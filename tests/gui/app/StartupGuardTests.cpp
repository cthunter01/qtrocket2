#include "QtRocket/gui/app/StartupGuard.h"

#include <thread>

#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/BugReportDialog.h"
#include "QtRocket/gui/dialogs/InternalErrorDialog.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"

// The start of the application as main() runs it (gui/main.cpp): the start is a function that the
// test gives.

namespace QtRocket::Gui
{

namespace
{

using StartupGuardTest = Test::GuiTest;
using PromptKind       = Gui::Test::ScriptedUserPrompts::Kind;
using Answer           = UserPrompts::InternalErrorAnswer;

constexpr int kStartedExitCode = 7;

int startAndEnd()
{
    return kStartedExitCode;
}

/// A start whose services break (a BugError while the ApplicationContext is made).
int breakingStart()
{
    bug("the services broke");
}

/// A start that reports an error condition (a missing resource) and goes on.
int reportingStart()
{
    Guard::reportErrorCondition(QStringLiteral("Image file :/x.svg not found, ignoring."));
    return kStartedExitCode;
}

TEST_F(StartupGuardTest, ReturnsWhatTheStartReturns)
{
    Gui::Test::ScriptedUserPrompts prompts;
    EXPECT_EQ(StartupGuard::run(prompts, &startAndEnd), kStartedExitCode);
    EXPECT_TRUE(prompts.prompts().empty());
}

TEST_F(StartupGuardTest, AStartThatThrowsIsShownInTheInternalErrorDialogAndFails)
{
    // SwingStartup registers SwingExceptionHandler before the services are made.
    Gui::Test::ScriptedUserPrompts prompts;
    prompts.answerInternalError(Answer::CONTINUE);
    EXPECT_EQ(StartupGuard::run(prompts, &breakingStart), StartupGuard::kStartupFailureExitCode);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& error = prompts.prompts().front();
    EXPECT_EQ(error.kind, PromptKind::INTERNAL_ERROR);
    ASSERT_EQ(error.texts.size(), 3);
    EXPECT_EQ(error.texts.at(0), QStringLiteral("BUG"));
    EXPECT_TRUE(error.texts.at(1).contains(QStringLiteral("the services broke")));
    EXPECT_EQ(error.texts.at(2), QStringLiteral("Start-up"));
}

TEST_F(StartupGuardTest, AnErrorConditionWhileTheStartRunsIsShownAndTheStartGoesOn)
{
    Gui::Test::ScriptedUserPrompts prompts;
    prompts.answerInternalError(Answer::QUIT);
    EXPECT_EQ(StartupGuard::run(prompts, &reportingStart), kStartedExitCode);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, PromptKind::INTERNAL_ERROR);
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("ERROR_CONDITION"),
                           QStringLiteral("Image file :/x.svg not found, ignoring."), QString()}));
}

/// Reads the text of the Bug report window into @p report and closes it.
struct ReadReport
{
    QString* report;

    void operator()(QWidget& widget) const
    {
        const auto* const window = qobject_cast<BugReportDialog*>(&widget);
        ASSERT_NE(window, nullptr);
        *report = window->reportText();
        widget.close();
    }
};

/// Clicks "Bug report..." in the internal error dialog, reads the report into @p report and
/// continues.
struct ReportAndContinue
{
    QString* report;

    void operator()(QWidget& widget) const
    {
        const auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        const Gui::Test::NextModalDialog read{ReadReport{.report = report}};
        dialog->bugReportButton()->click();
        dialog->continueButton()->click();
    }
};

TEST_F(StartupGuardTest, AStartThatBrokeCanBeReportedBeforeTheServicesExist)
{
    // The program's own questions (main()'s WidgetUserPrompts), which no ApplicationContext has
    // given a source of facts yet.
    WidgetUserPrompts                prompts;
    QString                          report;
    const Gui::Test::NextModalDialog answer{ReportAndContinue{.report = &report}};
    EXPECT_EQ(StartupGuard::run(prompts, &breakingStart), StartupGuard::kStartupFailureExitCode);
    EXPECT_TRUE(report.contains(QStringLiteral("the services broke")));
    EXPECT_TRUE(report.contains(QStringLiteral("\nIn: Start-up\n")));
    EXPECT_TRUE(report.contains(QStringLiteral("\nQtRocket version: ") +
                                BuildInfo::applicationVersion() + QStringLiteral("\n")));
    EXPECT_FALSE(report.contains(QStringLiteral("Motor database version")));
}

TEST_F(StartupGuardTest, QuitInTheDialogTellsTheStartToEnd)
{
    // main() ends the wait of the splash with it (StartupSplash::quit()).
    Gui::Test::ScriptedUserPrompts prompts;
    int                            quits = 0;
    prompts.answerInternalError(Answer::CONTINUE);
    EXPECT_EQ(StartupGuard::run(prompts, &reportingStart, [&] { ++quits; }), kStartedExitCode);
    EXPECT_EQ(quits, 0);
    prompts.answerInternalError(Answer::QUIT);
    EXPECT_EQ(StartupGuard::run(prompts, &reportingStart, [&] { ++quits; }), kStartedExitCode);
    EXPECT_EQ(quits, 1);
}

/// Reports an error condition from another thread.
void reportFromAnotherThread()
{
    std::thread worker(
        [] { Guard::reportErrorCondition(QStringLiteral("from a worker"), QStringLiteral("W")); });
    worker.join();
}

TEST_F(StartupGuardTest, AReportFromAnotherThreadIsShownOnTheGuiThread)
{
    Gui::Test::ScriptedUserPrompts prompts;
    prompts.answerInternalError(Answer::CONTINUE);
    const auto start = [&] {
        reportFromAnotherThread();
        // Not asked on the worker: the GUI thread's event loop asks (the splash's).
        EXPECT_TRUE(prompts.prompts().empty());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
        return kStartedExitCode;
    };
    EXPECT_EQ(StartupGuard::run(prompts, start), kStartedExitCode);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().texts.value(1), QStringLiteral("from a worker"));
}

TEST_F(StartupGuardTest, PutsTheHookBeforeBack)
{
    const Gui::Test::RecordingGuardHook before;
    Gui::Test::ScriptedUserPrompts      prompts;
    prompts.answerInternalError(Answer::CONTINUE);
    EXPECT_EQ(StartupGuard::run(prompts, &breakingStart), StartupGuard::kStartupFailureExitCode);
    EXPECT_TRUE(before.failures().empty());

    Guard::reportErrorCondition(QStringLiteral("after the start"));
    ASSERT_EQ(before.failures().size(), 1U);
    EXPECT_EQ(before.failures().front().message, QStringLiteral("after the start"));
    EXPECT_EQ(prompts.prompts().size(), 1U);
}

}  // namespace

}  // namespace QtRocket::Gui
