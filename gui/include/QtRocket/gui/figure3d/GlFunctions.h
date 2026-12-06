#pragma once

#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QPointer>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// The OpenGL 3.2 core functions of one context: the only way QtRocket calls OpenGL (the OpenGL
/// boundary of lint.layers, CLAUDE.md). OpenRocket calls LWJGL's static GL11 ... GL33 functions,
/// which act on whatever context is current on the thread; QtRocket calls its context's
/// QOpenGLFunctions_3_2_Core (QOpenGLVersionFunctionsFactory), never a free glXxx(), which is
/// deprecated on Apple and on Windows binds opengl32.dll's OpenGL 1.1 instead of the driver's (or
/// Qt's opengl32sw).
///
/// A value: it names its context weakly (the context owns the functions) and is copied into every
/// OpenGL object of the area figure3d (ShaderProgram, GlMesh, RenderTarget, ...), which releases
/// its names only while that context is current (isCurrent()): a context that is gone took its
/// own objects with it (framebuffers and vertex arrays; buffers, textures and programs live on
/// until the last context of its share group goes: a QOpenGLWidget's context shares them with its
/// window's, normally until the window closes), and one that is not current keeps them until it
/// goes (Milestone 6's rule: objects are made with their context current and released with it
/// current, in initializeGL() and on QOpenGLContext::aboutToBeDestroyed(), so that nothing waits
/// for the share group). For the GUI thread only.
class GlFunctions
{
public:
    /// The functions of the context current on this thread, initialized: an error (whose message
    /// says why) when no context is current, when it is OpenGL ES, or when it has no OpenGL 3.2
    /// core functions (a context of an older version: QOpenGLVersionFunctionsFactory gives none).
    [[nodiscard]] static Result<GlFunctions> current();

    /// The functions, for the calls: gl->glBindBuffer(...).
    [[nodiscard]] QOpenGLFunctions_3_2_Core* operator->() const noexcept { return m_functions; }
    /// The functions, as a reference.
    [[nodiscard]] QOpenGLFunctions_3_2_Core& functions() const noexcept { return *m_functions; }

    /// The context, or null when it is gone.
    [[nodiscard]] QOpenGLContext* context() const noexcept { return m_context.data(); }
    /// Whether the context still exists and is current on this thread: whether the functions may be
    /// called.
    [[nodiscard]] bool isCurrent() const noexcept;

    /// The framebuffer an "unbind" binds (OpenRocket's glBindFramebuffer(GL_FRAMEBUFFER, 0)): the
    /// context's defaultFramebufferObject(), which is a QOpenGLWidget's own framebuffer object
    /// while the widget paints (Qt redirects the context's default framebuffer to it), the window's
    /// (0) on a window and 0 on an offscreen surface. Asked at every unbind, as a QOpenGLWidget
    /// makes a new framebuffer object when it is resized. The context must be current.
    [[nodiscard]] GLuint defaultFramebuffer() const;

private:
    GlFunctions(QOpenGLContext& context, QOpenGLFunctions_3_2_Core& functions) noexcept;

    QPointer<QOpenGLContext>   m_context;
    QOpenGLFunctions_3_2_Core* m_functions;
};

}  // namespace QtRocket::Gui
