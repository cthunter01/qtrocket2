#pragma once

#include "QtRocket/gui/util/PreferencesTab.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// Opens the preferences dialog for the areas below the main windows (O-M5-9): the material
/// combo box's "Edit materials" (MaterialComboBox: PreferencesDialog.showPreferences(frame,
/// TAB_MATERIALS) for the frame whose design view shows the combo box's document). The
/// application's (ApplicationContext's, which forwards to app/WindowPreferencesOpener over
/// WindowManager::showPreferences(window, tab) while the application runs) opens it over the
/// design window of the document, as Edit > Preferences does. The tests'
/// (tests/gui/RecordingPreferencesOpener.h, in TestGuiServices) records the requests.
class PreferencesOpener
{
public:
    PreferencesOpener()                                    = default;
    virtual ~PreferencesOpener()                           = default;
    PreferencesOpener(const PreferencesOpener&)            = delete;
    PreferencesOpener& operator=(const PreferencesOpener&) = delete;
    PreferencesOpener(PreferencesOpener&&)                 = delete;
    PreferencesOpener& operator=(PreferencesOpener&&)      = delete;

    /// Opens the preferences dialog on @p tab over the design window of @p document (a dialog
    /// still open is closed first, as by its OK) and returns once it is shown; nothing when no
    /// window shows @p document (Java: no frame of the document).
    virtual void showPreferences(const OpenRocketDocument& document, PreferencesTab tab) = 0;
};

}  // namespace QtRocket::Gui
