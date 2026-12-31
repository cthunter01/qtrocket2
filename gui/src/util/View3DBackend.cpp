#include "QtRocket/gui/util/View3DBackend.h"

#include <QString>

#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"

namespace QtRocket::Gui
{

QString View3DBackend::graphicsNotInitialized()
{
    return QStringLiteral("not initialized (no 3D view opened this session)");
}

QString View3DBackend::describeGraphics(const View3DAvailability& availability)
{
    // simplified(): a reason may hold the driver's log, several lines.
    return availability.available
               ? QStringLiteral("%1 / OpenGL %2")
                     .arg(availability.renderer, availability.version)
                     .simplified()
               : QStringLiteral("not available: %1").arg(availability.reason).simplified();
}

QString View3DBackend::graphicsDescriptionOf(const View3DBackend* backend)
{
    return backend != nullptr ? backend->graphicsDescription() : QStringLiteral("no 3D view");
}

bool View3DBackend::enabledInPreferences(const Preferences& preferences)
{
    // RocketFigure3d.is3dEnabled(): the preference, true when unset.
    return preferences.getBoolean(PreferenceKeys::kOpenglEnabled, true);
}

}  // namespace QtRocket::Gui
