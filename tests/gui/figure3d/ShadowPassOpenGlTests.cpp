// The gl suite of ShadowPass (gui.opengl): its depth program, its map (a complete framebuffer of a
// depth texture that compares, no colour buffer, of the size the frame, the quality, the GPU's
// memory profile and the context allow), the casters of a small rocket (the blunt Estes Alpha III
// of RendererTestSupport.h, its scene fitted by Scene3DOrchestrator) drawn into it only when it
// must be drawn again, the state it gives back, and released. Structural checks (no OpenGL error,
// the formats, parameters and bindings, how often the map was made and drawn) and, of the map the
// pass drew, only what U-M6-4 allows (FrameCoverage): it is not uniformly its cleared depth, and
// its drawn bounding box lies within +-2 texels of the CPU's projection of the casters through the
// light-space matrix.

#include <array>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>
#include <QRgb>
#include <QSize>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/ShadowPassState.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/ShadowPass.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Error.h"
#include "RendererTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using PassKind = FramePlan::PassKind;

/// The frame: small (llvmpipe), not square.
constexpr QSize kFrameSize(160, 120);
/// The tolerance of the drawn box of the map (FrameCoverage: the rasteriser's coverage rule).
constexpr int kTolerance = 2;
/// The map's cleared depth as FrameCoverage reads it (depthCoverageImage()).
constexpr QRgb kClearedDepth = qRgba(255, 255, 255, 255);

/// The blunt Alpha III's scene as the 3D host holds it (the camera fitted, the design view's
/// light, LOW quality, shadows on) and the plans of its frames.
class CasterScene
{
public:
    CasterScene()
      : m_orchestrator(*m_rocket.alpha.rocket, m_preferences, kFrameSize.width(),
                       kFrameSize.height(), kFrameSize.width(), kFrameSize.height())
    {
        RenderingConfiguration& config = m_orchestrator.getRenderingConfiguration();
        config.getQuality().setQuality(RenderQuality::LOW);
        config.getQuality().setShadowsEnabled(true);
        m_orchestrator.replaceRocketObjects(RocketMeshBuilder::prepareSnapshotObjects(
            RocketMeshBuilder::buildSnapshot(*m_rocket.alpha.rocket, RenderQuality::LOW),
            [](const TextureSource&) { return false; }));
        m_orchestrator.focusOnRocket();
        m_orchestrator.update();
    }

    [[nodiscard]] std::span<SceneObject> objects() noexcept { return m_orchestrator.getObjects(); }
    [[nodiscard]] std::span<const Light> lights() const noexcept
    {
        return m_orchestrator.getLightModel().getLights();
    }

    /// The plan of a frame of the scene as it is now.
    [[nodiscard]] FramePlan plan()
    {
        return FramePlan::create(m_orchestrator.getObjects(), m_selection,
                                 m_orchestrator.getRenderingConfiguration(),
                                 FramePlan::Frame{.framebufferWidth  = kFrameSize.width(),
                                                  .framebufferHeight = kFrameSize.height(),
                                                  .background        = {},
                                                  .renderBackground  = true,
                                                  .interactionMode   = false},
                                 m_preferences, m_cache);
    }

    /// The objects the plan's SHADOWS pass draws (the casters).
    [[nodiscard]] std::vector<SceneObject> casters(const FramePlan& plan)
    {
        std::vector<SceneObject> casters;
        for (const FramePlan::Draw& draw : plan.pass(PassKind::SHADOWS).draws)
        {
            casters.push_back(m_orchestrator.getObjects()[draw.object]);
        }
        return casters;
    }

private:
    BluntAlphaIII           m_rocket;
    InMemoryPreferences     m_preferences;
    Scene3DOrchestrator     m_orchestrator;
    SceneSelection          m_selection;
    UnfinishedMaterialCache m_cache;
};

/// The fixture: the gl suites' own, with a texture manager and the pass's checks.
class ShadowPassOpenGl : public OpenGlTest
{
protected:
    /// A pass for frames of @p width x @p height pixels, its maps at most @p maxShadowMapSize, or
    /// null after a test failure.
    [[nodiscard]] std::unique_ptr<ShadowPass> makePass(TextureStateManager& textures, int width,
                                                       int height, int maxShadowMapSize) const
    {
        const GlFunctions gl = currentGlFunctions();
        GlSceneState::configure(gl);
        Result<std::unique_ptr<ShadowPass>> pass =
            Gui::ShadowPass::create(gl, textures, width, height, maxShadowMapSize);
        if (!pass.has_value())
        {
            ADD_FAILURE() << pass.error().message;
            return nullptr;
        }
        return std::move(*pass);
    }

    /// The width and height of the level 0 of the 2D texture @p texture.
    [[nodiscard]] QSize textureSize(GLuint texture) const
    {
        QOpenGLFunctions_3_2_Core& gl       = functions();
        const GLint                previous = integerState(GL_TEXTURE_BINDING_2D);
        GLint                      width    = 0;
        GLint                      height   = 0;
        gl.glBindTexture(GL_TEXTURE_2D, texture);
        gl.glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        gl.glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        gl.glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
        return {width, height};
    }

    /// Whether @p pass's map is a complete framebuffer of its depth texture alone, of the state's
    /// size, compared GL_LEQUAL, clamped to a white border, linearly filtered.
    [[nodiscard]] ::testing::AssertionResult isADepthMap(const ShadowPass& pass) const
    {
        const GlFunctions gl      = currentGlFunctions();
        const GLuint      texture = pass.depthTexture();
        const GLint       format  = textureInternalFormat(texture);
        // Apple's software renderer reports the precision it stores.
        if (format != GL_DEPTH_COMPONENT24 && format != GL_DEPTH_COMPONENT32)
        {
            return ::testing::AssertionFailure() << "the map's format is " << format;
        }
        const int size = pass.state().shadowMapSize();
        if (textureSize(texture) != QSize(size, size))
        {
            return ::testing::AssertionFailure() << "the map is not " << size << " texels large";
        }
        const std::array<std::pair<GLenum, GLint>, 6> parameters{{
            {GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE},
            {GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL},
            {GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER},
            {GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER},
            {GL_TEXTURE_MIN_FILTER, GL_LINEAR},
            {GL_TEXTURE_MAG_FILTER, GL_LINEAR},
        }};
        for (const auto& [name, value] : parameters)
        {
            if (textureParameter(gl, texture, name) != value)
            {
                return ::testing::AssertionFailure()
                       << "the parameter " << name << " is " << textureParameter(gl, texture, name);
            }
        }
        if (textureBorderColor(gl, texture) != std::vector<float>{1.0F, 1.0F, 1.0F, 1.0F})
        {
            return ::testing::AssertionFailure() << "the border is not white";
        }
        return framebufferOfDepthAlone(pass.framebuffer());
    }

    /// Whether @p framebuffer is complete without a colour buffer to draw or read (its binding
    /// restored).
    [[nodiscard]] ::testing::AssertionResult framebufferOfDepthAlone(GLuint framebuffer) const
    {
        QOpenGLFunctions_3_2_Core& gl       = functions();
        const GLint                previous = integerState(GL_FRAMEBUFFER_BINDING);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        const GLenum status     = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER);
        const GLint  drawBuffer = integerState(GL_DRAW_BUFFER);
        const GLint  readBuffer = integerState(GL_READ_BUFFER);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            return ::testing::AssertionFailure() << "the map's framebuffer is not complete";
        }
        if (drawBuffer != GL_NONE || readBuffer != GL_NONE)
        {
            return ::testing::AssertionFailure() << "the map's framebuffer has a colour buffer";
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether the state @p render() left is the one it found (@p cull and @p cullFace, the
    /// viewport of kFrameSize), the polygon offset off, the default framebuffer bound and the
    /// depth program current.
    [[nodiscard]] ::testing::AssertionResult gaveTheStateBack(const ShadowPass& pass, bool cull,
                                                              GLint cullFace) const
    {
        QOpenGLFunctions_3_2_Core& gl = functions();
        if ((gl.glIsEnabled(GL_CULL_FACE) == GL_TRUE) != cull ||
            integerState(GL_CULL_FACE_MODE) != cullFace)
        {
            return ::testing::AssertionFailure() << "the culling was not given back";
        }
        if (gl.glIsEnabled(GL_POLYGON_OFFSET_FILL) == GL_TRUE)
        {
            return ::testing::AssertionFailure() << "the polygon offset is on";
        }
        std::array<GLint, 4> viewport{};
        gl.glGetIntegerv(GL_VIEWPORT, viewport.data());
        if (viewport != std::array<GLint, 4>{0, 0, kFrameSize.width(), kFrameSize.height()})
        {
            return ::testing::AssertionFailure() << "the viewport was not given back";
        }
        if (integerState(GL_DRAW_FRAMEBUFFER_BINDING) !=
            static_cast<GLint>(currentGlFunctions().defaultFramebuffer()))
        {
            return ::testing::AssertionFailure() << "the default framebuffer is not bound";
        }
        if (integerState(GL_CURRENT_PROGRAM) != static_cast<GLint>(pass.program().programId()))
        {
            return ::testing::AssertionFailure() << "the depth program is not current";
        }
        return ::testing::AssertionSuccess();
    }

    /// A frame's state before the pass: @p cull (culling on with @p cullFace, or off) and the
    /// frame's viewport.
    void setFrameState(bool cull, GLenum cullFace) const
    {
        QOpenGLFunctions_3_2_Core& gl = functions();
        if (cull)
        {
            gl.glEnable(GL_CULL_FACE);
        }
        else
        {
            gl.glDisable(GL_CULL_FACE);
        }
        gl.glCullFace(cullFace);
        gl.glViewport(0, 0, kFrameSize.width(), kFrameSize.height());
    }
};

TEST_F(ShadowPassOpenGl, MakesADepthMapThatComparesWithoutAColourBuffer)
{
    TextureStateManager               textures(currentGlFunctions());
    const std::unique_ptr<ShadowPass> pass =
        makePass(textures, 320, 160, GpuMemoryProfile::kMaxShadowMapSize);
    ASSERT_NE(pass, nullptr);
    EXPECT_GE(pass->uniforms().lightSpaceMatrix, 0);
    EXPECT_GE(pass->uniforms().model, 0);
    // max(320, 160) at the scale 1 (no quality yet), at least 1024.
    EXPECT_EQ(pass->state().shadowMapSize(), ShadowPassState::kMinShadowMapSize);
    EXPECT_EQ(pass->mapsMade(), 1U);
    EXPECT_EQ(pass->mapsDrawn(), 0U);
    EXPECT_TRUE(isADepthMap(*pass));
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(currentGlFunctions().defaultFramebuffer()));
    // No shadow yet: the map's texture with the identity.
    EXPECT_TRUE(pass->state().isEnabled());
    EXPECT_FALSE(pass->state().hasShadowMap());
    EXPECT_EQ(pass->mapTexture().depthTexture, pass->depthTexture());
    EXPECT_EQ(pass->mapTexture().lightSpaceMatrix, Matrix4f());
    expectNoError("after the map was made");

    pass->release();
    EXPECT_EQ(pass->framebuffer(), 0U);
    EXPECT_EQ(pass->depthTexture(), 0U);
    EXPECT_EQ(pass->program().programId(), 0U);
    pass->release();
    expectNoError("after the pass was released");
}

TEST_F(ShadowPassOpenGl, TheMapFollowsTheFrameTheQualityAndTheLargestMap)
{
    TextureStateManager textures(currentGlFunctions());
    // A GPU that shares the system's memory: at most 2048 (O-M6-19).
    const std::unique_ptr<ShadowPass> constrained =
        makePass(textures, 1500, 10, GpuMemoryProfile::kConstrainedMaxShadowMapSize);
    ASSERT_NE(constrained, nullptr);
    EXPECT_EQ(constrained->state().shadowMapSize(), 1500);
    ASSERT_TRUE(constrained->setQuality(RenderQuality::HIGH).has_value());
    EXPECT_EQ(constrained->state().shadowMapSize(), GpuMemoryProfile::kConstrainedMaxShadowMapSize);
    EXPECT_EQ(constrained->mapsMade(), 2U);
    EXPECT_TRUE(isADepthMap(*constrained));
    // The same quality: nothing made again; a frame whose map has the same size: neither.
    ASSERT_TRUE(constrained->setQuality(RenderQuality::HIGH).has_value());
    ASSERT_TRUE(constrained->resize(1600, 10).has_value());
    EXPECT_EQ(constrained->mapsMade(), 2U);
    // A smaller frame: 1024.
    ASSERT_TRUE(constrained->resize(400, 300).has_value());
    EXPECT_EQ(constrained->state().shadowMapSize(), ShadowPassState::kMinShadowMapSize);
    EXPECT_EQ(constrained->mapsMade(), 3U);
    EXPECT_TRUE(isADepthMap(*constrained));
    constrained->release();

    // Another GPU: 1500 x 1.4.
    const std::unique_ptr<ShadowPass> unconstrained =
        makePass(textures, 1500, 10, GpuMemoryProfile::kMaxShadowMapSize);
    ASSERT_NE(unconstrained, nullptr);
    ASSERT_TRUE(unconstrained->setQuality(RenderQuality::HIGH).has_value());
    EXPECT_EQ(unconstrained->state().shadowMapSize(), 2100);
    EXPECT_TRUE(isADepthMap(*unconstrained));
    unconstrained->release();

    // At most the context's largest texture.
    const std::unique_ptr<ShadowPass> context = makePass(textures, 320, 160, 1 << 20);
    ASSERT_NE(context, nullptr);
    EXPECT_EQ(context->state().maxShadowMapSize(), integerState(GL_MAX_TEXTURE_SIZE));
    context->release();
    expectNoError("after the passes were released");
}

TEST_F(ShadowPassOpenGl, DrawsTheCastersOnlyWhenTheMapMustBeDrawnAgain)
{
    const GlFunctions                 gl = currentGlFunctions();
    TextureStateManager               textures(gl);
    GlMeshCache                       meshes(gl);
    CasterScene                       scene;
    const std::unique_ptr<ShadowPass> pass = makePass(
        textures, kFrameSize.width(), kFrameSize.height(), GpuMemoryProfile::kMaxShadowMapSize);
    ASSERT_NE(pass, nullptr);
    ASSERT_TRUE(pass->setQuality(RenderQuality::LOW).has_value());
    const FramePlan plan = scene.plan();
    ASSERT_TRUE(plan.runs(PassKind::SHADOWS));
    ASSERT_FALSE(plan.pass(PassKind::SHADOWS).draws.empty());

    // "3D Figure"'s frame: culling off.
    setFrameState(false, GL_BACK);
    ASSERT_TRUE(pass->render(plan, scene.objects(), scene.lights(), meshes).has_value());
    EXPECT_EQ(pass->mapsDrawn(), 1U);
    EXPECT_TRUE(pass->state().hasShadowMap());
    EXPECT_EQ(pass->state().castingLightIndex(), 0);
    EXPECT_NE(pass->mapTexture().lightSpaceMatrix, Matrix4f());
    EXPECT_TRUE(gaveTheStateBack(*pass, false, GL_BACK));
    expectNoError("after the casters were drawn");

    // Nothing changed: the map is kept.
    ASSERT_TRUE(pass->render(plan, scene.objects(), scene.lights(), meshes).has_value());
    EXPECT_EQ(pass->mapsDrawn(), 1U);
    EXPECT_TRUE(pass->state().hasShadowMap());

    // A caster turned, culling on with front faces culled before: drawn again, the culling given
    // back.
    scene.objects().front().getModelMatrix().rotateX(0.3F);
    setFrameState(true, GL_FRONT);
    ASSERT_TRUE(pass->render(scene.plan(), scene.objects(), scene.lights(), meshes).has_value());
    EXPECT_EQ(pass->mapsDrawn(), 2U);
    EXPECT_TRUE(gaveTheStateBack(*pass, true, GL_FRONT));

    // Shadows off (an interaction that reduces the effects): no shadow, the map stays for unit 2.
    pass->setEnabled(false);
    ASSERT_TRUE(pass->render(scene.plan(), scene.objects(), scene.lights(), meshes).has_value());
    EXPECT_EQ(pass->mapsDrawn(), 2U);
    EXPECT_FALSE(pass->state().hasShadowMap());
    EXPECT_EQ(pass->mapTexture().depthTexture, pass->depthTexture());
    EXPECT_NE(pass->depthTexture(), 0U);
    EXPECT_EQ(pass->mapTexture().lightSpaceMatrix, Matrix4f());

    // On again: the first frame draws it again.
    pass->setEnabled(true);
    ASSERT_TRUE(pass->render(scene.plan(), scene.objects(), scene.lights(), meshes).has_value());
    EXPECT_EQ(pass->mapsDrawn(), 3U);
    expectNoError("after the frames");

    meshes.release();
    pass->release();
    expectNoError("after the pass was released");
}

TEST_F(ShadowPassOpenGl, TheMapHoldsTheCastersWhereTheLightSeesThem)
{
    const GlFunctions                 gl = currentGlFunctions();
    TextureStateManager               textures(gl);
    GlMeshCache                       meshes(gl);
    CasterScene                       scene;
    const std::unique_ptr<ShadowPass> pass = makePass(
        textures, kFrameSize.width(), kFrameSize.height(), GpuMemoryProfile::kMaxShadowMapSize);
    ASSERT_NE(pass, nullptr);
    ASSERT_TRUE(pass->setQuality(RenderQuality::LOW).has_value());
    const FramePlan plan = scene.plan();
    setFrameState(true, GL_BACK);
    ASSERT_TRUE(pass->render(plan, scene.objects(), scene.lights(), meshes).has_value());
    ASSERT_EQ(pass->mapsDrawn(), 1U);

    const int           size = pass->state().shadowMapSize();
    const FrameCoverage coverage =
        frameCoverage(depthCoverageImage(gl, pass->depthTexture(), size), kClearedDepth);
    EXPECT_TRUE(coverage.valid);
    EXPECT_FALSE(coverage.uniform);
    const std::vector<SceneObject> casters = scene.casters(plan);
    EXPECT_TRUE(boundsWithin(
        coverage.drawnBounds,
        projectedCoveredPixels(casters, pass->state().lightSpaceMatrix(), QSize(size, size)),
        kTolerance));
    expectNoError("after the map was read");

    meshes.release();
    pass->release();
}

}  // namespace

}  // namespace QtRocket::Gui::Test
