#pragma once

#include <QObject>

namespace QtRocket::Gui
{

class WindowManager;

/// Answers File > Export as > SVG (.svg) (MainWindow::svgExportRequested()) of the design windows
/// of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as the Tools menu's request files answer their items
/// (ComponentAnalysisRequests, OptimizationRequests, CustomExpressionRequests). The application
/// makes one (app/ApplicationSession), which owns it.
///
/// What it does once it serves the item (BasicFrame.java:2146-2148's exportSvgProfilesAction(),
/// that is exportSvgProfilesAction(null) of BasicFrame.java:2022-2141: the SVG options dialog over
/// the design's exportable components, the file question, then the sheet written by the core's
/// SvgRocketPartsExporter): the profiles of the components of the design of the window that asks,
/// as one SVG sheet.
///
/// Until then it is a stub: it serves nothing, and File > Export as > SVG stays disabled in every
/// window (MainMenus makes it disabled; the stub keeps it so). The part that serves it (Milestone
/// 8 run 2's part G4) does all three of:
/// 1. here, enables the item in each window it connects (MainMenus::exportSvgAction()) and
///    answers its MainWindow::svgExportRequested(); nothing outside this file and its own new ones
///    (neither MainMenus, MainWindow nor ApplicationSession);
/// 2. deletes the item's "changed" row (ENABLED shown "false") of
///    tests/gui/exit/DesignTabChecklistTables.cpp, which fails once the item is enabled;
/// 3. corrects docs/gui-differences.md: the File menu's line of "Windows, menus and keys", which
///    names the item among those shown disabled, and the Milestone 8 line of "Not in QtRocket
///    yet".
class SvgExportRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit SvgExportRequests(WindowManager& windows, QObject* parent = nullptr);
};

}  // namespace QtRocket::Gui
