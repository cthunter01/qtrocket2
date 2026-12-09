#include "QtRocket/gui/figure3d/RealisticRenderer.h"

#include <algorithm>
#include <expected>
#include <memory>
#include <optional>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/AmbientOcclusionPass.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/CaretsPass.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/FxaaPass.h"
#include "QtRocket/gui/figure3d/GeometryPass.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/MaterialBinder.h"
#include "QtRocket/gui/figure3d/OutlinePass.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/SceneLighting.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/ShadowPass.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

using PassKind = FramePlan::PassKind;

/// The size of a frame: at least one pixel.
[[nodiscard]] int frameExtent(int extent) noexcept
{
    return std::max(1, extent);
}

}  // namespace

Result<std::unique_ptr<RealisticRenderer>> RealisticRenderer::create(
    const GlFunctions& gl, DecalTextureLookup& textureLookup,
    const RenderingConfiguration& configuration, int framebufferWidth, int framebufferHeight,
    std::optional<GpuMemoryProfile> memoryProfile)
{
    QTROCKET_ASSERT(gl.isCurrent());
    // Detected before any target is made: it decides how many samples the scene target may have.
    GpuMemoryProfile profile =
        memoryProfile.has_value() ? std::move(*memoryProfile) : GpuMemoryProfile::detect(gl);
    auto renderer = std::make_unique<RealisticRenderer>(
        Token{}, gl, textureLookup, std::move(profile), configuration.getQuality().getQuality(),
        frameExtent(framebufferWidth), frameExtent(framebufferHeight));
    if (Result<void> made = renderer->initialize(configuration); !made.has_value())
    {
        renderer->release();
        return std::unexpected(std::move(made.error()));
    }
    return renderer;
}

RealisticRenderer::RealisticRenderer(Token /*token*/, GlFunctions gl,
                                     DecalTextureLookup& textureLookup,
                                     GpuMemoryProfile memoryProfile, RenderQuality caretQuality,
                                     int width, int height)
  : m_gl(std::move(gl)),
    m_profile(std::move(memoryProfile)),
    m_textures(m_gl),
    m_decalTextures(textureLookup, DecalTextureCache::openGlTextures(m_gl, &m_textures)),
    m_unfinishedMaterials(textureLookup.loadCheck()),
    m_meshes(m_gl),
    m_background(m_gl),
    m_caretsState(caretQuality),
    m_width(width),
    m_height(height)
{
}

RealisticRenderer::~RealisticRenderer() = default;

Result<void> RealisticRenderer::initialize(const RenderingConfiguration& configuration)
{
    Result<std::unique_ptr<ShaderProgram>> mainProgram = ShaderProgram::create(
        m_gl, ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
    if (!mainProgram.has_value())
    {
        return std::unexpected(std::move(mainProgram.error()));
    }
    m_mainProgram                                 = std::move(*mainProgram);
    const Result<MainShaderUniforms> mainUniforms = MainShaderUniforms::resolve(*m_mainProgram);
    if (!mainUniforms.has_value())
    {
        return std::unexpected(mainUniforms.error());
    }
    m_mainUniforms = *mainUniforms;

    Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(m_gl);
    if (!quad.has_value())
    {
        return std::unexpected(std::move(quad.error()));
    }
    m_quad = std::move(*quad);

    Result<std::unique_ptr<RenderTarget>> target = RenderTarget::create(
        m_gl, m_width, m_height,
        requestedSceneSamples(configuration.getQuality().getSceneSampleCount()), &m_textures);
    if (!target.has_value())
    {
        return std::unexpected(std::move(target.error()));
    }
    m_target          = std::move(*target);
    m_resolvedTexture = m_target->colorTexture();

    // createShadowPass(): the map at most the memory profile's size, the configuration's quality
    // and shadows.
    Result<std::unique_ptr<ShadowPass>> shadows =
        ShadowPass::create(m_gl, m_textures, m_width, m_height, m_profile.maxShadowMapSize());
    if (!shadows.has_value())
    {
        return std::unexpected(std::move(shadows.error()));
    }
    m_shadows = std::move(*shadows);
    if (Result<void> quality = m_shadows->setQuality(configuration.getQuality().getQuality());
        !quality.has_value())
    {
        return quality;
    }
    m_shadows->setEnabled(configuration.getQuality().isShadowsEnabled());

    m_lighting = std::make_unique<SceneLighting>(*m_mainProgram, m_mainUniforms, m_textures);
    m_binder   = std::make_unique<MaterialBinder>(*m_mainProgram, m_mainUniforms, m_textures,
                                                  m_decalTextures);
    Result<std::unique_ptr<GeometryPass>> geometry =
        GeometryPass::create(m_gl,
                             GeometryPass::Resources{.program  = m_mainProgram.get(),
                                                     .uniforms = &m_mainUniforms,
                                                     .binder   = m_binder.get(),
                                                     .meshes   = &m_meshes},
                             *m_quad, m_textures);
    if (!geometry.has_value())
    {
        return std::unexpected(std::move(geometry.error()));
    }
    m_geometry = std::move(*geometry);

    // createCaretsPass(): the pass, then its resize() with the frame's size.
    Result<std::unique_ptr<CaretsPass>> carets = CaretsPass::create(m_gl, m_caretsState);
    if (!carets.has_value())
    {
        return std::unexpected(std::move(carets.error()));
    }
    m_carets = std::move(*carets);
    m_caretsState.resize(m_width, m_height);

    // createCameraPointOfInterestPass(): the pass, then its resize() with the frame's size.
    Result<std::unique_ptr<CameraPointOfInterestPass>> pointOfInterest =
        CameraPointOfInterestPass::create(m_gl, m_width, m_height);
    if (!pointOfInterest.has_value())
    {
        return std::unexpected(std::move(pointOfInterest.error()));
    }
    m_pointOfInterest = std::move(*pointOfInterest);

    // The post-processing passes.
    Result<std::unique_ptr<AmbientOcclusionPass>> ambientOcclusion =
        AmbientOcclusionPass::create(m_gl, *m_quad, m_textures, m_width, m_height);
    if (!ambientOcclusion.has_value())
    {
        return std::unexpected(std::move(ambientOcclusion.error()));
    }
    m_ambientOcclusion = std::move(*ambientOcclusion);

    Result<std::unique_ptr<OutlinePass>> outline =
        OutlinePass::create(m_gl,
                            OutlinePass::Resources{.mainProgram  = m_mainProgram.get(),
                                                   .mainUniforms = &m_mainUniforms,
                                                   .quad         = m_quad.get(),
                                                   .textures     = &m_textures},
                            selectionColor(), m_width, m_height);
    if (!outline.has_value())
    {
        return std::unexpected(std::move(outline.error()));
    }
    m_outline = std::move(*outline);

    Result<std::unique_ptr<FxaaPass>> fxaa =
        FxaaPass::create(m_gl, *m_quad, &m_textures, m_width, m_height);
    if (!fxaa.has_value())
    {
        return std::unexpected(std::move(fxaa.error()));
    }
    m_fxaa = std::move(*fxaa);

    return GlErrors::check(m_gl, "renderer initialization");
}

Result<void> RealisticRenderer::render(const FrameInput& input)
{
    return render(input, m_gl.defaultFramebuffer());
}

Result<void> RealisticRenderer::render(const FrameInput& input, GLuint targetFramebuffer)
{
    QTROCKET_ASSERT(input.selection != nullptr && input.configuration != nullptr &&
                    input.preferences != nullptr && input.camera != nullptr &&
                    input.rotation != nullptr && input.lights != nullptr);
    QTROCKET_ASSERT(!m_released);
    QTROCKET_ASSERT(m_gl.isCurrent());

    m_lastPlan.emplace(FramePlan::create(input.objects, *input.selection, *input.configuration,
                                         input.frame, *input.preferences, m_unfinishedMaterials));
    const FramePlan& plan = *m_lastPlan;

    // GLErrors.beginResourceCreation() (Java's at each rebuild of the scene, before its meshes and
    // textures are made; QtRocket makes them at their first draw): what was left before the frame
    // (by Qt, or by the draws of the frame before) is not blamed on the frame's uploads and
    // targets; a lone transient GL_INVALID_FRAMEBUFFER_OPERATION goes, any other fails the frame.
    Result<void> drawn = GlErrors::beginResourceCreation(m_gl, "3D view frame");
    // Before the frame (Java: the panel's resize() and the configuration listener's setSamples()).
    if (drawn.has_value())
    {
        drawn = resize(plan.frame().framebufferWidth, plan.frame().framebufferHeight);
    }
    if (drawn.has_value())
    {
        drawn = m_target->setSamples(requestedSceneSamples(plan.sampleCount()));
    }
    if (drawn.has_value())
    {
        drawn = m_shadows->setQuality(input.configuration->getQuality().getQuality());
    }
    if (drawn.has_value())
    {
        m_caretsState.setDisplayScale(input.displayScale);
        m_caretsState.setPositionsOfDesign(input.carets.cg, input.carets.cp, input.carets.length);
        drawn = drawFrame(plan, input);
    }
    if (!drawn.has_value())
    {
        m_resolvedTexture = 0;
        m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
        return drawn;
    }
    present(targetFramebuffer);
    return {};
}

void RealisticRenderer::present(GLuint framebuffer) const
{
    m_quad->present(m_resolvedTexture, m_width, m_height, framebuffer);
}

Result<void> RealisticRenderer::drawFrame(const FramePlan& plan, const FrameInput& input)
{
    m_lastChain = PostProcessingChain{};
    // Some passes bind textures directly instead of going through the manager: the frame's first
    // binds start from what it does not know.
    m_textures.reset();
    m_decalTextures.reclaimStaleTextures({});
    m_meshes.reclaimUnusedMeshes(input.objects);

    const Camera& camera = *input.camera;
    prepareFrameGLState(plan);
    // Rebuilding a complex shadow map for every mouse event can keep weaker drivers continuously
    // saturated (Java's comment): the plan's SHADOWS pass does not run during an interaction that
    // reduces the effects, and the first idle frame makes the map again.
    m_shadows->setEnabled(plan.runs(PassKind::SHADOWS));
    if (Result<void> shadows =
            m_shadows->render(plan, input.objects, input.lights->getLights(), m_meshes);
        !shadows.has_value())
    {
        return shadows;
    }
    m_gl->glViewport(0, 0, m_width, m_height);

    // The main program's uniforms that are constant for the frame, the shadow map's among them.
    m_lighting->bindFrameUniforms(
        camera.getViewMatrix(), camera.getProjectionMatrix(), camera.getPosition(),
        SceneLightingUniforms::compute(input.lights->getLights(), *input.configuration,
                                       plan.reducesInteractionEffects(),
                                       m_shadows->state().shadowMap()),
        m_shadows->mapTexture());

    if (Result<void> scene = renderSceneToTarget(plan, input); !scene.has_value())
    {
        return scene;
    }

    // Passes bound textures behind the manager: it forgets them before the post-processing.
    m_textures.reset();

    const Result<GLuint> finalTexture = runPostProcessingChain(plan, input);
    if (!finalTexture.has_value())
    {
        return std::unexpected(finalTexture.error());
    }
    resolveFinalTexture(*finalTexture);
    return {};
}

void RealisticRenderer::prepareFrameGLState(const FramePlan& plan) const
{
    m_gl->glEnable(GL_DEPTH_TEST);
    if (plan.cullsBackFaces())
    {
        m_gl->glEnable(GL_CULL_FACE);
        m_gl->glCullFace(GL_BACK);
    }
    else
    {
        m_gl->glDisable(GL_CULL_FACE);
    }
}

Result<void> RealisticRenderer::renderSceneToTarget(const FramePlan& plan, const FrameInput& input)
{
    const Camera& camera = *input.camera;
    m_target->bind();
    m_gl->glViewport(0, 0, m_width, m_height);
    m_background.render(plan);
    if (Result<void> opaque = m_geometry->render(plan, input.objects); !opaque.has_value())
    {
        return opaque;
    }

    // The opaque scene's multisampling resolved before the transparency: its attachments are
    // single-sampled and share the resolved depth texture.
    m_target->unbind();
    m_target->bindResolved();
    if (Result<void> transparent = m_geometry->renderTransparent(plan, input.objects, *m_target);
        !transparent.has_value())
    {
        return transparent;
    }

    // The particles, the smoke and the flames are out (U-M6-1).
    if (plan.runs(PassKind::CARETS))
    {
        m_carets->render(m_caretsState, input.configuration->getVisualEffects(), *input.rotation,
                         camera.getViewMatrix(), camera.getProjectionMatrix(),
                         CaretsPass::themeColors());
    }
    // The pass checks "Show rotation pivot" itself (CameraPointOfInterestPass.java:57): the plan.
    if (plan.runs(PassKind::POINT_OF_INTEREST))
    {
        m_pointOfInterest->render(
            CameraPointOfInterestPass::markerPosition(input.configuration->getVisualEffects(),
                                                      *input.rotation, camera),
            camera.getViewMatrix(), camera.getProjectionMatrix(),
            CameraPointOfInterestPass::themeColor());
    }
    m_target->unbindResolved();
    return {};
}

Result<GLuint> RealisticRenderer::runPostProcessingChain(const FramePlan&  plan,
                                                         const FrameInput& input)
{
    GLuint current         = m_target->colorTexture();
    m_lastChain.sceneColor = current;
    // The plan runs it while it is on and the frame does not reduce its effects.
    if (plan.runs(PassKind::AMBIENT_OCCLUSION))
    {
        m_lastChain.ambientOcclusionInput = current;
        m_ambientOcclusion->render(current, m_target->depthTexture(),
                                   input.camera->getProjectionMatrix(),
                                   input.configuration->getQuality());
        current = m_ambientOcclusion->outputTexture();
    }
    // The motion blur is out (U-M6-1).

    // The outline is screen-space and full-frame: the plan skips it while the frame reduces its
    // effects.
    if (plan.runs(PassKind::OUTLINE))
    {
        m_lastChain.outlineInput  = current;
        const Camera&      camera = *input.camera;
        const Result<void> outline =
            m_outline->render(current, plan, input.objects, m_meshes, camera.getViewMatrix(),
                              camera.getProjectionMatrix());
        if (!outline.has_value())
        {
            return std::unexpected(outline.error());
        }
        current = m_outline->outputTexture();
    }
    if (plan.runs(PassKind::FXAA))
    {
        m_lastChain.fxaaInput = current;
        m_fxaa->render(current);
        current = m_fxaa->outputTexture();
    }
    m_lastChain.output = current;
    return current;
}

void RealisticRenderer::resolveFinalTexture(GLuint currentTexture)
{
    if (currentTexture == 0)
    {
        m_resolvedTexture = 0;
        return;
    }
    if (currentTexture == m_target->colorTexture())
    {
        m_resolvedTexture = currentTexture;
        return;
    }
    m_quad->copyTextureTo(*m_target, currentTexture, m_width, m_height);
    m_resolvedTexture = m_target->colorTexture();
}

Result<void> RealisticRenderer::resize(int width, int height)
{
    const int newWidth  = frameExtent(width);
    const int newHeight = frameExtent(height);
    if (newWidth == m_width && newHeight == m_height)
    {
        return {};
    }
    QTROCKET_ASSERT(!m_released);
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_width  = newWidth;
    m_height = newHeight;

    Result<void> resized = m_target->resize(m_width, m_height);
    m_resolvedTexture    = m_target->colorTexture();
    if (resized.has_value())
    {
        resized = m_shadows->resize(m_width, m_height);
    }
    m_geometry->resize(m_width, m_height);
    if (resized.has_value())
    {
        resized = m_ambientOcclusion->resize(m_width, m_height);
    }
    if (resized.has_value())
    {
        resized = m_outline->resize(m_width, m_height);
    }
    if (resized.has_value())
    {
        resized = m_fxaa->resize(m_width, m_height);
    }
    m_caretsState.resize(m_width, m_height);
    m_pointOfInterest->resize(m_width, m_height);
    if (!resized.has_value())
    {
        // No size: the next frame (or resize()) makes every target again.
        m_width  = 0;
        m_height = 0;
    }
    return resized;
}

void RealisticRenderer::resetTextureState()
{
    m_textures.reset();
}

void RealisticRenderer::release()
{
    if (m_released)
    {
        return;
    }
    m_released = true;
    QTROCKET_ASSERT(m_gl.isCurrent());
    if (m_carets != nullptr)
    {
        m_carets->release();
    }
    if (m_pointOfInterest != nullptr)
    {
        m_pointOfInterest->release();
    }
    if (m_shadows != nullptr)
    {
        m_shadows->release();
    }
    if (m_geometry != nullptr)
    {
        m_geometry->release();
    }
    m_meshes.release();
    m_decalTextures.release();
    m_unfinishedMaterials.clear();
    if (m_ambientOcclusion != nullptr)
    {
        m_ambientOcclusion->release();
    }
    if (m_outline != nullptr)
    {
        m_outline->release();
    }
    if (m_fxaa != nullptr)
    {
        m_fxaa->release();
    }
    if (m_quad != nullptr)
    {
        m_quad->release();
    }
    if (m_mainProgram != nullptr)
    {
        m_mainProgram->release();
    }
    if (m_target != nullptr)
    {
        m_target->release();
    }
    m_resolvedTexture = 0;
    m_textures.reset();
}

GLuint RealisticRenderer::resolvedFramebuffer() const noexcept
{
    return m_target != nullptr ? m_target->framebuffer() : 0;
}

int RealisticRenderer::sceneSampleCount() const noexcept
{
    return m_target != nullptr ? m_target->samples() : 0;
}

Vector4f RealisticRenderer::selectionColor()
{
    return ColorSpace::srgbToLinear(Vector4f(1.0F, 0.2F, 0.1F, 1.0F));
}

int RealisticRenderer::requestedSceneSamples(int requested) const noexcept
{
    return m_profile.sceneSampleCount(requested);
}

}  // namespace QtRocket::Gui
