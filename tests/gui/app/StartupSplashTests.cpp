#include "QtRocket/gui/app/StartupSplash.h"

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QKeyEvent>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/SplashWindow.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"
#include "app/ManualStartupClock.h"

// The splash as gui/main.cpp uses it, by a clock of the tests' own; the whole start with it is in
// ApplicationSessionTests.cpp, and the program's in the ctests gui.start-splash.

namespace QtRocket::Gui
{

namespace
{

using std::chrono_literals::operator""ms;

/// Keeps every splash from being painted for as long as it lives: a system that does not show it.
class PaintBlocker final : public QObject
{
public:
    PaintBlocker() { QCoreApplication::instance()->installEventFilter(this); }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        return event->type() == QEvent::Paint && qobject_cast<SplashWindow*>(watched) != nullptr;
    }
};

/// The Quit of the macOS Dock or of the end of a session.
void sendQuit()
{
    QEvent quit(QEvent::Quit);
    quit.ignore();
    QCoreApplication::sendEvent(QCoreApplication::instance(), &quit);
    EXPECT_TRUE(quit.isAccepted());
}

class StartupSplashTest : public Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_clock.run();
    }

    [[nodiscard]] static Application& application()
    {
        Application* const current = Application::current();
        QTROCKET_ASSERT(current != nullptr);
        return *current;
    }

    [[nodiscard]] Gui::Test::ManualStartupClock& clock() noexcept { return m_clock; }

    /// A splash for the time of the user's start.
    [[nodiscard]] std::unique_ptr<StartupSplash> makeSplash(
        std::optional<std::chrono::milliseconds> time = StartupSplash::kLeastTime)
    {
        return std::make_unique<StartupSplash>(application(), time, m_clock);
    }

    /// Does @p action @p time from now, while an event loop runs.
    void after(std::chrono::milliseconds time, std::function<void()> action)
    {
        m_clock.callAfter(time, m_context, std::move(action));
    }

    /// Expects the time since @p from to be @p time, but for the turns of the event loop in which a
    /// window is painted or a call made.
    void expectElapsed(std::chrono::milliseconds from, std::chrono::milliseconds time) const
    {
        constexpr std::chrono::milliseconds kTurns = 10 * Gui::Test::ManualStartupClock::kStep;
        EXPECT_GE(m_clock.elapsed() - from, time);
        EXPECT_LE(m_clock.elapsed() - from, time + kTurns);
    }

private:
    Gui::Test::ManualStartupClock m_clock;
    QObject                       m_context;
};

using StartupSplashTimeTest = Test::GuiTest;

TEST_F(StartupSplashTimeTest, IsThreeSecondsButWhereNobodyWouldSeeTheSplash)
{
    EXPECT_EQ(StartupSplash::kLeastTime, 3000ms);
    const QString none;
    for (const QString& platform : {QStringLiteral("xcb"), QStringLiteral("wayland"),
                                    QStringLiteral("windows"), QStringLiteral("cocoa")})
    {
        EXPECT_EQ(StartupSplash::timeOf(platform, false, none), 3000ms);
        EXPECT_EQ(StartupSplash::timeOf(platform, true, none), std::nullopt);
    }
    EXPECT_EQ(StartupSplash::timeOf(QStringLiteral("offscreen"), false, none), std::nullopt);
    EXPECT_EQ(StartupSplash::timeOf(QStringLiteral("minimal"), false, none), std::nullopt);
}

TEST_F(StartupSplashTimeTest, IsWhatTheTestHookAsksFor)
{
    const QString offscreen = QStringLiteral("offscreen");
    EXPECT_EQ(StartupSplash::timeOf(offscreen, true, QStringLiteral("yes")), 3000ms);
    EXPECT_EQ(StartupSplash::timeOf(offscreen, true, QStringLiteral("250")), 250ms);
    EXPECT_EQ(StartupSplash::timeOf(QStringLiteral("xcb"), false, QStringLiteral("60000")),
              60000ms);
}

TEST_F(StartupSplashTest, IsPaintedWhenOpenReturnsAndStaysForItsTime)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    EXPECT_EQ(splash->window(), nullptr);
    splash->open();
    ASSERT_NE(splash->window(), nullptr);
    EXPECT_TRUE(splash->window()->isVisible());
    // Far less than the longest wait for it.
    expectElapsed(0ms, 0ms);

    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(0ms, StartupSplash::kLeastTime);
    // Until another window is there.
    ASSERT_NE(splash->window(), nullptr);
    EXPECT_TRUE(splash->window()->isVisible());
}

TEST_F(StartupSplashTest, TheTimeOfTheLoadingIsPartOfItsTime)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    clock().advance(2000ms);
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(0ms, StartupSplash::kLeastTime);
}

TEST_F(StartupSplashTest, DoesNotWaitAfterALongerLoading)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    clock().advance(4000ms);
    const std::chrono::milliseconds loaded = clock().elapsed();
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(loaded, 0ms);
}

TEST_F(StartupSplashTest, AQuitPostedWhileALongLoadingBlocksIsHeard)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    QMetaObject::invokeMethod(QCoreApplication::instance(), &sendQuit, Qt::QueuedConnection);
    clock().advance(4000ms);
    EXPECT_EQ(splash->wait(), std::optional<int>(0));
}

TEST_F(StartupSplashTest, WhatTheSystemSentWhileALongLoadingBlocksIsHeard)
{
    // Windows' event loop sends what is posted, among it the end of a wait without time left, and
    // then fetches the system's messages. What an event posts while it is sent comes after both on
    // every system, and stands for such a message here.
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    const auto close = [&] { splash->window()->close(); };
    QMetaObject::invokeMethod(
        splash->window(),
        [&] { QMetaObject::invokeMethod(splash->window(), close, Qt::QueuedConnection); },
        Qt::QueuedConnection);
    clock().advance(4000ms);
    EXPECT_EQ(splash->wait(), std::optional<int>(0));
}

TEST_F(StartupSplashTest, AClickEndsTheWait)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    const std::chrono::milliseconds opened = clock().elapsed();
    after(500ms, [&] { QTest::mouseClick(splash->window(), Qt::LeftButton); });
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(opened, 500ms);
}

TEST_F(StartupSplashTest, AKeyPressedWhileTheLoadingBlocksEndsTheWaitWhenItIsOver)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    // The system keeps it until the program asks.
    QCoreApplication::postEvent(
        splash->window(), makeQtOwned<QKeyEvent>(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier));
    clock().advance(700ms);
    const std::chrono::milliseconds loaded = clock().elapsed();
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(loaded, 0ms);
}

TEST_F(StartupSplashTest, ASystemThatNeverShowsItDoesNotStopTheStart)
{
    const PaintBlocker                   blocker;
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    expectElapsed(0ms, StartupSplash::kLongestPaintWait);
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(0ms, StartupSplash::kLeastTime);
}

TEST_F(StartupSplashTest, ItsTimeBeginsWhenASlowSystemShowsIt)
{
    auto                                 blocker = std::make_unique<PaintBlocker>();
    const std::unique_ptr<StartupSplash> splash  = makeSplash();
    splash->open();
    const std::chrono::milliseconds opened = clock().elapsed();
    after(1000ms, [&] {
        blocker.reset();
        splash->window()->update();
    });
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(opened, 1000ms + StartupSplash::kLeastTime);
}

TEST_F(StartupSplashTest, GoesWhenAnotherWindowIsPaintedAndNotBefore)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    EXPECT_EQ(splash->wait(), std::nullopt);
    const QPointer<SplashWindow> picture(splash->window());

    QWidget window;
    window.resize(200, 100);
    window.show();
    EXPECT_FALSE(picture.isNull()) << "shown, but not painted";
    const std::chrono::milliseconds shown = clock().elapsed();
    ASSERT_TRUE(QTest::qWaitFor([&] { return picture.isNull(); }));
    EXPECT_EQ(splash->window(), nullptr);
    expectElapsed(shown, 0ms);
    EXPECT_TRUE(window.isVisible());
}

TEST_F(StartupSplashTest, GoesSoonWhenTheOtherWindowIsNeverPainted)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    EXPECT_EQ(splash->wait(), std::nullopt);

    QWidget window;
    window.setUpdatesEnabled(false);
    window.show();
    const std::chrono::milliseconds shown = clock().elapsed();
    ASSERT_TRUE(QTest::qWaitFor([&] { return splash->window() == nullptr; }));
    expectElapsed(shown, StartupSplash::kLongestOverlap);
}

TEST_F(StartupSplashTest, StaysWhileTheOtherDesignsOfTheStartOpen)
{
    // No event loop runs then: the first window cannot be painted, nor a click on the splash heard.
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    EXPECT_EQ(splash->wait(), std::nullopt);
    QWidget window;
    window.resize(200, 100);
    window.show();
    clock().advance(2 * StartupSplash::kLongestOverlap);
    EXPECT_NE(splash->window(), nullptr);
    const std::chrono::milliseconds opened = clock().elapsed();
    ASSERT_TRUE(QTest::qWaitFor([&] { return splash->window() == nullptr; }));
    expectElapsed(opened, 0ms);
}

TEST_F(StartupSplashTest, AQuestionTakesItsPlaceAndTheWaitEndsWithTheAnswer)
{
    // An internal error another thread reports (StartupGuard).
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    const std::chrono::milliseconds opened            = clock().elapsed();
    bool                            besideTheQuestion = true;
    after(200ms, [&] {
        QDialog question;
        after(1000ms, [&] {
            besideTheQuestion = splash->window() != nullptr;
            question.accept();
        });
        question.exec();
    });
    EXPECT_EQ(splash->wait(), std::nullopt);
    expectElapsed(opened, 1200ms);
    EXPECT_FALSE(besideTheQuestion);
}

TEST_F(StartupSplashTest, AQuitOfTheSystemEndsTheStartAndItsQuestions)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    const std::chrono::milliseconds opened = clock().elapsed();
    after(300ms, [] {
        QDialog question;
        question.exec();
    });
    after(600ms, &sendQuit);
    EXPECT_EQ(splash->wait(), std::optional<int>(0));
    expectElapsed(opened, 600ms);
}

TEST_F(StartupSplashTest, ClosingItEndsTheStart)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    const std::chrono::milliseconds opened = clock().elapsed();
    after(100ms, [&] { splash->window()->close(); });
    EXPECT_EQ(splash->wait(), std::optional<int>(0));
    expectElapsed(opened, 100ms);
}

TEST_F(StartupSplashTest, AQuitWhileTheServicesAreMadeEndsTheStart)
{
    // Quit in the internal error dialog.
    const std::unique_ptr<StartupSplash> splash = makeSplash();
    splash->open();
    splash->quit(1);
    splash->quit(0);
    const std::chrono::milliseconds asked = clock().elapsed();
    EXPECT_EQ(splash->wait(), std::optional<int>(1));
    EXPECT_EQ(clock().elapsed(), asked);
    ASSERT_TRUE(QTest::qWaitFor([&] { return splash->window() == nullptr; }));
}

TEST_F(StartupSplashTest, WithoutATimeThereIsNoneAndNoWait)
{
    const std::unique_ptr<StartupSplash> splash = makeSplash(std::nullopt);
    splash->open();
    EXPECT_EQ(splash->window(), nullptr);
    EXPECT_EQ(splash->wait(), std::nullopt);
    EXPECT_EQ(clock().elapsed(), 0ms);
    splash->quit(1);
    EXPECT_EQ(splash->wait(), std::optional<int>(1));
}

TEST_F(StartupSplashTest, PutsTheQuitHookBack)
{
    int                         asked  = 0;
    const Application::QuitHook before = application().setQuitHook([&] {
        ++asked;
        return false;
    });
    {
        const std::unique_ptr<StartupSplash> splash = makeSplash(std::nullopt);
    }
    QEvent quit(QEvent::Quit);
    QCoreApplication::sendEvent(QCoreApplication::instance(), &quit);
    EXPECT_EQ(asked, 1);
    static_cast<void>(application().setQuitHook(before));
}

}  // namespace

}  // namespace QtRocket::Gui
