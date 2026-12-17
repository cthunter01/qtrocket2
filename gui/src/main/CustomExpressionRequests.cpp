#include "QtRocket/gui/main/CustomExpressionRequests.h"

#include <algorithm>
#include <vector>

#include <QAction>
#include <QDialog>
#include <QObject>
#include <QPointer>
#include <QString>

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Custom expressions");
}

}  // namespace

CustomExpressionRequests::CustomExpressionRequests(WindowManager& windows, QObject* parent)
  : QObject(parent)
{
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

CustomExpressionDialog* CustomExpressionRequests::showDialog(MainWindow& window)
{
    if (CustomExpressionDialog* const open = dialog(window); open != nullptr)
    {
        // The window's dialog, open: shown again over the others (OpenRocket would open another).
        open->show();
        open->raise();
        open->activateWindow();
        return open;
    }
    // BasicFrame's item: new CustomExpressionDialog(document, BasicFrame.this).setVisible(true).
    auto* const made =
        makeChild<CustomExpressionDialog>(&window, window.document(), window.services());
    forgetWindow(&window);
    m_dialogs.push_back({.window = &window, .dialog = made});
    // DISPOSE_ON_CLOSE: a closed dialog deletes itself later; the window's next request makes
    // another.
    connect(made, &QDialog::finished, this,
            guarded([this, made] { forgetDialog(made); }, context()));
    made->show();
    return made;
}

CustomExpressionDialog* CustomExpressionRequests::dialog(const MainWindow& window) const noexcept
{
    const auto found = std::ranges::find(m_dialogs, &window, &Entry::window);
    return found == m_dialogs.end() ? nullptr : found->dialog.data();
}

void CustomExpressionRequests::connectWindow(MainWindow& window)
{
    // MainMenus makes the item disabled: it is served here, in every window.
    window.menus().customExpressionsAction()->setEnabled(true);
    connect(&window, &MainWindow::customExpressionsRequested, this,
            guarded([this, &window] { showDialog(window); }, context()));
    connect(&window, &MainWindow::closed, this,
            guarded([this, &window] { windowClosed(window); }, context()));
    // A window destroyed without its close (its WindowManager going: no closed()) takes its
    // dialog along. Only the address is kept: the window is half destroyed when destroyed()
    // comes.
    const MainWindow* const address = &window;
    connect(&window, &QObject::destroyed, this, [this, address] { forgetWindow(address); });
}

void CustomExpressionRequests::windowClosed(const MainWindow& window)
{
    // BasicFrame.closeAction() disposes the frame, and the dialogs it owns with it.
    CustomExpressionDialog* const open = dialog(window);
    forgetWindow(&window);
    if (open != nullptr)
    {
        // Its close (a hidden dialog's too) deletes it later (Qt::WA_DeleteOnClose).
        open->close();
    }
}

void CustomExpressionRequests::forgetWindow(const MainWindow* window) noexcept
{
    std::erase_if(m_dialogs, [window](const Entry& entry) { return entry.window == window; });
}

void CustomExpressionRequests::forgetDialog(const CustomExpressionDialog* dialog) noexcept
{
    std::erase_if(m_dialogs,
                  [dialog](const Entry& entry) { return entry.dialog.data() == dialog; });
}

}  // namespace QtRocket::Gui
