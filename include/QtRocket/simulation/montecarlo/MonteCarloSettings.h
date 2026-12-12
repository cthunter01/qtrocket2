#pragma once

#include <cstdint>
#include <map>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// The configuration of a landing-dispersion (Monte Carlo) analysis (OpenRocket's
/// simulation/montecarlo/MonteCarloSettings): the number of dispersed runs, the 32-bit master
/// seed, which controls both the sampled uncertainties and the per-flight simulation seeds
/// (MonteCarloSampler: the same settings give the same analysis), and per parameter the
/// uncertainty it is sampled with. A parameter without one is fixed at its nominal value.
///
/// An immutable value, made by a Builder. Two settings are equal when their run counts, seeds
/// and uncertainties are (UncertaintySpec's record equality).
///
/// Deviations from OpenRocket:
/// - No thread count (the plan's C18): Java's settings carry the number of trajectories to
///   simulate at once (getThreadCount(), validated to be at least 1, part of equals() and
///   hashCode()); QtRocket's analysis runs them on the application's shared simulation executor,
///   so the settings have none and equality ignores it. A file never stored it anyway.
/// - No default seed: Java's Builder starts with (int) System.nanoTime() (MonteCarloSettings.java:
///   100); here the caller gives the seed to builder() (the dialog draws a fresh one, as Java's
///   dialog does with ThreadLocalRandom).
/// - Java's build() throws IllegalArgumentException for a run count outside 2 to 100000,
///   which the .ork reader catches ("Invalid landing-dispersion settings, ignoring."):
///   here build() returns that as a failure (INVALID_ARGUMENT). A log-normal uncertainty of a
///   parameter that is not relative, which Java's Builder.uncertainty() also throws for and
///   every caller checks first, is a programming error here (BugError): check it with
///   isDistributionAvailable().
/// - No hashCode(): nothing hashes settings.
class MonteCarloSettings
{
public:
    /// The number of runs a new analysis has (Java: DEFAULT_RUN_COUNT).
    static constexpr int kDefaultRunCount = 500;
    /// The least number of runs (Java: MIN_RUN_COUNT).
    static constexpr int kMinRunCount = 2;
    /// The largest number of runs (Java: MAX_RUN_COUNT).
    static constexpr int kMaxRunCount = 100'000;

    /// Builds settings (Java: MonteCarloSettings.Builder). A builder starts with
    /// kDefaultRunCount runs, its seed, and no uncertainty.
    class Builder
    {
    public:
        /// A builder of settings with the master seed @p seed (see the class comment: no seed
        /// from the clock).
        explicit Builder(std::int32_t seed) noexcept : m_seed(seed) { }

        /// Sets the number of runs. Any number is taken; build() checks it.
        Builder& runCount(int runCount) noexcept;

        /// Sets the master seed.
        Builder& seed(std::int32_t seed) noexcept;

        /// Sets the uncertainty of @p parameter to @p uncertainty, or removes it when its spread
        /// is 0 (-0 too), as Java does. Throws BugError when the distribution is not available
        /// for the parameter (a log-normal one of a parameter that is not relative:
        /// isDistributionAvailable(); Java: IllegalArgumentException "<DISTRIBUTION> can only be
        /// applied to a relative parameter, not <PARAMETER>").
        Builder& uncertainty(MonteCarloParameter parameter, const UncertaintySpec& uncertainty);

        /// uncertainty(parameter, UncertaintySpec(distribution, spread)): throws BugError also
        /// for a spread that is not finite or negative.
        Builder& uncertainty(MonteCarloParameter parameter, MonteCarloDistribution distribution,
                             double spread);

        /// The settings, or the failure INVALID_ARGUMENT with Java's message "Run count must be
        /// between 2 and 100000" when the number of runs is outside kMinRunCount to
        /// kMaxRunCount.
        [[nodiscard]] Result<MonteCarloSettings> build() const;

    private:
        int                                            m_runCount{kDefaultRunCount};
        std::int32_t                                   m_seed;
        std::map<MonteCarloParameter, UncertaintySpec> m_uncertainties;
    };

    /// A builder with the master seed @p seed (Java: MonteCarloSettings.builder()).
    [[nodiscard]] static Builder builder(std::int32_t seed) noexcept { return Builder(seed); }

    /// Whether @p runCount is a valid number of runs: kMinRunCount to kMaxRunCount.
    [[nodiscard]] static bool isValidRunCount(int runCount) noexcept;

    /// The number of dispersed runs (the nominal run is not counted).
    [[nodiscard]] int getRunCount() const noexcept { return m_runCount; }

    /// The master seed.
    [[nodiscard]] std::int32_t getSeed() const noexcept { return m_seed; }

    /// The uncertainty of @p parameter, or UncertaintySpec::none() (NORMAL, spread 0) when the
    /// parameter is fixed at its nominal value.
    [[nodiscard]] UncertaintySpec getUncertainty(MonteCarloParameter parameter) const;

    /// The parameters that vary with their uncertainties, in the parameters' order (Java's
    /// EnumMap); every spread is above 0.
    [[nodiscard]] const std::map<MonteCarloParameter, UncertaintySpec>& getUncertainties()
        const noexcept
    {
        return m_uncertainties;
    }

    /// Whether the run counts, the seeds and the uncertainties are equal (see the class
    /// comment). (Defined in the source file, as LandingDispersionSettings' is: inlined, the
    /// comparison of the maps trips GCC's -Wnull-dereference.)
    [[nodiscard]] bool operator==(const MonteCarloSettings& other) const;

private:
    MonteCarloSettings(int runCount, std::int32_t seed,
                       std::map<MonteCarloParameter, UncertaintySpec> uncertainties);

    int                                            m_runCount;
    std::int32_t                                   m_seed;
    std::map<MonteCarloParameter, UncertaintySpec> m_uncertainties;
};

}  // namespace QtRocket
