#pragma once

// What the tests of the landing-dispersion (Monte Carlo) analysis share: a trajectory flown on
// the test's thread as an analysis flies it (a duplicate of the simulation, the sampled options,
// a fresh variation listener), and the stable flights of the examples they fly (the
// chaotic-flight rule: at 0.01 s, without turbulence). Test-only.

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"
#include "QtRocket/simulation/montecarlo/MonteCarloVariationListener.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Test
{

/// A loaded example: the document, which owns its simulations, and the simulation a test flies.
struct StableExampleSimulation
{
    std::unique_ptr<OpenRocketDocument> document;
    std::shared_ptr<Simulation>         simulation;
};

/// Gives @p simulation the stable options: a time step of 0.01 s, the average wind's standard
/// deviation 0 (no turbulence; its speed and direction as they are) and the random seed fixed
/// at 0.
inline void setStableOptions(Simulation& simulation)
{
    SimulationOptions& options = simulation.getOptions();
    options.setTimeStep(0.01);
    options.getAverageWindModel().setStandardDeviation(0);
    options.setRandomSeedFixed(true);
    options.setRandomSeed(0);
}

/// Loads the example @p file (a name of data/examples, "A simple model rocket.ork") in the
/// shared environment of the examples and gives its simulation @p index the stable options
/// (setStableOptions()). ADD_FAILURE() and no simulation when the example does not load or has
/// no such simulation.
[[nodiscard]] inline StableExampleSimulation loadStableExampleSimulation(std::string_view file,
                                                                         std::size_t      index)
{
    StableExampleSimulation loadedExample;
    const GoldenExample*    example = findGoldenExample(file);
    if (example == nullptr)
    {
        ADD_FAILURE() << "the example " << file << " is not there";
        return loadedExample;
    }
    Result<LoadedDocument> loaded = loadGoldenExample(*example);
    if (!loaded.has_value() || loaded->document->getSimulationCount() <= index)
    {
        ADD_FAILURE() << "the example " << file << " did not load with simulation " << index;
        return loadedExample;
    }
    loadedExample.document   = std::move(loaded->document);
    loadedExample.simulation = loadedExample.document->getSimulation(index);
    setStableOptions(*loadedExample.simulation);
    return loadedExample;
}

/// One trajectory of an analysis flown on the test's thread: the duplicate it flew and how its
/// simulate() ended.
struct FlownTrajectory
{
    MonteCarloSample            sample;
    std::unique_ptr<Simulation> duplicate;
    Result<void>                outcome;

    /// The flight data of the trajectory; null when there is none.
    [[nodiscard]] const FlightData* data() const
    {
        return duplicate == nullptr ? nullptr : duplicate->getSimulatedData().get();
    }

    /// The trajectory's result (MonteCarloTrajectory::extractRunResult()), the error's message
    /// as its failure when simulate() failed.
    [[nodiscard]] MonteCarloRunResult result() const
    {
        std::optional<std::string> failure;
        if (!outcome.has_value())
        {
            failure = outcome.error().message;
        }
        return MonteCarloTrajectory::extractRunResult(sample, data(), std::move(failure));
    }
};

/// Flies @p sample as an analysis flies a trajectory, on the test's thread: a duplicate of
/// @p source (duplicateForIndependentSimulation()) whose options get
/// MonteCarloTrajectory::applySampledOptions(), simulated with a fresh
/// MonteCarloVariationListener, then @p extraListeners, and the InterruptListener of a stop that
/// is never requested (as a SimulationRun runs its duplicate). Without @p applyOptions the
/// options stay as they are (for a test of the listener alone).
[[nodiscard]] inline FlownTrajectory flyTrajectory(
    const Simulation& source, const MonteCarloSample& sample,
    std::span<const std::shared_ptr<SimulationListener>> extraListeners = {},
    bool                                                 applyOptions   = true)
{
    FlownTrajectory trajectory{
        .sample = sample, .duplicate = source.duplicateForIndependentSimulation(), .outcome = {}};
    if (applyOptions)
    {
        MonteCarloTrajectory::applySampledOptions(trajectory.duplicate->getOptions(), sample);
    }
    std::vector<std::shared_ptr<SimulationListener>> listeners{
        std::make_shared<MonteCarloVariationListener>(sample)};
    listeners.insert(listeners.end(), extraListeners.begin(), extraListeners.end());
    const std::stop_source neverStopped;
    trajectory.outcome = trajectory.duplicate->simulate(neverStopped.get_token(), listeners);
    return trajectory;
}

}  // namespace QtRocket::Test
