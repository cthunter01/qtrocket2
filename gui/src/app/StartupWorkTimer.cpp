#include "QtRocket/gui/app/StartupWorkTimer.h"

#include <chrono>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QWidget>

#include "QtRocket/gui/app/StartupClock.h"

namespace QtRocket::Gui
{

StartupWorkTimer::StartupWorkTimer(const StartupClock& clock)
  : m_clock(&clock), m_beginning(clock.now())
{
    QCoreApplication::instance()->installEventFilter(this);
}

std::chrono::milliseconds StartupWorkTimer::elapsed() const
{
    // While a question is open, the work stands still.
    const StartupClock::TimePoint until = m_questions.empty() ? m_clock->now() : m_asking;
    return std::chrono::duration_cast<std::chrono::milliseconds>(until - m_beginning - m_asked);
}

bool StartupWorkTimer::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Show)
    {
        const auto* const widget = qobject_cast<const QWidget*>(watched);
        if (widget != nullptr && widget->isWindow() && widget->isModal())
        {
            if (m_questions.empty())
            {
                m_asking = m_clock->now();
            }
            m_questions.push_back(watched);
        }
    }
    else if (event->type() == QEvent::Hide && std::erase(m_questions, watched) > 0 &&
             m_questions.empty())
    {
        m_asked += m_clock->now() - m_asking;
    }
    return QObject::eventFilter(watched, event);
}

}  // namespace QtRocket::Gui
