#include "QtRocket/gui/dialogs/InternalErrorDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QSysInfo>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtVersion>

#include "QtRocket/gui/dialogs/BugReportDialog.h"
#include "QtRocket/gui/dialogs/DetailDialog.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/PersonalPaths.h"
#include "QtRocket/gui/util/UserPrompts.h"

namespace QtRocket::Gui
{

InternalErrorDialog::InternalErrorDialog(const Guard::Failure& failure, UserPrompts& prompts,
                                         QWidget* parent)
  : DetailDialog(messageFor(failure), detailsFor(failure),
                 // QtRocket's own text (OpenRocket's title "Uncaught exception" is no key).
                 tr("Internal error"), UserPrompts::Severity::ERROR, parent),
    m_failure(failure),
    m_prompts(&prompts)
{
    setObjectName(QStringLiteral("internalErrorDialog"));
    // The failure's message and context are never markup, and long lines wrap.
    for (QLabel* label : messageLabels())
    {
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
    }

    buttonBox()->setStandardButtons(QDialogButtonBox::NoButton);
    m_continue = buttonBox()->addButton(tr("Continue"), QDialogButtonBox::AcceptRole);
    m_continue->setObjectName(QStringLiteral("continueButton"));
    m_continue->setDefault(true);
    // SwingExceptionHandler.showDialog()'s "View bug report".
    m_bugReport = buttonBox()->addButton(tr("Bug report..."), QDialogButtonBox::ActionRole);
    m_bugReport->setObjectName(QStringLiteral("bugReportButton"));
    m_quit = buttonBox()->addButton(tr("Quit QtRocket"), QDialogButtonBox::DestructiveRole);
    m_quit->setObjectName(QStringLiteral("quitButton"));
    connect(m_bugReport, &QPushButton::clicked, this,
            guarded([this] { showBugReport(); }, QStringLiteral("Bug report")));
    connect(m_quit, &QPushButton::clicked, this, [this] {
        m_answer = UserPrompts::InternalErrorAnswer::QUIT;
        accept();
    });
}

InternalErrorDialog::~InternalErrorDialog() = default;

UserPrompts::InternalErrorAnswer InternalErrorDialog::ask(QWidget* parent, UserPrompts& prompts,
                                                          const Guard::Failure& failure)
{
    // Made for the question, so that it survives its parent being destroyed while it is open
    // (the answer is then CONTINUE, as for a dialog that was closed).
    ModalDialog<InternalErrorDialog> dialog(parent, failure, prompts);
    dialog.exec();
    const InternalErrorDialog* const answered = dialog.get();
    return answered != nullptr ? answered->answer() : UserPrompts::InternalErrorAnswer::CONTINUE;
}

QStringList InternalErrorDialog::messageFor(const Guard::Failure& failure)
{
    // QtRocket's own texts (OpenRocket's are not in messages.properties).
    QStringList lines{tr("QtRocket ran into an internal error. This is a bug in QtRocket."),
                      failure.message};
    if (!failure.context.isEmpty())
    {
        lines.append(tr("In: %1").arg(failure.context));
    }
    lines.append(
        tr("You can continue, but the design may be in an inconsistent state now: save "
           "it under a new name (File > Save as) rather than over its file. Quit QtRocket "
           "ends QtRocket at once, without saving any design."));
    lines.append(
        tr("Please report this bug to the developers of QtRocket: \"Bug report...\" gives you the "
           "text for it. Paste or save that text before you quit QtRocket."));
    return lines;
}

QString InternalErrorDialog::detailsFor(const Guard::Failure& failure)
{
    // In English, for the developers who read the report.
    QStringList lines{
        BuildInfo::versionText(),
        QStringLiteral("Qt %1").arg(QString::fromLatin1(qVersion())),
        QStringLiteral("%1 (%2 %3, %4)")
            .arg(QSysInfo::prettyProductName(), QSysInfo::kernelType(), QSysInfo::kernelVersion(),
                 QSysInfo::currentCpuArchitecture()),
        QString(),
    };
    lines << BugReportText::failureLines(failure, PersonalPaths::ofThisComputer());
    return lines.join(QStringLiteral("\n"));
}

void InternalErrorDialog::showBugReport()
{
    // Over this dialog, which may be gone when the report closes.
    const QPointer<InternalErrorDialog> alive(this);
    const bool                          shown =
        Guard::run([this] { BugReportDialog::showDialog(this, *m_prompts, m_failure); },
                   QStringLiteral("Bug report"));
    if (shown || alive.isNull())
    {
        return;
    }
    // The error hook runs already, for this dialog, so that no other one tells of it.
    m_prompts->showMessage(
        this, {.severity = UserPrompts::Severity::ERROR,
               //: bugreport.dlg.title
               .title = tr("Bug report"),
               // QtRocket's own text.
               .lines = {tr("The text of the bug report could not be made. Please report the bug "
                            "with the details in the window behind this message, which you can "
                            "select and copy.")}});
}

}  // namespace QtRocket::Gui
