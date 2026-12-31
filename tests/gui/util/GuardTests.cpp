#include "QtRocket/gui/util/Guard.h"

#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUnhandledException>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"

namespace QtRocket::Gui
{

namespace
{

using GuardTest = Test::GuiTest;
using Kind      = Guard::Failure::Kind;

using RecordingHook = Test::RecordingGuardHook;

// The guarded callables (out of the test bodies, which then stay simple).
void throwBug()
{
    bug("the slot broke");
}

void throwRuntimeError()
{
    throw std::runtime_error("boom");
}

void throwInt()
{
    // NOLINTNEXTLINE(bugprone-std-exception-baseclass): a throw that is no std::exception
    throw 42;
}

/// Adds its step to a counter.
struct Increment
{
    int* calls;
    int  step = 1;
    void operator()() const { *calls += step; }
};

/// Adds the argument to a counter.
struct AddArgument
{
    int* calls;
    void operator()(int step) const { *calls += step; }
};

/// Keeps the name it is given.
struct RecordName
{
    QString* name;
    void     operator()(const QString& newName) const { *name = newName; }
};

TEST_F(GuardTest, ABugErrorInAGuardedSlotReachesTheHook)
{
    const RecordingHook hook;
    QObject             sender;
    QObject::connect(&sender, &QObject::objectNameChanged, &sender,
                     guarded(&throwBug, QStringLiteral("Delete")));
    sender.setObjectName(QStringLiteral("rocket"));
    ASSERT_EQ(hook.failures().size(), 1U);
    const Guard::Failure& failure = hook.failures().front();
    EXPECT_EQ(failure.kind, Kind::BUG);
    EXPECT_TRUE(failure.message.startsWith(QStringLiteral("BUG: the slot broke (")))
        << failure.message.toStdString();
    EXPECT_TRUE(failure.file.endsWith(QStringLiteral("GuardTests.cpp")))
        << failure.file.toStdString();
    EXPECT_GT(failure.line, 0);
    EXPECT_EQ(failure.context, QStringLiteral("Delete"));
}

TEST_F(GuardTest, NoExceptionLeavesTheEventLoop)
{
    const RecordingHook hook;
    const QObject       context;
    QTimer::singleShot(0, &context, guarded(&throwRuntimeError));
    QCoreApplication::processEvents();
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Kind::EXCEPTION);
    EXPECT_EQ(hook.failures().front().message, QStringLiteral("boom"));
}

TEST_F(GuardTest, ReportsWhatIsNoStdException)
{
    const RecordingHook hook;
    EXPECT_FALSE(Guard::run(&throwInt));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Kind::UNKNOWN);
    EXPECT_EQ(hook.failures().front().message, QStringLiteral("unknown exception"));
}

TEST_F(GuardTest, ACallThatReturnsReportsNothing)
{
    const RecordingHook hook;
    int                 calls = 0;
    EXPECT_TRUE(Guard::run(Increment{.calls = &calls}));
    auto slot = guarded(Increment{.calls = &calls});
    slot();
    EXPECT_EQ(calls, 2);
    EXPECT_TRUE(hook.failures().empty());
}

TEST_F(GuardTest, PassesTheSignalsLeadingArgumentsTheSlotTakes)
{
    const RecordingHook hook;
    QObject             sender;
    QString             name;
    int                 calls = 0;
    QObject::connect(&sender, &QObject::objectNameChanged, &sender,
                     guarded(RecordName{.name = &name}));
    QObject::connect(&sender, &QObject::objectNameChanged, &sender,
                     guarded(Increment{.calls = &calls}));
    sender.setObjectName(QStringLiteral("stage"));
    EXPECT_EQ(name, QStringLiteral("stage"));
    EXPECT_EQ(calls, 1);
    // A direct call with more arguments than the callable takes drops the trailing ones.
    auto slot = guarded(AddArgument{.calls = &calls});
    slot(10, QStringLiteral("dropped"));
    EXPECT_EQ(calls, 11);
    EXPECT_TRUE(hook.failures().empty());
}

TEST_F(GuardTest, AnExceptionThatQtConcurrentCarriedIsTheExceptionItCarries)
{
    const Guard::Failure failure = Guard::failureOf(
        std::make_exception_ptr(QUnhandledException(std::make_exception_ptr(BugError("worker")))),
        QStringLiteral("Simulate"));
    EXPECT_EQ(failure.kind, Kind::BUG);
    EXPECT_TRUE(failure.message.startsWith(QStringLiteral("BUG: worker")))
        << failure.message.toStdString();
    EXPECT_EQ(failure.context, QStringLiteral("Simulate"));
    EXPECT_EQ(Guard::failureOf(std::make_exception_ptr(QUnhandledException()), {}).kind,
              Kind::EXCEPTION);
    EXPECT_EQ(Guard::failureOf(nullptr, {}).kind, Kind::UNKNOWN);
}

TEST_F(GuardTest, ReportsAnErrorCondition)
{
    const RecordingHook hook;
    Guard::reportErrorCondition(QStringLiteral("Image file x.svg not found, ignoring."));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Kind::ERROR_CONDITION);
    EXPECT_EQ(hook.failures().front().message,
              QStringLiteral("Image file x.svg not found, ignoring."));
    EXPECT_TRUE(hook.failures().front().file.isEmpty());
}

TEST_F(GuardTest, AFailureWhileTheHookRunsDoesNotReachTheHookAgain)
{
    int         calls    = 0;
    Guard::Hook previous = Guard::setHook([&calls](const Guard::Failure& /*failure*/) {
        ++calls;
        // The dialog's own failure (OpenRocket ignores it while it handles one).
        Guard::reportErrorCondition(QStringLiteral("nested"));
    });
    Guard::reportErrorCondition(QStringLiteral("first"));
    static_cast<void>(Guard::setHook(std::move(previous)));
    EXPECT_EQ(calls, 1);
}

/// A hook that fails, as an error dialog that cannot be shown.
void failAsAHook(const Guard::Failure& /*failure*/)
{
    throw std::runtime_error("hook");
}

TEST_F(GuardTest, WhatTheHookThrowsStaysInTheReport)
{
    Guard::Hook previous = Guard::setHook(&failAsAHook);
    EXPECT_NO_THROW(Guard::reportErrorCondition(QStringLiteral("first")));
    static_cast<void>(Guard::setHook(std::move(previous)));
    // The next bug report tells why no dialog showed the first one.
    const std::vector<Guard::RecentFailure> kept = Guard::recentFailures();
    ASSERT_EQ(kept.size(), 2U);
    EXPECT_EQ(kept.front().failure.message, QStringLiteral("first"));
    EXPECT_EQ(kept.back().failure.kind, Kind::EXCEPTION);
    EXPECT_EQ(kept.back().failure.message, QStringLiteral("hook"));
    EXPECT_EQ(kept.back().failure.context, QStringLiteral("Reporting an internal error"));
}

TEST_F(GuardTest, AHookThatThrewIsCalledAgain)
{
    int         calls    = 0;
    Guard::Hook previous = Guard::setHook([&calls](const Guard::Failure& /*failure*/) {
        ++calls;
        throw std::runtime_error("hook");
    });
    Guard::reportErrorCondition(QStringLiteral("first"));
    Guard::reportErrorCondition(QStringLiteral("second"));
    static_cast<void>(Guard::setHook(std::move(previous)));
    EXPECT_EQ(calls, 2);
}

TEST_F(GuardTest, SetHookReturnsTheHookItReplaces)
{
    int         calls    = 0;
    Guard::Hook previous = Guard::setHook([&calls](const Guard::Failure& /*failure*/) { ++calls; });
    const Guard::Hook mine = Guard::setHook(std::move(previous));
    ASSERT_TRUE(mine);
    mine(Guard::Failure{});
    EXPECT_EQ(calls, 1);
}

TEST_F(GuardTest, DescribesAFailureForTheStandardError)
{
    Guard::Failure failure;
    failure.message = QStringLiteral("BUG: broken (Rocket.cpp:12)");
    EXPECT_EQ(Guard::describe(failure),
              QStringLiteral("QtRocket: internal error: BUG: broken (Rocket.cpp:12)"));
    failure.context = QStringLiteral("Delete");
    EXPECT_EQ(Guard::describe(failure),
              QStringLiteral("QtRocket: internal error: BUG: broken (Rocket.cpp:12) (in Delete)"));
}

/// The messages of the failures kept, each with its count: "first x1".
[[nodiscard]] QStringList keptFailures()
{
    QStringList texts;
    for (const Guard::RecentFailure& recent : Guard::recentFailures())
    {
        texts.append(QStringLiteral("%1 x%2").arg(recent.failure.message).arg(recent.count));
    }
    return texts;
}

/// Raises a BugError at one place, with a message that differs.
void failWithNumber(int number)
{
    bug("index " + std::to_string(number));
}

TEST_F(GuardTest, KeepsTheLastFailuresInTheirOrder)
{
    const RecordingHook hook;
    EXPECT_TRUE(Guard::recentFailures().empty());
    EXPECT_FALSE(Guard::run(&throwRuntimeError, QStringLiteral("Delete")));
    EXPECT_FALSE(Guard::run(&throwBug));
    const std::vector<Guard::RecentFailure> kept = Guard::recentFailures();
    ASSERT_EQ(kept.size(), 2U);
    EXPECT_EQ(kept.front().failure.message, QStringLiteral("boom"));
    EXPECT_EQ(kept.front().failure.context, QStringLiteral("Delete"));
    EXPECT_EQ(kept.front().count, 1U);
    EXPECT_EQ(kept.back().failure.kind, Kind::BUG);
    EXPECT_FALSE(kept.back().failure.file.isEmpty());
    Guard::forgetRecentFailures();
    EXPECT_TRUE(Guard::recentFailures().empty());
}

TEST_F(GuardTest, AFailureReportedAgainIsCountedAndIsTheLatest)
{
    const RecordingHook hook;
    Guard::reportErrorCondition(QStringLiteral("first"));
    Guard::reportErrorCondition(QStringLiteral("second"));
    // A paint event that fails each time.
    for (int index = 0; index < 5000; ++index)
    {
        Guard::reportErrorCondition(QStringLiteral("first"));
    }
    EXPECT_EQ(keptFailures(),
              QStringList({QStringLiteral("second x1"), QStringLiteral("first x5001")}));
    EXPECT_EQ(hook.failures().size(), 5002U);
}

TEST_F(GuardTest, KeepsTenDifferentFailures)
{
    const RecordingHook hook;
    for (int index = 0; index < 12; ++index)
    {
        Guard::reportErrorCondition(QString::number(index));
    }
    EXPECT_EQ(Guard::kMostRecentFailures, 10U);
    const QStringList kept = keptFailures();
    ASSERT_EQ(kept.size(), 10);
    EXPECT_EQ(kept.front(), QStringLiteral("2 x1"));
    EXPECT_EQ(kept.back(), QStringLiteral("11 x1"));
    // One that was dropped is new again.
    Guard::reportErrorCondition(QStringLiteral("0"));
    EXPECT_EQ(keptFailures().back(), QStringLiteral("0 x1"));
    EXPECT_EQ(keptFailures().front(), QStringLiteral("3 x1"));
}

TEST_F(GuardTest, WhatMakesTwoFailuresTheSame)
{
    const RecordingHook hook;
    // One place, whatever the message says: the first message is kept.
    EXPECT_FALSE(Guard::run([] { failWithNumber(5); }));
    EXPECT_FALSE(Guard::run([] { failWithNumber(6); }));
    // Another place, another context, another kind of the same message.
    EXPECT_FALSE(Guard::run(&throwBug));
    EXPECT_FALSE(Guard::run([] { failWithNumber(5); }, QStringLiteral("Paint")));
    EXPECT_FALSE(Guard::run(&throwRuntimeError));
    Guard::reportErrorCondition(QStringLiteral("boom"));
    const std::vector<Guard::RecentFailure> kept = Guard::recentFailures();
    ASSERT_EQ(kept.size(), 5U);
    EXPECT_EQ(kept.front().count, 2U);
    EXPECT_TRUE(kept.front().failure.message.startsWith(QStringLiteral("BUG: index 5 (")))
        << kept.front().failure.message.toStdString();
}

TEST_F(GuardTest, KeepsAFailureReportedWhileTheHookRuns)
{
    // No dialog shows it, and a Windows program has no standard error.
    Guard::Hook previous = Guard::setHook([](const Guard::Failure& /*failure*/) {
        Guard::reportErrorCondition(QStringLiteral("nested"));
        throw std::runtime_error("the hook");
    });
    Guard::reportErrorCondition(QStringLiteral("first"));
    static_cast<void>(Guard::setHook(std::move(previous)));
    EXPECT_EQ(keptFailures(), QStringList({QStringLiteral("first x1"), QStringLiteral("nested x1"),
                                           QStringLiteral("the hook x1")}));
}

TEST_F(GuardTest, KeepsTheFailuresOfOtherThreads)
{
    const Guard::Hook ignore   = [](const Guard::Failure& /*failure*/) { };
    Guard::Hook       previous = Guard::setHook(ignore);
    {
        std::vector<std::jthread> threads;
        threads.reserve(4);
        for (int thread = 0; thread < 4; ++thread)
        {
            threads.emplace_back([thread] {
                for (int index = 0; index < 100; ++index)
                {
                    Guard::reportErrorCondition(QString::number(thread));
                    static_cast<void>(Guard::recentFailures());
                }
            });
        }
    }
    static_cast<void>(Guard::setHook(std::move(previous)));
    QStringList kept = keptFailures();
    kept.sort();
    EXPECT_EQ(kept, QStringList({QStringLiteral("0 x100"), QStringLiteral("1 x100"),
                                 QStringLiteral("2 x100"), QStringLiteral("3 x100")}));
}

TEST_F(GuardTest, AFailureTheHookReportsOnceMoreCountsOnce)
{
    // The application's hook hands a failure of another thread to the GUI thread so
    // (ApplicationSession::showInternalError()).
    std::vector<Guard::Failure> received;
    Guard::Hook                 previous =
        Guard::setHook([&received](const Guard::Failure& failure) { received.push_back(failure); });
    Guard::reportErrorCondition(QStringLiteral("worker"));
    ASSERT_EQ(received.size(), 1U);
    EXPECT_TRUE(received.front().kept);
    const Guard::Failure again = received.front();
    Guard::report(again);
    static_cast<void>(Guard::setHook(std::move(previous)));
    EXPECT_EQ(received.size(), 2U);
    EXPECT_EQ(keptFailures(), QStringList({QStringLiteral("worker x1")}));
    EXPECT_FALSE(Guard::recentFailures().front().failure.kept);
}

TEST_F(GuardTest, KeepsWhatRanOutOfMemory)
{
    const RecordingHook hook;
    EXPECT_FALSE(Guard::run([] { throw std::bad_alloc(); }, QStringLiteral("Open")));
    const std::vector<Guard::RecentFailure> kept = Guard::recentFailures();
    ASSERT_EQ(kept.size(), 1U);
    EXPECT_EQ(kept.front().failure.kind, Kind::EXCEPTION);
    EXPECT_FALSE(kept.front().failure.message.isEmpty());
    EXPECT_EQ(kept.front().failure.context, QStringLiteral("Open"));
}

}  // namespace

}  // namespace QtRocket::Gui
