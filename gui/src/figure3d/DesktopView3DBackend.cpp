#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"

#include <functional>
#include <optional>
#include <utility>

#include <QGuiApplication>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/figure3d/GlProbeReport.h"
#include "QtRocket/gui/figure3d/GlSceneWidget.h"
#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

DesktopView3DBackend::DesktopView3DBackend(const Preferences& preferences)
  : DesktopView3DBackend(preferences, std::nullopt, ReportProbe(&GlSupport::probe))
{
}

DesktopView3DBackend::DesktopView3DBackend(const Preferences& preferences, QString platformName,
                                           Probe probe)
  : m_preferences(&preferences),
    m_platformName(std::move(platformName)),
    m_probe(answersOf(std::move(probe)))
{
}

DesktopView3DBackend::DesktopView3DBackend(const Preferences& preferences, QString platformName,
                                           ReportProbe probe)
  : DesktopView3DBackend(preferences, std::optional<QString>(std::move(platformName)),
                         std::move(probe))
{
}

DesktopView3DBackend::DesktopView3DBackend(const Preferences&     preferences,
                                           std::optional<QString> platformName, ReportProbe probe)
  : m_preferences(&preferences),
    m_platformName(std::move(platformName)),
    m_probe(answersOf(std::move(probe)))
{
}

std::function<DesktopView3DBackend::ProbeAnswer()> DesktopView3DBackend::answersOf(Probe probe)
{
    QTROCKET_ASSERT(probe != nullptr);
    return [probe = std::move(probe)] {
        const View3DAvailability availability = probe();
        return ProbeAnswer{.availability   = availability,
                           .maxTextureSize = 0,
                           .graphics       = describeGraphics(availability)};
    };
}

std::function<DesktopView3DBackend::ProbeAnswer()> DesktopView3DBackend::answersOf(
    ReportProbe probe)
{
    QTROCKET_ASSERT(probe != nullptr);
    return [probe = std::move(probe)] {
        const GlProbeReport      report       = probe();
        const View3DAvailability availability = GlSupport::availability(report);
        return ProbeAnswer{.availability   = availability,
                           .maxTextureSize = report.maxTextureSize,
                           .graphics = availability.available && report.memoryProfile.has_value()
                                           ? report.memoryProfile->describeForBugReport()
                                           : describeGraphics(availability)};
    };
}

bool DesktopView3DBackend::viewsOffered()
{
    return enabledInPreferences(*m_preferences);
}

View3DAvailability DesktopView3DBackend::availability()
{
    const QString platform = platformName();
    if (!GlSupport::mayProbeOn(platform))
    {
        return {
            .available = false, .renderer = {}, .version = {}, .reason = platformReason(platform)};
    }
    if (!m_probed.has_value())
    {
        m_probed = m_probe();
    }
    return m_probed->availability;
}

View3DSurface* DesktopView3DBackend::makeSurface(QWidget& parent, View3DSurfaceHost& host)
{
    // Only where the probe ran and found OpenGL available (never on the offscreen or the minimal
    // platform, where nothing probes): elsewhere a QOpenGLWidget cannot show the view.
    if (!m_probed.has_value() || !m_probed->availability.available)
    {
        return nullptr;
    }
    return makeChild<GlSceneWidget>(&parent, host, maxTextureSize());
}

QString DesktopView3DBackend::graphicsDescription() const
{
    if (const QString platform = platformName(); !GlSupport::mayProbeOn(platform))
    {
        return describeGraphics({.available = false,
                                 .renderer  = {},
                                 .version   = {},
                                 .reason    = platformReason(platform)});
    }
    return m_probed.has_value() ? m_probed->graphics : graphicsNotInitialized();
}

QString DesktopView3DBackend::platformName() const
{
    return m_platformName.value_or(QGuiApplication::platformName());
}

int DesktopView3DBackend::maxTextureSize() const noexcept
{
    return m_probed.has_value() && m_probed->maxTextureSize > 0 ? m_probed->maxTextureSize
                                                                : kFallbackMaxTextureSize;
}

QString DesktopView3DBackend::platformReason(const QString& platformName)
{
    return QStringLiteral("no 3D view on the Qt platform \"%1\", which shows no OpenGL widget")
        .arg(platformName);
}

}  // namespace QtRocket::Gui
