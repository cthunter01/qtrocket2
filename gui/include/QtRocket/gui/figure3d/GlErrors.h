#pragma once

#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlError.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// OpenGL's error flags made visible (OpenRocket's GLErrors, GLErrors.java). OpenGL reports a
/// failure only through glGetError(): a bad draw call or buffer set-up usually just draws nothing.
/// check() after one-time set-up (a mesh's upload, a program's link, a framebuffer's creation)
/// makes such a mistake an error of the set-up, which the 3D view shows in its failure panel.
///
/// Every function that takes a GlFunctions needs its context current.
///
/// Not ported (O-M6-18): debugCheck() and isDebugEnabled() (the per-frame poll of the system
/// property openrocket.figure3d.glDebug: OpenRocket's GLDebug is not ported) and the logging
/// (QtRocket keeps no debug log): logErrors() is !drainErrors().empty(). The one warning it logs
/// is reportPendingErrors()'s.
class GlErrors
{
public:
    GlErrors() = delete;

    /// How many errors drainErrors() reads at most: a lost context or a driver bug can make
    /// glGetError() never answer GL_NO_ERROR (GLErrors.drainErrors()).
    static constexpr std::size_t kMaximumErrors = 32;

    /// The name of the OpenGL error @p errorCode ("GL_INVALID_ENUM"), or
    /// "UNKNOWN_GL_ERROR(0xBEEF)" for a code that is none (GLErrors.errorString()).
    [[nodiscard]] static std::string errorString(GLenum errorCode);
    /// The names of @p errorCodes, joined by ", " (GLErrors.errorStrings()).
    [[nodiscard]] static std::string errorStrings(std::span<const GLenum> errorCodes);

    /// Every error flag glGetError() reports now, in order, at most kMaximumErrors: the flags
    /// are cleared (GLErrors.drainErrors()).
    [[nodiscard]] static std::vector<GLenum> drainErrors(const GlFunctions& gl);

    /// Clears every error flag, and fails with them, named after @p operation, when there were any
    /// (GLErrors.check()).
    [[nodiscard]] static Result<void> check(const GlFunctions& gl, std::string_view operation);

    /// The start of a resource-creation phase at the native canvas' boundary
    /// (GLErrors.beginResourceCreation()): the flags are cleared, and the one error a transient
    /// default-framebuffer failure leaves while a native window is set up
    /// (GL_INVALID_FRAMEBUFFER_OPERATION) is let through, any other fails.
    [[nodiscard]] static Result<void> beginResourceCreation(const GlFunctions& gl,
                                                            std::string_view   operation);

    /// The flags left before @p operation, an upload in the middle of a frame whose own check()
    /// must see its own errors alone (a decal texture's or a mesh's, made at its first bind or
    /// draw): cleared, and logged as a warning (qWarning(): "OpenGL errors pending before
    /// <operation>, not its own: <names>") unless beginResourceCreation()'s rule lets them through
    /// (none, or GL_INVALID_FRAMEBUFFER_OPERATION alone). The flags it cleared, in order.
    ///
    /// Deviation from OpenRocket: Java's Texture.completeCreation() and GLRenderableMesh drain
    /// every flag into the upload's own GLException, blaming an earlier draw's error on the upload;
    /// Java uploads at the scene's rebuild, behind beginResourceCreation(), and QtRocket in the
    /// middle of a frame, after other draws (the frame's own boundary is
    /// RealisticRenderer::render()'s).
    [[nodiscard]] static std::vector<GLenum> reportPendingErrors(const GlFunctions& gl,
                                                                 std::string_view   operation);

    /// The rule of beginResourceCreation() for the flags @p errorCodes it cleared
    /// (GLErrors.verifyResourceBoundary()): nothing when there are none or all are
    /// GL_INVALID_FRAMEBUFFER_OPERATION, else the error "before <operation>" with every code.
    [[nodiscard]] static std::expected<void, GlError> verifyResourceBoundary(
        std::string_view operation, std::span<const GLenum> errorCodes);
};

}  // namespace QtRocket::Gui
