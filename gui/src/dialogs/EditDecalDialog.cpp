#include "QtRocket/gui/dialogs/EditDecalDialog.h"

#include <optional>

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QString>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"

namespace QtRocket::Gui
{

namespace
{

/// The text area's height in lines (Java's JTextArea grows with its text; here it has room for a
/// few lines and scrolls beyond).
constexpr int kCommandLines = 3;
/// MigLayout's paragraph gap ("gapleft para" before "all").
constexpr int kParagraphGap = 12;

}  // namespace

EditDecalDialog::EditDecalDialog(const UserPrompts::EditDecalRequest& request, UserPrompts& prompts,
                                 QWidget* parent)
  : QDialog(parent), m_prompts(&prompts), m_request(request)
{
    setObjectName(QStringLiteral("EditDecalDialog"));
    //: EditDecalDialog.title
    setWindowTitle(tr("Edit decal"));
    // Dialog.ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    // MigLayout("fill, ins para"): one column, each widget a row of its own.
    auto* panel  = makeChild<QWidget>(this);
    auto* layout = makeChild<QVBoxLayout>(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    if (request.askForEditor)
    {
        addEditorChoice(*panel, *layout);
    }
    if (request.usageCount > 1)
    {
        addUsageChoice(*panel, *layout);
    }
    if (request.askForEditor)
    {
        //: EditDecalDialog.lbl.always
        m_savePref = makeChild<QCheckBox>(panel, tr("Always use these settings"));
        m_savePref->setObjectName(QStringLiteral("savePref"));
        layout->addWidget(m_savePref);
    }

    // OK / Cancel buttons ("tag ok, spanx, split" and "tag cancel": the platform's order).
    auto* buttons = makeChild<QDialogButtonBox>(panel);
    //: dlg.but.ok
    m_ok = buttons->addButton(tr("OK"), QDialogButtonBox::AcceptRole);
    m_ok->setObjectName(QStringLiteral("okButton"));
    //: dlg.but.cancel
    m_cancel = buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    // GUIUtil.setDisposableDialogOptions(this, okButton): OK is the default button.
    m_ok->setDefault(true);
    layout->addWidget(buttons);
    // OpenRocket bug 62, fixed: Cancel, Escape and the close button reject (QDialog's own), and
    // only OK accepts.
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* top = makeChild<QVBoxLayout>(this);
    top->addWidget(panel);
    refreshCommandEnabled();
    // pack().
    adjustSize();
}

EditDecalDialog::~EditDecalDialog() = default;

void EditDecalDialog::addEditorChoice(QWidget& panel, QVBoxLayout& layout)
{
    //: EditDecalDialog.lbl.select
    m_selectLabel = makeChild<QLabel>(&panel, tr("Select Editor"));
    m_selectLabel->setObjectName(QStringLiteral("selectLbl"));
    layout.addWidget(m_selectLabel);

    // ButtonGroup execGroup: "Use Default Editor" (chosen) and "Command Line".
    auto* group = makeChild<QButtonGroup>(&panel);
    //: EditDecalDialog.lbl.system
    m_systemRadio = makeChild<QRadioButton>(&panel, tr("Use Default Editor"));
    m_systemRadio->setObjectName(QStringLiteral("systemRadio"));
    m_systemRadio->setChecked(true);
    group->addButton(m_systemRadio);
    layout.addWidget(m_systemRadio);
    //: EditDecalDialog.lbl.cmdline
    m_commandRadio = makeChild<QRadioButton>(&panel, tr("Command Line"));
    m_commandRadio->setObjectName(QStringLiteral("commandRadio"));
    group->addButton(m_commandRadio);
    layout.addWidget(m_commandRadio);

    // The text area ("growx, wrap") and the chooser ("growx, wrap"), disabled at first.
    m_commandText = makeChild<QPlainTextEdit>(&panel);
    m_commandText->setObjectName(QStringLiteral("commandText"));
    const QFontMetrics metrics(m_commandText->font());
    m_commandText->setFixedHeight(
        (metrics.lineSpacing() * kCommandLines) + (2 * m_commandText->frameWidth()) +
        (2 * static_cast<int>(m_commandText->document()->documentMargin())));
    layout.addWidget(m_commandText);
    //: EditDecalDialog.btn.chooser
    m_chooser = makeChild<QPushButton>(&panel, tr("Select Graphics Editor Program"));
    m_chooser->setObjectName(QStringLiteral("chooser"));
    m_chooser->setAutoDefault(false);
    layout.addWidget(m_chooser);
    connect(m_chooser, &QPushButton::clicked, this,
            guarded([this] { chooseEditor(); }, QStringLiteral("chooser")));
    connect(m_commandRadio, &QRadioButton::toggled, this,
            guarded([this] { refreshCommandEnabled(); }, QStringLiteral("commandRadio")));
}

void EditDecalDialog::addUsageChoice(QWidget& panel, QVBoxLayout& layout)
{
    // ButtonGroup bg: "just this one" (chosen, "left") and "all" ("gapleft para, right, wrap"),
    // Java's English literals (no keys in messages.properties).
    auto* row       = makeChild<QWidget>(&panel);
    auto* rowLayout = makeChild<QHBoxLayout>(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    auto* group   = makeChild<QButtonGroup>(row);
    m_justThisOne = makeChild<QRadioButton>(row, QStringLiteral("just this one"));
    m_justThisOne->setObjectName(QStringLiteral("justThisOne"));
    m_justThisOne->setChecked(true);
    group->addButton(m_justThisOne);
    m_all = makeChild<QRadioButton>(row, QStringLiteral("all"));
    m_all->setObjectName(QStringLiteral("all"));
    group->addButton(m_all);
    rowLayout->addWidget(m_justThisOne);
    rowLayout->addSpacing(kParagraphGap);
    rowLayout->addStretch(1);
    rowLayout->addWidget(m_all);
    layout.addWidget(row);
}

std::optional<UserPrompts::EditDecalAnswer> EditDecalDialog::ask(
    QWidget* parent, const UserPrompts::EditDecalRequest& request, UserPrompts& prompts)
{
    ModalDialog<EditDecalDialog> dialog(parent, request, prompts);
    const int                    result   = dialog.exec();
    const EditDecalDialog* const answered = dialog.get();
    if (result != QDialog::Accepted || answered == nullptr)
    {
        return std::nullopt;
    }
    return answered->answer();
}

UserPrompts::EditDecalAnswer EditDecalDialog::answer() const
{
    UserPrompts::EditDecalAnswer chosen;
    chosen.editOne = m_justThisOne == nullptr || m_justThisOne->isChecked();
    if (m_request.askForEditor)
    {
        chosen.useSystemEditor = m_systemRadio->isChecked();
        chosen.commandLine     = chosen.useSystemEditor ? QString() : m_commandText->toPlainText();
        chosen.rememberEditor  = m_savePref->isChecked();
    }
    return chosen;
}

void EditDecalDialog::chooseEditor()
{
    // GraphicsEditorChooser.chooseEditor(): a JFileChooser of OPEN's default title and filter,
    // starting in determineInitialDirectory() (the request's editorDirectory).
    UserPrompts::OpenFileRequest request;
    request.directory = m_request.editorDirectory;
    // The question runs an event loop, in which the dialog may go with its parent.
    const QPointer<EditDecalDialog>                  self(this);
    UserPrompts* const                               prompts = m_prompts;
    const std::optional<UserPrompts::OpenFileAnswer> chosen  = prompts->askOpenFiles(this, request);
    if (self.isNull() || !chosen.has_value() || chosen->files.empty())
    {
        return;
    }
    m_commandText->setPlainText(EditorCommandLine::quoted(
        QtStrings::fromPath(FileNames::absoluteFile(chosen->files.front()))));
}

void EditDecalDialog::refreshCommandEnabled()
{
    if (m_commandRadio == nullptr)
    {
        return;
    }
    const bool enabled = m_commandRadio->isChecked();
    m_commandText->setEnabled(enabled);
    m_chooser->setEnabled(enabled);
}

}  // namespace QtRocket::Gui
