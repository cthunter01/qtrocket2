// The gl suite of WeightedBlendedTransparency (gui.opengl): its framebuffer of an RGBA16F
// accumulation, an R8 revealage and the scene target's resolved depth, complete; the two geometry
// passes with their draw buffer and blend functions and depth writes off; the composite that leaves
// the scene alone where nothing translucent was drawn; the attachments following the scene
// target's size, samples and generation, and an invalidation; the state restored after a failure.
// Structural checks, and of the frame only that it stays uniformly its background (U-M6-4).

#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>
#include <QRgb>
#include <QSize>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/gui/figure3d/WeightedBlendedTransparency.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using WeightedBlendedTransparencyOpenGl = OpenGlTest;

/// The scene target's size: small (llvmpipe).
constexpr QSize kTargetSize(64, 48);
/// The opaque scene's background (black, opaque: exact in every encoding).
constexpr QRgb kBackground = qRgba(0, 0, 0, 255);

/// What one geometry pass found when it was asked to draw.
struct PassState
{
    TransparencyOutputMode mode;
    GLint                  framebuffer;
    GLint                  drawBuffer;
    GLboolean              blend;
    GLint                  sourceFactor;
    GLint                  destinationFactor;
    GLboolean              depthWrites;
    GLboolean              depthTest;

    [[nodiscard]] friend bool operator==(const PassState&, const PassState&) = default;
};

/// @p state's values, for a failure.
[[nodiscard]] std::string describe(const PassState& state)
{
    return std::format(
        "mode {}, framebuffer {}, draw buffer 0x{:04X}, blend {}, factors "
        "0x{:04X}/0x{:04X}, depth writes {}, depth test {}",
        transparencyOutputModeShaderValue(state.mode), state.framebuffer, state.drawBuffer,
        state.blend, state.sourceFactor, state.destinationFactor, state.depthWrites,
        state.depthTest);
}

/// The transparency's objects: the texture manager, a scene target, the full-screen quad and the
/// transparency, made in the current context, the context's state set as OpenRocket's set-up sets
/// it, the scene target cleared to the background with its depth.
class TransparencyScene
{
public:
    explicit TransparencyScene(const GlFunctions& gl) : m_gl(gl), m_textures(gl)
    {
        gl->glEnable(GL_DEPTH_TEST);
        gl->glEnable(GL_CULL_FACE);
        gl->glEnable(GL_FRAMEBUFFER_SRGB);
        Result<std::unique_ptr<RenderTarget>> target =
            RenderTarget::create(gl, kTargetSize.width(), kTargetSize.height(), 0, &m_textures);
        Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
        if (!target.has_value() || !quad.has_value())
        {
            ADD_FAILURE() << "the scene target or the quad cannot be made";
            return;
        }
        m_target = std::move(*target);
        m_quad   = std::move(*quad);
        Result<std::unique_ptr<WeightedBlendedTransparency>> transparency =
            WeightedBlendedTransparency::create(gl, *m_quad, m_textures);
        if (!transparency.has_value())
        {
            ADD_FAILURE() << transparency.error().message;
            return;
        }
        m_transparency = std::move(*transparency);
        clearScene();
    }

    [[nodiscard]] bool isReady() const noexcept { return m_transparency != nullptr; }

    /// The opaque scene: cleared to the background, resolved, its resolved framebuffer bound.
    void clearScene() const
    {
        m_target->bind();
        m_gl->glViewport(0, 0, m_target->width(), m_target->height());
        m_gl->glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        m_gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        m_target->unbind();
        m_target->bindResolved();
    }

    /// render() with geometry that draws nothing.
    [[nodiscard]] Result<void> renderNothing()
    {
        return m_transparency->render(*m_target,
                                      [](TransparencyOutputMode) -> Result<void> { return {}; });
    }

    [[nodiscard]] RenderTarget&                target() noexcept { return *m_target; }
    [[nodiscard]] WeightedBlendedTransparency& transparency() noexcept { return *m_transparency; }

private:
    GlFunctions                                  m_gl;
    TextureStateManager                          m_textures;
    std::unique_ptr<RenderTarget>                m_target;
    std::unique_ptr<FullscreenQuad>              m_quad;
    std::unique_ptr<WeightedBlendedTransparency> m_transparency;
};

/// The OpenGL state one pass found.
[[nodiscard]] PassState passStateOf(const GlFunctions& gl, TransparencyOutputMode mode)
{
    PassState state{.mode              = mode,
                    .framebuffer       = 0,
                    .drawBuffer        = 0,
                    .blend             = gl->glIsEnabled(GL_BLEND),
                    .sourceFactor      = 0,
                    .destinationFactor = 0,
                    .depthWrites       = GL_FALSE,
                    .depthTest         = gl->glIsEnabled(GL_DEPTH_TEST)};
    gl->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &state.framebuffer);
    gl->glGetIntegerv(GL_DRAW_BUFFER0, &state.drawBuffer);
    gl->glGetIntegerv(GL_BLEND_SRC_RGB, &state.sourceFactor);
    gl->glGetIntegerv(GL_BLEND_DST_RGB, &state.destinationFactor);
    gl->glGetBooleanv(GL_DEPTH_WRITEMASK, &state.depthWrites);
    return state;
}

/// The object attached at @p attachment of the framebuffer @p framebuffer, and whether that
/// framebuffer is complete (the read binding is restored).
struct Attachment
{
    GLint  objectName;
    GLenum status;
};

[[nodiscard]] Attachment attachmentOf(const GlFunctions& gl, GLuint framebuffer, GLenum attachment)
{
    GLint previous = 0;
    gl->glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previous);
    gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    Attachment result{.objectName = 0, .status = 0};
    gl->glGetFramebufferAttachmentParameteriv(
        GL_READ_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &result.objectName);
    result.status = gl->glCheckFramebufferStatus(GL_READ_FRAMEBUFFER);
    gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previous));
    return result;
}

/// Whether @p passes are the two passes WeightedBlendedTransparency.java:121-128 draws into the
/// framebuffer @p framebuffer: the accumulation into attachment 0 with (GL_ONE, GL_ONE), then the
/// revealage into attachment 1 with (GL_ZERO, GL_ONE_MINUS_SRC_ALPHA), each blended, depth tested,
/// without depth writes.
[[nodiscard]] ::testing::AssertionResult twoBlendedPasses(const std::vector<PassState>& passes,
                                                          GLuint                        framebuffer)
{
    const auto                   fbo = static_cast<GLint>(framebuffer);
    const std::vector<PassState> expected{
        PassState{.mode              = TransparencyOutputMode::ACCUMULATION,
                  .framebuffer       = fbo,
                  .drawBuffer        = GL_COLOR_ATTACHMENT0,
                  .blend             = GL_TRUE,
                  .sourceFactor      = GL_ONE,
                  .destinationFactor = GL_ONE,
                  .depthWrites       = GL_FALSE,
                  .depthTest         = GL_TRUE},
        PassState{.mode              = TransparencyOutputMode::REVEALAGE,
                  .framebuffer       = fbo,
                  .drawBuffer        = GL_COLOR_ATTACHMENT1,
                  .blend             = GL_TRUE,
                  .sourceFactor      = GL_ZERO,
                  .destinationFactor = GL_ONE_MINUS_SRC_ALPHA,
                  .depthWrites       = GL_FALSE,
                  .depthTest         = GL_TRUE},
    };
    if (passes == expected)
    {
        return ::testing::AssertionSuccess();
    }
    ::testing::AssertionResult failure = ::testing::AssertionFailure();
    for (const PassState& pass : passes)
    {
        failure << "\n  drawn:    " << describe(pass);
    }
    for (const PassState& pass : expected)
    {
        failure << "\n  expected: " << describe(pass);
    }
    return failure;
}

/// The state render() leaves (Java's finally): the resolved framebuffer, its first colour
/// attachment, no blending, depth writes and the depth test on.
void expectStateRestored(const GlFunctions& gl, const RenderTarget& target)
{
    GLint framebuffer = 0;
    gl->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
    EXPECT_EQ(framebuffer, static_cast<GLint>(target.framebuffer()));
    GLint drawBuffer = 0;
    gl->glGetIntegerv(GL_DRAW_BUFFER0, &drawBuffer);
    EXPECT_EQ(drawBuffer, GL_COLOR_ATTACHMENT0);
    EXPECT_EQ(gl->glIsEnabled(GL_BLEND), GL_FALSE);
    GLboolean depthWrites = GL_FALSE;
    gl->glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrites);
    EXPECT_EQ(depthWrites, GL_TRUE);
    EXPECT_EQ(gl->glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
}

TEST_F(WeightedBlendedTransparencyOpenGl, DrawsTwoBlendedPassesIntoItsTargetsOverTheScenesDepth)
{
    const GlFunctions gl = currentGlFunctions();
    TransparencyScene scene(gl);
    ASSERT_TRUE(scene.isReady());
    WeightedBlendedTransparency& transparency = scene.transparency();
    EXPECT_EQ(transparency.framebuffer(), 0U);

    std::vector<PassState> passes;
    const Result<void>     rendered = transparency.render(
        scene.target(), [&gl, &passes](TransparencyOutputMode mode) -> Result<void> {
            passes.push_back(passStateOf(gl, mode));
            return {};
        });
    ASSERT_TRUE(rendered.has_value()) << rendered.error().message;
    expectNoError("after the transparency's passes and composite");
    EXPECT_TRUE(twoBlendedPasses(passes, transparency.framebuffer()));

    // At least the 16-bit floats asked for: Apple's software renderer reports the 32 bits it
    // stores.
    const GLint accumulationFormat = textureInternalFormat(transparency.accumulationTexture());
    EXPECT_TRUE(accumulationFormat == GL_RGBA16F || accumulationFormat == GL_RGBA32F)
        << accumulationFormat;
    EXPECT_EQ(textureInternalFormat(transparency.revealageTexture()), GL_R8);
    EXPECT_EQ(transparency.width(), kTargetSize.width());
    EXPECT_EQ(transparency.height(), kTargetSize.height());
    const Attachment depth = attachmentOf(gl, transparency.framebuffer(), GL_DEPTH_ATTACHMENT);
    EXPECT_EQ(depth.status, static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
    EXPECT_EQ(depth.objectName, static_cast<GLint>(scene.target().depthTexture()));
    EXPECT_EQ(attachmentOf(gl, transparency.framebuffer(), GL_COLOR_ATTACHMENT0).objectName,
              static_cast<GLint>(transparency.accumulationTexture()));
    EXPECT_EQ(attachmentOf(gl, transparency.framebuffer(), GL_COLOR_ATTACHMENT1).objectName,
              static_cast<GLint>(transparency.revealageTexture()));
    expectStateRestored(gl, scene.target());

    // Nothing translucent was drawn: the composite leaves the scene as it was.
    const FrameCoverage coverage =
        frameCoverage(readFramebuffer(scene.target().framebuffer(), kTargetSize), kBackground);
    EXPECT_TRUE(coverage.valid);
    EXPECT_TRUE(coverage.uniform);
    expectNoError("after the frame was read");
}

TEST_F(WeightedBlendedTransparencyOpenGl, FollowsTheSceneTargetAndItsInvalidation)
{
    const GlFunctions gl = currentGlFunctions();
    TransparencyScene scene(gl);
    ASSERT_TRUE(scene.isReady());
    WeightedBlendedTransparency& transparency = scene.transparency();
    ASSERT_TRUE(scene.renderNothing().has_value());
    EXPECT_EQ(transparency.attachedTargetGeneration(), scene.target().generation());

    // A resize: made again at the new size, over the new depth texture.
    ASSERT_TRUE(scene.target().resize(80, 60).has_value());
    scene.clearScene();
    ASSERT_TRUE(scene.renderNothing().has_value());
    EXPECT_EQ(transparency.width(), 80);
    EXPECT_EQ(transparency.height(), 60);
    EXPECT_EQ(attachmentOf(gl, transparency.framebuffer(), GL_DEPTH_ATTACHMENT).objectName,
              static_cast<GLint>(scene.target().depthTexture()));

    // Other samples at the same size: a new depth texture, whose name may be the old one's.
    const std::uint64_t before = scene.target().generation();
    ASSERT_TRUE(scene.target().setSamples(2).has_value());
    EXPECT_GT(scene.target().generation(), before);
    scene.clearScene();
    ASSERT_TRUE(scene.renderNothing().has_value());
    EXPECT_EQ(transparency.attachedTargetGeneration(), scene.target().generation());
    EXPECT_EQ(transparency.attachedDepthTexture(), scene.target().depthTexture());
    const Attachment depth = attachmentOf(gl, transparency.framebuffer(), GL_DEPTH_ATTACHMENT);
    EXPECT_EQ(depth.objectName, static_cast<GLint>(scene.target().depthTexture()));
    EXPECT_EQ(depth.status, static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));

    // Invalidated (the geometry pass's resize()): made again at the next render().
    transparency.invalidateAttachments();
    EXPECT_EQ(transparency.framebuffer(), 0U);
    EXPECT_EQ(transparency.attachedTargetGeneration(), 0U);
    ASSERT_TRUE(scene.renderNothing().has_value());
    EXPECT_NE(transparency.framebuffer(), 0U);
    expectNoError("after the attachments were made again");

    transparency.release();
    EXPECT_EQ(transparency.framebuffer(), 0U);
    EXPECT_EQ(transparency.compositeProgram().programId(), 0U);
    expectNoError("after the release");
}

TEST_F(WeightedBlendedTransparencyOpenGl, AFailureOfTheGeometryStopsItAndRestoresTheState)
{
    const GlFunctions gl = currentGlFunctions();
    TransparencyScene scene(gl);
    ASSERT_TRUE(scene.isReady());
    int                calls    = 0;
    const Result<void> rendered = scene.transparency().render(
        scene.target(), [&calls](TransparencyOutputMode) -> Result<void> {
            ++calls;
            return fail(ErrorCode::UNKNOWN, "the geometry failed");
        });
    ASSERT_FALSE(rendered.has_value());
    EXPECT_EQ(rendered.error().message, "the geometry failed");
    EXPECT_EQ(calls, 1);
    expectStateRestored(gl, scene.target());
    expectNoError("after the failed transparency");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
