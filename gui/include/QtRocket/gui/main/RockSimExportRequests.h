#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class MainWindow;
class WindowManager;

/// Answers File > Export as > RockSim (.rkt) in the design windows of one WindowManager: those
/// open when it is made and every one opened later (WindowManager::windowOpened()), as the Tools
/// menu's request files answer their items (ComponentAnalysisRequests, OptimizationRequests,
/// CustomExpressionRequests) and SvgExportRequests the SVG export's. The application makes one
/// (app/ApplicationSession), which owns it; it keeps nothing between two requests. In each window
/// it enables the item (MainMenus::exportRockSimAction(), which MainMenus makes disabled) and
/// answers it (MainWindow::rockSimExportRequested(): BasicFrame.exportRockSimAction(), swing
/// gui/main/BasicFrame.java:1877-1893) with RockSimExport::exportDesign() of that window's design
/// (the file question, the warning of the format, the RockSim file), one turn of the event loop
/// later (exportLater()), once the menu that held the item has closed: the questions are modal. A
/// window closed before that turn asks nothing (MainWindow::isClosed()), nor does one that went.
///
/// Without it File > Export as > RockSim stays disabled and its request goes unanswered: the
/// windows of the tests of the parts.
class RockSimExportRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit RockSimExportRequests(WindowManager& windows, QObject* parent = nullptr);

    /// RockSimExport::exportDesign() of @p window with its services, one turn of the event loop
    /// later; nothing when @p window went meanwhile, or was closed (exportDesign() asks nothing
    /// then).
    static void exportLater(MainWindow& window);

private:
    /// Connects @p window: enables its item and answers its request.
    void connectWindow(MainWindow& window);
};

}  // namespace QtRocket::Gui
