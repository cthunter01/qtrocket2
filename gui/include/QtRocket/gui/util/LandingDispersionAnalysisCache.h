#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

namespace QtRocket
{
class MonteCarloResult;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The landing-dispersion (Monte Carlo) results of a design's window, kept so that the analysis
/// need not run again (OpenRocket's swing gui/simulation/LandingDispersionAnalysisCache.java): the
/// last completed analysis of each simulation, valid only while everything the simulation flies
/// with is as it was when the analysis was put, and shown only for the settings it was run with.
/// The setup dialog (dialogs/simulation/LandingDispersionDialog) puts every result it gets and
/// offers "Plot cached analysis" while get() finds one for its settings. The printed Monte Carlo
/// report reads the results of the simulations' saved settings (get(simulation,
/// simulation.getLandingDispersionSettings()): the "Result status" of its choice of simulations,
/// dialogs/print/MonteCarloReportTableModel, and what is printed, main/PrintDesignInfo), and the
/// dialog that runs the missing ones, dialogs/print/MonteCarloReportRunDialog, puts what it gets.
///
/// A result belongs to a simulation by identity: the simulation object put (held weakly, so that
/// the cache keeps no simulation alive; one that has gone takes its result with it, removed at
/// the next get() or put()). A copy of the simulation (an undo, a paste, Duplicate) is another
/// simulation, which finds nothing. With the result the cache keeps what the simulation flew with
/// at put() (Java's SimulationInputState):
/// - the rocket's modification id (Rocket::getModId(): any change of the rocket, its name
///   included, draws a new one);
/// - the flight configuration's id and that configuration's modification id;
/// - a copy of the options (SimulationOptions' copy constructor, Java's clone()), compared with
///   SimulationOptions::operator== and, as Java adds them, the CSV rows of the two lookup tables
///   (the launch-into-wind flag, the ISA flag, the geodetic computation and the lookup paths,
///   which Java's cache adds too, are part of QtRocket's operator==: OpenRocket bug 29);
/// - the extensions' ids and configurations (SimulationExtensionSnapshot, Java's ExtensionState
///   list: the same number of extensions, pairwise the same id and configuration).
/// get() finds a result only while all of these match the simulation as it is now; one that no
/// longer matches is dropped for good (a change undone later does not bring it back).
///
/// The settings (get() with settings): a valid result is shown only for settings that match those
/// it was run with (settingsMatch(): the run count, the seed, and for every parameter the
/// distribution and the spread within 4 ulps). A mismatch hides the result without dropping it.
///
/// One per window (MainWindow::landingDispersionCache(), decision O-M7-7), where OpenRocket keeps
/// one list for the whole process: a design has one window, so a simulation finds the same results
/// either way. On the GUI thread only (Java's methods are synchronized); the results are shared,
/// never copied (an analysis of 100000 runs is large).
///
/// Deviation from OpenRocket: the settings have no thread count (MonteCarloSettings), so
/// settingsMatch() has none to ignore. A null extension in the list is recorded as null and
/// matches only a null one (SimulationExtensionSnapshot; Java's cache would throw a
/// NullPointerException).
class LandingDispersionAnalysisCache final
{
public:
    LandingDispersionAnalysisCache();
    ~LandingDispersionAnalysisCache();
    LandingDispersionAnalysisCache(const LandingDispersionAnalysisCache&)            = delete;
    LandingDispersionAnalysisCache& operator=(const LandingDispersionAnalysisCache&) = delete;
    LandingDispersionAnalysisCache(LandingDispersionAnalysisCache&&)                 = delete;
    LandingDispersionAnalysisCache& operator=(LandingDispersionAnalysisCache&&)      = delete;

    /// The result put for @p simulation (this very object), when everything it flies with is
    /// still as it was then (see the class comment); null otherwise. A result that no longer
    /// matches is dropped, and so is that of every simulation that has gone (Java's
    /// get(simulation)).
    [[nodiscard]] std::shared_ptr<const MonteCarloResult> get(const Simulation& simulation);

    /// get(@p simulation) when its result was run with settings that match @p settings
    /// (settingsMatch()); null otherwise. A result whose settings do not match is hidden, not
    /// dropped (Java's get(simulation, settings)).
    [[nodiscard]] std::shared_ptr<const MonteCarloResult> get(const Simulation&         simulation,
                                                              const MonteCarloSettings& settings);

    /// get(@p simulation, *@p settings), or null for no settings (Java's get(simulation, null):
    /// a simulation without landing-dispersion settings, as the choice of the printed Monte Carlo
    /// report's simulations lists them too).
    [[nodiscard]] std::shared_ptr<const MonteCarloResult> get(
        const Simulation& simulation, const std::optional<MonteCarloSettings>& settings);

    /// Keeps @p result as the result of @p simulation, in place of the one it had, with what the
    /// simulation flies with now (see the class comment; Java's put()). The simulations that have
    /// gone are dropped.
    /// @throws BugError when @p simulation or @p result is null
    void put(const std::shared_ptr<const Simulation>& simulation,
             std::shared_ptr<const MonteCarloResult>  result);

    /// Forgets every result (Java's clear(), for its tests).
    void clear() noexcept;

    /// How many results the cache holds, those of simulations that have gone or no longer match
    /// included until a get() or a put() drops them.
    [[nodiscard]] std::size_t size() const noexcept { return m_entries.size(); }

    /// Java's settingsMatch(): whether @p first and @p second define the same analysis: the same
    /// run count and seed, and for every parameter (MonteCarloSettings::getUncertainty(), a fixed
    /// one NORMAL with the spread 0) the same distribution and spreads that are equal or within
    /// 4 ulps of the larger of the two (Java's Math.ulp()). Unlike MonteCarloSettings::operator==,
    /// which compares the spreads exactly.
    [[nodiscard]] static bool settingsMatch(const MonteCarloSettings& first,
                                            const MonteCarloSettings& second);

    /// settingsMatch() of two settings that may be missing: false when either is (Java's null).
    [[nodiscard]] static bool settingsMatch(const std::optional<MonteCarloSettings>& first,
                                            const std::optional<MonteCarloSettings>& second);

private:
    struct Entry;

    std::vector<std::unique_ptr<Entry>> m_entries;
};

}  // namespace QtRocket::Gui
