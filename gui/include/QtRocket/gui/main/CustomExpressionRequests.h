#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class WindowManager;

/// Answers Tools > Custom expressions (MainWindow::customExpressionsRequested()) of the design
/// windows of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as ConfigDialogRequests answers the configuration dialog's
/// requests. The application makes one (app/ApplicationSession), which owns it.
///
/// What it does once it serves the item (BasicFrame.java:848-857's item: new
/// CustomExpressionDialog(document, frame).setVisible(true), a modeless dialog): the custom
/// expressions dialog of the window that asks, over that window, one per window (plan 14.2, where
/// OpenRocket opens another at every request); the dialog goes with its window
/// (MainWindow::closed()).
///
/// Until then it is a stub: it serves nothing, and Tools > Custom expressions stays disabled in
/// every window (MainMenus makes it disabled; the stub keeps it so). The part that serves it (plan
/// 14.7: run 3's E3) does all three of:
/// 1. here, enables the item in each window it connects (MainMenus::customExpressionsAction())
///    and answers its MainWindow::customExpressionsRequested() with the dialog, the dialog in
///    files of its own (dialogs/customexpression/); nothing outside this file and the new ones;
/// 2. deletes the item's "changed" row (ENABLED shown "false") of
///    tests/gui/exit/DesignTabChecklistTables.cpp, which fails once the item is enabled;
/// 3. edits the item's words in the Tools line of docs/gui-differences.md ("Windows, menus and
///    keys"), which lists it among the items that are not there yet.
class CustomExpressionRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit CustomExpressionRequests(WindowManager& windows, QObject* parent = nullptr);
};

}  // namespace QtRocket::Gui
