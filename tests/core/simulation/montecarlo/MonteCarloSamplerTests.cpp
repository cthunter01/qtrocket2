// MonteCarloSampler, QtRocket's own Monte Carlo draws (the user's decision U-M7-2 of 2026-12-10):
// OpenRocket's sampler (core simulation/montecarlo/MonteCarloSampler.java) on GaussianRandom
// instead of java.util.Random. Four checks of OpenRocket's MonteCarloSamplerTest (core
// src/test/.../simulation/montecarlo/MonteCarloSamplerTest.java) are ported for their structure,
// never Java's exact values, which come from another generator (its two checks of the settings
// are in MonteCarloSettingsTests). QtRocket's draws are DEFINED by the rules of
// MonteCarloSampler's class comment: the tests below check each rule on GaussianRandom itself,
// and pin the SHA-256 digest of 12,000 samples, the test CI runs on Linux, macOS and Windows,
// which is what tools/openrocket-probes/monte-carlo-sampler (MonteCarloSamplerProbe, Milestone 7
// run 2, part S4) computes in Java from the same rules, with OpenRocket's own
// MonteCarloDistribution.sample() and MonteCarloSettings fed QtRocket's generator.

#include "QtRocket/simulation/montecarlo/MonteCarloSampler.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/GaussianRandom.h"
#include "QtRocket/util/Sha256.h"

namespace
{

using QtRocket::BugError;
using QtRocket::GaussianRandom;
using QtRocket::kAllMonteCarloParameters;
using QtRocket::kMonteCarloParameterCount;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSampler;
using QtRocket::MonteCarloSettings;

/// The bits of @p value.
[[nodiscard]] std::uint64_t bitsOfDraw(double value)
{
    return std::bit_cast<std::uint64_t>(value);
}

/// The settings @p builder builds; a failure is a failed test (and the default settings of the
/// seed 0).
[[nodiscard]] MonteCarloSettings settingsBuiltBy(const MonteCarloSettings::Builder& builder)
{
    auto built = builder.build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// Whether @p first and @p second have the same run number, simulation seed and variations,
/// bit for bit.
[[nodiscard]] testing::AssertionResult sameSample(const MonteCarloSample& first,
                                                  const MonteCarloSample& second)
{
    if (first.getRunNumber() != second.getRunNumber() ||
        first.getSimulationSeed() != second.getSimulationSeed())
    {
        return testing::AssertionFailure()
               << "run " << first.getRunNumber() << " seed " << first.getSimulationSeed()
               << " against run " << second.getRunNumber() << " seed "
               << second.getSimulationSeed();
    }
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (bitsOfDraw(first.getVariation(parameter)) != bitsOfDraw(second.getVariation(parameter)))
        {
            return testing::AssertionFailure() << QtRocket::monteCarloParameterName(parameter)
                                               << ": " << first.getVariation(parameter)
                                               << " against " << second.getVariation(parameter);
        }
    }
    return testing::AssertionSuccess();
}

/// Whether two samplers of @p settings give the same first @p count samples.
[[nodiscard]] testing::AssertionResult reproducible(const MonteCarloSettings& settings, int count)
{
    MonteCarloSampler first(settings);
    MonteCarloSampler repeat(settings);
    for (int run = 1; run <= count; ++run)
    {
        const testing::AssertionResult same =
            sameSample(first.nextSample(run), repeat.nextSample(run));
        if (!same)
        {
            return same;
        }
    }
    return testing::AssertionSuccess();
}

/// The largest magnitude of @p parameter's variation in the first @p count samples of
/// @p settings.
[[nodiscard]] double largestVariation(const MonteCarloSettings& settings,
                                      MonteCarloParameter parameter, int count)
{
    MonteCarloSampler sampler(settings);
    double            largest = 0;
    for (int run = 1; run <= count; ++run)
    {
        largest = std::max(largest, std::abs(sampler.nextSample(run).getVariation(parameter)));
    }
    return largest;
}

// Port of MonteCarloSamplerTest.testSamplingIsReproducibleFromMasterSeed (structure: U-M7-2).
TEST(MonteCarloSampler, SamplingIsReproducibleFromMasterSeed)
{
    const MonteCarloSettings settings = settingsBuiltBy(
        MonteCarloSettings::builder(0x5EED)
            .runCount(20)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0)
            .uncertainty(MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
                         0.5));
    EXPECT_TRUE(reproducible(settings, 10));
    EXPECT_LE(largestVariation(settings, MonteCarloParameter::WIND_DIRECTION, 10), 0.5);
}

// Port of MonteCarloSamplerTest.testDifferentMasterSeedsProduceDifferentSamples (structure:
// U-M7-2).
TEST(MonteCarloSampler, DifferentMasterSeedsProduceDifferentSamples)
{
    const MonteCarloSettings firstSettings =
        settingsBuiltBy(MonteCarloSettings::builder(1).runCount(2).uncertainty(
            MonteCarloParameter::TOTAL_MASS, MonteCarloDistribution::NORMAL, 0.05));
    const MonteCarloSettings secondSettings =
        settingsBuiltBy(MonteCarloSettings::builder(2).runCount(2).uncertainty(
            MonteCarloParameter::TOTAL_MASS, MonteCarloDistribution::NORMAL, 0.05));

    const MonteCarloSample first  = MonteCarloSampler(firstSettings).nextSample(1);
    const MonteCarloSample second = MonteCarloSampler(secondSettings).nextSample(1);
    EXPECT_NE(first.getVariation(MonteCarloParameter::TOTAL_MASS),
              second.getVariation(MonteCarloParameter::TOTAL_MASS));
}

/// Whether, over @p count samples, adding THRUST to @p plain's settings (as @p extended's)
/// leaves WIND_SPEED's draws and the simulation seeds as they are, and THRUST varies.
[[nodiscard]] testing::AssertionResult extraParameterLeavesOthers(MonteCarloSampler& plain,
                                                                  MonteCarloSampler& extended,
                                                                  int                count)
{
    for (int run = 1; run <= count; ++run)
    {
        const MonteCarloSample plainSample    = plain.nextSample(run);
        const MonteCarloSample extendedSample = extended.nextSample(run);
        if (bitsOfDraw(plainSample.getVariation(MonteCarloParameter::WIND_SPEED)) !=
                bitsOfDraw(extendedSample.getVariation(MonteCarloParameter::WIND_SPEED)) ||
            plainSample.getSimulationSeed() != extendedSample.getSimulationSeed())
        {
            return testing::AssertionFailure() << "run " << run << " changed";
        }
        if (extendedSample.getVariation(MonteCarloParameter::THRUST) == 0.0)
        {
            return testing::AssertionFailure() << "run " << run << ": no thrust variation";
        }
    }
    return testing::AssertionSuccess();
}

// Port of MonteCarloSamplerTest.testEnablingAnotherParameterLeavesOtherStreamsUntouched
// (structure: U-M7-2). Enabling an extra parameter must not disturb the parameters that were
// already enabled, otherwise a one-parameter-at-a-time study at a fixed seed is meaningless.
TEST(MonteCarloSampler, EnablingAnotherParameterLeavesOtherStreamsUntouched)
{
    const MonteCarloSettings withoutExtra =
        settingsBuiltBy(MonteCarloSettings::builder(4242).runCount(10).uncertainty(
            MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0));
    const MonteCarloSettings withExtra = settingsBuiltBy(
        MonteCarloSettings::builder(4242)
            .runCount(10)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::UNIFORM, 0.05));

    MonteCarloSampler plain(withoutExtra);
    MonteCarloSampler extended(withExtra);
    EXPECT_TRUE(extraParameterLeavesOthers(plain, extended, 10));
}

/// The smallest variation of a parameter and the mean of log1p of its variations.
struct LogNormalDraws
{
    double smallest;
    double meanLog;
};

/// Over @p count samples of @p settings, the smallest variation of @p parameter and the mean of
/// log1p of its variations.
[[nodiscard]] LogNormalDraws logNormalDraws(const MonteCarloSettings& settings,
                                            MonteCarloParameter parameter, int count)
{
    MonteCarloSampler sampler(settings);
    LogNormalDraws    draws{.smallest = std::numeric_limits<double>::infinity(), .meanLog = 0};
    double            logTotal = 0;
    for (int run = 1; run <= count; ++run)
    {
        const double variation = sampler.nextSample(run).getVariation(parameter);
        draws.smallest         = std::min(draws.smallest, variation);
        logTotal += std::log1p(variation);
    }
    draws.meanLog = logTotal / count;
    return draws;
}

// Port of MonteCarloSamplerTest.testLogNormalKeepsMultiplierPositiveAndIsRestrictedToRelative-
// Parameters (structure: U-M7-2). The multiplier 1 + variation stays positive, and the log of
// the multiplier is normal with zero mean, so its sample mean is about 0 (MonteCarloSamplerProbe:
// QtRocket's draws give the smallest variation -0.5790388934069903 and the mean -0.0129527765624).
// The refusal of LOG_NORMAL for WIND_DIRECTION, an IllegalArgumentException in Java, is a
// BugError here (MonteCarloSettings' class comment).
TEST(MonteCarloSampler, LogNormalKeepsMultiplierPositiveAndIsRestrictedToRelativeParameters)
{
    const MonteCarloSettings settings =
        settingsBuiltBy(MonteCarloSettings::builder(31337).runCount(500).uncertainty(
            MonteCarloParameter::RECOVERY_DRAG, MonteCarloDistribution::LOG_NORMAL, 0.30));
    const LogNormalDraws draws = logNormalDraws(settings, MonteCarloParameter::RECOVERY_DRAG, 500);
    EXPECT_GT(draws.smallest, -1.0);
    EXPECT_NEAR(draws.meanLog, 0.0, 0.05);

    EXPECT_FALSE(QtRocket::isDistributionAvailable(MonteCarloDistribution::LOG_NORMAL,
                                                   MonteCarloParameter::WIND_DIRECTION));
    MonteCarloSettings::Builder builder = MonteCarloSettings::builder(1);
    EXPECT_THROW(builder.uncertainty(MonteCarloParameter::WIND_DIRECTION,
                                     MonteCarloDistribution::LOG_NORMAL, 0.1),
                 BugError);
}

// Java: IllegalArgumentException "Monte Carlo run numbers start at one".
TEST(MonteCarloSampler, RunNumbersStartAtOne)
{
    MonteCarloSampler sampler(settingsBuiltBy(MonteCarloSettings::builder(1)));
    EXPECT_THROW((void)sampler.nextSample(0), BugError);
    EXPECT_THROW((void)sampler.nextSample(-1), BugError);
    EXPECT_EQ(sampler.nextSample(1).getRunNumber(), 1);
    // The run number is carried, not drawn from: a later sample may have any number.
    EXPECT_EQ(sampler.nextSample(1000).getRunNumber(), 1000);
}

// ---------------------------------------------------------------------------------------------
// The definition of QtRocket's draws (MonteCarloSampler's class comment), rule by rule.

TEST(MonteCarloSampler, TheMasterStateIsTheSeedWidenedWithItsSign)
{
    EXPECT_EQ(MonteCarloSampler::masterState(0), 0U);
    EXPECT_EQ(MonteCarloSampler::masterState(1), 1U);
    EXPECT_EQ(MonteCarloSampler::masterState(13579), 13579U);
    EXPECT_EQ(MonteCarloSampler::masterState(-1), 0xffffffffffffffffULL);
    EXPECT_EQ(MonteCarloSampler::masterState(std::numeric_limits<std::int32_t>::min()),
              0xffffffff80000000ULL);
    EXPECT_EQ(MonteCarloSampler::masterState(std::numeric_limits<std::int32_t>::max()),
              0x7fffffffULL);
}

TEST(MonteCarloSampler, ASimulationSeedIsTheUpper32Bits)
{
    EXPECT_EQ(MonteCarloSampler::simulationSeedOf(0x00000001ffffffffULL), 1);
    EXPECT_EQ(MonteCarloSampler::simulationSeedOf(0xffffffff00000000ULL), -1);
    EXPECT_EQ(MonteCarloSampler::simulationSeedOf(0x8000000012345678ULL),
              std::numeric_limits<std::int32_t>::min());
    EXPECT_EQ(MonteCarloSampler::simulationSeedOf(0x7fffffff00000000ULL),
              std::numeric_limits<std::int32_t>::max());
}

/// The sample QtRocket's rules make of the master seed @p seed for the first sample, written out
/// on GaussianRandom: the master's 13 draws seed the parameters' generators in order, its 14th
/// the seeds' generator; every parameter with @p distribution and its spread from @p spreads
/// (0: none), then the simulation seed.
[[nodiscard]] MonteCarloSample firstSampleByTheRules(
    std::int32_t seed, MonteCarloDistribution distribution,
    const std::array<double, kMonteCarloParameterCount>& spreads)
{
    GaussianRandom              master(MonteCarloSampler::masterState(seed));
    std::vector<GaussianRandom> streams;
    streams.reserve(kMonteCarloParameterCount);
    for (std::size_t i = 0; i < kMonteCarloParameterCount; ++i)
    {
        streams.emplace_back(master.nextBits());
    }
    GaussianRandom               seeds(master.nextBits());
    MonteCarloSample::Variations variations{};
    for (std::size_t i = 0; i < kMonteCarloParameterCount; ++i)
    {
        variations.at(i) = QtRocket::sample(distribution, streams.at(i), spreads.at(i));
    }
    return MonteCarloSample::ofVariations(1, MonteCarloSampler::simulationSeedOf(seeds.nextBits()),
                                          variations);
}

/// The settings of @p seed with every parameter @p distribution is available for at its spread
/// in @p spreads (a spread of 0 leaves it fixed), 1000 runs.
[[nodiscard]] MonteCarloSettings settingsWithSpreads(
    std::int32_t seed, MonteCarloDistribution distribution,
    const std::array<double, kMonteCarloParameterCount>& spreads)
{
    MonteCarloSettings::Builder builder = MonteCarloSettings::builder(seed).runCount(1000);
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (QtRocket::isDistributionAvailable(distribution, parameter))
        {
            builder.uncertainty(parameter, distribution, spreads.at(QtRocket::ordinal(parameter)));
        }
    }
    return settingsBuiltBy(builder);
}

/// The spreads of the parameters in their order: the Swing dialog's default spreads in SI units
/// (1 m/s, 10 degrees, 2 %, 1 degree, 5 degrees, 2 %, 5 mm, 10 %, 10 %, 5 %, 0.1 s, 15 %, 0.5 s),
/// as MonteCarloSamplerProbe's SPREADS.
constexpr std::array<double, kMonteCarloParameterCount> kSpreads{1.0,
                                                                 0.17453292519943295,
                                                                 0.02,
                                                                 0.017453292519943295,
                                                                 0.08726646259971647,
                                                                 0.02,
                                                                 0.005,
                                                                 0.1,
                                                                 0.1,
                                                                 0.05,
                                                                 0.1,
                                                                 0.15,
                                                                 0.5};

/// The spreads settingsWithSpreads() gives the parameters for @p distribution: kSpreads, 0 for a
/// parameter the distribution is not available for.
[[nodiscard]] std::array<double, kMonteCarloParameterCount> spreadsFor(
    MonteCarloDistribution distribution)
{
    std::array<double, kMonteCarloParameterCount> spreads{};
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (QtRocket::isDistributionAvailable(distribution, parameter))
        {
            spreads.at(QtRocket::ordinal(parameter)) = kSpreads.at(QtRocket::ordinal(parameter));
        }
    }
    return spreads;
}

/// Whether the sampler's first sample of the seed @p seed and @p distribution is the one the
/// rules make (firstSampleByTheRules()).
[[nodiscard]] testing::AssertionResult firstSampleFollowsTheRules(
    std::int32_t seed, MonteCarloDistribution distribution)
{
    MonteCarloSampler        sampler(settingsWithSpreads(seed, distribution, kSpreads));
    testing::AssertionResult same = sameSample(
        sampler.nextSample(1), firstSampleByTheRules(seed, distribution, spreadsFor(distribution)));
    if (!same)
    {
        same << " (" << QtRocket::monteCarloDistributionName(distribution) << ", seed " << seed
             << ")";
    }
    return same;
}

TEST(MonteCarloSampler, EveryParameterDrawsFromAStreamOfItsOwnSeededByTheMaster)
{
    EXPECT_TRUE(firstSampleFollowsTheRules(0, MonteCarloDistribution::NORMAL));
    EXPECT_TRUE(firstSampleFollowsTheRules(-1, MonteCarloDistribution::NORMAL));
    EXPECT_TRUE(firstSampleFollowsTheRules(13579, MonteCarloDistribution::UNIFORM));
    EXPECT_TRUE(firstSampleFollowsTheRules(-1, MonteCarloDistribution::UNIFORM));
    EXPECT_TRUE(firstSampleFollowsTheRules(0, MonteCarloDistribution::LOG_NORMAL));
    EXPECT_TRUE(firstSampleFollowsTheRules(13579, MonteCarloDistribution::LOG_NORMAL));
}

// The nominal run draws nothing: the analysis gives it the master seed (Java's runner,
// MonteCarloSimulationRunner.java:67: MonteCarloSample.nominal(settings.getSeed())).
TEST(MonteCarloSampler, TheNominalSampleIsTheMasterSeedsWithoutVariations)
{
    const MonteCarloSettings settings =
        settingsWithSpreads(24301, MonteCarloDistribution::NORMAL, kSpreads);
    const MonteCarloSample nominal = MonteCarloSample::nominal(settings.getSeed());
    EXPECT_EQ(nominal.getRunNumber(), 0);
    EXPECT_EQ(nominal.getSimulationSeed(), 24301);
    EXPECT_EQ(nominal.getVariations(), MonteCarloSample::Variations{});
}

TEST(MonteCarloSampler, DrawSamplesGivesEveryRunInOrder)
{
    const MonteCarloSettings settings =
        settingsWithSpreads(-1, MonteCarloDistribution::UNIFORM, kSpreads);
    const std::vector<MonteCarloSample> samples = MonteCarloSampler::drawSamples(settings);
    ASSERT_EQ(samples.size(), 1000U);
    MonteCarloSampler sampler(settings);
    EXPECT_TRUE(sameSample(samples.front(), sampler.nextSample(1)));
    EXPECT_TRUE(sameSample(samples.at(1), sampler.nextSample(2)));
    EXPECT_EQ(samples.back().getRunNumber(), 1000);
}

// ---------------------------------------------------------------------------------------------
// The draws pinned: MonteCarloSamplerProbe's SAMPLE, CONFIG and DIGEST lines.

/// A sample pinned by MonteCarloSamplerProbe: its simulation seed and the bits of its variations
/// in the parameters' order.
struct PinnedSample
{
    std::int32_t                                         simulationSeed;
    std::array<std::uint64_t, kMonteCarloParameterCount> variations;
};

/// Whether @p sample is @p pinned, bit for bit.
[[nodiscard]] testing::AssertionResult isPinned(const MonteCarloSample& sample,
                                                const PinnedSample&     pinned)
{
    if (sample.getSimulationSeed() != pinned.simulationSeed)
    {
        return testing::AssertionFailure() << "simulation seed " << sample.getSimulationSeed();
    }
    for (std::size_t i = 0; i < kMonteCarloParameterCount; ++i)
    {
        if (bitsOfDraw(sample.getVariations().at(i)) != pinned.variations.at(i))
        {
            return testing::AssertionFailure()
                   << QtRocket::monteCarloParameterName(kAllMonteCarloParameters.at(i)) << ": "
                   << sample.getVariations().at(i);
        }
    }
    return testing::AssertionSuccess();
}

/// The first @p count samples of the seed @p seed and @p distribution (settingsWithSpreads()).
[[nodiscard]] std::vector<MonteCarloSample> firstSamples(std::int32_t           seed,
                                                         MonteCarloDistribution distribution,
                                                         int                    count)
{
    MonteCarloSampler             sampler(settingsWithSpreads(seed, distribution, kSpreads));
    std::vector<MonteCarloSample> samples;
    for (int run = 1; run <= count; ++run)
    {
        samples.push_back(sampler.nextSample(run));
    }
    return samples;
}

TEST(MonteCarloSampler, TheFirstSamplesAreTheProbes)
{
    // SAMPLE seed=13579 distribution=NORMAL run=1 and run=2
    const std::vector<MonteCarloSample> normal =
        firstSamples(13579, MonteCarloDistribution::NORMAL, 2);
    EXPECT_TRUE(isPinned(
        normal.at(0),
        {.simulationSeed = -1135188879,
         .variations     = {0xbfb5a8f50e53ca62ULL, 0xbfdb806079ff25e3ULL, 0x3f94ead4fd6e4417ULL,
                            0xbf639b59d5baf079ULL, 0x3fa2634aaa64ec12ULL, 0x3f903f5047faba61ULL,
                            0x3f8859254f8483c7ULL, 0x3fc30e6d1baad70bULL, 0xbfc29ff85df6f678ULL,
                            0x3f7f220afdab5a48ULL, 0x3f905c3e266a58b4ULL, 0x3fc186ce9aacbd51ULL,
                            0xbfdbd897a272e638ULL}}));
    EXPECT_TRUE(isPinned(
        normal.at(1),
        {.simulationSeed = 50180375,
         .variations     = {0xbfcb3af4d734648aULL, 0xbfb69c4d11dec858ULL, 0xbf94df63d6c635baULL,
                            0xbf95680db638a9ccULL, 0xbfb90c059fb746daULL, 0xbf96c15499ee24a5ULL,
                            0xbf6597afe16d703fULL, 0xbf5e90f5f7158218ULL, 0x3fc57b852e57ed91ULL,
                            0xbf9e236eefdbe21cULL, 0x3f8f8abb9ac61b9cULL, 0x3f9c1ff53ba8a2f8ULL,
                            0xbfe597fb19abb3c1ULL}}));
    // SAMPLE seed=0 distribution=UNIFORM run=1
    EXPECT_TRUE(isPinned(
        firstSamples(0, MonteCarloDistribution::UNIFORM, 1).at(0),
        {.simulationSeed = -1386986177,
         .variations     = {0x3fd3836e97a68cbcULL, 0xbfb3fef72b7b2b7eULL, 0x3f919fe41d9ee9caULL,
                            0xbf7bda4ec50a6b9dULL, 0xbfa40b006a69bdb0ULL, 0xbf914ebc373c7171ULL,
                            0xbf4b6df84f0a70d7ULL, 0x3fb544b4b7ac6f4dULL, 0xbfb6ac1cf3d93aedULL,
                            0x3fa0e46383209b68ULL, 0x3fb1676e8ba89beaULL, 0xbfbfb266838a8e31ULL,
                            0x3fd11ecf42240c34ULL}}));
    // SAMPLE seed=-2147483648 distribution=LOG_NORMAL run=1: the seven fixed parameters +0.
    EXPECT_TRUE(isPinned(firstSamples(std::numeric_limits<std::int32_t>::min(),
                                      MonteCarloDistribution::LOG_NORMAL, 1)
                             .at(0),
                         {.simulationSeed = 814193197,
                          .variations = {0, 0, 0x3f842305b5964501ULL, 0, 0, 0xbf828edb3bab1f0cULL,
                                         0, 0x3f8f6dd65a79ff2bULL, 0x3fa45e18c56f1b08ULL,
                                         0x3fa874dab681c372ULL, 0, 0xbf98de7592de234dULL, 0}}));
}

/// Appends the eight bytes of @p value, the least significant first (Java's little-endian
/// ByteBuffer).
void appendDrawBytes(std::vector<std::byte>& bytes, double value)
{
    const std::uint64_t bits = bitsOfDraw(value);
    for (unsigned shift = 0; shift < 64; shift += 8)
    {
        bytes.push_back(static_cast<std::byte>((bits >> shift) & 0xffU));
    }
}

/// Appends the four bytes of @p value, the least significant first.
void appendSeedBytes(std::vector<std::byte>& bytes, std::int32_t value)
{
    const auto bits = std::bit_cast<std::uint32_t>(value);
    for (unsigned shift = 0; shift < 32; shift += 8)
    {
        bytes.push_back(static_cast<std::byte>((bits >> shift) & 0xffU));
    }
}

/// The bytes of the 1000 samples of the seed @p seed and @p distribution (settingsWithSpreads()),
/// as MonteCarloSamplerProbe writes them: each sample's thirteen variations, then its simulation
/// seed.
[[nodiscard]] std::vector<std::byte> configurationBytes(std::int32_t           seed,
                                                        MonteCarloDistribution distribution)
{
    std::vector<std::byte> bytes;
    bytes.reserve(1000 * ((kMonteCarloParameterCount * 8) + 4));
    for (const MonteCarloSample& sample :
         MonteCarloSampler::drawSamples(settingsWithSpreads(seed, distribution, kSpreads)))
    {
        for (const double variation : sample.getVariations())
        {
            appendDrawBytes(bytes, variation);
        }
        appendSeedBytes(bytes, sample.getSimulationSeed());
    }
    return bytes;
}

/// A configuration's digest of MonteCarloSamplerProbe's CONFIG lines.
struct PinnedConfiguration
{
    std::int32_t           seed;
    MonteCarloDistribution distribution;
    const char*            digest;
};

// The test CI runs on Linux, macOS and Windows: 12,000 samples (156,000 variations and 12,000
// simulation seeds) of four master seeds and every distribution a parameter can have, bit for bit
// MonteCarloSamplerProbe's, which computes them from the class comment's rules in Java, with
// OpenRocket's own MonteCarloDistribution.sample() and StrictMath. A compiler that fused a
// multiply-add, a platform whose log, sqrt or expm1 the draws relied on, or a change of the
// rules would change them.
TEST(MonteCarloSampler, TheDigestOfTwelveThousandSamplesIsTheSameEverywhere)
{
    constexpr std::int32_t kLowest = std::numeric_limits<std::int32_t>::min();
    constexpr std::array<PinnedConfiguration, 12> kConfigurations{{
        {.seed         = 0,
         .distribution = MonteCarloDistribution::NORMAL,
         .digest       = "ee827e01db91d52873d99c8e33be5df390286617f48fe239bcdf1b734b68e404"},
        {.seed         = 0,
         .distribution = MonteCarloDistribution::UNIFORM,
         .digest       = "da37b55413b6ea12ed11d2167440f70a164d98d5792adc2149748d5fd0f67015"},
        {.seed         = 0,
         .distribution = MonteCarloDistribution::LOG_NORMAL,
         .digest       = "2895d67ee3da3d17b46a81b82fc08df28910bce73034700228a3deeecc470ce3"},
        {.seed         = -1,
         .distribution = MonteCarloDistribution::NORMAL,
         .digest       = "911c1f65795a5ac09395d94c0021e2d76f8c9eb8d7a7fb7f4feb5ed3a9fc830f"},
        {.seed         = -1,
         .distribution = MonteCarloDistribution::UNIFORM,
         .digest       = "d4cf8cc831f1d66a158c16376d945a5b9f3eefb73ef6431674cd6d7745da7c85"},
        {.seed         = -1,
         .distribution = MonteCarloDistribution::LOG_NORMAL,
         .digest       = "d9b83682c9c2b5328239ebf22df63725c7fe1cd758b9505bfd4f4311c2e82007"},
        {.seed         = 13579,
         .distribution = MonteCarloDistribution::NORMAL,
         .digest       = "963a1a54f182d6298974b98e1112179676c7ef7d25eda172f38735b8b602f368"},
        {.seed         = 13579,
         .distribution = MonteCarloDistribution::UNIFORM,
         .digest       = "1a4719cbbb7e30d96fb5d6ce6bac974b437267a3049f95110d03ece1e86480c9"},
        {.seed         = 13579,
         .distribution = MonteCarloDistribution::LOG_NORMAL,
         .digest       = "f554d11eb6b01193a29b4f7651b0910651ba5a4e6cbec41067aeea96e06d1ab2"},
        {.seed         = kLowest,
         .distribution = MonteCarloDistribution::NORMAL,
         .digest       = "793456d8c2e3d6e219248d746c8f0bbe6137ec268a34e10011e45814cc3c0ead"},
        {.seed         = kLowest,
         .distribution = MonteCarloDistribution::UNIFORM,
         .digest       = "3d6afa34f8d17392dd5101594ebbfed9ec1a3a6fd431e24b03b6e9a0cc3266fd"},
        {.seed         = kLowest,
         .distribution = MonteCarloDistribution::LOG_NORMAL,
         .digest       = "a77a6f295e9545f020be78f9f99ab34757d795fd4444d674b60180450416e1be"},
    }};
    std::vector<std::byte>                        all;
    for (const PinnedConfiguration& pinned : kConfigurations)
    {
        const std::vector<std::byte> bytes = configurationBytes(pinned.seed, pinned.distribution);
        EXPECT_EQ(QtRocket::sha256Hex(bytes), pinned.digest)
            << pinned.seed << " " << QtRocket::monteCarloDistributionName(pinned.distribution);
        all.insert(all.end(), bytes.begin(), bytes.end());
    }
    EXPECT_EQ(QtRocket::sha256Hex(all),
              "596178071ee10a4d62f2799596e62e8ee3d3f3607c8a84e0488368e27ffaf071");
}

// ---------------------------------------------------------------------------------------------
// The draws checked statistically: 100,000 samples (the largest run count) of a normal, a
// uniform and a log-normal parameter. The draws are the same everywhere, so these checks pass or
// fail alike on every platform; their bounds are about five standard errors (of the mean
// sigma/sqrt(n), of the standard deviation sigma/sqrt(2n) for a normal variable, and of the
// median 1.2533 sigma/sqrt(n)): what a sound generator meets.

/// The mean, the standard deviation (n - 1) and the median of @p values.
struct Statistics
{
    double mean;
    double standardDeviation;
    double median;
};

[[nodiscard]] Statistics statisticsOf(std::vector<double> values)
{
    double sum = 0;
    for (const double value : values)
    {
        sum += value;
    }
    const double mean         = sum / static_cast<double>(values.size());
    double       sumOfSquares = 0;
    for (const double value : values)
    {
        const double deviation = value - mean;
        sumOfSquares += deviation * deviation;
    }
    std::ranges::sort(values);
    const std::size_t middle = values.size() / 2;
    return {.mean              = mean,
            .standardDeviation = std::sqrt(sumOfSquares / static_cast<double>(values.size() - 1)),
            .median            = (values.at(middle - 1) + values.at(middle)) / 2};
}

/// A variation as it is.
[[nodiscard]] double itself(double variation)
{
    return variation;
}

/// The multiplier of a relative parameter's variation, 1 + variation.
[[nodiscard]] double multiplierOf(double variation)
{
    return 1 + variation;
}

/// The natural logarithm of the multiplier of a relative parameter's variation.
[[nodiscard]] double logOfMultiplier(double variation)
{
    return GaussianRandom::strictLog(1 + variation);
}

/// The variations of @p parameter in @p samples, each put through @p transform.
[[nodiscard]] std::vector<double> variationsOf(const std::vector<MonteCarloSample>& samples,
                                               MonteCarloParameter                  parameter,
                                               double (*transform)(double))
{
    std::vector<double> values;
    values.reserve(samples.size());
    for (const MonteCarloSample& sample : samples)
    {
        values.push_back(transform(sample.getVariation(parameter)));
    }
    return values;
}

/// 100,000 samples of the seed 20261212 with WIND_SPEED normal (2 m/s), THRUST uniform (0.5)
/// and RECOVERY_DRAG log-normal (0.3).
[[nodiscard]] std::vector<MonteCarloSample> largeSample()
{
    return MonteCarloSampler::drawSamples(settingsBuiltBy(
        MonteCarloSettings::builder(20261212)
            .runCount(MonteCarloSettings::kMaxRunCount)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::UNIFORM, 0.5)
            .uncertainty(MonteCarloParameter::RECOVERY_DRAG, MonteCarloDistribution::LOG_NORMAL,
                         0.3)));
}

TEST(MonteCarloSampler, LargeSamplesHaveTheirDistributionsMomentsAndMedians)
{
    const std::vector<MonteCarloSample> samples = largeSample();
    ASSERT_EQ(samples.size(), 100'000U);

    // Normal, sigma 2: the mean's standard error is 0.0063, the deviation's 0.0045.
    const Statistics normal =
        statisticsOf(variationsOf(samples, MonteCarloParameter::WIND_SPEED, itself));
    EXPECT_NEAR(normal.mean, 0.0, 0.032);
    EXPECT_NEAR(normal.standardDeviation, 2.0, 0.023);
    EXPECT_NEAR(normal.median, 0.0, 0.04);

    // Uniform on [-0.5, 0.5): sigma 0.5/sqrt(3) = 0.288675, the mean's standard error 0.00091,
    // the deviation's 0.00041 (a uniform variable's fourth moment).
    const std::vector<double> uniformValues =
        variationsOf(samples, MonteCarloParameter::THRUST, itself);
    const auto [lowest, highest] = std::ranges::minmax(uniformValues);
    EXPECT_GE(lowest, -0.5);
    EXPECT_LT(highest, 0.5);
    const Statistics uniform = statisticsOf(uniformValues);
    EXPECT_NEAR(uniform.mean, 0.0, 0.0046);
    EXPECT_NEAR(uniform.standardDeviation, 0.2886751345948129, 0.0021);
}

TEST(MonteCarloSampler, ALargeLogNormalSampleHasMedianOneAndNormalLogarithms)
{
    const std::vector<MonteCarloSample> samples = largeSample();
    // The multiplier 1 + variation: positive, median 1, mean exp(sigma^2 / 2) = 1.046028 (its
    // standard error 0.001); its logarithm normal with mean 0 and sigma 0.3 (standard errors
    // 0.00095 and 0.00067).
    const Statistics multiplier =
        statisticsOf(variationsOf(samples, MonteCarloParameter::RECOVERY_DRAG, multiplierOf));
    EXPECT_NEAR(multiplier.median, 1.0, 0.006);
    EXPECT_NEAR(multiplier.mean, 1.046027859908717, 0.005);
    const std::vector<double> logarithms =
        variationsOf(samples, MonteCarloParameter::RECOVERY_DRAG, logOfMultiplier);
    EXPECT_GT(std::ranges::min(logarithms), -std::numeric_limits<double>::infinity());
    const Statistics logarithm = statisticsOf(logarithms);
    EXPECT_NEAR(logarithm.mean, 0.0, 0.0048);
    EXPECT_NEAR(logarithm.standardDeviation, 0.3, 0.0034);
}

}  // namespace
