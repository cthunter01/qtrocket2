#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class GeneralOptimizationDialog;
class MainWindow;
class WindowManager;

/// Answers Tools > Rocket optimization (MainWindow::optimizationRequested()) of the design windows
/// of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as ConfigDialogRequests answers the configuration dialog's
/// requests, and enables the item in each of them (MainMenus makes it disabled). The application
/// makes one (app/ApplicationSession), which owns it; it keeps nothing between two requests
/// (plan 14.2: a new dialog per use).
///
/// - A request (BasicFrame.java:832-845's item: new GeneralOptimizationDialog(document,
///   frame).setVisible(true), a modeless dialog) shows a new Rocket optimization dialog
///   (dialogs/optimization/GeneralOptimizationDialog::showDialog()) for the design of the window
///   that asks, a child of that window (so that it stays over it and goes with it), at every
///   request: several may be open, of one window or of several. A design without simulations
///   gets OpenRocket's message "No simulations created yet to optimize" and no dialog. The dialog
///   does not pause the window's design view estimate, as in OpenRocket.
/// - The dialog is deleted once it is closed (DISPOSE_ON_CLOSE); closing it stops its run.
/// - A window closed (MainWindow::closed(), BasicFrame.closeAction()): its dialogs close, and so
///   their runs stop (OpenRocket bug 160: in OpenRocket the window's close disposes the dialog
///   without stopping its run, whose next hand-over throws in the disposed dialog).
class OptimizationRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit OptimizationRequests(WindowManager& windows, QObject* parent = nullptr);

    /// The request of @p window (the item's answer): a new dialog of @p window's design over it,
    /// which it returns, or null (and the message) for a design without simulations (see the class
    /// comment).
    static GeneralOptimizationDialog* showDialog(MainWindow& window);

private:
    /// Connects @p window: enables its item and answers its requests.
    void connectWindow(MainWindow& window);
};

}  // namespace QtRocket::Gui
