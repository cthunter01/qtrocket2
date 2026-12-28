#include "QtRocket/gui/main/RockSimExportRequests.h"

#include <QAction>
#include <QObject>
#include <QString>
#include <QTimer>

#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RockSimExport.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("RockSim export");
}

}  // namespace

RockSimExportRequests::RockSimExportRequests(WindowManager& windows, QObject* parent)
  : QObject(parent)
{
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

void RockSimExportRequests::exportLater(MainWindow& window)
{
    // The modal questions run after the menu that held the item has closed; the window is the
    // timer's context, so that nothing runs once it went (and exportDesign() asks nothing over a
    // window closed meanwhile, hidden and still to be deleted). The call is given a copy of the
    // window's services.
    QTimer::singleShot(
        0, &window,
        guarded([target   = &window,
                 services = window.services()] { RockSimExport::exportDesign(*target, services); },
                context()));
}

void RockSimExportRequests::connectWindow(MainWindow& window)
{
    // MainMenus makes the item disabled: it is served here, in every window.
    window.menus().exportRockSimAction()->setEnabled(true);
    // BasicFrame's item: exportRockSimAction().
    connect(&window, &MainWindow::rockSimExportRequested, this,
            guarded([&window] { exportLater(window); }, context()));
}

}  // namespace QtRocket::Gui
