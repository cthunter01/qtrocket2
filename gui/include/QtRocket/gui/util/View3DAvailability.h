#pragma once

#include <QString>

namespace QtRocket::Gui
{

/// The answer of a View3DBackend's availability(), asked when a design window first switches to a
/// 3D view: whether OpenGL can show it, and the OpenGL it draws with. OpenRocket has no one object
/// for it: the view selector offers the 3D views when RocketFigure3d.is3dEnabled() says so (the
/// system property openrocket.3d.disable and the preference "OpenGLIsEnabled";
/// View3DBackend::viewsOffered()), and a context that cannot be made shows the failure panel in the
/// view's place at the switch ("3D view unavailable", RocketFigure3d.showGLInitFailureUI(),
/// RocketFigure3d.java:206-262).
///
/// A value: copied freely, compared field by field.
struct View3DAvailability
{
    /// Whether a 3D view can be shown.
    bool available = false;
    /// GL_RENDERER of the context the backend made to find out ("llvmpipe (LLVM 21.1.8, 256
    /// bits)"); empty when it made none (it said no before, or has no OpenGL: the tests').
    QString renderer;
    /// GL_VERSION of that context ("4.5 (Core Profile) Mesa 26.2.4"); empty when it made none.
    QString version;
    /// Why no 3D view can be shown, empty when one can: a diagnostic in English, never translated
    /// (Qt's own reasons are not either), which the failure panel shows after OpenRocket's
    /// translated detail (U-M6-7, Milestone 6 run 3).
    QString reason;

    friend bool operator==(const View3DAvailability&, const View3DAvailability&) = default;
};

}  // namespace QtRocket::Gui
