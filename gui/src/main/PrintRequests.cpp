#include "QtRocket/gui/main/PrintRequests.h"

#include <utility>

#include <QAction>
#include <QApplication>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/PrintDesignInfo.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Print design info");
}

}  // namespace

PrintRequests::PrintRequests(WindowManager& windows, QObject* parent)
  : PrintRequests(windows, &PrintSettingsPreferences::processEnvironment, {}, parent)
{
}

PrintRequests::PrintRequests(WindowManager& windows, PaperEnvironmentSource paperEnvironment,
                             PrintDesignInfo::PlanObserver planObserver, QObject* parent)
  : QObject(parent),
    m_paperEnvironment(std::move(paperEnvironment)),
    m_planObserver(std::move(planObserver))
{
    QTROCKET_ASSERT(m_paperEnvironment != nullptr);
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

void PrintRequests::connectWindow(MainWindow& window)
{
    // MainMenus makes the item disabled: it is served here, in every window.
    window.menus().printAction()->setEnabled(true);
    // BasicFrame's item: printAction().
    connect(&window, &MainWindow::printRequested, this,
            guarded([this, &window] { showLater(window); }, context()));
}

void PrintRequests::showLater(MainWindow& window) const
{
    // The modal dialog opens after the menu that held the item has closed; the window is the
    // timer's context, so that nothing runs once it went (and show() opens nothing over a window
    // closed meanwhile, hidden and still to be deleted). The call is given copies: the dialog's
    // event loop may outlive this object.
    QTimer::singleShot(
        0, &window,
        guarded(
            [target = &window, services = window.services(), environment = m_paperEnvironment,
             observer = m_planObserver] {
                // Ctrl+P pressed again, or held, before the dialog of the first press
                // came: Java's frame gets no key while a dialog is modal. A dialog
                // modal to another window alone (Qt::WindowModal) holds up nothing.
                const QWidget* const modal = QApplication::activeModalWidget();
                if (modal != nullptr && modal->windowModality() == Qt::ApplicationModal)
                {
                    return;
                }
                PrintDesignInfo::show(*target, services,
                                      PrintSettingsPreferences::defaultPaperSize(environment()),
                                      observer);
            },
            context()));
}

}  // namespace QtRocket::Gui
