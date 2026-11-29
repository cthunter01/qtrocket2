#include "QtRocket/gui/dialogs/CaptureDesignViewDialog.h"

#include <initializer_list>
#include <optional>

#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"

namespace QtRocket::Gui
{

CaptureDesignViewDialog::CaptureDesignViewDialog(QWidget* parent)
  : QDialog(parent),
    //: RocketPanel.dlg.captureDesignView.message
    m_message(makeChild<QLabel>(this, tr("Where would you like to save the design view screenshot "
                                         "to?"))),
    //: RocketPanel.btn.saveToFile
    m_saveToFile(
        makeChild<QPushButton>(this, Icons::icon(Icons::Id::FILE_SAVE), tr("Save to file"))),
    //: RocketPanel.btn.copyToClipboard
    m_copyToClipboard(
        makeChild<QPushButton>(this, Icons::icon(Icons::Id::EDIT_COPY), tr("Copy to clipboard")))
{
    setObjectName(QStringLiteral("captureDesignViewDialog"));
    //: RocketPanel.dlg.captureDesignView.title
    setWindowTitle(tr("Capture Design View"));
    setWindowModality(Qt::ApplicationModal);

    // MigLayout("fill, ins 15", "[grow]", "[]15[]"): the label ("wrap"), then the buttons'
    // row ("growx").
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(kGap, kGap, kGap, kGap);
    layout->setSpacing(kGap);
    m_message->setObjectName(QStringLiteral("messageLabel"));
    layout->addWidget(m_message);

    // The buttons' panel, MigLayout("ins 0", "[grow][grow]", "[]"): each button "grow".
    auto* buttonPanel = makeChild<QWidget>(this);
    buttonPanel->setObjectName(QStringLiteral("buttonPanel"));
    auto* buttons = makeChild<QHBoxLayout>(buttonPanel);
    buttons->setContentsMargins(0, 0, 0, 0);
    for (QPushButton* const button : {m_saveToFile, m_copyToClipboard})
    {
        // No default button: Return presses neither (class comment).
        button->setAutoDefault(false);
        button->setDefault(false);
        buttons->addWidget(button, 1);
    }
    layout->addWidget(buttonPanel);
    m_saveToFile->setObjectName(QStringLiteral("saveToFileButton"));
    m_copyToClipboard->setObjectName(QStringLiteral("copyToClipboardButton"));
    connect(m_saveToFile, &QPushButton::clicked, this,
            [this] { choose(UserPrompts::CaptureDestination::SAVE_TO_FILE); });
    connect(m_copyToClipboard, &QPushButton::clicked, this,
            [this] { choose(UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD); });
}

CaptureDesignViewDialog::~CaptureDesignViewDialog() = default;

std::optional<UserPrompts::CaptureDestination> CaptureDesignViewDialog::ask(QWidget* parent)
{
    ModalDialog<CaptureDesignViewDialog> dialog(parent);
    dialog.exec();
    const CaptureDesignViewDialog* const question = dialog.get();
    if (question == nullptr)
    {
        return std::nullopt;
    }
    return question->destination();
}

void CaptureDesignViewDialog::choose(UserPrompts::CaptureDestination destination)
{
    m_destination = destination;
    accept();
}

}  // namespace QtRocket::Gui
