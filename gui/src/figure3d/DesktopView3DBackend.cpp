#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"

#include <utility>

#include <QGuiApplication>
#include <QString>

#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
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

View3DAvailability DesktopView3DBackend::availability()
{
    const QString platform = m_platformName.value_or(QGuiApplication::platformName());
    if (!GlSupport::mayProbeOn(platform))
    {
        return {
            .available = false, .renderer = {}, .version = {}, .reason = platformReason(platform)};
    }
    // RocketFigure3d.is3dEnabled(): the preference, true when unset.
    if (!m_preferences->getBoolean(PreferenceKeys::kOpenglEnabled, true))
    {
        return {.available = false, .renderer = {}, .version = {}, .reason = preferenceReason()};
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

QString DesktopView3DBackend::preferenceReason()
{
    return QStringLiteral("3D graphics are turned off in the preferences (\"Enable 3D Graphics\")");
}

}  // namespace QtRocket::Gui
