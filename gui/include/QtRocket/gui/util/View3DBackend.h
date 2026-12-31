#pragma once

#include <QString>

#include "QtRocket/gui/util/View3DAvailability.h"

class QWidget;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class View3DSurface;
class View3DSurfaceHost;

/// Whether QtRocket offers and can show a 3D view (Milestone 6, plan section 13.2, O-M6-6,
/// O-M6-22): the services' view3DBackend() (util/GuiServices). It answers two questions, at two
/// moments, as OpenRocket decides them:
///
/// - viewsOffered(): whether a design window offers the 3D views ("3D Figure", "3D Unfinished",
///   "3D Finished") in its view selector. A window asks once, when it is made, as OpenRocket's
///   RocketPanel and RocketFigure3d read RocketFigure3d.is3dEnabled() once, in their constructors
///   (RocketPanel.java:335-336), and its Graphics page says "The effects will take place the next
///   time you open a window.": an answer that changes reaches the windows made afterwards, never an
///   open one. It needs no OpenGL and makes no context: the preference "Enable 3D Graphics"
///   (PreferenceKeys::kOpenglEnabled, true by default, OpenRocket's
///   ApplicationPreferences.OPENGL_ENABLED; enabledInPreferences()), read at every question. The
///   platform does not hide the views, as no OpenGL failure does in OpenRocket: a window whose 3D
///   view cannot be shown says why when it switches to one.
/// - availability(): whether OpenGL can show the 3D view, and the OpenGL it gets. A window asks it
///   when it first switches to a 3D view (OpenRocket's RocketPanel.go3D() and
///   RocketFigure3d.startRendering(), which make the canvas at the first switch,
///   RocketFigure3d.java:459-476), never when it is made or the application starts (the start makes
///   no OpenGL context). Unavailable, the window shows the failure panel in the view's place with
///   the reason (OpenRocket's RocketFigure3d.showGLInitFailureUI(), U-M6-7, Milestone 6 run 3).
///   The preference is not read again here: the window decided that when it was made, and
///   OpenRocket's window draws its 3D view after the preference was turned off as well.
///
/// The application's backend (DesktopView3DBackend of the GUI area figure3d, which
/// app/ApplicationContext makes) answers availability() by these rules, in this order:
/// 1. the platform: unavailable on the offscreen and the minimal platform (the GUI tests and the
///    program's ctests run offscreen, where a QOpenGLWidget warns when it is made, and on macOS and
///    Windows that platform has no OpenGL at all), where nothing probes;
/// 2. OpenGL itself: at the first question that gets this far, and only then, the backend makes a
///    context of the default format (util/DefaultSurfaceFormat) on an offscreen surface, checks
///    OpenGL 3.2 with the core profile (GL_CONTEXT_PROFILE_MASK, as an offscreen context under
///    X11 reports the format asked for, not the one it gave) and links the main shader program;
///    the answer (the renderer and version, or the reason) is kept for the rest of the run.
/// The tests' backend (tests/gui/HeadlessView3DBackend.h, in TestGuiServices) touches no OpenGL:
/// it offers the views by the same preference, answers availability() what the test set
/// (available at first) and counts the questions.
///
/// Services without a backend offer no 3D view: GuiServices::view3DBackend() is null in the
/// services a test makes of its own objects. Ask through viewsOfferedBy() and availabilityOf(),
/// which answer no and unavailable for none.
///
/// makeSurface() (Milestone 6 run 3) makes the widget that shows a window's 3D scene
/// (util/View3DSurface, with its contract), for the window's 3D view, after availability() said
/// it can be shown: an OpenGL one in the application (DesktopView3DBackend's: the GUI area
/// figure3d's GlSceneWidget) and a headless one in the tests (HeadlessView3DBackend's: a plain
/// QWidget whose renderer records the frame plans it is given), so that no GUI test makes an
/// OpenGL widget or context. A backend that makes none (null) leaves the window's 3D view
/// unavailable, with its failure panel.
///
/// graphicsDescription() (Milestone 9) says for the bug report what is known of the graphics by
/// then, and never finds out more: a report must not start OpenGL, whose driver may be what failed.
///
/// For the GUI thread only.
class View3DBackend
{
public:
    View3DBackend()                                = default;
    virtual ~View3DBackend()                       = default;
    View3DBackend(const View3DBackend&)            = delete;
    View3DBackend& operator=(const View3DBackend&) = delete;
    View3DBackend(View3DBackend&&)                 = delete;
    View3DBackend& operator=(View3DBackend&&)      = delete;

    /// Whether a design window made now offers the 3D views (see the class comment): asked once by
    /// each window when it is made; never makes an OpenGL context.
    [[nodiscard]] virtual bool viewsOffered() = 0;

    /// Whether OpenGL can show the 3D view, and the OpenGL it gets (see the class comment): asked
    /// when a window first switches to a 3D view. Not const: the first answer of the application's
    /// backend makes and keeps its probe's result.
    [[nodiscard]] virtual View3DAvailability availability() = 0;

    /// A new surface of @p host (a window's 3D view), a child of @p parent (the host's widget),
    /// which Qt owns: the observer of it, or null when the backend makes none (the host shows its
    /// failure panel then). The host asks it after availability() said available, at its first
    /// switch to 3D and once more after its surface failed (util/View3DSurface's contract).
    [[nodiscard]] virtual View3DSurface* makeSurface(QWidget& parent, View3DSurfaceHost& host) = 0;

    /// What is known of the graphics now, in English, for the bug report (util/SystemInformation):
    /// graphicsNotInitialized() before the first availability(), then the OpenGL of the 3D views,
    /// or why none can be shown. One line. Never makes an OpenGL context.
    [[nodiscard]] virtual QString graphicsDescription() const = 0;

    /// The graphicsDescription() before anything has asked for a 3D view (OpenRocket's
    /// GpuMemoryProfile.describeForBugReport() before its first detection): "not initialized (no 3D
    /// view opened this session)".
    [[nodiscard]] static QString graphicsNotInitialized();

    /// The graphicsDescription() of a backend that knows @p availability and nothing more:
    /// "<renderer> / OpenGL <version>", or "not available: <reason>".
    [[nodiscard]] static QString describeGraphics(const View3DAvailability& availability);

    /// The graphicsDescription() of @p backend, or "no 3D view" when @p backend is null: the
    /// services' backend, which may be none.
    [[nodiscard]] static QString graphicsDescriptionOf(const View3DBackend* backend);

    /// The viewsOffered() of @p backend, or false when @p backend is null: the services' backend,
    /// which may be none.
    [[nodiscard]] static bool viewsOfferedBy(View3DBackend* backend)
    {
        return backend != nullptr && backend->viewsOffered();
    }

    /// The availability() of @p backend, or unavailable (no renderer, no version, no reason) when
    /// @p backend is null: the services' backend, which may be none.
    [[nodiscard]] static View3DAvailability availabilityOf(View3DBackend* backend)
    {
        return backend != nullptr ? backend->availability() : View3DAvailability{};
    }

    /// Whether @p preferences turn the 3D views on: "Enable 3D Graphics"
    /// (PreferenceKeys::kOpenglEnabled), true when it is not set (the second half of OpenRocket's
    /// RocketFigure3d.is3dEnabled(); its first half, the system property openrocket.3d.disable, is
    /// not ported, O-M6-18). The rule of every backend's viewsOffered().
    [[nodiscard]] static bool enabledInPreferences(const Preferences& preferences);
};

}  // namespace QtRocket::Gui
