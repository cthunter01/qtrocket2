#pragma once

#include <functional>
#include <optional>

#include <QString>

#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"

class QWidget;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class View3DSurface;
class View3DSurfaceHost;

/// The application's 3D backend (util/View3DBackend, which app/ApplicationContext installs in the
/// services; O-M6-6, O-M6-22).
///
/// viewsOffered(): the preference "Enable 3D Graphics" (View3DBackend::enabledInPreferences(): the
/// second half of OpenRocket's RocketFigure3d.is3dEnabled()), read at every call and never kept,
/// as the Graphics page changes it while QtRocket runs; never a context, on any platform. A window
/// asks it once, when it is made.
///
/// availability(), asked at a window's first switch to a 3D view, in this order:
/// 1. the Qt platform: on the offscreen and the minimal platform (GlSupport::mayProbeOn())
///    unavailable, with the reason, and nothing is probed;
/// 2. OpenGL: the probe (GlSupport::probeAvailability(): a context of OpenGL 3.2 with the core
///    profile that builds the main program), run at the first call that gets this far and only
///    then, never when the backend is made, and its answer kept for the rest of the run (a
///    version below 3.2, another profile or a main program that does not build is unavailable,
///    with the reason and the driver's log).
/// It does not read the preference: the window that asks decided that when it was made (see
/// util/View3DBackend).
///
/// makeSurface(): none yet (null), which the window's 3D view shows as unavailable (its failure
/// panel, with an internal reason). R4 (Milestone 6 run 3) makes the OpenGL surface here (the
/// QOpenGLWidget GlSceneWidget, with util/View3DSurface's contract); no test outside a gl suite
/// calls it (on the offscreen platform a QOpenGLWidget warns when it is made).
///
/// Not ported (O-M6-18): the system property openrocket.3d.disable, the first half of
/// is3dEnabled().
///
/// For the GUI thread only.
class DesktopView3DBackend final : public View3DBackend
{
public:
    /// What finds out whether OpenGL can show a 3D view: GlSupport::probeAvailability() in the
    /// application.
    using Probe = std::function<View3DAvailability()>;

    /// The application's backend over the preferences @p preferences (which outlive it), on the
    /// platform QGuiApplication::platformName() names when it is asked, probing with
    /// GlSupport::probeAvailability().
    explicit DesktopView3DBackend(const Preferences& preferences);
    /// A backend over @p preferences that takes @p platformName for the Qt platform and @p probe
    /// (not empty) for the probe: a test's (a regular suite's, with a probe that makes no context,
    /// or a gl suite's, with the real probe and a platform that lets it run).
    DesktopView3DBackend(const Preferences& preferences, QString platformName, Probe probe);

    [[nodiscard]] bool               viewsOffered() override;
    [[nodiscard]] View3DAvailability availability() override;
    /// None yet: null (the class comment; R4).
    [[nodiscard]] View3DSurface* makeSurface(QWidget& parent, View3DSurfaceHost& host) override;

    /// The reason on the Qt platform @p platformName, where nothing probes.
    [[nodiscard]] static QString platformReason(const QString& platformName);

private:
    const Preferences* m_preferences;
    /// The platform a test gives, else nullopt (Qt's, when asked).
    std::optional<QString> m_platformName;
    Probe                  m_probe;
    /// The probe's answer, once it was asked.
    std::optional<View3DAvailability> m_probed;
};

}  // namespace QtRocket::Gui
