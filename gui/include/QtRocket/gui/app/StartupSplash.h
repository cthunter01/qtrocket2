#pragma once

#include <chrono>
#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/SplashWindow.h"
#include "QtRocket/gui/app/StartupClock.h"

class QEvent;
class QEventLoop;

namespace QtRocket::Gui
{

/// The splash of the program's start (OpenRocket's, which its launcher shows while Java starts, and
/// Splash.java, which writes the version on it): gui/main.cpp shows the SplashWindow as soon as the
/// QApplication exists (open()), makes the services behind it (ApplicationContext), lets it stay
/// for its time (wait()) and then starts the application (ApplicationSession).
///
/// The splash goes when another window of the program is on the screen (painted), be it the first
/// design's window or a message of the start, and not before. Without a window, a program can lose
/// the focus to another one: Windows gives it to the next window on the desktop, and lets only the
/// program that has it, or that the user used last, bring a window to the front
/// (SetForegroundWindow()); Wayland's desktops ask the same (xdg_activation_v1). So Java does it
/// too, whose splash closes with the first window it shows. A window that is never painted, as the
/// desktop does not show it, takes the splash away after an event loop has run for kLongestOverlap,
/// so that the splash hides no message.
///
/// No events are handled while the services are made. What the user does meanwhile, and what the
/// system asks (a design to open: Application keeps it for the session), counts in wait().
///
/// While this object lives, a QEvent::Quit (the macOS Dock and Cmd+Q, the end of an X11 session)
/// is a quit(0) wherever no hook of the session's replaces it: the start ends without a window. At
/// the end of a Windows session no QEvent::Quit comes: Windows ends the program itself. Closing the
/// splash or pressing Ctrl+Q on it is a quit(0) too, until wait() is over. After that, while the
/// splash still stands beside the first windows, it sends the application a QEvent::Quit, which
/// the session answers as File > Quit.
///
/// Never a QSplashScreen: its show() waits a second for an event that comes after it (Qt 6.12.1,
/// waitForWidgetMapped() in its own show event).
///
/// Deviation: OpenRocket's splash goes as soon as the first window is there. Here it stays for
/// kLeastTime, unless the user ends it.
class StartupSplash final : public QObject
{
    Q_OBJECT

public:
    /// How long the splash is shown at least, from when it is visible.
    static constexpr std::chrono::milliseconds kLeastTime{3000};
    /// How long open() waits at most for the splash to be painted.
    static constexpr std::chrono::milliseconds kLongestPaintWait{200};
    /// How long the splash stays at most beside another window that is not painted, while an event
    /// loop runs.
    static constexpr std::chrono::milliseconds kLongestOverlap{500};

    /// How long a start of the program shows the splash: kLeastTime; nullopt, no splash, on Qt's
    /// platforms without a screen, "offscreen" and "minimal", and in a start that quits as soon as
    /// it has started (@p quitAfterStart, the test hook QTROCKET_TEST_QUIT_AFTER_START). The test
    /// hook QTROCKET_TEST_SPLASH (@p asked, empty when it is not set) asks for one all the same: a
    /// number of milliseconds, or anything else for kLeastTime.
    [[nodiscard]] static std::optional<std::chrono::milliseconds> timeOf(const QString& platform,
                                                                         bool quitAfterStart,
                                                                         const QString& asked);

    /// A splash that is shown for @p time, or, without one, none: open() then does nothing and
    /// wait() does not wait. @p application and @p clock must outlive it, and so must it the
    /// session.
    StartupSplash(Application& application, std::optional<std::chrono::milliseconds> time,
                  StartupClock& clock);
    /// Takes the splash away and puts the application's quit hook back.
    ~StartupSplash() override;
    StartupSplash(const StartupSplash&)            = delete;
    StartupSplash& operator=(const StartupSplash&) = delete;
    StartupSplash(StartupSplash&&)                 = delete;
    StartupSplash& operator=(StartupSplash&&)      = delete;

    /// Shows the splash and returns once it is painted, or after kLongestPaintWait: a platform that
    /// takes longer paints it in wait().
    void open();

    /// Runs the event loop until the splash has been visible for its time, and at least until all
    /// is handled that came while the services were made; without a first painting the time counts
    /// from open(). Returns earlier when the user clicks on the splash or presses a key, when
    /// another window takes its place (an internal error of another thread) and at a quit(). The
    /// splash is still there afterwards, for the first window to take its place.
    ///
    /// Gives the exit code of a quit(), before or during the wait: the program is to end without
    /// opening a window. nullopt: the start goes on.
    [[nodiscard]] std::optional<int> wait();

    /// The program is to end with @p exitCode (the first one given counts), before the first
    /// window: takes the splash away and ends wait(). Does nothing to a session that runs already.
    void quit(int exitCode);

    /// The splash while it is there, else null.
    [[nodiscard]] SplashWindow* window() const noexcept { return m_window.get(); }

    /// Watches for the first other window (the application's event filter, while the splash is
    /// there).
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /// Runs the event loop until endLoop().
    void runLoop();
    void endLoop();
    /// Until when the splash stays.
    [[nodiscard]] StartupClock::TimePoint end() const;
    /// The user closed the splash or pressed the shortcut of File > Quit on it.
    void quitAsked();
    /// The splash was painted for the first time.
    void noteVisible();
    /// @p window was opened: the splash goes once it is painted.
    void followWindow(QWidget& window);
    /// takeAway() in the next turn of the event loop.
    void takeAwaySoon();
    /// Destroys the splash's window.
    void takeAway();

    Application*                             m_application;
    std::optional<std::chrono::milliseconds> m_time;
    StartupClock*                            m_clock;
    Application::QuitHook                    m_previousQuitHook;
    std::unique_ptr<SplashWindow>            m_window;
    /// When the splash was painted first, before that when it was opened.
    StartupClock::TimePoint m_visibleSince;
    /// The latest window opened beside the splash.
    QPointer<QWidget> m_successor;
    /// The event loop that runs, or null.
    QEventLoop* m_loop{nullptr};
    /// Whether the user clicked on the splash or pressed a key.
    bool               m_dismissed{false};
    std::optional<int> m_exitCode;
    /// Whether wait() is over and the start goes on: a quit is the session's from now on.
    bool m_startGoesOn{false};
};

}  // namespace QtRocket::Gui
