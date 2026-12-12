#pragma once

#include <cstdint>
#include <vector>

#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/GaussianRandom.h"

namespace QtRocket
{

/// Deterministically produces the independent samples of a landing-dispersion analysis
/// (OpenRocket's simulation/montecarlo/MonteCarloSampler): each parameter and the per-flight
/// simulation seed draw from random streams of their own, all derived from the master seed, so
/// that the same settings give the same samples, and enabling, disabling or changing one
/// parameter leaves the draws of every other parameter and the simulation seeds as they were.
///
/// Deviation (the user's decision U-M7-2 of 2026-12-10): the streams are QtRocket's own
/// generator, GaussianRandom (SplitMix64, the polar method with strictLog(), strictExpm1()), not
/// java.util.Random, so that the draws are the same, bit for bit, on Linux, macOS and Windows. A
/// seed therefore draws other samples than OpenRocket's (statistically alike). The structure is
/// Java's. QtRocket's draws are DEFINED by these rules (MonteCarloSamplerTests pins the SHA-256
/// digest of many of them, which CI checks on the three platforms, and
/// tools/openrocket-probes/monte-carlo-sampler computes the same in Java, with OpenRocket's own
/// MonteCarloDistribution.sample() fed this generator):
/// 1. The master generator is GaussianRandom(masterState(seed)): the 32-bit master seed of the
///    settings extended to 64 bits with its sign, as Java widens an int to a long (seed 1 is the
///    state 1, seed -1 the state 0xffffffffffffffff). Java: new Random(settings.getSeed()).
/// 2. The master's first thirteen nextBits() are the states of the parameters' generators, in
///    the parameters' order (kAllMonteCarloParameters: WIND_SPEED's first); its fourteenth is
///    the state of the generator of the simulation seeds. Java: new Random(seedSource.nextLong())
///    in the same order. The master draws nothing more.
/// 3. nextSample() draws every parameter in the parameters' order from that parameter's
///    generator with its uncertainty (MonteCarloSettings::getUncertainty()), by sample() of
///    MonteCarloDistribution: a spread of 0 gives +0 and draws nothing; NORMAL gives
///    nextGaussian() * spread; UNIFORM (2 nextDouble() - 1) * spread; LOG_NORMAL
///    strictExpm1(nextGaussian() * spread). Each generator keeps the second value of the polar
///    method's pair for its next nextGaussian(), as Java's Random does.
/// 4. Then the sample's simulation seed: simulationSeedOf() the next nextBits() of the seed
///    generator, its upper 32 bits as a two's-complement int (Java: seedStream.nextInt(), the
///    upper 32 bits of the 48-bit state's next value).
/// The nominal run's sample draws nothing: MonteCarloSample::nominal(settings.getSeed()) (run 0,
/// the master seed as its simulation seed, no variation), as Java's runner makes it.
///
/// Not thread-safe (each nextSample() advances the generators): an analysis draws its samples on
/// one thread (drawSamples()) and hands them, immutable values, to the trajectories' jobs.
class MonteCarloSampler
{
public:
    /// A sampler of @p settings (a copy is kept), its generators seeded as the class comment says.
    explicit MonteCarloSampler(const MonteCarloSettings& settings);

    /// The next sample, of run @p runNumber (Java: nextSample(runNumber)). The draws depend on
    /// the number of samples drawn before, not on @p runNumber, which the sample only carries.
    /// Throws BugError when @p runNumber is below 1 (Java: IllegalArgumentException "Monte
    /// Carlo run numbers start at one"; every caller numbers the runs from 1).
    [[nodiscard]] MonteCarloSample nextSample(int runNumber);

    /// The samples of every dispersed run of @p settings, runs 1 to getRunCount() in order, from
    /// a fresh sampler: what Java's MonteCarloSimulationRunner draws before the first
    /// trajectory (MonteCarloSimulationRunner.java:71-75).
    [[nodiscard]] static std::vector<MonteCarloSample> drawSamples(
        const MonteCarloSettings& settings);

    /// The state of the master generator of the master seed @p seed: @p seed extended to 64
    /// bits with its sign (rule 1 of the class comment).
    [[nodiscard]] static std::uint64_t masterState(std::int32_t seed) noexcept;

    /// The simulation seed of the bits @p bits of the seed generator: their upper 32 bits as a
    /// two's-complement int (rule 4 of the class comment).
    [[nodiscard]] static std::int32_t simulationSeedOf(std::uint64_t bits) noexcept;

private:
    /// Seeds the generators from @p master, which the member initializers draw from in the
    /// order of the members' declaration (rule 2 of the class comment).
    MonteCarloSampler(MonteCarloSettings settings, GaussianRandom master);

    MonteCarloSettings m_settings;
    /// The parameters' generators, by ordinal() of their parameters.
    std::vector<GaussianRandom> m_parameterStreams;
    /// The generator of the simulation seeds.
    GaussianRandom m_simulationSeedStream;
};

}  // namespace QtRocket
