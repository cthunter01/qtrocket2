#include "QtRocket/gui/figure3d/GlErrors.h"

#include <expected>
#include <string>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/figure3d/GlError.h"
#include "QtRocket/util/Error.h"

// OpenGL's error codes in words and the rule of a resource-creation boundary, without OpenGL
// (GLErrorsTest: pure functions). What drains a real context's flags: GlErrorsOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using GlErrorsTest = Test::GuiTest;

/// Whether @p text contains @p part.
[[nodiscard]] bool contains(const std::string& text, const std::string& part)
{
    return text.contains(part);
}

// Port of GLErrorsTest.testErrorStringMapping
TEST_F(GlErrorsTest, ErrorStringMapping)
{
    EXPECT_EQ(GlErrors::errorString(GL_INVALID_ENUM), "GL_INVALID_ENUM");
    EXPECT_EQ(GlErrors::errorString(GL_INVALID_VALUE), "GL_INVALID_VALUE");
    EXPECT_EQ(GlErrors::errorString(GL_INVALID_OPERATION), "GL_INVALID_OPERATION");
    // GL_STACK_OVERFLOW and GL_STACK_UNDERFLOW, which Apple's core header need not define.
    EXPECT_EQ(GlErrors::errorString(0x0503), "GL_STACK_OVERFLOW");
    EXPECT_EQ(GlErrors::errorString(0x0504), "GL_STACK_UNDERFLOW");
    EXPECT_EQ(GlErrors::errorString(GL_OUT_OF_MEMORY), "GL_OUT_OF_MEMORY");
    EXPECT_EQ(GlErrors::errorString(GL_INVALID_FRAMEBUFFER_OPERATION),
              "GL_INVALID_FRAMEBUFFER_OPERATION");
}

// Port of GLErrorsTest.testUnknownErrorCode
TEST_F(GlErrorsTest, UnknownErrorCode)
{
    EXPECT_EQ(GlErrors::errorString(0xBEEF), "UNKNOWN_GL_ERROR(0xBEEF)");
    EXPECT_EQ(GlErrors::errorString(0x12), "UNKNOWN_GL_ERROR(0x0012)");
}

// Port of GLErrorsTest.testExceptionMessageContainsOperationAndErrors
TEST_F(GlErrorsTest, ExceptionMessageContainsOperationAndErrors)
{
    const GlError error{.operation  = "mesh buffer upload",
                        .errorCodes = {GL_INVALID_OPERATION, GL_INVALID_VALUE}};

    EXPECT_TRUE(contains(error.message(), "mesh buffer upload"));
    EXPECT_TRUE(contains(error.message(), "GL_INVALID_OPERATION"));
    EXPECT_TRUE(contains(error.message(), "GL_INVALID_VALUE"));
    EXPECT_EQ(error.errorCodes, (std::vector<GLenum>{GL_INVALID_OPERATION, GL_INVALID_VALUE}));
    // GLException's message, word for word, and as the error of a Result.
    EXPECT_EQ(error.message(),
              "OpenGL error during 'mesh buffer upload': GL_INVALID_OPERATION, GL_INVALID_VALUE");
    EXPECT_EQ(error.toError().message, error.message());
    EXPECT_EQ(error.toError().code, ErrorCode::UNKNOWN);
}

// Port of GLErrorsTest.testResourceBoundaryIgnoresOnlyFramebufferErrors
TEST_F(GlErrorsTest, ResourceBoundaryIgnoresOnlyFramebufferErrors)
{
    EXPECT_TRUE(
        GlErrors::verifyResourceBoundary("rocket scene resource creation",
                                         std::vector<GLenum>{GL_INVALID_FRAMEBUFFER_OPERATION})
            .has_value());

    const std::expected<void, GlError> outOfMemory = GlErrors::verifyResourceBoundary(
        "rocket scene resource creation", std::vector<GLenum>{GL_OUT_OF_MEMORY});
    ASSERT_FALSE(outOfMemory.has_value());
    EXPECT_EQ(outOfMemory.error().errorCodes, std::vector<GLenum>{GL_OUT_OF_MEMORY});

    const std::expected<void, GlError> mixed = GlErrors::verifyResourceBoundary(
        "rocket scene resource creation",
        std::vector<GLenum>{GL_INVALID_FRAMEBUFFER_OPERATION, GL_OUT_OF_MEMORY});
    ASSERT_FALSE(mixed.has_value());
    EXPECT_EQ(mixed.error().errorCodes,
              (std::vector<GLenum>{GL_INVALID_FRAMEBUFFER_OPERATION, GL_OUT_OF_MEMORY}));
}

TEST_F(GlErrorsTest, ABoundaryErrorHappenedBeforeTheOperation)
{
    // GLErrors.verifyResourceBoundary(): new GLException("before " + operation, errors).
    const std::expected<void, GlError> error =
        GlErrors::verifyResourceBoundary("mesh upload", std::vector<GLenum>{GL_INVALID_ENUM});
    ASSERT_FALSE(error.has_value());
    EXPECT_EQ(error.error().message(), "OpenGL error during 'before mesh upload': GL_INVALID_ENUM");
    EXPECT_TRUE(GlErrors::verifyResourceBoundary("mesh upload", {}).has_value());
}

TEST_F(GlErrorsTest, ErrorStringsJoinTheNames)
{
    EXPECT_EQ(GlErrors::errorStrings(std::vector<GLenum>{GL_INVALID_ENUM, 0xBEEF}),
              "GL_INVALID_ENUM, UNKNOWN_GL_ERROR(0xBEEF)");
    EXPECT_EQ(GlErrors::errorStrings({}), "");
}

}  // namespace

}  // namespace QtRocket::Gui
