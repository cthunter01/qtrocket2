#include "QtRocket/gui/util/View3DBackend.h"

#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"

namespace QtRocket::Gui
{

bool View3DBackend::enabledInPreferences(const Preferences& preferences)
{
    // RocketFigure3d.is3dEnabled(): the preference, true when unset.
    return preferences.getBoolean(PreferenceKeys::kOpenglEnabled, true);
}

}  // namespace QtRocket::Gui
