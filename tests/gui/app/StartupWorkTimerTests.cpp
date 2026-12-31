#include "QtRocket/gui/app/StartupWorkTimer.h"

#include <memory>

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "app/ManualStartupClock.h"

namespace QtRocket::Gui
{

namespace
{

using StartupWorkTimerTest = Test::GuiTest;
using std::chrono_literals::operator""ms;

TEST_F(StartupWorkTimerTest, MeasuresFromWhenItWasMade)
{
    Gui::Test::ManualStartupClock clock;
    clock.advance(40ms);
    const StartupWorkTimer timer(clock);
    EXPECT_EQ(timer.elapsed(), 0ms);
    clock.advance(150ms);
    EXPECT_EQ(timer.elapsed(), 150ms);
}

TEST_F(StartupWorkTimerTest, LeavesOutTheTimeOfTheQuestions)
{
    Gui::Test::ManualStartupClock clock;
    const StartupWorkTimer        timer(clock);
    clock.advance(10ms);
    QDialog question;
    question.setModal(true);
    question.show();
    clock.advance(5000ms);
    EXPECT_EQ(timer.elapsed(), 10ms) << "while it is open";
    // A message over the question.
    QDialog message;
    message.setModal(true);
    message.show();
    clock.advance(300ms);
    message.close();
    clock.advance(1000ms);
    EXPECT_EQ(timer.elapsed(), 10ms);
    question.close();
    clock.advance(7ms);
    EXPECT_EQ(timer.elapsed(), 17ms);

    // And one that is destroyed while it is open.
    auto last = std::make_unique<QDialog>();
    last->setModal(true);
    last->show();
    clock.advance(100ms);
    last.reset();
    clock.advance(3ms);
    EXPECT_EQ(timer.elapsed(), 20ms);
}

TEST_F(StartupWorkTimerTest, CountsTheTimeBesideAWindowThatAsksNothing)
{
    Gui::Test::ManualStartupClock clock;
    const StartupWorkTimer        timer(clock);
    QWidget                       window;
    window.show();
    clock.advance(25ms);
    window.close();
    clock.advance(25ms);
    EXPECT_EQ(timer.elapsed(), 50ms);
}

}  // namespace

}  // namespace QtRocket::Gui
