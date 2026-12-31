#pragma once

#include <functional>
#include <optional>

#include <QString>

#include "QtRocket/gui/figure3d/GlProbeReport.h"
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
/// 2. OpenGL: the probe (GlSupport::probe(): a context of OpenGL 3.2 with the core profile that
///    builds the main program, judged by GlSupport::availability()), run at the first call that
///    gets this far and only then, never when the backend is made, and its answer kept for the
///    rest of the run (a version below 3.2, another profile or a main program that does not build
///    is unavailable, with the reason and the driver's log), with the largest texture it read
///    (GL_MAX_TEXTURE_SIZE, for the surfaces).
/// It does not read the preference: the window that asks decided that when it was made (see
/// util/View3DBackend).
///
/// makeSurface(): the OpenGL surface (GlSceneWidget, the QOpenGLWidget that renders the window's
/// scene with RealisticRenderer, with util/View3DSurface's contract), whose textures are at most
/// the probe's GL_MAX_TEXTURE_SIZE texels wide and high (maxTextureSize()), once availability()
/// found OpenGL available; null before that, or when it did not (the window's 3D view then shows
/// its failure panel), so that nothing makes a QOpenGLWidget where Qt cannot show one. No test
/// outside a gl suite calls it after an available answer (on the offscreen platform a
/// QOpenGLWidget warns when it is made).
///
/// graphicsDescription(): why no 3D view can be shown on the offscreen and the minimal platform,
/// which needs no probe; elsewhere graphicsNotInitialized() until availability() has probed, then
/// the probe's memory profile (GpuMemoryProfile::describeForBugReport()) or why OpenGL is not
/// available. It never probes.
///
/// Not ported (O-M6-18): the system property openrocket.3d.disable, the first half of
/// is3dEnabled().
///
/// For the GUI thread only.
class DesktopView3DBackend final : public View3DBackend
{
public:
    /// What finds out whether OpenGL can show a 3D view, without the rest of the probe's report (a
    /// test's: the surfaces' textures then take kFallbackMaxTextureSize).
    using Probe = std::function<View3DAvailability()>;
    /// What probes the OpenGL a 3D view would get: GlSupport::probe() in the application, whose
    /// report gives the availability (GlSupport::availability()) and the surfaces' largest texture
    /// (GlProbeReport::maxTextureSize).
    using ReportProbe = std::function<GlProbeReport()>;

    /// The largest texture of the surfaces' texture lookups when the probe read none (a Probe's
    /// answer, or a report of 0): 1024, the least GL_MAX_TEXTURE_SIZE OpenGL 3.2 allows.
    static constexpr int kFallbackMaxTextureSize = 1024;

    /// The application's backend over the preferences @p preferences (which outlive it), on the
    /// platform QGuiApplication::platformName() names when it is asked, probing with
    /// GlSupport::probe().
    explicit DesktopView3DBackend(const Preferences& preferences);
    /// A backend over @p preferences that takes @p platformName for the Qt platform and @p probe
    /// (not empty) for the probe: a test's (a regular suite's, with a probe that makes no context,
    /// or a gl suite's, with the real probe and a platform that lets it run).
    DesktopView3DBackend(const Preferences& preferences, QString platformName, Probe probe);
    /// A backend over @p preferences that takes @p platformName for the Qt platform and @p probe
    /// (not empty) for the probe's whole report (a test's, with a report of its own).
    DesktopView3DBackend(const Preferences& preferences, QString platformName, ReportProbe probe);

    [[nodiscard]] bool               viewsOffered() override;
    [[nodiscard]] View3DAvailability availability() override;
    /// A GlSceneWidget of @p host, a child of @p parent, once availability() found OpenGL
    /// available; else null (the class comment).
    [[nodiscard]] View3DSurface* makeSurface(QWidget& parent, View3DSurfaceHost& host) override;

    [[nodiscard]] QString graphicsDescription() const override;

    /// The largest texture of the surfaces' texture lookups: the probe's GL_MAX_TEXTURE_SIZE once
    /// it ran and read one, else kFallbackMaxTextureSize.
    [[nodiscard]] int maxTextureSize() const noexcept;

    /// The reason on the Qt platform @p platformName, where nothing probes.
    [[nodiscard]] static QString platformReason(const QString& platformName);

private:
    /// What a probe found: the availability, GL_MAX_TEXTURE_SIZE (0: not read) and the
    /// graphicsDescription() from then on.
    struct ProbeAnswer
    {
        View3DAvailability availability;
        int                maxTextureSize{0};
        QString            graphics{};
    };

    /// The Qt platform: a test's, or the application's now.
    [[nodiscard]] QString platformName() const;

    /// The backend of the constructors with a report's probe: @p platformName nullopt for Qt's.
    DesktopView3DBackend(const Preferences& preferences, std::optional<QString> platformName,
                         ReportProbe probe);

    /// The answers of @p probe (not empty).
    [[nodiscard]] static std::function<ProbeAnswer()> answersOf(Probe probe);
    [[nodiscard]] static std::function<ProbeAnswer()> answersOf(ReportProbe probe);

    const Preferences* m_preferences;
    /// The platform a test gives, else nullopt (Qt's, when asked).
    std::optional<QString>       m_platformName;
    std::function<ProbeAnswer()> m_probe;
    /// The probe's answer, once it was asked.
    std::optional<ProbeAnswer> m_probed;
};

}  // namespace QtRocket::Gui
