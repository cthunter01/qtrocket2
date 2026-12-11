#include "QtRocket/gui/main/ComponentAnalysisRequests.h"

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
    return QStringLiteral("Component analysis");
}

/// Connects @p window (the class comment's step 1 serves the item here). The stub: Tools >
/// Component analysis stays disabled, and no MainWindow::componentAnalysisRequested() is answered.
void connectWindow(const MainWindow& window)
{
    window.menus().componentAnalysisAction()->setEnabled(false);
}

}  // namespace

ComponentAnalysisRequests::ComponentAnalysisRequests(WindowManager& windows, QObject* parent)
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
