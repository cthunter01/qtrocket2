#include "QtRocket/gui/app/StartupSplash.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <utility>

#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QEventLoop>
#include <QMetaObject>
#include <QObject>
#include <QScopeGuard>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/SplashWindow.h"
#include "QtRocket/gui/app/StartupClock.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

std::optional<std::chrono::milliseconds> StartupSplash::timeOf(const QString& platform,
                                                               bool           quitAfterStart,
                                                               const QString& asked)
{
    if (!asked.isEmpty())
    {
        bool      isNumber     = false;
        const int milliseconds = asked.toInt(&isNumber);
        return isNumber ? std::chrono::milliseconds(milliseconds) : kLeastTime;
    }
    if (quitAfterStart || platform == QStringLiteral("offscreen") ||
        platform == QStringLiteral("minimal"))
    {
        return std::nullopt;
    }
    return kLeastTime;
}

StartupSplash::StartupSplash(Application&                             application,
                             std::optional<std::chrono::milliseconds> time, StartupClock& clock)
  : m_application(&application),
    m_time(time),
    m_clock(&clock),
    m_previousQuitHook(application.setQuitHook([this] {
        quit(0);
        // As Qt without a hook: an open message of the start closes, and what waits for it goes on.
        QApplication::closeAllWindows();
        return true;
    }))
{
}

StartupSplash::~StartupSplash()
{
    static_cast<void>(m_application->setQuitHook(std::move(m_previousQuitHook)));
}

void StartupSplash::open()
{
    if (!m_time.has_value() || m_exitCode.has_value())
    {
        return;
    }
    QTROCKET_ASSERT(m_window == nullptr);
    m_window = std::make_unique<SplashWindow>();
    connect(m_window.get(), &SplashWindow::painted, this, &StartupSplash::noteVisible);
    connect(m_window.get(), &SplashWindow::dismissed, this, [this] {
        m_dismissed = true;
        endLoop();
    });
    connect(m_window.get(), &SplashWindow::quitRequested, this, &StartupSplash::quitAsked);
    m_application->installEventFilter(this);
    m_visibleSince = m_clock->now();
    m_window->show();
    m_clock->callAfter(kLongestPaintWait, *this, [this] { endLoop(); });
    runLoop();
}

std::optional<int> StartupSplash::wait()
{
    if (m_window != nullptr && !m_exitCode.has_value())
    {
        // Every message the system has kept, before a loop that may be due to end at once: Windows'
        // loop would then end without having fetched one (Qt 6.12.1,
        // QEventDispatcherWin32::processEvents()). What Qt makes of them may wait for the loop's
        // next turn, the one below.
        QCoreApplication::processEvents();
    }
    while (m_window != nullptr && !m_exitCode.has_value())
    {
        const auto left = std::chrono::ceil<std::chrono::milliseconds>(end() - m_clock->now());
        m_clock->callAfter(m_dismissed ? std::chrono::milliseconds(0)
                                       : std::max(left, std::chrono::milliseconds(0)),
                           *this, [this] { endLoop(); });
        runLoop();
        if (m_dismissed || m_clock->now() >= end())
        {
            break;
        }
    }
    m_startGoesOn = !m_exitCode.has_value();
    return m_exitCode;
}

void StartupSplash::quit(int exitCode)
{
    if (!m_exitCode.has_value())
    {
        m_exitCode = exitCode;
    }
    // Not at once: the window may be the one that asked.
    takeAwaySoon();
    endLoop();
}

bool StartupSplash::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Show)
    {
        auto* const widget = qobject_cast<QWidget*>(watched);
        if (widget != nullptr && widget->isWindow() && widget != m_window.get())
        {
            followWindow(*widget);
        }
    }
    else if (event->type() == QEvent::Paint && watched == m_successor.data())
    {
        takeAwaySoon();
    }
    return QObject::eventFilter(watched, event);
}

void StartupSplash::runLoop()
{
    QEventLoop loop;
    m_loop           = &loop;
    const auto reset = qScopeGuard([this] { m_loop = nullptr; });
    loop.exec();
}

void StartupSplash::endLoop()
{
    if (m_loop != nullptr)
    {
        m_loop->quit();
    }
}

StartupClock::TimePoint StartupSplash::end() const
{
    return m_visibleSince + m_time.value_or(std::chrono::milliseconds(0));
}

void StartupSplash::quitAsked()
{
    if (!m_startGoesOn)
    {
        quit(0);
        return;
    }
    // As the system's Quit, which the session answers as File > Quit. Posted: the session closes
    // the windows and may ask about a design, and this window still handles the event that asked.
    QCoreApplication::postEvent(m_application, makeQtOwned<QEvent>(QEvent::Quit));
}

void StartupSplash::noteVisible()
{
    m_visibleSince = m_clock->now();
    // The event loop's next turn sends the picture to an X or Wayland server; then open() returns.
    // In wait() the loop runs again, with the time counted from now.
    m_clock->callAfter(std::chrono::milliseconds(0), *this, [this] { endLoop(); });
}

void StartupSplash::followWindow(QWidget& window)
{
    m_successor = &window;
    // The time counts from the next turn of an event loop: until then (other designs may still
    // open) nothing can be painted, and what the user asked of the splash is not heard yet.
    m_clock->callAfter(std::chrono::milliseconds(0), *this, [this] {
        m_clock->callAfter(kLongestOverlap, *this, [this] { takeAwaySoon(); });
    });
}

void StartupSplash::takeAwaySoon()
{
    QMetaObject::invokeMethod(this, &StartupSplash::takeAway, Qt::QueuedConnection);
}

void StartupSplash::takeAway()
{
    m_application->removeEventFilter(this);
    m_window.reset();
    endLoop();
}

}  // namespace QtRocket::Gui
