#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class WindowManager;

/// Answers Tools > Rocket optimization (MainWindow::optimizationRequested()) of the design windows
/// of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as ConfigDialogRequests answers the configuration dialog's
/// requests. The application makes one (app/ApplicationSession), which owns it; it keeps nothing
/// between two requests (plan 14.2: a new dialog per use).
///
/// What it does once it serves the item (BasicFrame.java:832-845's item: new
/// GeneralOptimizationDialog(document, frame).setVisible(true), a modeless dialog): a new
/// optimizer dialog for the design of the window that asks, over that window, at every request
/// (several may be open); it does not pause the window's design view estimate, as in OpenRocket.
///
/// Until then it is a stub: it serves nothing, and Tools > Rocket optimization stays disabled in
/// every window (MainMenus makes it disabled; the stub keeps it so). The part that serves it (plan
/// 14.7: run 3's P4) does all three of:
/// 1. here, enables the item in each window it connects (MainMenus::optimizationAction()) and
///    answers its MainWindow::optimizationRequested() with the dialog, the dialog in files of its
///    own (dialogs/optimization/); nothing outside this file and the new ones;
/// 2. deletes the item's "changed" row (ENABLED shown "false") of
///    tests/gui/exit/DesignTabChecklistTables.cpp, which fails once the item is enabled;
/// 3. edits the item's words in the Tools line of docs/gui-differences.md ("Windows, menus and
///    keys"), which lists it among the items that are not there yet.
class OptimizationRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit OptimizationRequests(WindowManager& windows, QObject* parent = nullptr);
};

}  // namespace QtRocket::Gui
