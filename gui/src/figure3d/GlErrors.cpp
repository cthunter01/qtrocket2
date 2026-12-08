#include "QtRocket/gui/figure3d/GlErrors.h"

#include <algorithm>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QDebug>
#include <QMessageLogContext>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlError.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// GL_STACK_OVERFLOW and GL_STACK_UNDERFLOW (OpenGL 1.1; core again from 4.3, with KHR_debug): the
/// headers of a core profile before 4.3 (Apple's OpenGL/gl3.h) need not define them.
constexpr GLenum kStackOverflow  = 0x0503;
constexpr GLenum kStackUnderflow = 0x0504;

}  // namespace

std::string GlErrors::errorString(GLenum errorCode)
{
    switch (errorCode)
    {
        case GL_INVALID_ENUM:
            return "GL_INVALID_ENUM";
        case GL_INVALID_VALUE:
            return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION:
            return "GL_INVALID_OPERATION";
        case kStackOverflow:
            return "GL_STACK_OVERFLOW";
        case kStackUnderflow:
            return "GL_STACK_UNDERFLOW";
        case GL_OUT_OF_MEMORY:
            return "GL_OUT_OF_MEMORY";
        case GL_INVALID_FRAMEBUFFER_OPERATION:
            return "GL_INVALID_FRAMEBUFFER_OPERATION";
        default:
            return std::format("UNKNOWN_GL_ERROR(0x{:04X})", errorCode);
    }
}

std::string GlErrors::errorStrings(std::span<const GLenum> errorCodes)
{
    std::string text;
    for (const GLenum errorCode : errorCodes)
    {
        if (!text.empty())
        {
            text += ", ";
        }
        text += errorString(errorCode);
    }
    return text;
}

std::vector<GLenum> GlErrors::drainErrors(const GlFunctions& gl)
{
    std::vector<GLenum> errors;
    for (GLenum errorCode = gl->glGetError(); errorCode != GL_NO_ERROR;
         errorCode        = gl->glGetError())
    {
        errors.push_back(errorCode);
        if (errors.size() >= kMaximumErrors)
        {
            break;
        }
    }
    return errors;
}

Result<void> GlErrors::check(const GlFunctions& gl, std::string_view operation)
{
    std::vector<GLenum> errors = drainErrors(gl);
    if (errors.empty())
    {
        return {};
    }
    return std::unexpected(
        GlError{.operation = std::string(operation), .errorCodes = std::move(errors)}.toError());
}

Result<void> GlErrors::beginResourceCreation(const GlFunctions& gl, std::string_view operation)
{
    const std::vector<GLenum> errors = drainErrors(gl);
    if (std::expected<void, GlError> verified = verifyResourceBoundary(operation, errors);
        !verified.has_value())
    {
        return std::unexpected(verified.error().toError());
    }
    return {};
}

std::vector<GLenum> GlErrors::reportPendingErrors(const GlFunctions& gl, std::string_view operation)
{
    std::vector<GLenum> errors = drainErrors(gl);
    if (const std::expected<void, GlError> verified = verifyResourceBoundary(operation, errors);
        !verified.has_value())
    {
        qWarning().noquote() << QtStrings::fromUtf8(std::format(
            "OpenGL errors pending before {}, not its own: {}", operation, errorStrings(errors)));
    }
    return errors;
}

std::expected<void, GlError> GlErrors::verifyResourceBoundary(std::string_view        operation,
                                                              std::span<const GLenum> errorCodes)
{
    if (errorCodes.empty() || std::ranges::all_of(errorCodes, [](GLenum errorCode) {
            return errorCode == GL_INVALID_FRAMEBUFFER_OPERATION;
        }))
    {
        return {};
    }
    return std::unexpected(
        GlError{.operation  = std::format("before {}", operation),
                .errorCodes = std::vector<GLenum>(errorCodes.begin(), errorCodes.end())});
}

}  // namespace QtRocket::Gui
