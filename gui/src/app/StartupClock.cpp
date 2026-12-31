#include "QtRocket/gui/app/StartupClock.h"

#include <chrono>
#include <functional>
#include <utility>

#include <QObject>
#include <QTimer>
#include <Qt>

namespace QtRocket::Gui
{

StartupClock::TimePoint StartupClock::now() const
{
    return std::chrono::steady_clock::now();
}

void StartupClock::callAfter(std::chrono::milliseconds time, const QObject& context,
                             std::function<void()> callable)
{
    // A coarse timer may come up to a twentieth of its time too early.
    QTimer::singleShot(time, Qt::PreciseTimer, &context, std::move(callable));
}

}  // namespace QtRocket::Gui
