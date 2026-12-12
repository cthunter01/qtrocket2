// MonteCarloSettings, the configuration of a landing-dispersion analysis (OpenRocket's core
// simulation/montecarlo/MonteCarloSettings.java), with the two checks of OpenRocket's
// MonteCarloSamplerTest that test the settings (core src/test/.../simulation/montecarlo/
// MonteCarloSamplerTest.java; the other four are in MonteCarloSamplerTests) and the rules of its
// Builder read from the Java source. The deviations (no thread count, the seed from the caller,
// build()'s Result) are in the class comment.

#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace
{

using QtRocket::BugError;
using QtRocket::ErrorCode;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloSettings;
using QtRocket::UncertaintySpec;

/// The settings @p builder builds; a failure is a failed test (and the default settings of the
/// seed 0).
[[nodiscard]] MonteCarloSettings builtSettings(const MonteCarloSettings::Builder& builder)
{
    auto built = builder.build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// Settings of the seed 5 with @p runCount runs and a normal TOTAL_MASS of @p spread.
[[nodiscard]] MonteCarloSettings massSettings(int runCount, double spread)
{
    return builtSettings(MonteCarloSettings::builder(5).runCount(runCount).uncertainty(
        MonteCarloParameter::TOTAL_MASS, MonteCarloDistribution::NORMAL, spread));
}

/// The names of the parameters of @p settings' getUncertainties(), in its order.
[[nodiscard]] std::vector<std::string> uncertainParameters(const MonteCarloSettings& settings)
{
    std::vector<std::string> names;
    for (const auto& [parameter, uncertainty] : settings.getUncertainties())
    {
        names.emplace_back(QtRocket::monteCarloParameterName(parameter));
    }
    return names;
}

/// Whether build() refuses @p runCount with Java's message.
[[nodiscard]] testing::AssertionResult runCountRefused(int runCount)
{
    const auto built = MonteCarloSettings::builder(1).runCount(runCount).build();
    if (built.has_value())
    {
        return testing::AssertionFailure() << runCount << " was taken";
    }
    if (built.error().code != ErrorCode::INVALID_ARGUMENT ||
        built.error().message != "Run count must be between 2 and 100000")
    {
        return testing::AssertionFailure() << runCount << ": " << built.error().toString();
    }
    return testing::AssertionSuccess();
}

// Port of MonteCarloSamplerTest.testSettingsHaveValueEquality. Java's settings also carry the
// thread count 3 on each side, which QtRocket's settings do not have (the plan's C18), and Java
// compares hashCode(), which QtRocket's settings do not have (nothing hashes them).
TEST(MonteCarloSettings, SettingsHaveValueEquality)
{
    const MonteCarloSettings first =
        builtSettings(MonteCarloSettings::builder(0x5EED).runCount(20).uncertainty(
            MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0));
    const MonteCarloSettings same =
        builtSettings(MonteCarloSettings::builder(0x5EED).runCount(20).uncertainty(
            MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0));
    const MonteCarloSettings differentSeed =
        builtSettings(MonteCarloSettings::builder(0x5EEE).runCount(20).uncertainty(
            MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0));

    EXPECT_EQ(first, same);
    EXPECT_NE(first, differentSeed);
}

// Port of MonteCarloSamplerTest.testSettingsValidateRunCountAndSpread. Java's two
// IllegalArgumentExceptions: build() reports the run count as a failure here, and an invalid
// spread is refused by UncertaintySpec::create() (its constructor throws BugError: see
// UncertaintySpecTests).
TEST(MonteCarloSettings, SettingsValidateRunCountAndSpread)
{
    EXPECT_FALSE(MonteCarloSettings::builder(1).runCount(1).build().has_value());
    EXPECT_FALSE(UncertaintySpec::create(MonteCarloDistribution::NORMAL, -0.1).has_value());
}

TEST(MonteCarloSettings, ARunCountIsTwoToAHundredThousand)
{
    EXPECT_EQ(MonteCarloSettings::kDefaultRunCount, 500);
    EXPECT_EQ(MonteCarloSettings::kMinRunCount, 2);
    EXPECT_EQ(MonteCarloSettings::kMaxRunCount, 100'000);
    EXPECT_EQ(builtSettings(MonteCarloSettings::builder(1)).getRunCount(), 500);
    EXPECT_EQ(builtSettings(MonteCarloSettings::builder(1).runCount(2)).getRunCount(), 2);
    EXPECT_EQ(builtSettings(MonteCarloSettings::builder(1).runCount(100'000)).getRunCount(),
              100'000);
    EXPECT_TRUE(runCountRefused(1));
    EXPECT_TRUE(runCountRefused(0));
    EXPECT_TRUE(runCountRefused(-500));
    EXPECT_TRUE(runCountRefused(100'001));
    EXPECT_TRUE(runCountRefused(std::numeric_limits<int>::min()));
    EXPECT_TRUE(MonteCarloSettings::isValidRunCount(2));
    EXPECT_FALSE(MonteCarloSettings::isValidRunCount(100'001));
}

// No seed from the clock: the caller's, any 32-bit int; seed() replaces it.
TEST(MonteCarloSettings, TheSeedIsTheCallers)
{
    EXPECT_EQ(builtSettings(MonteCarloSettings::builder(-7)).getSeed(), -7);
    const std::int32_t lowest = std::numeric_limits<std::int32_t>::min();
    EXPECT_EQ(builtSettings(MonteCarloSettings::builder(lowest)).getSeed(), lowest);
    EXPECT_EQ(builtSettings(MonteCarloSettings::builder(1).seed(24301)).getSeed(), 24301);
}

// Java's Builder.uncertainty(): a spread of 0 removes the parameter's uncertainty, the last one
// given wins, and getUncertainty() of a fixed parameter is NONE.
TEST(MonteCarloSettings, TheLastUncertaintyOfAParameterWinsAndZeroRemovesIt)
{
    const MonteCarloSettings settings = builtSettings(
        MonteCarloSettings::builder(1)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::NORMAL, 0.05)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::LOG_NORMAL, 0.1)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::UNIFORM, 2.0)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 0.0)
            .uncertainty(MonteCarloParameter::CG_AXIAL, MonteCarloDistribution::NORMAL, -0.0)
            .uncertainty(MonteCarloParameter::AIR_DENSITY, MonteCarloDistribution::NORMAL, 0.02));
    EXPECT_EQ(settings.getUncertainty(MonteCarloParameter::THRUST),
              UncertaintySpec(MonteCarloDistribution::LOG_NORMAL, 0.1));
    EXPECT_EQ(settings.getUncertainty(MonteCarloParameter::WIND_SPEED), UncertaintySpec::none());
    EXPECT_EQ(settings.getUncertainty(MonteCarloParameter::CG_AXIAL), UncertaintySpec::none());
    EXPECT_EQ(uncertainParameters(settings), (std::vector<std::string>{"AIR_DENSITY", "THRUST"}));
}

// Java: IllegalArgumentException "LOG_NORMAL can only be applied to a relative parameter, not
// WIND_DIRECTION"; every caller checks isDistributionAvailable() first, so it is a bug here.
TEST(MonteCarloSettings, ALogNormalUncertaintyOfAnAbsoluteParameterIsABug)
{
    MonteCarloSettings::Builder builder = MonteCarloSettings::builder(1);
    EXPECT_THROW(builder.uncertainty(MonteCarloParameter::WIND_DIRECTION,
                                     MonteCarloDistribution::LOG_NORMAL, 0.1),
                 BugError);
    EXPECT_THROW(builder.uncertainty(MonteCarloParameter::DEPLOYMENT_DELAY,
                                     UncertaintySpec(MonteCarloDistribution::LOG_NORMAL, 0.0)),
                 BugError);
    EXPECT_THROW(
        builder.uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::NORMAL, -1.0),
        BugError);
    EXPECT_TRUE(builtSettings(builder).getUncertainties().empty());
}

TEST(MonteCarloSettings, EqualityComparesRunCountSeedAndUncertainties)
{
    EXPECT_EQ(massSettings(10, 0.02), massSettings(10, 0.02));
    EXPECT_NE(massSettings(10, 0.02), massSettings(11, 0.02));
    EXPECT_NE(massSettings(10, 0.02), massSettings(10, 0.03));
    EXPECT_NE(massSettings(10, 0.02), massSettings(10, 0.0));
}

}  // namespace
