#pragma once

#include <vector>

#include <QObject>
#include <QPointer>

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"

namespace QtRocket::Gui
{

class MainWindow;
class WindowManager;

/// Answers Tools > Custom expressions (MainWindow::customExpressionsRequested()) of the design
/// windows of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as ConfigDialogRequests answers the configuration dialog's
/// requests, and enables the item in each of them (MainMenus makes it disabled). The application
/// makes one (app/ApplicationSession), which owns it.
///
/// - A request (BasicFrame.java:848-857's item: new CustomExpressionDialog(document,
///   frame).setVisible(true), a modeless dialog over the window) shows the custom expressions
///   dialog of the window that asks (showDialog()): its ONE dialog (plan 14.2, decision O-M7-7),
///   a CustomExpressionDialog of the window's document and services, a child of the window (so
///   that it stays over it, and goes with it), made and shown at the window's first request and
///   shown, raised and activated at the next ones while it is open.
/// - The dialog closed (its Close, Escape, its window button: it deletes itself later,
///   CustomExpressionDialog): the window has no dialog any more, and its next request makes a new
///   one, which shows the design's expressions as they are then.
/// - A window closed (MainWindow::closed()): its dialog closes with it (OpenRocket's dialog, owned
///   by the frame, is disposed with it); the other windows' dialogs stay. A window destroyed
///   without being closed (its WindowManager going) takes its dialog, its child, along.
/// - Destroyed (before the windows: ApplicationSession declares it after them), it leaves the
///   dialogs to their windows, which go right after it (a dialog listens to its design, which
///   outlives its window).
///
/// Deviation from OpenRocket: one dialog per window. OpenRocket opens another dialog at every
/// request, each editing the design's expressions on its own (the rows of one do not follow the
/// edits of another, CustomExpressionPanel.updateExpressions()); here a request shows the dialog
/// the window has open.
///
/// History: until run 3's part E3 served the item, this class was a stub that kept it disabled
/// and answered nothing (plan 14.7's three steps: the item enabled here, its "changed" row of
/// tests/gui/exit/DesignTabChecklistTables.cpp deleted, its words removed from the Tools line of
/// docs/gui-differences.md).
class CustomExpressionRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit CustomExpressionRequests(WindowManager& windows, QObject* parent = nullptr);

    /// The request of @p window (the item's answer): shows @p window's dialog, made now when the
    /// window has none open, and returns it (see the class comment).
    CustomExpressionDialog* showDialog(MainWindow& window);

    /// The dialog @p window has open (shown by a request, not closed since), or null.
    [[nodiscard]] CustomExpressionDialog* dialog(const MainWindow& window) const noexcept;

private:
    /// A window's dialog.
    struct Entry
    {
        /// The window, only compared (never dereferenced: it may be half destroyed when its
        /// destroyed() comes).
        const MainWindow*                window{nullptr};
        QPointer<CustomExpressionDialog> dialog;
    };

    /// Connects @p window: enables its item and answers its request and its close.
    void connectWindow(MainWindow& window);
    /// @p window was closed: its dialog closes (see the class comment).
    void windowClosed(const MainWindow& window);
    /// Forgets the dialog of the window at @p window (closed, or the window gone).
    void forgetWindow(const MainWindow* window) noexcept;
    /// Forgets @p dialog, which closed (the next request of its window makes a new one).
    void forgetDialog(const CustomExpressionDialog* dialog) noexcept;

    /// The open dialog of each window that has one.
    std::vector<Entry> m_dialogs;
};

}  // namespace QtRocket::Gui
