#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class WindowManager;

/// Answers File > Print design info... (MainWindow::printRequested()) of the design windows of one
/// WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as the Tools menu's request files answer their items
/// (ComponentAnalysisRequests, OptimizationRequests, CustomExpressionRequests). The application
/// makes one (app/ApplicationSession), which owns it.
///
/// What it does once it serves the item (BasicFrame.java:2359-2362's printAction(): new
/// PrintDialog(frame, document, rocketpanel.getFigure().getRotation()), a modal dialog): the
/// Print design info dialog of the design of the window that asks, with the rotation of its
/// design view's figure; QtRocket saves a PDF (the user's decision for Milestone 8: no printer
/// dialog).
///
/// Until then it is a stub: it serves nothing, and File > Print design info stays disabled in
/// every window (MainMenus makes it disabled, with its key; the stub keeps it so). The part that
/// serves it (Milestone 8 run 4) does all three of:
/// 1. here, enables the item in each window it connects (MainMenus::printAction()) and answers
///    its MainWindow::printRequested(), the dialog in files of its own; nothing outside this file
///    and the new ones (neither MainMenus, MainWindow nor ApplicationSession);
/// 2. deletes the item's "changed" row (ENABLED shown "false") of
///    tests/gui/exit/DesignTabChecklistTables.cpp, which fails once the item is enabled;
/// 3. corrects docs/gui-differences.md: the File menu's line of "Windows, menus and keys", which
///    names the item among those shown disabled, and the Milestone 8 line of "Not in QtRocket
///    yet".
class PrintRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit PrintRequests(WindowManager& windows, QObject* parent = nullptr);
};

}  // namespace QtRocket::Gui
