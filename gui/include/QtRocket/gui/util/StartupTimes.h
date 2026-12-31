#pragma once

#include <chrono>
#include <optional>

#include <QString>

namespace QtRocket::Gui
{

/// How long the start of the program took, part by part, for the bug report (util/
/// SystemInformation): QtRocket's own, so that a slow start can be told from a report.
///
/// Whoever starts the program measures (gui/main.cpp, app/ApplicationSession) and gives the times
/// to ApplicationContext::setStartupTimes(). Each is the program's own work alone, one after the
/// other: the time the splash window stays open longer than that work is in none of them. nullopt
/// for a part that was not measured or has not ended.
struct StartupTimes
{
    /// Making the QApplication, from the beginning of main().
    std::optional<std::chrono::milliseconds> application = std::nullopt;
    /// Making the services (app/ApplicationContext): the preferences, the materials, the motors and
    /// the component presets.
    std::optional<std::chrono::milliseconds> data = std::nullopt;
    /// Making and showing the first window, with the design it opens.
    std::optional<std::chrono::milliseconds> firstWindow = std::nullopt;

    /// "application 90 ms, data 150 ms, first window 90 ms", without the parts that are nullopt;
    /// empty without any. English, never translated: the developers read it.
    [[nodiscard]] QString text() const;

    friend bool operator==(const StartupTimes&, const StartupTimes&) = default;
};

}  // namespace QtRocket::Gui
