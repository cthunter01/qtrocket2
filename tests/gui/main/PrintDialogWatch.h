#pragma once

#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QWidget>

#include "QtRocket/gui/dialogs/print/PrintDialog.h"

namespace QtRocket::Gui::Test
{

/// Records every Print design info dialog (PrintDialog) shown while it lives and closes each with
/// its Cancel button in the next turn of the dialog's event loop: for the tests in which none may
/// open, which a dialog would block, and over a closed window a dialog that opens is destroyed at
/// once, so that NextModalDialog and activeModalWidget() may miss it.
class PrintDialogWatch final : public QObject
{
public:
    PrintDialogWatch() { QCoreApplication::instance()->installEventFilter(this); }
    ~PrintDialogWatch() override { QCoreApplication::instance()->removeEventFilter(this); }
    PrintDialogWatch(const PrintDialogWatch&)            = delete;
    PrintDialogWatch& operator=(const PrintDialogWatch&) = delete;
    PrintDialogWatch(PrintDialogWatch&&)                 = delete;
    PrintDialogWatch& operator=(PrintDialogWatch&&)      = delete;

    /// The window of each dialog shown so far, null for one that went since.
    [[nodiscard]] const std::vector<QPointer<QWidget>>& windows() const noexcept
    {
        return m_windows;
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show)
        {
            if (const auto* const dialog = qobject_cast<const PrintDialog*>(watched);
                dialog != nullptr)
            {
                m_windows.emplace_back(dialog->parentWidget());
                QTimer::singleShot(0, dialog, [dialog] { dialog->cancelButton().click(); });
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::vector<QPointer<QWidget>> m_windows;
};

}  // namespace QtRocket::Gui::Test
