#pragma once

#include <vector>

#include <QObject>

#include "QtRocket/gui/main/SvgExport.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

class MainWindow;
class WindowManager;

/// Answers the SVG parts export's three entries in the design windows of one WindowManager: those
/// open when it is made and every one opened later (WindowManager::windowOpened()), as the Tools
/// menu's request files answer their items (ComponentAnalysisRequests, OptimizationRequests,
/// CustomExpressionRequests). The application makes one (app/ApplicationSession), which owns it;
/// it keeps nothing between two requests. In each window it
/// - enables File > Export as > SVG (.svg) (MainMenus::exportSvgAction(), which MainMenus makes
///   disabled) and answers it (MainWindow::svgExportRequested(): BasicFrame.java:603-608 and
///   2146-2148, exportSvgProfilesAction()) with the export of the design, the components
///   selected in the window's tree when the item was chosen selected in the options dialog and
///   the rocket's name proposed for the file (SvgExport::NameSource::ROCKET);
/// - answers "Export as SVG (.svg)" of the component tree's popup and of the configuration
///   dialog's kebab menu (RocketActions::svgExportRequested() of the window's design panel:
///   RocketActions' ExportSVGAction and BasicFrame.exportSVGAction(), BasicFrame.java:2153-2159)
///   with the export of the selected components, the request's ids, whose name is proposed for
///   the file (SvgExport::NameSource::COMPONENTS). A window without a design panel (none of the
///   WindowManager's) has no such entry.
/// Each is SvgExport::exportParts() (the options dialog, the file question, the sheet) one turn of
/// the event loop later (exportLater()), once the menu that held the entry has closed, as Scale
/// (RocketActions): the questions are modal. A window closed before that turn asks nothing
/// (MainWindow::isClosed()), nor does one that went.
///
/// Without it File > Export as > SVG stays disabled and the popup's and the kebab menu's request
/// goes unanswered: the windows of the tests of the parts.
class SvgExportRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit SvgExportRequests(WindowManager& windows, QObject* parent = nullptr);

    /// SvgExport::exportParts() of @p window with its services, @p selection (kept by value: ids)
    /// and @p source, one turn of the event loop later; nothing when @p window went meanwhile, or
    /// was closed (exportParts() asks nothing then).
    static void exportLater(MainWindow& window, std::vector<Uuid> selection,
                            SvgExport::NameSource source);

private:
    /// Connects @p window: enables its item and answers its requests.
    void connectWindow(MainWindow& window);
};

}  // namespace QtRocket::Gui
