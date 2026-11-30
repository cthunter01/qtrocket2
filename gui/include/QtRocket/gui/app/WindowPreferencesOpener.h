#pragma once

#include "QtRocket/gui/util/PreferencesOpener.h"
#include "QtRocket/gui/util/PreferencesTab.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class WindowManager;

/// The application's PreferencesOpener over its design windows (O-M5-9): a request for a document
/// opens the preferences dialog on the tab over the design window of that document
/// (WindowManager::findWindow() of its rocket, then WindowManager::showPreferences(window, tab):
/// a dialog still open is closed first, as by its OK), as Java's MaterialComboBox opens
/// PreferencesDialog.showPreferences(frame, TAB_MATERIALS) for the frame of the combo box's
/// document; a document no window shows opens nothing (Java: no frame).
///
/// The application's session (app/ApplicationSession) makes it over its WindowManager once the
/// manager is made, and the context's opener, which the services copied everywhere hand out
/// (GuiServices::preferencesOpener()), forwards to it from then on
/// (ApplicationContext::setWindowPreferencesOpener()) until the session takes it away, before the
/// manager goes.
///
/// GUI thread only. showPreferences() returns once the dialog is shown (it runs no event loop),
/// so a caller may go on with what it showed: the material combo box's configuration dialog
/// stays open behind the preferences dialog.
class WindowPreferencesOpener final : public PreferencesOpener
{
public:
    /// The opener over the windows of @p windows, which must outlive it.
    explicit WindowPreferencesOpener(WindowManager& windows) noexcept;
    ~WindowPreferencesOpener() override                                = default;
    WindowPreferencesOpener(const WindowPreferencesOpener&)            = delete;
    WindowPreferencesOpener& operator=(const WindowPreferencesOpener&) = delete;
    WindowPreferencesOpener(WindowPreferencesOpener&&)                 = delete;
    WindowPreferencesOpener& operator=(WindowPreferencesOpener&&)      = delete;

    /// Opens the preferences dialog on @p tab over the window of @p document (see the class
    /// comment); nothing when no window of the manager shows it.
    void showPreferences(const OpenRocketDocument& document, PreferencesTab tab) override;

private:
    WindowManager* m_windows;
};

}  // namespace QtRocket::Gui
