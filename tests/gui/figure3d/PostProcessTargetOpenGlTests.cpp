// The gl suite of PostProcessTarget (gui.opengl): a post-processing pass' colour framebuffer,
// complete, sRGB, bound and unbound, resized and released; an incomplete one. Structural checks
// only (U-M6-4).

#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using PostProcessTargetOpenGl = OpenGlTest;

TEST_F(PostProcessTargetOpenGl, IsAnSrgbColourFramebuffer)
{
    const GlFunctions                                gl = currentGlFunctions();
    const Result<std::unique_ptr<PostProcessTarget>> made =
        PostProcessTarget::create(gl, "outline", 64, 48);
    ASSERT_TRUE(made.has_value()) << made.error().message;
    PostProcessTarget& target = **made;
    EXPECT_EQ(target.label(), "outline");
    EXPECT_EQ(textureInternalFormat(target.colorTexture()), GL_SRGB8_ALPHA8);
    target.bind();
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING), static_cast<GLint>(target.framebuffer()));
    EXPECT_EQ(gl->glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER),
              static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
    target.unbind();
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(context().defaultFramebufferObject()));
    ASSERT_TRUE(target.resize(16, 8).has_value());
    EXPECT_EQ(target.width(), 16);
    EXPECT_EQ(target.height(), 8);
    target.release();
    EXPECT_EQ(target.framebuffer(), 0U);
    EXPECT_EQ(target.colorTexture(), 0U);
    expectNoError("after the post-processing target was used and released");
}

TEST_F(PostProcessTargetOpenGl, AnEmptyTargetIsNotComplete)
{
    const Result<std::unique_ptr<PostProcessTarget>> made =
        PostProcessTarget::create(currentGlFunctions(), "fxaa", 0, 0);
    ASSERT_FALSE(made.has_value());
    EXPECT_TRUE(made.error().message.starts_with("fxaa framebuffer is not complete (status 0x"))
        << made.error().message;
    expectNoError("after the empty target failed");
}

TEST_F(PostProcessTargetOpenGl, ResizingWithoutItsContextCurrentDeletesNothing)
{
    const GlFunctions                                gl = currentGlFunctions();
    const Result<std::unique_ptr<PostProcessTarget>> made =
        PostProcessTarget::create(gl, "outline", 64, 48);
    ASSERT_TRUE(made.has_value()) << made.error().message;
    PostProcessTarget& target       = **made;
    const GLuint       framebuffer  = target.framebuffer();
    const GLuint       colorTexture = target.colorTexture();
    context().doneCurrent();
    EXPECT_THROW(static_cast<void>(target.resize(32, 24).has_value()), BugError);
    ASSERT_TRUE(context().makeCurrent(&surface()));
    EXPECT_EQ(target.framebuffer(), framebuffer);
    EXPECT_EQ(target.colorTexture(), colorTexture);
    EXPECT_EQ(target.width(), 64);
    EXPECT_EQ(gl->glIsFramebuffer(framebuffer), GL_TRUE);
    EXPECT_EQ(gl->glIsTexture(colorTexture), GL_TRUE);
    expectNoError("after the target was asked to change without its context");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
