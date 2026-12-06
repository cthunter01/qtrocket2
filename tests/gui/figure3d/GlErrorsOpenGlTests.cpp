// The gl suite of GlErrors (gui.opengl): a real context's error flags drained, checked and
// cleared.

#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlErrorsOpenGl = OpenGlTest;

/// Leaves GL_INVALID_ENUM: an enum no capability has.
void makeAnInvalidEnumError(const GlFunctions& gl)
{
    gl->glEnable(0xBEEF);
}

TEST_F(GlErrorsOpenGl, ChecksAndClearsTheContextsFlags)
{
    const GlFunctions gl = currentGlFunctions();
    EXPECT_TRUE(GlErrors::check(gl, "nothing").has_value());
    makeAnInvalidEnumError(gl);
    const Result<void> checked = GlErrors::check(gl, "a deliberate error");
    ASSERT_FALSE(checked.has_value());
    EXPECT_EQ(checked.error().message, "OpenGL error during 'a deliberate error': GL_INVALID_ENUM");
    EXPECT_TRUE(GlErrors::drainErrors(gl).empty());
    expectNoError("after the flags were cleared");
}

TEST_F(GlErrorsOpenGl, TheResourceBoundaryRefusesAnyOtherError)
{
    const GlFunctions gl = currentGlFunctions();
    EXPECT_TRUE(GlErrors::beginResourceCreation(gl, "the scene's resources").has_value());
    makeAnInvalidEnumError(gl);
    const Result<void> begun = GlErrors::beginResourceCreation(gl, "the scene's resources");
    ASSERT_FALSE(begun.has_value());
    EXPECT_EQ(begun.error().message,
              "OpenGL error during 'before the scene's resources': GL_INVALID_ENUM");
    expectNoError("after the boundary cleared the flags");
}

TEST_F(GlErrorsOpenGl, DrainsEveryFlagInOrder)
{
    const GlFunctions gl = currentGlFunctions();
    makeAnInvalidEnumError(gl);
    const std::vector<GLenum> errors = GlErrors::drainErrors(gl);
    ASSERT_FALSE(errors.empty());
    EXPECT_EQ(errors.front(), static_cast<GLenum>(GL_INVALID_ENUM));
    EXPECT_TRUE(GlErrors::drainErrors(gl).empty());
}

}  // namespace

}  // namespace QtRocket::Gui::Test
