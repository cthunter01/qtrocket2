#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"

#include <utility>

#include <QGuiApplication>
#include <QString>

#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

DesktopView3DBackend::DesktopView3DBackend(const Preferences& preferences)
  : m_preferences(&preferences), m_probe(&GlSupport::probeAvailability)
{
}

DesktopView3DBackend::DesktopView3DBackend(const Preferences& preferences, QString platformName,
                                           Probe probe)
  : m_preferences(&preferences), m_platformName(std::move(platformName)), m_probe(std::move(probe))
{
    QTROCKET_ASSERT(m_probe != nullptr);
}

bool DesktopView3DBackend::viewsOffered()
{
    return enabledInPreferences(*m_preferences);
}

View3DAvailability DesktopView3DBackend::availability()
{
    const QString platform = m_platformName.value_or(QGuiApplication::platformName());
    if (!GlSupport::mayProbeOn(platform))
    {
        return {
            .available = false, .renderer = {}, .version = {}, .reason = platformReason(platform)};
    }
    if (!m_probed.has_value())
    {
        m_probed = m_probe();
    }
    return *m_probed;
}

QString DesktopView3DBackend::platformReason(const QString& platformName)
{
    return QStringLiteral("no 3D view on the Qt platform \"%1\", which shows no OpenGL widget")
        .arg(platformName);
}

}  // namespace QtRocket::Gui
