#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class MainWindow;
class WindowManager;

/// Answers the design windows' requests for the component configuration dialog
/// (ComponentConfigDialog, the application's one dialog), for every window of one WindowManager:
/// those open when it is made and every one opened later (WindowManager::windowOpened()). In
/// OpenRocket the parts call ComponentConfigDialog's statics themselves (BasicFrame, DesignPanel,
/// RocketPanel, ComponentButton, RocketActions); here they ask their window by signal (decision
/// O12), and this object connects each window to the dialog:
/// - MainWindow::configDialogRequested() (a double-click in the tree or in the figure, with Shift
///   or Ctrl for the other selected components too; Edit; an add button's new component; File >
///   Properties and an example's rocket; the dialog following the tree's selection) shows
///   ComponentConfigDialog::showDialog() for that window, its services and its document, with
///   the request's other components, new component and remembered tab;
/// - MainWindow::closeConfigDialogRequested() (RocketActions before a change of the design, the
///   window closing: BasicFrame.closeAction()) closes the dialog, keeping its edits
///   (ComponentConfigDialog::disposeDialog());
/// - Undo and Redo first commit the dialog's edits still being typed
///   (UndoRedoActions::aboutToUndoOrRedo(), ComponentConfigDialog::commitPendingEdits(): the
///   window's menu or key may leave them pending); the undo or redo then closes the dialog (an
///   UNDO change);
/// - the window's design panel learns whether the dialog is visible
///   (DesignPanel::setConfigDialogVisible() with ComponentConfigDialog::isDialogVisible()): while
///   it is, a double-click in the tree does not edit, and the dialog follows the tree's selection
///   (closed and shown again for the first selected component with the others, the remembered tab
///   kept, one turn of the event loop later, or at once for Save as: DesignPanel);
/// - the dialog's header menu (the kebab menu, RocketComponentConfig) of the dialogs shown for the
///   window gets the window's Scale action (MainMenus::scaleAction(), which the window's
///   RocketActions drives: RocketComponentConfig.createHeaderActionMenu()'s Scale), a separator
///   (an action of the window's) and the window's Export as SVG (RocketActions::
///   exportSvgAction() of its design panel, getExportSVGAction(): the popup's action, never the
///   File menu's MainMenus::exportSvgAction()), through ConfigDialogHeaderActions::install().
///   Scale: the scale dialog of the window's selection, asked once the menu has closed; a Cancel
///   of the configuration dialog afterwards undoes the scale alone (one undo, as OpenRocket's
///   Cancel: O-M5-23). Export as SVG: the SVG parts export of the window's selection, which
///   main/SvgExportRequests answers; it is enabled by RocketActions' rule for the window's
///   selection (a dialog opened for a parachute, the selected component, shows it disabled).
///   Java's Export as OBJ is not in QtRocket; a window without a design panel gets Scale alone.
/// The dialog is the application's, so that a request of one window closes the dialog another
/// window showed, as in OpenRocket.
///
/// The application makes one (app/ApplicationSession). Without it the requests go unanswered:
/// the windows of the tests of the parts record them instead. Destroyed, it answers no more
/// requests (its connections go with it), and the design panels keep asking the dialog whether it
/// is visible, which it then never is again.
class ConfigDialogRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit ConfigDialogRequests(WindowManager& windows, QObject* parent = nullptr);

private:
    /// Connects @p window (see the class comment).
    void connectWindow(MainWindow& window);
};

}  // namespace QtRocket::Gui
