#include "app/ManualStartupClock.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <utility>

#include <QObject>
#include <QTimer>

#include "QtRocket/gui/app/StartupClock.h"

namespace QtRocket::Gui::Test
{

void ManualStartupClock::callAfter(std::chrono::milliseconds time, const QObject& context,
                                   std::function<void()> callable)
{
    if (time <= std::chrono::milliseconds(0))
    {
        StartupClock::callAfter(time, context, std::move(callable));
        return;
    }
    m_calls.push_back({.time = m_now + time, .context = &context, .callable = std::move(callable)});
}

std::chrono::milliseconds ManualStartupClock::elapsed() const
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(m_now - TimePoint());
}

void ManualStartupClock::advance(std::chrono::milliseconds time)
{
    const TimePoint end = m_now + time;
    for (;;)
    {
        const auto next = std::ranges::min_element(m_calls, {}, &Call::time);
        if (next == m_calls.end() || next->time > end)
        {
            break;
        }
        const Call call = std::move(*next);
        m_calls.erase(next);
        // A call may run an event loop, in which the clock goes on.
        m_now = std::max(m_now, call.time);
        if (!call.context.isNull())
        {
            call.callable();
        }
    }
    m_now = std::max(m_now, end);
}

void ManualStartupClock::run()
{
    // The next turn first: a call may run an event loop of its own.
    QTimer::singleShot(std::chrono::milliseconds(0), &m_context, [this] {
        run();
        advance(kStep);
    });
}

}  // namespace QtRocket::Gui::Test
