// MonteCarloSample, one run's sampled deviations (OpenRocket's core simulation/montecarlo/
// MonteCarloSample.java). No JUnit test exists for the class itself; Java's tests make samples
// with its constructor and nominal() (MonteCarloVariationListenerTest, MonteCarloResultTest),
// whose rules these tests check.

#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <map>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace
{

using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloSample;

/// Whether every variation of @p sample is +0.
[[nodiscard]] bool allVariationsArePositiveZero(const MonteCarloSample& sample)
{
    return std::ranges::all_of(sample.getVariations(), [](double variation) {
        return std::bit_cast<std::uint64_t>(variation) == 0;
    });
}

TEST(MonteCarloSample, TheNominalSampleIsRunZeroWithoutVariations)
{
    const MonteCarloSample nominal = MonteCarloSample::nominal(-17);
    EXPECT_EQ(nominal.getRunNumber(), 0);
    EXPECT_EQ(nominal.getSimulationSeed(), -17);
    EXPECT_TRUE(allVariationsArePositiveZero(nominal));
    EXPECT_EQ(nominal.getVariation(MonteCarloParameter::WIND_SPEED), 0.0);
}

// Java's getVariation(): getOrDefault(parameter, 0.0).
TEST(MonteCarloSample, AParameterNotGivenDoesNotVary)
{
    const MonteCarloSample sample(
        3, 42,
        {{MonteCarloParameter::TOTAL_MASS, 0.1}, {MonteCarloParameter::DEPLOYMENT_DELAY, -0.25}});
    EXPECT_EQ(sample.getRunNumber(), 3);
    EXPECT_EQ(sample.getSimulationSeed(), 42);
    EXPECT_EQ(sample.getVariation(MonteCarloParameter::TOTAL_MASS), 0.1);
    EXPECT_EQ(sample.getVariation(MonteCarloParameter::DEPLOYMENT_DELAY), -0.25);
    EXPECT_EQ(sample.getVariation(MonteCarloParameter::WIND_SPEED), 0.0);
    EXPECT_EQ(sample.getVariations().at(QtRocket::ordinal(MonteCarloParameter::TOTAL_MASS)), 0.1);
    EXPECT_TRUE(allVariationsArePositiveZero(
        MonteCarloSample(1, 0, std::map<MonteCarloParameter, double>{})));
}

TEST(MonteCarloSample, OfVariationsKeepsAllThirteen)
{
    MonteCarloSample::Variations variations{};
    for (std::size_t i = 0; i < variations.size(); ++i)
    {
        variations.at(i) = static_cast<double>(i) / 8;
    }
    const MonteCarloSample sample = MonteCarloSample::ofVariations(7, 13579, variations);
    EXPECT_EQ(sample.getRunNumber(), 7);
    EXPECT_EQ(sample.getSimulationSeed(), 13579);
    EXPECT_EQ(sample.getVariations(), variations);
    EXPECT_EQ(sample.getVariation(MonteCarloParameter::DEPLOYMENT_DELAY), 1.5);
}

}  // namespace
