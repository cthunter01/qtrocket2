#include "QtRocket/gui/dialogs/InternalErrorDialog.h"

#include <algorithm>
#include <memory>
#include <vector>

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QSysInfo>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtVersion>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/BugReportDialog.h"
#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/PersonalPaths.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"

namespace QtRocket::Gui
{

namespace
{

using InternalErrorDialogTest = Test::GuiTest;
using Answer                  = UserPrompts::InternalErrorAnswer;

/// A BugError's failure, as Guard reports it.
[[nodiscard]] Guard::Failure bugFailure()
{
    Guard::Failure failure;
    failure.kind     = Guard::Failure::Kind::BUG;
    failure.message  = QStringLiteral("BUG: the stage has no parent (Rocket.cpp:12)");
    failure.file     = QStringLiteral("Rocket.cpp");
    failure.line     = 12;
    failure.function = QStringLiteral("void QtRocket::Rocket::check()");
    failure.context  = QStringLiteral("Delete");
    return failure;
}

/// Whether every message line of @p dialog is plain text that wraps.
[[nodiscard]] bool plainAndWrapped(const InternalErrorDialog& dialog)
{
    return std::ranges::all_of(dialog.messageLabels(), [](const QLabel* label) {
        return label->textFormat() == Qt::PlainText && label->wordWrap();
    });
}

/// Clicks "Quit QtRocket" in the internal error dialog.
struct ClickQuit
{
    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->quitButton()->click();
    }
};

TEST_F(InternalErrorDialogTest, ShowsTheFailureAndWhatToDo)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const InternalErrorDialog      dialog(bugFailure(), prompts);
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Internal error"));
    EXPECT_EQ(
        dialog.messageLines(),
        (QStringList{
            QStringLiteral("QtRocket ran into an internal error. This is a bug in QtRocket."),
            QStringLiteral("BUG: the stage has no parent (Rocket.cpp:12)"),
            QStringLiteral("In: Delete"),
            QStringLiteral(
                "You can continue, but the design may be in an inconsistent state now: save it "
                "under a new name (File > Save as) rather than over its file. Quit QtRocket ends "
                "QtRocket at once, without saving any design."),
            QStringLiteral(
                "Please report this bug to the developers of QtRocket: \"Bug report...\" gives you "
                "the text for it. Paste or save that text before you quit QtRocket.")}));
    // The failure's texts are never markup.
    EXPECT_TRUE(plainAndWrapped(dialog));
    ASSERT_NE(dialog.detailsView(), nullptr);
    EXPECT_EQ(dialog.detailsView()->toPlainText(), InternalErrorDialog::detailsFor(bugFailure()));
}

TEST_F(InternalErrorDialogTest, TheDetailsNameTheVersionsTheSystemAndTheSource)
{
    const QStringList lines =
        InternalErrorDialog::detailsFor(bugFailure()).split(QStringLiteral("\n"));
    EXPECT_EQ(lines,
              (QStringList{BuildInfo::versionText(),
                           QStringLiteral("Qt ") + QString::fromLatin1(qVersion()),
                           QStringLiteral("%1 (%2 %3, %4)")
                               .arg(QSysInfo::prettyProductName(), QSysInfo::kernelType(),
                                    QSysInfo::kernelVersion(), QSysInfo::currentCpuArchitecture()),
                           QString(), QStringLiteral("Kind: BugError (a broken invariant)"),
                           QStringLiteral("Message: BUG: the stage has no parent (Rocket.cpp:12)"),
                           QStringLiteral("Source: Rocket.cpp, line 12"),
                           QStringLiteral("Function: void QtRocket::Rocket::check()"),
                           QStringLiteral("In: Delete")}));
}

TEST_F(InternalErrorDialogTest, TheDetailsNameNoDirectoryOfTheUser)
{
    // The user may copy them: as in the bug report (util/BugReportText).
    Guard::Failure failure = bugFailure();
    failure.message        = QStringLiteral("cannot open %1/Rockets/a.ork").arg(QDir::homePath());
    failure.file           = QStringLiteral("/build/src/rocket/Rocket.cpp");
    const QString details  = InternalErrorDialog::detailsFor(failure);
    EXPECT_TRUE(details.contains(QStringLiteral("\nMessage: cannot open ~/Rockets/a.ork\n")));
    EXPECT_TRUE(details.contains(QStringLiteral("\nSource: Rocket.cpp, line 12\n")));
}

TEST_F(InternalErrorDialogTest, AnErrorConditionHasNoSource)
{
    Guard::Failure failure;
    failure.kind              = Guard::Failure::Kind::ERROR_CONDITION;
    failure.message           = QStringLiteral("Undo/Redo error: no such step");
    const QStringList message = InternalErrorDialog::messageFor(failure);
    EXPECT_EQ(message.size(), 4);
    EXPECT_EQ(message.at(1), QStringLiteral("Undo/Redo error: no such step"));
    const QString details = InternalErrorDialog::detailsFor(failure);
    EXPECT_TRUE(details.contains(QStringLiteral("Kind: error condition (no exception)")));
    EXPECT_FALSE(details.contains(QStringLiteral("Source:")));
    EXPECT_FALSE(details.contains(QStringLiteral("Function:")));
    EXPECT_FALSE(details.contains(QStringLiteral("In:")));
}

TEST_F(InternalErrorDialogTest, ContinueIsTheDefaultAndClosingTheDialogContinues)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const InternalErrorDialog      dialog(bugFailure(), prompts);
    EXPECT_TRUE(dialog.continueButton()->isDefault());
    EXPECT_EQ(dialog.continueButton()->text(), QStringLiteral("Continue"));
    EXPECT_EQ(dialog.buttonBox()->buttonRole(dialog.continueButton()),
              QDialogButtonBox::AcceptRole);
    dialog.continueButton()->click();
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(dialog.answer(), Answer::CONTINUE);

    InternalErrorDialog closed(bugFailure(), prompts);
    closed.reject();
    EXPECT_EQ(closed.answer(), Answer::CONTINUE);
}

TEST_F(InternalErrorDialogTest, QuitQtRocketAnswersQuit)
{
    // On the heap: the click changes the dialog's answer, so the dialog cannot be a const object.
    Gui::Test::ScriptedUserPrompts prompts;
    const auto dialog = std::make_unique<InternalErrorDialog>(bugFailure(), prompts);
    EXPECT_EQ(dialog->quitButton()->text(), QStringLiteral("Quit QtRocket"));
    dialog->quitButton()->click();
    EXPECT_EQ(dialog->answer(), Answer::QUIT);
    EXPECT_EQ(dialog->result(), QDialog::Accepted);
}

/// What the Bug report window over an internal error dialog looked like, and whether the dialog
/// was still open once the window had closed.
struct ReportSeen
{
    bool    overTheDialog = false;
    bool    dialogOpen    = false;
    bool    openAfter     = false;
    QString report;
};

/// Writes "Undo" into the Bug report window @p widget over @p dialog, records it and closes it.
void writeAndCloseReport(QWidget& widget, const InternalErrorDialog& dialog, ReportSeen& seen)
{
    auto* const report = qobject_cast<BugReportDialog*>(&widget);
    ASSERT_NE(report, nullptr);
    seen.overTheDialog = report->parentWidget() == &dialog && report->isModal();
    seen.dialogOpen    = dialog.isVisible();
    QTest::keyClicks(&report->reportEdit(), QStringLiteral("Undo"));
    seen.report = report->reportText();
    report->close();
}

/// Clicks "Bug report..." in the internal error dialog, writes the report and quits.
struct WriteReportAndQuit
{
    ReportSeen* seen;

    void operator()(QWidget& widget) const
    {
        const auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->bugReportButton()->text(), QStringLiteral("Bug report..."));
        const Gui::Test::NextModalDialog report([dialog, reportSeen = seen](QWidget& shown) {
            writeAndCloseReport(shown, *dialog, *reportSeen);
        });
        dialog->bugReportButton()->click();
        seen->openAfter = dialog->isVisible();
        dialog->quitButton()->click();
    }
};

TEST_F(InternalErrorDialogTest, BugReportOpensOverTheDialogWhichStaysOpenForTheAnswer)
{
    // OpenRocket's "View bug report" closes the error dialog.
    Gui::Test::ScriptedUserPrompts prompts;
    // What was written is not kept.
    prompts.answerYesNo(true);
    ReportSeen                       seen;
    const Gui::Test::NextModalDialog answer{WriteReportAndQuit{.seen = &seen}};
    EXPECT_EQ(InternalErrorDialog::ask(nullptr, prompts, bugFailure()), Answer::QUIT);
    EXPECT_TRUE(seen.overTheDialog);
    EXPECT_TRUE(seen.dialogOpen);
    EXPECT_TRUE(seen.openAfter);
    EXPECT_TRUE(seen.report.contains(QStringLiteral("\n1. Undo\n2. \n")));
    EXPECT_TRUE(seen.report.contains(
        BugReportText::failureLines(bugFailure(), PersonalPaths::ofThisComputer())
            .join(QStringLiteral("\n"))));
}

/// The facts of a program that cannot tell them.
[[nodiscard]] SystemInformation noInformation()
{
    bug("no facts");
}

/// Clicks "Bug report..." in the internal error dialog, notes whether it is still open and
/// continues.
struct AskForAReportAndContinue
{
    bool* openAfter;

    void operator()(QWidget& widget) const
    {
        const auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->bugReportButton()->click();
        *openAfter = dialog->isVisible() && dialog->detailsView()->isVisible();
        dialog->continueButton()->click();
    }
};

TEST_F(InternalErrorDialogTest, AReportThatCannotBeMadeIsToldAndTheDetailsStay)
{
    // The error hook runs already, so that no other dialog tells it.
    Gui::Test::ScriptedUserPrompts prompts;
    prompts.setSystemInformationSource(&noInformation);
    const Gui::Test::RecordingGuardHook hook;
    bool                                openAfter = false;
    const Gui::Test::NextModalDialog    answer{AskForAReportAndContinue{.openAfter = &openAfter}};
    EXPECT_EQ(InternalErrorDialog::ask(nullptr, prompts, bugFailure()), Answer::CONTINUE);
    EXPECT_TRUE(openAfter);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Bug report"));
    ASSERT_EQ(prompts.prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = prompts.prompts().front();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Bug report"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("The text of the bug report could not be made. Please "
                                          "report the bug with the details in the window behind "
                                          "this message, which you can select and copy.")}));
}

/// Reports an error over the Bug report window, notes whether the window still is the topmost
/// one, and closes it.
struct FailOverTheReport
{
    bool* reportOnTop;

    void operator()(QWidget& widget) const
    {
        Guard::reportErrorCondition(QStringLiteral("while the user writes"));
        QCoreApplication::processEvents();
        *reportOnTop = qobject_cast<BugReportDialog*>(&widget) != nullptr &&
                       QApplication::activeModalWidget() == &widget;
        widget.close();
    }
};

/// Clicks "Bug report..." in the internal error dialog, lets an error happen over the window and
/// continues.
struct FailDuringTheReportAndContinue
{
    bool* reportOnTop;

    void operator()(QWidget& widget) const
    {
        const auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        const Gui::Test::NextModalDialog report{FailOverTheReport{.reportOnTop = reportOnTop}};
        dialog->bugReportButton()->click();
        EXPECT_TRUE(dialog->isVisible());
        dialog->continueButton()->click();
    }
};

TEST_F(InternalErrorDialogTest, AnErrorWhileTheReportIsOpenIsKeptAndShowsNoSecondDialog)
{
    // OpenRocket bug 273. The error dialog runs inside the error hook, as in the application.
    Gui::Test::ScriptedUserPrompts   prompts;
    int                              hookCalls   = 0;
    bool                             reportOnTop = false;
    const Gui::Test::NextModalDialog answer{
        FailDuringTheReportAndContinue{.reportOnTop = &reportOnTop}};
    const Gui::Test::RecordingGuardHook putsTheHookBack;
    Guard::setHook([&prompts, &hookCalls](const Guard::Failure& failure) {
        ++hookCalls;
        static_cast<void>(InternalErrorDialog::ask(nullptr, prompts, failure));
    });
    Guard::reportErrorCondition(QStringLiteral("the first error"));
    EXPECT_EQ(hookCalls, 1);
    EXPECT_TRUE(reportOnTop);
    // For the next report.
    const std::vector<Guard::RecentFailure> recent = Guard::recentFailures();
    ASSERT_EQ(recent.size(), 2U);
    EXPECT_EQ(recent.back().failure.message, QStringLiteral("while the user writes"));
}

TEST_F(InternalErrorDialogTest, AskShowsTheDialogAndReturnsTheAnswer)
{
    Gui::Test::ScriptedUserPrompts   prompts;
    const Gui::Test::NextModalDialog quit{ClickQuit{}};
    EXPECT_EQ(InternalErrorDialog::ask(nullptr, prompts, bugFailure()), Answer::QUIT);
    EXPECT_TRUE(quit.acted());
}

}  // namespace

}  // namespace QtRocket::Gui
