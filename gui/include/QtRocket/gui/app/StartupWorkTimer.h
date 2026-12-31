#pragma once

#include <chrono>
#include <vector>

#include <QObject>

#include "QtRocket/gui/app/StartupClock.h"

class QEvent;

namespace QtRocket::Gui
{

/// How long a part of the program's start works, without the time it waits for the user: the
/// clock's time since the timer was made, less the time in which a modal window was open (the
/// questions and messages of the start, an internal error). gui/main.cpp measures the parts of
/// util/StartupTimes with one each.
class StartupWorkTimer final : public QObject
{
    Q_OBJECT

public:
    /// Starts to measure by @p clock, which must outlive the timer. Needs the QApplication, whose
    /// modal windows it watches for as long as it lives.
    explicit StartupWorkTimer(const StartupClock& clock);

    /// The time worked until now.
    [[nodiscard]] std::chrono::milliseconds elapsed() const;

    /// Watches the modal windows open and close.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    const StartupClock*     m_clock;
    StartupClock::TimePoint m_beginning;
    /// The modal windows open now; one may ask over another.
    std::vector<const QObject*> m_questions;
    /// Since when m_questions has not been empty.
    StartupClock::TimePoint m_asking;
    /// How long it was not empty before that.
    StartupClock::TimePoint::duration m_asked{};
};

}  // namespace QtRocket::Gui
