// UncertaintySpec, the distribution and spread of one uncertain parameter (OpenRocket's record
// core simulation/montecarlo/UncertaintySpec.java). Its JUnit check, a negative spread refused,
// is part of MonteCarloSamplerTest.testSettingsValidateRunCountAndSpread (ported in
// MonteCarloSettingsTests); these tests add Java's other rules, read from the record.

#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace
{

using QtRocket::BugError;
using QtRocket::ErrorCode;
using QtRocket::MonteCarloDistribution;
using QtRocket::UncertaintySpec;

constexpr double kInfinity = std::numeric_limits<double>::infinity();
constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();

TEST(UncertaintySpec, NoneIsNormalWithoutSpread)
{
    const UncertaintySpec none = UncertaintySpec::none();
    EXPECT_EQ(none.distribution(), MonteCarloDistribution::NORMAL);
    EXPECT_EQ(none.spread(), 0.0);
    EXPECT_FALSE(std::signbit(none.spread()));
}

TEST(UncertaintySpec, KeepsItsDistributionAndSpread)
{
    const UncertaintySpec spec(MonteCarloDistribution::LOG_NORMAL, 0.3);
    EXPECT_EQ(spec.distribution(), MonteCarloDistribution::LOG_NORMAL);
    EXPECT_EQ(spec.spread(), 0.3);
}

// Java: !Double.isFinite(spread) || spread < 0 throws IllegalArgumentException; -0 passes.
TEST(UncertaintySpec, ASpreadIsFiniteAndNotNegative)
{
    EXPECT_TRUE(UncertaintySpec::isValidSpread(0.0));
    EXPECT_TRUE(UncertaintySpec::isValidSpread(-0.0));
    EXPECT_TRUE(UncertaintySpec::isValidSpread(std::numeric_limits<double>::denorm_min()));
    EXPECT_TRUE(UncertaintySpec::isValidSpread(std::numeric_limits<double>::max()));
    EXPECT_FALSE(UncertaintySpec::isValidSpread(-0.1));
    EXPECT_FALSE(UncertaintySpec::isValidSpread(-std::numeric_limits<double>::denorm_min()));
    EXPECT_FALSE(UncertaintySpec::isValidSpread(kInfinity));
    EXPECT_FALSE(UncertaintySpec::isValidSpread(-kInfinity));
    EXPECT_FALSE(UncertaintySpec::isValidSpread(kNaN));
}

/// Whether create() refuses @p spread with Java's message.
[[nodiscard]] testing::AssertionResult refusedWithJavasMessage(double spread)
{
    const auto refused = UncertaintySpec::create(MonteCarloDistribution::NORMAL, spread);
    if (refused.has_value())
    {
        return testing::AssertionFailure() << spread << " was taken";
    }
    if (refused.error().code != ErrorCode::INVALID_ARGUMENT ||
        refused.error().message != "Uncertainty spread must be finite and non-negative")
    {
        return testing::AssertionFailure() << spread << ": " << refused.error().toString();
    }
    return testing::AssertionSuccess();
}

TEST(UncertaintySpec, CreateReportsJavasMessage)
{
    const auto created = UncertaintySpec::create(MonteCarloDistribution::UNIFORM, 0.5);
    ASSERT_TRUE(created.has_value());
    EXPECT_EQ(created->distribution(), MonteCarloDistribution::UNIFORM);
    EXPECT_EQ(created->spread(), 0.5);
    EXPECT_TRUE(refusedWithJavasMessage(-0.1));
    EXPECT_TRUE(refusedWithJavasMessage(kInfinity));
    EXPECT_TRUE(refusedWithJavasMessage(kNaN));
}

// Deviation: Java's constructor throws for the reader to catch; QtRocket's input goes through
// create() or isValidSpread(), so an invalid spread here is a programming error.
TEST(UncertaintySpec, TheConstructorRefusesAnInvalidSpreadAsABug)
{
    EXPECT_THROW(UncertaintySpec(MonteCarloDistribution::NORMAL, -0.1), BugError);
    EXPECT_THROW(UncertaintySpec(MonteCarloDistribution::NORMAL, kNaN), BugError);
    EXPECT_THROW(UncertaintySpec(MonteCarloDistribution::UNIFORM, kInfinity), BugError);
}

// The record's equals(): the distribution, and the spreads under Double.compare.
TEST(UncertaintySpec, EqualityIsTheRecords)
{
    EXPECT_EQ(UncertaintySpec(MonteCarloDistribution::NORMAL, 0.1),
              UncertaintySpec(MonteCarloDistribution::NORMAL, 0.1));
    EXPECT_NE(UncertaintySpec(MonteCarloDistribution::NORMAL, 0.1),
              UncertaintySpec(MonteCarloDistribution::UNIFORM, 0.1));
    EXPECT_NE(UncertaintySpec(MonteCarloDistribution::NORMAL, 0.1),
              UncertaintySpec(MonteCarloDistribution::NORMAL, 0.2));
    EXPECT_NE(UncertaintySpec(MonteCarloDistribution::NORMAL, 0.0),
              UncertaintySpec(MonteCarloDistribution::NORMAL, -0.0));
    EXPECT_EQ(UncertaintySpec::none(), UncertaintySpec(MonteCarloDistribution::NORMAL, 0.0));
}

}  // namespace
