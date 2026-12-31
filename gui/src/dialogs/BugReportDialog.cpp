#include "QtRocket/gui/dialogs/BugReportDialog.h"

#include <filesystem>
#include <optional>
#include <system_error>
#include <utility>

#include <QBoxLayout>
#include <QChar>
#include <QClipboard>
#include <QDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/dialogs/BugReportEdit.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/PersonalPaths.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

BugReportDialog::BugReportDialog(const BugReportText::Report& report, Occasion occasion,
                                 UserPrompts& prompts, std::filesystem::path directory,
                                 QWidget* parent)
  : QDialog(parent),
    m_prompts(&prompts),
    m_directory(std::move(directory)),
    m_heading(makeChild<StyledLabel>(this, heading(occasion), StyledLabel::Style::BOLD)),
    m_addressLead(makeChild<QLabel>(
        //: bugreport.dlg.connectedInternet
        this, tr("To submit a bug online, include the text below at:"))),
    m_address(makeChild<QLabel>(this)),
    m_report(makeChild<BugReportEdit>(this)),
    m_notice(makeChild<StyledLabel>(
        this,
        //: bugreport.lbl.Theinformation
        tr("The information above may be included in a public bug report. Make sure it does not "
           "contain any sensitive information you do not want to be made public."),
        kNoticeSize))
{
    setObjectName(QStringLiteral("bugReportDialog"));
    //: bugreport.dlg.title
    setWindowTitle(tr("Bug report"));
    // new JDialog(parent, title, APPLICATION_MODAL).
    setWindowModality(Qt::ApplicationModal);

    m_heading->setObjectName(QStringLiteral("headingLabel"));
    m_heading->setWordWrap(true);
    m_addressLead->setObjectName(QStringLiteral("addressLeadLabel"));
    // Text to select, never a link: QLabel makes none of a plain text.
    m_address->setObjectName(QStringLiteral("addressLabel"));
    m_address->setTextFormat(Qt::PlainText);
    m_address->setText(BuildInfo::issuesPageAddress());
    m_address->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_notice->setObjectName(QStringLiteral("noticeLabel"));
    m_notice->setWordWrap(true);

    m_report->setObjectName(QStringLiteral("reportEdit"));
    // The keyboard alone reaches the buttons too; a report needs no tab character.
    m_report->setTabChangesFocus(true);
    m_report->setPlainText(report.text);
    // The editor ends its lines its own way, whatever an error message holds.
    m_kept = reportText();
    m_report->setFocus();

    auto* content = makeChild<QVBoxLayout>(this);
    content->addWidget(m_heading);
    content->addSpacing(kParagraphGap);
    content->addWidget(m_addressLead);
    content->addWidget(m_address);
    content->addWidget(m_report, 1);
    content->addWidget(m_notice);
    content->addSpacing(kParagraphGap);
    content->addWidget(makeButtons());

    // pack(), with the wrapped texts as high as they are at the window's width, on the screen that
    // shows the parent.
    content->activate();
    const int   width = sizeHint().width();
    const QSize wanted(width, hasHeightForWidth() ? heightForWidth(width) : sizeHint().height());
    const QScreen* const where = (parent != nullptr ? parent : this)->screen();
    resize(where != nullptr ? openingSize(wanted, where->availableGeometry().size()) : wanted);

    // The text cursor where the user writes, with what is asked above it in sight (Java:
    // setCaretPosition(0)): a text cursor set in a view not yet as large as it will be scrolls it.
    QTextCursor cursor = m_report->textCursor();
    cursor.setPosition(static_cast<int>(report.descriptionPosition));
    m_report->setTextCursor(cursor);
    m_report->verticalScrollBar()->setValue(0);
}

BugReportDialog::~BugReportDialog() = default;

void BugReportDialog::showDialog(QWidget* parent, const GuiServices& services)
{
    const BugReportText::Report report =
        BugReportText::compose(SystemInformation::gather(services), std::nullopt,
                               Guard::recentFailures(), PersonalPaths::ofThisComputer());
    const std::optional<std::filesystem::path> directory =
        services.preferences().getDefaultDirectory();
    ModalDialog<BugReportDialog> dialog(parent, report, Occasion::HELP_MENU, services.prompts(),
                                        directory.value_or(std::filesystem::path()));
    dialog.exec();
}

void BugReportDialog::showDialog(QWidget* parent, UserPrompts& prompts,
                                 const Guard::Failure& failure)
{
    const BugReportText::Report report =
        BugReportText::compose(prompts.systemInformation(), failure, Guard::recentFailures(),
                               PersonalPaths::ofThisComputer());
    ModalDialog<BugReportDialog> dialog(parent, report, Occasion::INTERNAL_ERROR, prompts,
                                        std::filesystem::path());
    dialog.exec();
}

QString BugReportDialog::heading(Occasion occasion)
{
    // QtRocket's own, in place of bugreport.reportDialog.txt and txt2, which name OpenRocket's
    // developers and their e-mail address.
    switch (occasion)
    {
        case Occasion::HELP_MENU:
            //: %1 is the program's name
            return tr("Please report bugs to the developers of %1, with the text below.")
                .arg(BuildInfo::applicationName());
        case Occasion::INTERNAL_ERROR:
            //: %1 is the program's name
            return tr("Sorry for the bug. Please help to fix it by reporting it to the developers "
                      "of %1, with the text below.")
                .arg(BuildInfo::applicationName());
    }
    QTROCKET_UNREACHABLE();
}

QSize BugReportDialog::openingSize(const QSize& wanted, const QSize& available)
{
    return wanted.boundedTo(available - QSize(0, kFrameHeight));
}

QString BugReportDialog::reportText() const
{
    // toPlainText() but for its blanks in the place of no-break spaces.
    QString text = m_report->document()->toRawText();
    text.replace(QChar(QChar::ParagraphSeparator), QChar(u'\n'));
    text.replace(QChar(QChar::LineSeparator), QChar(u'\n'));
    return text;
}

bool BugReportDialog::hasUnkeptChanges() const
{
    const QString text = reportText();
    // The clipboard is read only after a copy: it may be another program's to give.
    return text != m_kept && (text != m_copied || QGuiApplication::clipboard()->text() != text);
}

void BugReportDialog::reject()
{
    if (hasUnkeptChanges())
    {
        // The question runs an event loop, in which the window may go.
        const QPointer<BugReportDialog> alive(this);
        const bool                      close = m_prompts->askYesNo(
            this,
            {.severity = UserPrompts::Severity::WARNING,
             // QtRocket's own texts.
             .title = tr("Close bug report"),
             .text  = tr(
                 "Your changes to the bug report will be lost when it closes. Close it anyway?")});
        if (alive.isNull() || !close)
        {
            return;
        }
    }
    QDialog::reject();
}

QWidget* BugReportDialog::makeButtons()
{
    auto* row    = makeChild<QWidget>(this);
    auto* layout = makeChild<QHBoxLayout>(row);
    layout->setContentsMargins(0, 0, 0, 0);

    //: RocketPanel.btn.copyToClipboard
    m_copy = makeChild<QPushButton>(row, tr("Copy to clipboard"));
    m_copy->setObjectName(QStringLiteral("copyButton"));
    connect(m_copy, &QPushButton::clicked, this,
            guarded([this] { copyReport(); }, QStringLiteral("Copy bug report")));
    layout->addWidget(m_copy);

    // QtRocket's own text.
    m_save = makeChild<QPushButton>(row, tr("Save..."));
    m_save->setObjectName(QStringLiteral("saveButton"));
    connect(m_save, &QPushButton::clicked, this,
            guarded([this] { saveReport(); }, QStringLiteral("Save bug report")));
    layout->addWidget(m_save);
    layout->addStretch(1);

    //: dlg.but.close
    m_close = makeChild<QPushButton>(row, tr("Close"));
    m_close->setObjectName(QStringLiteral("close"));
    // GUIUtil.setDisposableDialogOptions(dialog, close): the default button. In the report Return
    // is a new line all the same, as the editor takes it.
    m_close->setDefault(true);
    connect(m_close, &QPushButton::clicked, this, &QDialog::reject);
    layout->addWidget(m_close);
    return row;
}

void BugReportDialog::copyReport()
{
    m_copied = reportText();
    QGuiApplication::clipboard()->setText(*m_copied);
}

void BugReportDialog::saveReport()
{
    UserPrompts::SaveFileRequest request;
    // QtRocket's own texts.
    request.title       = tr("Save bug report");
    request.nameFilters = QStringList{tr("Text files (*.txt)")};
    request.directory   = m_directory;
    //: The proposed name of the bug report's file; %1 is the program's name
    request.fileName           = tr("%1 bug report.txt").arg(BuildInfo::applicationName());
    request.refuseIllegalNames = true;

    // A question runs an event loop, in which the window may go.
    const QPointer<BugReportDialog>                  alive(this);
    const std::optional<UserPrompts::SaveFileAnswer> answer = m_prompts->askSaveFile(this, request);
    if (alive.isNull() || !answer.has_value())
    {
        return;
    }
    const std::filesystem::path file =
        FileNames::forceExtension(answer->file, QStringLiteral("txt"));
    // FileHelper.confirmWrite().
    std::error_code error;
    if (std::filesystem::exists(file, error))
    {
        const bool overwrite = m_prompts->askOverwrite(this, QtStrings::fromPath(file.filename()));
        if (alive.isNull() || !overwrite)
        {
            return;
        }
    }
    const QString text = reportText();
    if (const Result<void> written = writeTextFile(file, QtStrings::toUtf8(text));
        !written.has_value())
    {
        m_prompts->showMessage(this, {.severity = UserPrompts::Severity::ERROR,
                                      //: error.writing.title
                                      .title = tr("Error writing file"),
                                      //: error.writing.desc
                                      .lines = {tr("An error occurred while writing to the file:"),
                                                QtStrings::fromUtf8(written.error().message)}});
        return;
    }
    // A second Save starts where the first one ended.
    m_directory = answer->directory;
    m_kept      = text;
}

}  // namespace QtRocket::Gui
