// The gl suite of GlFunctions (gui.opengl): the current context's OpenGL 3.2 core functions, the
// default framebuffer an "unbind" binds, and no functions without a current context.

#include <string>

#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QSurface>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlFunctionsOpenGl = OpenGlTest;

/// The error of @p functions, "none" when there are functions.
[[nodiscard]] std::string errorOf(const Result<GlFunctions>& functions)
{
    return functions.has_value() ? std::string("none") : functions.error().message;
}

TEST_F(GlFunctionsOpenGl, AreTheCurrentContextsCoreFunctions)
{
    const Result<GlFunctions> gl = GlFunctions::current();
    ASSERT_TRUE(gl.has_value()) << gl.error().message;
    EXPECT_EQ(gl->context(), &context());
    EXPECT_TRUE(gl->isCurrent());
    EXPECT_EQ(&gl->functions(), &functions());
    // An offscreen surface's default framebuffer (a QOpenGLWidget's own while it paints).
    EXPECT_EQ(gl->defaultFramebuffer(), context().defaultFramebufferObject());
    expectNoError("after the functions were taken");
}

TEST_F(GlFunctionsOpenGl, NoContextIsCurrentNoFunctions)
{
    const GlFunctions gl      = currentGlFunctions();
    QSurface* const   surface = context().surface();
    ASSERT_NE(surface, nullptr);
    context().doneCurrent();
    EXPECT_EQ(errorOf(GlFunctions::current()), "no OpenGL context is current");
    // What was made with the context is not current either: its objects are not released then.
    EXPECT_FALSE(gl.isCurrent());
    ASSERT_TRUE(context().makeCurrent(surface));
    EXPECT_TRUE(gl.isCurrent());
    expectNoError("after the context was current again");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
