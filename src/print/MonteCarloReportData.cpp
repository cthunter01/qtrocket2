#include "QtRocket/print/MonteCarloReportData.h"

#include <memory>
#include <utility>

#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"

namespace QtRocket
{

MonteCarloReportData::Entry MonteCarloReportData::entryOf(
    const Simulation& simulation, const Preferences& preferences,
    std::shared_ptr<const MonteCarloResult> result)
{
    return {.simulationName    = simulation.getName(),
            .configurationName = simulation.getActiveConfiguration().getName(preferences),
            .result            = std::move(result)};
}

}  // namespace QtRocket
