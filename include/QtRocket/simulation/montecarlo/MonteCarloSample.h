#pragma once

#include <array>
#include <cstdint>
#include <map>

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket
{

/// One reproducible set of sampled deviations from a nominal simulation (OpenRocket's
/// simulation/montecarlo/MonteCarloSample): the number of the run (1 to the run count; the
/// nominal run is 0), the seed of the run's simulation (SimulationOptions::setRandomSeed()) and
/// per parameter the sampled variation, in the parameter's SI units (a fraction for a relative
/// parameter), 0 for a parameter that does not vary.
///
/// An immutable value of fixed size (13 doubles), safe to read from any thread: an analysis draws
/// all its samples on one thread (MonteCarloSampler) and hands them to the trajectories' jobs.
///
/// Deviation: Java keeps the variations in an EnumMap, every parameter in a drawn sample (0 for
/// one that does not vary) and none in the nominal one; here they are an array of all thirteen,
/// zeros for the nominal sample. getVariation() is the same for both.
class MonteCarloSample
{
public:
    /// The variations by ordinal() of their parameters.
    using Variations = std::array<double, kMonteCarloParameterCount>;

    /// A sample of run @p runNumber whose simulation seed is @p simulationSeed, with the
    /// variations @p variations (0 for a parameter not in it): Java's constructor (package-private
    /// there, used by its sampler and tests), public here for the ported tests. QtRocket's
    /// MonteCarloSampler makes its samples with ofVariations().
    MonteCarloSample(int runNumber, std::int32_t simulationSeed,
                     const std::map<MonteCarloParameter, double>& variations);

    /// The nominal sample (Java: nominal(simulationSeed)): run 0, the simulation seed
    /// @p simulationSeed (the analysis gives the master seed), and no variation.
    [[nodiscard]] static MonteCarloSample nominal(std::int32_t simulationSeed) noexcept;

    /// A sample of run @p runNumber with the simulation seed @p simulationSeed and the
    /// variations @p variations, all thirteen (what MonteCarloSampler makes).
    [[nodiscard]] static MonteCarloSample ofVariations(int runNumber, std::int32_t simulationSeed,
                                                       const Variations& variations) noexcept;

    /// The number of the run: 1 to the run count, 0 for the nominal run.
    [[nodiscard]] int getRunNumber() const noexcept { return m_runNumber; }

    /// The seed of the run's simulation (the random seed of its options).
    [[nodiscard]] std::int32_t getSimulationSeed() const noexcept { return m_simulationSeed; }

    /// The sampled variation of @p parameter: 0 when it does not vary.
    [[nodiscard]] double getVariation(MonteCarloParameter parameter) const
    {
        return m_variations.at(ordinal(parameter));
    }

    /// Every variation, by ordinal() of its parameter (see the class comment).
    [[nodiscard]] const Variations& getVariations() const noexcept { return m_variations; }

private:
    MonteCarloSample(int runNumber, std::int32_t simulationSeed) noexcept;

    int          m_runNumber;
    std::int32_t m_simulationSeed;
    Variations   m_variations{};
};

}  // namespace QtRocket
