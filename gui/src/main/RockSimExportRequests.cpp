#include "QtRocket/gui/main/RockSimExportRequests.h"

#include <QAction>
#include <QObject>
#include <QString>

#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("RockSim export");
}

/// Connects @p window (the class comment's step 1 serves the item here). The stub: File > Export
/// as > RockSim stays disabled, and no MainWindow::rockSimExportRequested() is answered.
void connectWindow(const MainWindow& window)
{
    window.menus().exportRockSimAction()->setEnabled(false);
}

}  // namespace

RockSimExportRequests::RockSimExportRequests(WindowManager& windows, QObject* parent)
  : QObject(parent)
{
    for (const MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([](const MainWindow* window) { connectWindow(*window); }, context()));
}

}  // namespace QtRocket::Gui
