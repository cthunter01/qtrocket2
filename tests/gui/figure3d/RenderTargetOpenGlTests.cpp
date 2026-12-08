// The gl suite of RenderTarget (gui.opengl): the scene's framebuffer without multisampling and at
// the clamped maximum, its resolve, its isolated depth buffer, resizing, releasing and an
// incomplete one. Structural checks only (complete framebuffers, formats, bindings, no OpenGL
// error): no pixel is read (U-M6-4).

#include <algorithm>
#include <memory>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using RenderTargetOpenGl = OpenGlTest;

/// A parameter of the depth attachment of the framebuffer bound for drawing.
[[nodiscard]] GLint depthAttachment(const GlFunctions& gl, GLenum name)
{
    GLint value = 0;
    gl->glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, name,
                                              &value);
    return value;
}

/// The target @p gl makes, 64 x 48 pixels, with @p samples samples asked for (a test failure and
/// null when it cannot).
[[nodiscard]] std::unique_ptr<RenderTarget> renderTarget(const GlFunctions& gl, int samples,
                                                         TextureStateManager* textures = nullptr)
{
    Result<std::unique_ptr<RenderTarget>> target =
        RenderTarget::create(gl, 64, 48, samples, textures);
    if (!target.has_value())
    {
        ADD_FAILURE() << target.error().message;
        return nullptr;
    }
    return std::move(*target);
}

/// Expects the framebuffer bound for drawing to be complete.
void expectComplete(const GlFunctions& gl)
{
    EXPECT_EQ(gl->glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER),
              static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
}

/// The overlay of withIsolatedDepthBuffer(): notes the type of the depth attachment it draws with,
/// and that it was called.
struct NoteTheDepthAttachment
{
    const GlFunctions* gl;
    GLint*             type;
    int*               calls;

    void operator()() const
    {
        *type = depthAttachment(*gl, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE);
        ++*calls;
    }
};

TEST_F(RenderTargetOpenGl, WithoutMultisamplingTheSceneIsDrawnIntoTheResolveFramebuffer)
{
    const GlFunctions                   gl     = currentGlFunctions();
    const std::unique_ptr<RenderTarget> target = renderTarget(gl, 0);
    ASSERT_NE(target, nullptr);
    EXPECT_EQ(target->samples(), 0);
    EXPECT_EQ(target->multisampleFramebuffer(), 0U);
    EXPECT_EQ(target->width(), 64);
    EXPECT_EQ(target->height(), 48);
    EXPECT_EQ(textureInternalFormat(target->colorTexture()), GL_SRGB8_ALPHA8);
    // At least the 24 bits asked for: Apple's software renderer reports the 32 bits it stores.
    const GLint depthFormat = textureInternalFormat(target->depthTexture());
    EXPECT_TRUE(depthFormat == GL_DEPTH_COMPONENT24 || depthFormat == GL_DEPTH_COMPONENT32)
        << depthFormat;

    target->bind();
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING), static_cast<GLint>(target->framebuffer()));
    expectComplete(gl);
    gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    target->unbind();
    // The "unbind" binds the context's default framebuffer (an offscreen surface's: 0).
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(context().defaultFramebufferObject()));
    expectNoError("after the target was made, bound, cleared and unbound");
}

TEST_F(RenderTargetOpenGl, AtTheClampedMaximumTheMultisampledSceneResolves)
{
    const GlFunctions gl      = currentGlFunctions();
    const GLint       maximum = integerState(GL_MAX_SAMPLES);
    // More samples than any driver has: OffscreenRenderTarget clamps to GL_MAX_SAMPLES (none
    // without multisampling: Mesa's opengl32sw may have none).
    const std::unique_ptr<RenderTarget> target = renderTarget(gl, 64);
    ASSERT_NE(target, nullptr);
    EXPECT_EQ(target->requestedSamples(), 64);
    EXPECT_EQ(target->samples(), maximum > 1 ? std::min(64, maximum) : 0)
        << "GL_MAX_SAMPLES " << maximum;
    target->bind();
    expectComplete(gl);
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(target->samples() > 1 ? target->multisampleFramebuffer()
                                                       : target->framebuffer()));
    gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // The resolve: a blit of colour and depth into the resolve framebuffer.
    target->unbind();
    expectNoError("after the multisampled scene was resolved");
    target->bindResolved();
    expectComplete(gl);
    target->unbindResolved();
    expectNoError("after the resolve framebuffer was bound");
}

TEST_F(RenderTargetOpenGl, FourSamplesAreClampedToTheDriversMaximum)
{
    const GlFunctions                   gl      = currentGlFunctions();
    const GLint                         maximum = integerState(GL_MAX_SAMPLES);
    const std::unique_ptr<RenderTarget> target  = renderTarget(gl, 4);
    ASSERT_NE(target, nullptr);
    EXPECT_EQ(target->samples(), maximum > 1 ? std::min(4, maximum) : 0);
    // One sample is none.
    ASSERT_TRUE(target->setSamples(1).has_value());
    EXPECT_EQ(target->samples(), 0);
    EXPECT_EQ(target->multisampleFramebuffer(), 0U);
    expectNoError("after the samples changed");
}

TEST_F(RenderTargetOpenGl, ResizesAndReleases)
{
    const GlFunctions                   gl = currentGlFunctions();
    TextureStateManager                 textures(gl);
    const std::unique_ptr<RenderTarget> target = renderTarget(gl, 2, &textures);
    ASSERT_NE(target, nullptr);
    textures.bindTexture(0, GL_TEXTURE_2D, target->colorTexture());
    const Result<void> resized = target->resize(32, 16);
    ASSERT_TRUE(resized.has_value()) << resized.error().message;
    EXPECT_EQ(target->width(), 32);
    EXPECT_EQ(target->height(), 16);
    target->bind();
    expectComplete(gl);
    target->unbind();
    target->release();
    EXPECT_EQ(target->framebuffer(), 0U);
    EXPECT_EQ(target->colorTexture(), 0U);
    EXPECT_EQ(target->depthTexture(), 0U);
    EXPECT_EQ(target->samples(), 0);
    expectNoError("after the target was resized and released");
}

TEST_F(RenderTargetOpenGl, EachMakingOfItsObjectsIsANewGeneration)
{
    const GlFunctions                   gl     = currentGlFunctions();
    const std::unique_ptr<RenderTarget> target = renderTarget(gl, 0);
    ASSERT_NE(target, nullptr);
    EXPECT_EQ(target->generation(), 1U);
    // What it has already: nothing is made again.
    ASSERT_TRUE(target->resize(64, 48).has_value());
    ASSERT_TRUE(target->setSamples(0).has_value());
    EXPECT_EQ(target->generation(), 1U);
    // Made again: a resize, other samples at the same size (whose depth texture's name may be
    // the deleted one's: the generation tells them apart).
    ASSERT_TRUE(target->resize(32, 16).has_value());
    EXPECT_EQ(target->generation(), 2U);
    ASSERT_TRUE(target->setSamples(2).has_value());
    EXPECT_EQ(target->generation(), 3U);
    target->release();
    EXPECT_EQ(target->generation(), 3U);
    expectNoError("after the target was made three times");
}

TEST_F(RenderTargetOpenGl, AnIsolatedDepthBufferIsAttachedWhileTheOverlayIsDrawn)
{
    const GlFunctions                   gl     = currentGlFunctions();
    const std::unique_ptr<RenderTarget> target = renderTarget(gl, 0);
    ASSERT_NE(target, nullptr);
    GLint              typeWhileDrawing = 0;
    int                calls            = 0;
    const Result<void> drawn            = target->withIsolatedDepthBuffer(
        NoteTheDepthAttachment{.gl = &gl, .type = &typeWhileDrawing, .calls = &calls});
    ASSERT_TRUE(drawn.has_value()) << drawn.error().message;
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(typeWhileDrawing, GL_RENDERBUFFER);
    // The scene's depth texture is back, the resolve framebuffer bound.
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING), static_cast<GLint>(target->framebuffer()));
    EXPECT_EQ(depthAttachment(gl, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE), GL_TEXTURE);
    EXPECT_EQ(depthAttachment(gl, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME),
              static_cast<GLint>(target->depthTexture()));
    target->unbindResolved();
    expectNoError("after the overlay was drawn with its own depth");
}

TEST_F(RenderTargetOpenGl, AnEmptyTargetIsAnErrorThatLeavesNothing)
{
    const Result<std::unique_ptr<RenderTarget>> target =
        RenderTarget::create(currentGlFunctions(), 0, 0, 0);
    ASSERT_FALSE(target.has_value());
    EXPECT_TRUE(
        target.error().message.starts_with("Failed to create off-screen framebuffer (status 0x"))
        << target.error().message;
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(context().defaultFramebufferObject()));
    expectNoError("after the empty target failed");
}

TEST_F(RenderTargetOpenGl, ResizingWithoutItsContextCurrentDeletesNothing)
{
    // The names of another context are not the target's: the check comes before anything is
    // deleted (a BugError), and the target keeps its objects.
    const GlFunctions                   gl     = currentGlFunctions();
    const std::unique_ptr<RenderTarget> target = renderTarget(gl, 0);
    ASSERT_NE(target, nullptr);
    const GLuint framebuffer  = target->framebuffer();
    const GLuint colorTexture = target->colorTexture();
    context().doneCurrent();
    EXPECT_THROW(static_cast<void>(target->resize(32, 24).has_value()), BugError);
    EXPECT_THROW(static_cast<void>(target->setSamples(4).has_value()), BugError);
    ASSERT_TRUE(context().makeCurrent(&surface()));
    EXPECT_EQ(target->framebuffer(), framebuffer);
    EXPECT_EQ(target->colorTexture(), colorTexture);
    EXPECT_EQ(target->width(), 64);
    EXPECT_EQ(target->requestedSamples(), 0);
    EXPECT_EQ(gl->glIsFramebuffer(framebuffer), GL_TRUE);
    EXPECT_EQ(gl->glIsTexture(colorTexture), GL_TRUE);
    expectNoError("after the target was asked to change without its context");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
