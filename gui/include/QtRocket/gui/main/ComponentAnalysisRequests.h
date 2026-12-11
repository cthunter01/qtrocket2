#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class WindowManager;

/// Answers Tools > Component analysis (MainWindow::componentAnalysisRequested()) of the design
/// windows of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as ConfigDialogRequests answers the configuration dialog's
/// requests. The application makes one (app/ApplicationSession), which owns it: it is where the
/// application's one component analysis dialog lives, with the settings that dialog keeps for the
/// next one it shows (OpenRocket's ComponentAnalysisDialog statics; decision O-M7-7: no
/// process-wide state).
///
/// What it does once it serves the item (BasicFrame.java:818-829's item:
/// ComponentAnalysisDialog.showDialog(document, rocketpanel), a modeless dialog): the design of
/// the window that asks is analysed in the application's one dialog, over that window, in place
/// of the dialog another window showed (showDialog() disposes it); the dialog closes as its own
/// window closes (MainWindow::closed(); BasicFrame.closeAction()'s
/// ComponentAnalysisDialog.hideDialog(), BasicFrame.java:2339, which closes it whichever window
/// closes: OpenRocket bug 133).
///
/// Until then it is a stub: it serves nothing, and Tools > Component analysis stays disabled in
/// every window (MainMenus makes it disabled; the stub keeps it so). The part that serves it (plan
/// 14.7: run 2's G5) does all three of:
/// 1. here, enables the item in each window it connects (MainMenus::componentAnalysisAction())
///    and answers its MainWindow::componentAnalysisRequested() with the dialog (and its
///    MainWindow::closed() with the dialog's close), the dialog in files of its own
///    (dialogs/componentanalysis/); nothing outside this file and the new ones;
/// 2. deletes the item's "changed" row (ENABLED shown "false") of
///    tests/gui/exit/DesignTabChecklistTables.cpp, which fails once the item is enabled;
/// 3. edits the item's words in the Tools line of docs/gui-differences.md ("Windows, menus and
///    keys"), which lists it among the items that are not there yet.
class ComponentAnalysisRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit ComponentAnalysisRequests(WindowManager& windows, QObject* parent = nullptr);
};

}  // namespace QtRocket::Gui
