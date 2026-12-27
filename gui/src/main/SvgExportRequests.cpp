#include "QtRocket/gui/main/SvgExportRequests.h"

#include <utility>
#include <vector>

#include <QAction>
#include <QObject>
#include <QString>
#include <QTimer>

#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/SvgExport.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("SVG export");
}

/// The ids of the components selected in @p window's tree, in the order of their selection
/// (BasicFrame.getSelectedComponents()); none for a window without a design panel.
[[nodiscard]] std::vector<Uuid> selectedComponentIds(const MainWindow& window)
{
    const DesignPanel* const panel = window.componentDesignPanel();
    return panel != nullptr ? panel->selection().selectedComponentIds() : std::vector<Uuid>();
}

}  // namespace

SvgExportRequests::SvgExportRequests(WindowManager& windows, QObject* parent) : QObject(parent)
{
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

void SvgExportRequests::exportLater(MainWindow& window, std::vector<Uuid> selection,
                                    SvgExport::NameSource source)
{
    // The modal questions run after the menu that held the entry has closed; the window is the
    // timer's context, so that nothing runs once it went (and exportParts() asks nothing over a
    // window closed meanwhile, hidden and still to be deleted). The call is given copies: the
    // window's services by value, the components by id.
    QTimer::singleShot(
        0, &window,
        guarded([target = &window, services = window.services(), ids = std::move(selection),
                 source] { SvgExport::exportParts(*target, services, ids, source); },
                context()));
}

void SvgExportRequests::connectWindow(MainWindow& window)
{
    // MainMenus makes the item disabled: it is served here, in every window.
    window.menus().exportSvgAction()->setEnabled(true);
    // BasicFrame's item: exportSvgProfilesAction(), that is exportSvgProfilesAction(null), whose
    // initial selection is the tree's (getSelectedComponents(), read as the action starts).
    connect(&window, &MainWindow::svgExportRequested, this,
            guarded(
                [&window] {
                    exportLater(window, selectedComponentIds(window),
                                SvgExport::NameSource::ROCKET);
                },
                context()));
    // RocketActions' ExportSVGAction (the popup, the kebab menu): BasicFrame.exportSVGAction(),
    // exportSvgProfilesAction(selectedComponents).
    if (const DesignPanel* const panel = window.componentDesignPanel(); panel != nullptr)
    {
        connect(&panel->rocketActions(), &RocketActions::svgExportRequested, this,
                guarded(
                    [&window](const std::vector<Uuid>& componentIds) {
                        exportLater(window, componentIds, SvgExport::NameSource::COMPONENTS);
                    },
                    context()));
    }
}

}  // namespace QtRocket::Gui
