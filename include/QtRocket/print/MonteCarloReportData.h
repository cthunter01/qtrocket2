#pragma once

#include <memory>
#include <string>
#include <vector>

#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"

namespace QtRocket
{

class Preferences;
class Simulation;

/// What the Monte Carlo report of Print design info is made from (OpenRocket's swing
/// gui/print/MonteCarloReportData.java, "Prepared inputs for a Monte Carlo PDF report"): the
/// analyses that have a result to print, in the order they are printed, and the names of the
/// selected simulations that have none (the print dialog's "omitted" simulations: no valid cached
/// result).
///
/// Deviation: Java's Entry holds the Simulation, of which the report reads two names. Here an
/// entry holds the names, taken when it is made (entryOf()), and shares the result, which is
/// immutable: the report's model reads values alone and keeps nothing of the design.
struct MonteCarloReportData
{
    /// One analysis of the report.
    struct Entry
    {
        /// The simulation's name (Simulation.getName()): the entry's heading.
        std::string simulationName;
        /// The name of the simulation's flight configuration
        /// (Simulation.getActiveConfiguration().getName()).
        std::string configurationName;
        /// The analysis' result. An entry without one is refused by the report's model.
        std::shared_ptr<const MonteCarloResult> result;
    };

    /// The analyses, in the order of the report.
    std::vector<Entry> entries;
    /// The names of the simulations left out.
    std::vector<std::string> omittedSimulations;

    /// The entry of @p simulation with @p result: the names Java's report reads of the
    /// simulation, its own and its active configuration's (which takes @p preferences, as
    /// FlightConfiguration::getName() does).
    [[nodiscard]] static Entry entryOf(const Simulation& simulation, const Preferences& preferences,
                                       std::shared_ptr<const MonteCarloResult> result);
};

}  // namespace QtRocket
