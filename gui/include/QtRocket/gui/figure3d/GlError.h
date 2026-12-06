#pragma once

#include <source_location>
#include <string>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// The OpenGL error flags a checked operation left (OpenRocket's GLException, GLException.java):
/// what was being done and the codes glGetError() gave, in order. GlErrors::check() and
/// GlErrors::verifyResourceBoundary() make one; the GL foundation's factories hand it on as an
/// Error (toError()), as OpenRocket's exception ends the 3D view's initialization.
struct GlError
{
    /// What was being done ("mesh buffer upload", "before rocket scene resource creation").
    std::string operation;
    /// The codes glGetError() gave (GLException.getErrorCodes()).
    std::vector<GLenum> errorCodes;

    /// "OpenGL error during '<operation>': GL_INVALID_OPERATION, GL_INVALID_VALUE"
    /// (GLException.buildMessage()).
    [[nodiscard]] std::string message() const;

    /// The error of a Result: message(), of the code UNKNOWN (an OpenGL failure is none of the
    /// kinds ErrorCode names).
    [[nodiscard]] Error toError(std::source_location where = std::source_location::current()) const;

    friend bool operator==(const GlError&, const GlError&) = default;
};

}  // namespace QtRocket::Gui
