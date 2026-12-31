#include "QtRocket/gui/app/StartupClock.h"

#include <memory>

#include <QObject>
#include <QTest>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using StartupClockTest = Test::GuiTest;
using std::chrono_literals::operator""ms;

TEST_F(StartupClockTest, CallsOnceTheTimeHasPassed)
{
    StartupClock                  clock;
    const QObject                 context;
    const StartupClock::TimePoint before = clock.now();
    StartupClock::TimePoint       called = before;
    clock.callAfter(20ms, context, [&] { called = clock.now(); });
    ASSERT_TRUE(QTest::qWaitFor([&] { return called != before; }));
    EXPECT_GE(called - before, 20ms);
}

TEST_F(StartupClockTest, CallsNothingForAContextThatIsGone)
{
    StartupClock  clock;
    const QObject context;
    auto          gone   = std::make_unique<QObject>();
    bool          called = false;
    bool          waited = false;
    clock.callAfter(0ms, *gone, [&] { called = true; });
    gone.reset();
    clock.callAfter(1ms, context, [&] { waited = true; });
    ASSERT_TRUE(QTest::qWaitFor([&] { return waited; }));
    EXPECT_FALSE(called);
}

}  // namespace

}  // namespace QtRocket::Gui
