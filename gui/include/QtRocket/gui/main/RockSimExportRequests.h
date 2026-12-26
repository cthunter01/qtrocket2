#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class WindowManager;

/// Answers File > Export as > RockSim (.rkt) (MainWindow::rockSimExportRequested()) of the design
/// windows of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as the Tools menu's request files answer their items
/// (ComponentAnalysisRequests, OptimizationRequests, CustomExpressionRequests). The application
/// makes one (app/ApplicationSession), which owns it.
///
/// What it does once it serves the item (BasicFrame.java:1878-1893's exportRockSimAction(): the
/// Save as file question for the type ROCKSIM, the extension "rkt" forced, the overwrite question,
/// then saveAsRockSim(), which warns of the format first): the design of the window that asks,
/// written as a RockSim file.
///
/// Until then it is a stub: it serves nothing, and File > Export as > RockSim stays disabled in
/// every window (MainMenus makes it disabled; the stub keeps it so). The part that serves it
/// (Milestone 8 run 3's part E1, once the core's RockSim export is on main) does all three of:
/// 1. here, enables the item in each window it connects (MainMenus::exportRockSimAction()) and
///    answers its MainWindow::rockSimExportRequested(); nothing outside this file and its own new
///    ones (neither MainMenus, MainWindow nor ApplicationSession);
/// 2. deletes the item's "changed" row (ENABLED shown "false") of
///    tests/gui/exit/DesignTabChecklistTables.cpp, which fails once the item is enabled;
/// 3. corrects docs/gui-differences.md: the File menu's line of "Windows, menus and keys", which
///    names the item among those shown disabled, and the Milestone 8 line of "Not in QtRocket
///    yet".
class RockSimExportRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit RockSimExportRequests(WindowManager& windows, QObject* parent = nullptr);
};

}  // namespace QtRocket::Gui
