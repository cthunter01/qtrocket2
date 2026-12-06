// The gl suite of FullscreenQuad and the GL foundation as a whole (gui.opengl; the smoke test of
// Milestone 6 run 1): one opaque triangle drawn through OpenRocket's main program
// (vertex.glsl and fragment.glsl) with MainShaderUniforms set as OpenRocket's frame sets them
// (SceneLighting.bindFrameUniforms(), GeometryPass.render(), DefaultMaterialBinder.bind() of a
// finished object without a texture) into a RenderTarget, resolved, and presented through the
// full-screen quad's gamma pass into a framebuffer object; also copied (copyTextureTo()) and drawn
// as a texture (drawTexture()). The frame is checked only as U-M6-4 allows: not uniformly the
// background, and the drawn pixels' bounding box within +-2 pixels of the CPU's projection of the
// three vertices with the same matrices (FrameCoverage). No OpenGL error after any step.

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

#include <QGenericMatrix>
#include <QMatrix4x4>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QVector3D>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using FullscreenQuadOpenGl = OpenGlTest;

/// The frame: small (llvmpipe), not square (a swapped axis shows).
constexpr QSize kFrameSize(160, 120);
/// The background, linear and opaque: channels of 0 and 1, which the sRGB encodings and the
/// gamma pass keep exactly (FrameCoverage compares it exactly).
constexpr QRgb kBackground = qRgb(0, 0, 255);

/// A vertex of GlMesh's layout.
struct SceneVertex
{
    std::array<float, 3> position;
    std::array<float, 3> normal;
    std::array<float, 2> uv;
    std::int32_t         surfaceId;
};
static_assert(sizeof(SceneVertex) == GlMesh::kVertexStride);

/// The triangle, counter-clockwise seen from the camera, facing it, on the outside surface (0).
constexpr std::array<SceneVertex, 3>   kTriangle{{
    {.position  = {-1.0F, -0.5F, 0.0F},
     .normal    = {0.0F, 0.0F, 1.0F},
     .uv        = {0.0F, 0.0F},
     .surfaceId = 0},
    {.position  = {1.0F, -0.5F, 0.0F},
     .normal    = {0.0F, 0.0F, 1.0F},
     .uv        = {1.0F, 0.0F},
     .surfaceId = 0},
    {.position  = {0.0F, 1.0F, 0.0F},
     .normal    = {0.0F, 0.0F, 1.0F},
     .uv        = {0.5F, 1.0F},
     .surfaceId = 0},
}};
constexpr std::array<std::uint32_t, 3> kIndices{0, 1, 2};

/// The camera's place.
constexpr QVector3D kEye(0.0F, 0.0F, 5.0F);

/// The model matrix: turned by 20 degrees about y, so that it is not the identity.
[[nodiscard]] QMatrix4x4 modelMatrix()
{
    QMatrix4x4 model;
    model.rotate(20.0F, 0.0F, 1.0F, 0.0F);
    return model;
}

[[nodiscard]] QMatrix4x4 viewMatrix()
{
    QMatrix4x4 view;
    view.lookAt(kEye, QVector3D(0.0F, 0.0F, 0.0F), QVector3D(0.0F, 1.0F, 0.0F));
    return view;
}

[[nodiscard]] QMatrix4x4 projectionMatrix()
{
    QMatrix4x4 projection;
    projection.perspective(
        30.0F, static_cast<float>(kFrameSize.width()) / static_cast<float>(kFrameSize.height()),
        0.1F, 100.0F);
    return projection;
}

/// @p matrix column by column, as a uniform takes it.
[[nodiscard]] std::span<const float, 16> columns(const QMatrix4x4& matrix)
{
    return std::span<const float, 16>(matrix.constData(), 16);
}

[[nodiscard]] std::span<const float, 9> columns(const QMatrix3x3& matrix)
{
    return std::span<const float, 9>(matrix.constData(), 9);
}

/// Where the CPU puts the triangle in the frame.
[[nodiscard]] QRect expectedPixels()
{
    std::array<QVector3D, kTriangle.size()> points;
    for (std::size_t index = 0; index < kTriangle.size(); ++index)
    {
        const std::array<float, 3>& position = kTriangle.at(index).position;
        points.at(index)                     = QVector3D(position[0], position[1], position[2]);
    }
    return projectedPixelBounds(projectionMatrix() * viewMatrix() * modelMatrix(), points,
                                kFrameSize);
}

/// SceneLighting.bindFrameUniforms() for the design view: the camera, no shadows (the shadow map
/// on unit 2 all the same), the scene's one directional light (Scene.java:68-70), no fog, the
/// default ambient light (VisualEffectsSettings' 0.1), no roughness bump.
void bindFrameUniforms(const ShaderProgram& program, const MainShaderUniforms& uniforms,
                       TextureStateManager& textures)
{
    program.use();
    const QMatrix4x4 projection = projectionMatrix();
    const QMatrix4x4 view       = viewMatrix();
    program.setUniformMatrix4f(uniforms.projection, columns(projection));
    program.setUniformMatrix4f(uniforms.view, columns(view));
    program.setUniformVector3f(uniforms.viewPos, kEye.x(), kEye.y(), kEye.z());
    const QMatrix4x4 lightSpace;
    program.setUniformMatrix4f(uniforms.lightSpaceMatrix, columns(lightSpace));
    textures.bindTexture(TextureStateManager::kShadowMapUnit, GL_TEXTURE_2D, 0);
    program.setUniformInt(uniforms.shadowMap, TextureStateManager::kShadowMapUnit);
    program.setUniformInt(uniforms.shadowsEnabled, 0);
    program.setUniformInt(uniforms.shadowLightIndex, -1);
    program.setUniformFloat(uniforms.shadowStrength, 0.0F);
    program.setUniformInt(uniforms.numLights, 1);
    const QVector3D direction = QVector3D(-0.5F, -1.0F, -0.5F).normalized();
    program.setUniformInt(uniforms.lights[0].type, 0);
    program.setUniformVector3f(uniforms.lights[0].position, 0.0F, 0.0F, 0.0F);
    program.setUniformVector3f(uniforms.lights[0].direction, direction.x(), direction.y(),
                               direction.z());
    program.setUniformVector3f(uniforms.lights[0].color, 1.0F, 1.0F, 1.0F);
    program.setUniformInt(uniforms.fogEnabled, 0);
    program.setUniformFloat(uniforms.ambientLightFactor, 0.1F);
    program.setUniformInt(uniforms.enableRoughnessBump, 0);
}

/// GeometryPass.render()'s state for the opaque objects, and DefaultMaterialBinder.bind() of a
/// finished object without a texture: a solid paint, white specular, opaque.
void bindOpaqueObject(const GlFunctions& gl, const ShaderProgram& program,
                      const MainShaderUniforms& uniforms)
{
    program.setUniformInt(uniforms.transparencyOutputMode,
                          transparencyOutputModeShaderValue(TransparencyOutputMode::SCENE_COLOR));
    gl->glDisable(GL_BLEND);
    gl->glEnable(GL_DEPTH_TEST);
    gl->glDepthMask(GL_TRUE);
    const QMatrix4x4 model        = modelMatrix();
    const QMatrix3x3 normalMatrix = model.normalMatrix();
    const QMatrix4x4 textureTransform;
    program.setUniformMatrix4f(uniforms.model, columns(model));
    program.setUniformMatrix3f(uniforms.normalMatrix, columns(normalMatrix));
    program.setUniformInt(uniforms.isUnlit, 0);
    program.setUniformInt(uniforms.xrayMode, 0);
    program.setUniformVector3f(uniforms.objectColor, 0.8F, 0.3F, 0.1F);
    program.setUniformVector3f(uniforms.materialSpecular, 1.0F, 1.0F, 1.0F);
    program.setUniformInt(uniforms.renderStyle, 0);
    program.setUniformFloat(uniforms.shine, 0.5F);
    program.setUniformFloat(uniforms.roughnessScale, 0.0F);
    program.setUniformFloat(uniforms.roughnessStrength, 0.0F);
    program.setUniformInt(uniforms.textureOpacityAffectsAlpha, 1);
    program.setUniformInt(uniforms.hideInnerSurfaces, 0);
    program.setUniformFloat(uniforms.opacity, 1.0F);
    program.setUniformMatrix4f(uniforms.textureTransformMatrix, columns(textureTransform));
    program.setUniformInt(uniforms.textureSampler, TextureStateManager::kMaterialTextureUnit);
    program.setUniformInt(uniforms.hasTexture, 0);
    program.setUniformInt(uniforms.forceWhite, 0);
}

/// GLScenePanel.configureGlState() (GLScenePanel.java:877-891): the state OpenRocket's renderer
/// assumes, set once when its context is set up, before anything is made or drawn: the depth test,
/// back-face culling and GL_FRAMEBUFFER_SRGB, so that the linear colours the passes write into the
/// sRGB targets (RenderTarget, PostProcessTarget) are encoded from the first frame on (the 3D
/// host's initializeGL() does the same).
void configureGlState(const GlFunctions& gl)
{
    gl->glEnable(GL_DEPTH_TEST);
    gl->glEnable(GL_CULL_FACE);
    gl->glEnable(GL_FRAMEBUFFER_SRGB);
}

/// The GL foundation's objects for one opaque triangle, made in the current context: the main
/// program and its uniforms, the triangle's mesh, the scene target (with the samples asked for,
/// clamped), the full-screen quad and a framebuffer object of the frame's size to present into;
/// the context's state first set as OpenRocket's set-up sets it (configureGlState()).
class OpaqueTriangleScene
{
public:
    OpaqueTriangleScene(const GlFunctions& gl, int samples)
      : m_gl(gl), m_textures(gl), m_presented(kFrameSize)
    {
        configureGlState(gl);
        Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
            gl, ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
        if (!program.has_value())
        {
            ADD_FAILURE() << program.error().message;
            return;
        }
        m_program                                 = std::move(*program);
        const Result<MainShaderUniforms> uniforms = MainShaderUniforms::resolve(*m_program);
        Result<std::unique_ptr<GlMesh>>  mesh =
            GlMesh::create(gl, std::as_bytes(std::span(kTriangle)), kIndices);
        Result<std::unique_ptr<RenderTarget>> target =
            RenderTarget::create(gl, kFrameSize.width(), kFrameSize.height(), samples, &m_textures);
        Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
        if (!uniforms.has_value() || !mesh.has_value() || !target.has_value() || !quad.has_value())
        {
            ADD_FAILURE() << "the scene cannot be made";
            return;
        }
        m_uniforms = *uniforms;
        m_mesh     = std::move(*mesh);
        m_target   = std::move(*target);
        m_quad     = std::move(*quad);
    }

    /// Whether everything was made.
    [[nodiscard]] bool isReady() const noexcept
    {
        return m_program != nullptr && m_mesh != nullptr && m_target != nullptr &&
               m_quad != nullptr && m_presented.isValid();
    }

    /// RealisticRenderer's frame up to the post-processing: the frame's state and uniforms, the
    /// scene target cleared to the background, the triangle drawn, the target resolved.
    void render()
    {
        // RealisticRenderer.prepareFrameGLState(): a finished view culls back faces.
        m_gl->glEnable(GL_DEPTH_TEST);
        m_gl->glEnable(GL_CULL_FACE);
        m_gl->glCullFace(GL_BACK);
        bindFrameUniforms(*m_program, m_uniforms, m_textures);
        m_target->bind();
        m_gl->glViewport(0, 0, kFrameSize.width(), kFrameSize.height());
        // RealisticRenderer.clearRenderTarget(): the solid background, premultiplied.
        m_gl->glClearColor(0.0F, 0.0F, 1.0F, 1.0F);
        m_gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        bindOpaqueObject(m_gl, *m_program, m_uniforms);
        m_mesh->render();
        m_target->unbind();
    }

    /// The frame presented into the framebuffer object (FullscreenQuad::present()).
    void present() const
    {
        m_quad->present(m_target->colorTexture(), kFrameSize.width(), kFrameSize.height(),
                        m_presented.handle());
    }

    [[nodiscard]] const RenderTarget&       target() const noexcept { return *m_target; }
    [[nodiscard]] const FullscreenQuad&     quad() const noexcept { return *m_quad; }
    [[nodiscard]] TextureStateManager&      textures() noexcept { return m_textures; }
    [[nodiscard]] QOpenGLFramebufferObject& presented() noexcept { return m_presented; }
    [[nodiscard]] GLuint presentedFramebuffer() const noexcept { return m_presented.handle(); }

private:
    GlFunctions                     m_gl;
    TextureStateManager             m_textures;
    QOpenGLFramebufferObject        m_presented;
    std::unique_ptr<ShaderProgram>  m_program;
    MainShaderUniforms              m_uniforms;
    std::unique_ptr<GlMesh>         m_mesh;
    std::unique_ptr<RenderTarget>   m_target;
    std::unique_ptr<FullscreenQuad> m_quad;
};

TEST_F(FullscreenQuadOpenGl, PresentsTheMainProgramsTriangleWhereTheCpuProjectsIt)
{
    OpaqueTriangleScene scene(currentGlFunctions(), 0);
    ASSERT_TRUE(scene.isReady());
    expectNoError("after the scene's objects were made");
    scene.render();
    expectNoError("after the triangle was drawn and the scene target resolved");
    scene.present();
    expectNoError("after the frame was presented through the gamma pass");
    // FullscreenQuad.present() turns sRGB writes off for its own draw and on again.
    EXPECT_EQ(functions().glIsEnabled(GL_FRAMEBUFFER_SRGB), GL_TRUE);
    const FrameCoverage coverage =
        frameCoverage(readFramebuffer(scene.presentedFramebuffer(), kFrameSize), kBackground);
    EXPECT_TRUE(coverage.valid);
    EXPECT_FALSE(coverage.uniform);
    EXPECT_TRUE(boundsWithin(coverage.drawnBounds, expectedPixels(), 2));
    expectNoError("after the frame was read");
}

TEST_F(FullscreenQuadOpenGl, AtTheClampedMaximumOfMultisamplingTheTriangleIsWhereTheCpuPutsIt)
{
    OpaqueTriangleScene scene(currentGlFunctions(), integerState(GL_MAX_SAMPLES));
    ASSERT_TRUE(scene.isReady());
    RecordProperty("gl_scene_samples", scene.target().samples());
    scene.render();
    expectNoError("after the multisampled triangle was drawn and resolved");
    scene.present();
    expectNoError("after the frame was presented");
    const FrameCoverage coverage =
        frameCoverage(readFramebuffer(scene.presentedFramebuffer(), kFrameSize), kBackground);
    EXPECT_FALSE(coverage.uniform);
    EXPECT_TRUE(boundsWithin(coverage.drawnBounds, expectedPixels(), 2));
}

TEST_F(FullscreenQuadOpenGl, CopiesAndDrawsTheFrameAsATexture)
{
    const GlFunctions   gl = currentGlFunctions();
    OpaqueTriangleScene scene(gl, 0);
    ASSERT_TRUE(scene.isReady());
    scene.render();
    // RealisticRenderer.resolveFinalTexture(): a post-processed frame copied back into a scene
    // target (with sRGB writes on, as since the context's set-up in OpenRocket).
    const Result<std::unique_ptr<RenderTarget>> copy =
        RenderTarget::create(gl, kFrameSize.width(), kFrameSize.height(), 0, &scene.textures());
    ASSERT_TRUE(copy.has_value()) << copy.error().message;
    scene.quad().copyTextureTo(**copy, scene.target().colorTexture(), kFrameSize.width(),
                               kFrameSize.height());
    expectNoError("after the frame was copied");
    // Drawn as a texture, without the gamma pass, into the framebuffer object.
    ASSERT_TRUE(scene.presented().bind());
    gl->glViewport(0, 0, kFrameSize.width(), kFrameSize.height());
    scene.quad().drawTexture((*copy)->colorTexture(), scene.textures());
    expectNoError("after the copy was drawn as a texture");
    const FrameCoverage coverage =
        frameCoverage(readFramebuffer(scene.presentedFramebuffer(), kFrameSize), kBackground);
    EXPECT_FALSE(coverage.uniform);
    EXPECT_TRUE(boundsWithin(coverage.drawnBounds, expectedPixels(), 2));
}

TEST_F(FullscreenQuadOpenGl, PresentingNoTextureDrawsNothing)
{
    const GlFunctions                             gl   = currentGlFunctions();
    const Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
    ASSERT_TRUE(quad.has_value()) << quad.error().message;
    QOpenGLFramebufferObject target(kFrameSize);
    ASSERT_TRUE(target.bind());
    gl->glClearColor(0.0F, 0.0F, 1.0F, 1.0F);
    gl->glClear(GL_COLOR_BUFFER_BIT);
    (*quad)->present(0, kFrameSize.width(), kFrameSize.height(), target.handle());
    EXPECT_TRUE(frameCoverage(readFramebuffer(target.handle(), kFrameSize), kBackground).uniform);
    (*quad)->release();
    expectNoError("after nothing was presented and the quad released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
