#pragma once

#include <QSurfaceFormat>

namespace QtRocket::Gui
{

/// The format of every OpenGL surface and context QtRocket makes (Milestone 6, O-M6-5, U-M6-6):
/// desktop OpenGL 3.2 with the core profile, a depth buffer of 24 bits, a stencil buffer of 8 bits
/// and no multisampling. apply() makes it Qt's default (QSurfaceFormat::setDefaultFormat()), which
/// every QOpenGLWidget, QOpenGLContext and QOffscreenSurface takes unless told otherwise.
///
/// Process-wide state: apply() is called once, before the QApplication is made (gui/main.cpp,
/// tests/gui/GuiTestMain.cpp), as QOpenGLWidget's documentation requires on macOS for a core
/// profile (Qt's own contexts, with which a QOpenGLWidget's context shares, are made with the
/// default too), and nothing changes the default afterwards. No Qt::AA_ShareOpenGLContexts: each
/// 3D view has its own context and its own objects in it.
///
/// OpenRocket asks LWJGL for desktop OpenGL 3.1 or newer without a profile, double-buffered and
/// without samples (GLScenePanel.createGLData(), GLScenePanel.java:730-765). QtRocket asks for 3.2
/// with the core profile on every platform (U-M6-6): macOS gives a version above 2.1 only to a
/// core profile, and one request keeps one path everywhere; Qt
/// gives the newest version of that profile the driver has, as LWJGL's AT_LEAST does (4.1 on
/// macOS, 4.5 or 4.6 with Mesa). A driver of OpenGL 3.1 alone (the Raspberry Pi's Mesa, which
/// OpenRocket's request without a profile allows) has no 3D view, nor has Qt's software OpenGL on
/// Windows (opengl32sw, Mesa 11.2.2 in Qt 6.12.1's packages: OpenGL 3.0 without the core profile).
/// No samples, as OpenRocket's getRequestedSampleCount(): the renderer draws into multisampled
/// framebuffers of its own and resolves them, and a multisampled default framebuffer makes context
/// creation fail on some Windows drivers. Not asked for, as OpenRocket asks for them or not: a
/// swap interval (OpenRocket's 0 against stalls of several canvases drawn from one thread; a
/// QOpenGLWidget draws into a framebuffer object and swaps nothing itself), a robust context
/// (OpenRocket's on Windows, with its retry and its rebuild after a reset: not ported, O-M6-18)
/// and a debug context (GLDebug: not ported).
class DefaultSurfaceFormat
{
public:
    DefaultSurfaceFormat() = delete;

    /// The format (see the class comment).
    [[nodiscard]] static QSurfaceFormat format();

    /// Makes format() the default of the process (QSurfaceFormat::setDefaultFormat()). Before the
    /// QApplication.
    static void apply();
};

}  // namespace QtRocket::Gui
