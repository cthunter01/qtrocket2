#pragma once

#include <chrono>
#include <functional>
#include <vector>

#include <QObject>
#include <QPointer>

#include "QtRocket/gui/app/StartupClock.h"

namespace QtRocket::Gui::Test
{

/// A StartupClock that goes on only when the test says: by advance(), or by itself while an event
/// loop runs (run()), kStep for each turn of it. What is to be called after no time comes with the
/// next turn, as the computer's clock has it.
class ManualStartupClock final : public StartupClock
{
public:
    /// How far the clock goes in one turn of an event loop.
    static constexpr std::chrono::milliseconds kStep{10};

    [[nodiscard]] TimePoint now() const override { return m_now; }
    void                    callAfter(std::chrono::milliseconds time, const QObject& context,
                                      std::function<void()> callable) override;

    /// The time since the clock was made.
    [[nodiscard]] std::chrono::milliseconds elapsed() const;
    /// Goes on by @p time, and makes the calls that are due, each at its time.
    void advance(std::chrono::milliseconds time);
    /// Goes on by itself from now on.
    void run();

private:
    struct Call
    {
        TimePoint               time;
        QPointer<const QObject> context;
        std::function<void()>   callable;
    };

    TimePoint         m_now;
    std::vector<Call> m_calls;
    QObject           m_context;
};

}  // namespace QtRocket::Gui::Test
