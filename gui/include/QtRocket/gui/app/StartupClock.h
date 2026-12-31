#pragma once

#include <chrono>
#include <functional>

class QObject;

namespace QtRocket::Gui
{

/// The time as the start of the program sees it (StartupSplash, StartupWorkTimer): the computer's
/// here; a test gives a clock of its own (tests/gui/app/ManualStartupClock.h), so that none waits
/// for the splash's seconds.
class StartupClock
{
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    StartupClock()                               = default;
    virtual ~StartupClock()                      = default;
    StartupClock(const StartupClock&)            = delete;
    StartupClock& operator=(const StartupClock&) = delete;
    StartupClock(StartupClock&&)                 = delete;
    StartupClock& operator=(StartupClock&&)      = delete;

    [[nodiscard]] virtual TimePoint now() const;

    /// Calls @p callable from the event loop once @p time has passed, never earlier; not at all
    /// when @p context is gone by then.
    virtual void callAfter(std::chrono::milliseconds time, const QObject& context,
                           std::function<void()> callable);
};

}  // namespace QtRocket::Gui
