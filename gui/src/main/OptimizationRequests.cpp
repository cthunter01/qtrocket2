#include "QtRocket/gui/main/OptimizationRequests.h"

#include <QAction>
#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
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
    return QStringLiteral("Rocket optimization");
}

}  // namespace

OptimizationRequests::OptimizationRequests(WindowManager& windows, QObject* parent)
  : QObject(parent)
{
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

void OptimizationRequests::connectWindow(MainWindow& window)
{
    // MainMenus makes the item disabled: it is served here, in every window.
    window.menus().optimizationAction()->setEnabled(true);
    connect(&window, &MainWindow::optimizationRequested, this,
            guarded([&window] { static_cast<void>(showDialog(window)); }, context()));
}

GeneralOptimizationDialog* OptimizationRequests::showDialog(MainWindow& window)
{
    GeneralOptimizationDialog* const dialog =
        GeneralOptimizationDialog::showDialog(window.document(), window.services(), window);
    if (dialog != nullptr)
    {
        // The window's close closes its dialogs (OpenRocket bug 160: their runs stop); the
        // connection goes with the dialog.
        connect(&window, &MainWindow::closed, dialog, &QWidget::close);
    }
    return dialog;
}

}  // namespace QtRocket::Gui
