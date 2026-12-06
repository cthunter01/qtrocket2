#pragma once

#include "QtRocket/gui/util/View3DAvailability.h"

namespace QtRocket::Gui
{

/// Whether QtRocket can show a 3D view (Milestone 6, plan section 13.2, O-M6-6): the services'
/// view3DBackend() (util/GuiServices), which a design window asks before it offers the 3D views
/// ("3D Figure", "3D Unfinished", "3D Finished") and makes one. A window asks once, when it is
/// made, as OpenRocket reads RocketFigure3d.is3dEnabled() once per window (RocketPanel's
/// constructor, RocketPanel.java:335-336) and its Graphics page says "The effects will take place
/// the next time you open a window.": an answer that changes reaches the windows made afterwards,
/// never an open one.
///
/// availability() is decided when it is asked, never when the backend is made or the application
/// starts (the start makes no OpenGL context). The application's backend (DesktopView3DBackend
/// of the GUI area figure3d, which app/ApplicationContext makes; Milestone 6 run 1, part K3)
/// answers by these rules, in this order:
/// 1. the platform: unavailable on the offscreen and the minimal platform (the GUI tests and the
///    program's ctests run offscreen, where a QOpenGLWidget warns when it is made, and on macOS and
///    Windows that platform has no OpenGL at all);
/// 2. the preference "Enable 3D Graphics" (PreferenceKeys::kOpenglEnabled, true by default, as
///    OpenRocket's ApplicationPreferences.OPENGL_ENABLED), read at every call, never kept (the
///    Graphics page changes it while QtRocket runs);
/// 3. OpenGL itself: at the first call that gets this far, and only then, the backend makes a
///    context of the default format (util/DefaultSurfaceFormat) on an offscreen surface, checks
///    OpenGL 3.2 with the core profile (GL_CONTEXT_PROFILE_MASK, as an offscreen context under
///    X11 reports the format asked for, not the one it gave) and links the main shader program;
///    the answer (the renderer and version, or the reason) is kept for the rest of the run.
/// The tests' backend (tests/gui/HeadlessView3DBackend.h, in TestGuiServices) touches no OpenGL:
/// it answers what the test set (available at first) and counts the questions.
///
/// Services without a backend have no 3D view: GuiServices::view3DBackend() is null in the
/// services a test makes of its own objects, and in the application's until part K3 gives it its
/// backend. Ask through availabilityOf(), which answers unavailable for none.
///
/// Milestone 6 run 3 (part H1) adds the surface factory here: what makes the widget that shows a
/// window's 3D scene, an OpenGL one in the application and a headless one (a plain QWidget with a
/// renderer that records the frames it is given) in the tests, so that no GUI test makes an
/// OpenGL widget or context.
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

    /// Whether a window made now may show a 3D view, and the OpenGL it would get (see the class
    /// comment). Not const: the first answer of the application's backend makes and keeps its
    /// probe's result.
    [[nodiscard]] virtual View3DAvailability availability() = 0;

    /// The availability() of @p backend, or unavailable (no renderer, no version, no reason) when
    /// @p backend is null: the services' backend, which may be none.
    [[nodiscard]] static View3DAvailability availabilityOf(View3DBackend* backend)
    {
        return backend != nullptr ? backend->availability() : View3DAvailability{};
    }
};

}  // namespace QtRocket::Gui
