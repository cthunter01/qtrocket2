#pragma once

// The first simulation of the example "A simple model rocket" flown with simulation extensions
// at the stable step, as the M7 scouting flew it with OpenRocket (the extensions scout's probe
// ExtensionsProbe, its section "A simple model rocket #1 with each extension") and on QtRocket's
// engine (its C++ prototype stop_probe.cpp, which gave the same flights): the random seed fixed
// at 0, no turbulence (the average wind's standard deviation 0, its speed as the file has it), and
// a time step of 0.01 s. At that step the flight can be compared with OpenRocket's (the chaotic-
// flight rule: never at 0.05 s or with turbulence). Test-only.

#include <format>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"
#include "simulation/FlightDifferences.h"

namespace QtRocket::Test
{

/// A flight of the example: the document (which owns the simulation), its first simulation, and
/// how simulate() ended.
struct StableExtensionFlight
{
    std::unique_ptr<OpenRocketDocument> document;
    std::shared_ptr<Simulation>         simulation;
    /// Whether simulate() succeeded, and its error's message when it did not.
    bool        flew{false};
    std::string error;

    /// The flight data of the run; null when there is none.
    [[nodiscard]] const FlightData* data() const
    {
        return simulation == nullptr ? nullptr : simulation->getSimulatedData().get();
    }

    /// The first branch of the flight data; null when there is none.
    [[nodiscard]] const FlightDataBranch* sustainer() const
    {
        const FlightData* flight = data();
        return flight == nullptr || flight->getBranchCount() == 0 ? nullptr : &flight->getBranch(0);
    }
};

/// Loads "A simple model rocket" (the shared environment of the examples, whose extensions write
/// nothing) and gives its first simulation the stable options and the extensions @p extensions,
/// in their order, without flying it (flew is false). ADD_FAILURE() when the example does not
/// load (no document then).
[[nodiscard]] inline StableExtensionFlight prepareStableSimpleRocket(
    const std::vector<std::shared_ptr<SimulationExtension>>& extensions)
{
    StableExtensionFlight flight;
    const GoldenExample*  example = findGoldenExample("A simple model rocket.ork");
    if (example == nullptr)
    {
        ADD_FAILURE() << "the example \"A simple model rocket\" is not there";
        return flight;
    }
    Result<LoadedDocument> loaded = loadGoldenExample(*example);
    if (!loaded.has_value() || loaded->document->getSimulationCount() == 0)
    {
        ADD_FAILURE() << "the example \"A simple model rocket\" did not load";
        return flight;
    }
    flight.document            = std::move(loaded->document);
    flight.simulation          = flight.document->getSimulation(0);
    SimulationOptions& options = flight.simulation->getOptions();
    options.setRandomSeedFixed(true);
    options.setRandomSeed(0);
    options.getAverageWindModel().setStandardDeviation(0);
    options.setTimeStep(0.01);
    for (const std::shared_ptr<SimulationExtension>& extension : extensions)
    {
        flight.simulation->getSimulationExtensions().push_back(extension);
    }
    return flight;
}

/// Flies the simulation of @p flight (again) and records how simulate() ended in it.
inline void flyStableFlight(StableExtensionFlight& flight)
{
    if (flight.simulation == nullptr)
    {
        return;
    }
    const Result<void> result = flight.simulation->simulate();
    flight.flew               = result.has_value();
    flight.error              = result.has_value() ? std::string() : result.error().message;
}

/// prepareStableSimpleRocket() and flyStableFlight(): "A simple model rocket" #1 flown at the
/// stable step with the extensions @p extensions.
[[nodiscard]] inline StableExtensionFlight flyStableSimpleRocket(
    const std::vector<std::shared_ptr<SimulationExtension>>& extensions)
{
    StableExtensionFlight flight = prepareStableSimpleRocket(extensions);
    flyStableFlight(flight);
    return flight;
}

/// What differs between the flights @p expected and @p actual to the last bit, the wall clock
/// aside (flightDifferences()); "" when they are the same flight, and a text that says so when
/// one has no flight data.
[[nodiscard]] inline std::string stableFlightDifferences(const StableExtensionFlight& expected,
                                                         const StableExtensionFlight& actual)
{
    const FlightData* const expectedData = expected.data();
    const FlightData* const actualData   = actual.data();
    if (expectedData == nullptr || actualData == nullptr)
    {
        return "no flight data";
    }
    return flightDifferences(*expectedData, *actualData);
}

/// "rows=<the rows of the first branch> warnings=<the warnings of the flight>" of @p flight, or
/// "no flight data".
[[nodiscard]] inline std::string rowsAndWarningsOf(const StableExtensionFlight& flight)
{
    const FlightData* const       data   = flight.data();
    const FlightDataBranch* const branch = flight.sustainer();
    if (data == nullptr || branch == nullptr)
    {
        return "no flight data";
    }
    return std::format("rows={} warnings={}", branch->getLength(), data->getWarningSet().size());
}

}  // namespace QtRocket::Test
