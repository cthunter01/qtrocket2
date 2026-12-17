// MetricStatistics, the statistics of one scalar output of a landing-dispersion analysis
// (OpenRocket's core simulation/montecarlo/MetricStatistics.java). Ports MetricStatisticsTest (3
// tests; Java's IllegalArgumentException is a BugError here) and pins the values OpenRocket gives
// for fixed values (the probe tools/openrocket-probes/monte-carlo-statistics, its METRIC lines;
// the scout's nine values are the M7 Monte Carlo scout's statistics pins). Every value comes from
// + - * / and sqrt alone, so every pin is exact (O-M7-10).

#include "QtRocket/simulation/montecarlo/MetricStatistics.h"

#include <cmath>
#include <format>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"

namespace
{

using QtRocket::BugError;
using QtRocket::MetricStatistics;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// Whether @p value is @p expected with the same sign (a zero's sign included).
[[nodiscard]] testing::AssertionResult isSignedValue(double value, double expected)
{
    if (value == expected && std::signbit(value) == std::signbit(expected))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << std::format("{} is not {}", value, expected);
}

/// The message of the BugError @p call throws ("BUG: <message> (<file>:<line>)"), or "no
/// exception".
[[nodiscard]] std::string metricBugMessage(const std::function<void()>& call)
{
    try
    {
        call();
    }
    catch (const BugError& error)
    {
        return error.what();
    }
    return "no exception";
}

/// metricBugMessage() of MetricStatistics::from(@p values).
[[nodiscard]] std::string fromBug(const std::vector<double>& values)
{
    return metricBugMessage([&values] { static_cast<void>(MetricStatistics::from(values)); });
}

/// metricBugMessage() of @p statistics' getQuantile(@p probability).
[[nodiscard]] std::string quantileBug(const MetricStatistics& statistics, double probability)
{
    return metricBugMessage(
        [&statistics, probability] { static_cast<void>(statistics.getQuantile(probability)); });
}

/// MetricStatistics::from() of a list (Java: from(List.of(...))).
[[nodiscard]] MetricStatistics statisticsOf(const std::vector<double>& values)
{
    return MetricStatistics::from(values);
}

}  // namespace

// Port of MetricStatisticsTest.testDescriptiveStatisticsAndNearestRankQuantiles.
TEST(MetricStatistics, DescriptiveStatisticsAndNearestRankQuantiles)
{
    const MetricStatistics statistics = statisticsOf({5.0, 1.0, 4.0, 2.0, 3.0});

    EXPECT_EQ(statistics.getSampleCount(), 5);
    EXPECT_EQ(statistics.getMinimum(), 1.0);
    EXPECT_EQ(statistics.getMaximum(), 5.0);
    EXPECT_EQ(statistics.getMean(), 3.0);
    EXPECT_EQ(statistics.getMedian(), 3.0);
    EXPECT_NEAR(statistics.getStandardDeviation(), std::sqrt(2.5), 1.0e-12);
    EXPECT_EQ(statistics.getQuantile(0.05), 1.0);
    EXPECT_EQ(statistics.getQuantile(0.95), 5.0);
}

// Port of MetricStatisticsTest.testNonFiniteValuesAreIgnored.
TEST(MetricStatistics, NonFiniteValuesAreIgnored)
{
    const MetricStatistics statistics = statisticsOf({kNaN, 2.0, kInfinity, 4.0});

    EXPECT_EQ(statistics.getSampleCount(), 2);
    EXPECT_EQ(statistics.getMean(), 3.0);
    EXPECT_THROW(static_cast<void>(statisticsOf({kNaN})), BugError);
}

// Port of MetricStatisticsTest.testEvenSampleMedianAveragesTheMiddleValues.
TEST(MetricStatistics, EvenSampleMedianAveragesTheMiddleValues)
{
    const MetricStatistics statistics = statisticsOf({1.0, 2.0, 4.0, 8.0});

    EXPECT_EQ(statistics.getMedian(), 3.0);
    EXPECT_EQ(statistics.getQuantile(0.5), 2.0);
}

// The scout's nine values (a NaN and an infinity among them), exactly as OpenRocket gives them;
// the probe's "METRIC scout".
TEST(MetricStatistics, TheScoutsValuesAreOpenRockets)
{
    const MetricStatistics statistics =
        statisticsOf({310.5, 298.25, kNaN, 305.0, 301.75, 299.5, 312.0, kInfinity, 300.0});
    EXPECT_EQ(statistics.getSampleCount(), 7);
    EXPECT_EQ(statistics.getMinimum(), 298.25);
    EXPECT_EQ(statistics.getMaximum(), 312.0);
    EXPECT_EQ(statistics.getMean(), 303.85714285714283);
    EXPECT_EQ(statistics.getMedian(), 301.75);
    EXPECT_EQ(statistics.getStandardDeviation(), 5.499729430574181);
    EXPECT_EQ(statistics.getQuantile(0.05), 298.25);
    EXPECT_EQ(statistics.getQuantile(0.95), 312.0);
    EXPECT_EQ(statistics.getQuantile(0.5), 301.75);
    EXPECT_EQ(statistics.getQuantile(1.0), 312.0);
}

// The pins of MetricStatisticsTest's own lists, exact where Java's test has a tolerance; the
// probe's "METRIC five", "finite" and "even".
TEST(MetricStatistics, TheTestsListsAreOpenRockets)
{
    EXPECT_EQ(statisticsOf({5.0, 1.0, 4.0, 2.0, 3.0}).getStandardDeviation(), 1.5811388300841898);
    const MetricStatistics finite = statisticsOf({kNaN, 2.0, kInfinity, 4.0});
    EXPECT_EQ(finite.getMedian(), 3.0);
    EXPECT_EQ(finite.getStandardDeviation(), 1.4142135623730951);
    EXPECT_EQ(finite.getQuantile(0.5), 2.0);
    const MetricStatistics even = statisticsOf({1.0, 2.0, 4.0, 8.0});
    EXPECT_EQ(even.getMean(), 3.75);
    EXPECT_EQ(even.getStandardDeviation(), 3.095695936834452);
}

// The values are sorted in Java's Double.compareTo order, -0.0 before 0.0: the minimum is -0.0,
// the quantiles below the middle are -0.0, and the median -0.0 + (0.0 - -0.0) / 2 is +0.0; the
// probe's "METRIC zeros".
TEST(MetricStatistics, NegativeZeroSortsBeforeZero)
{
    const MetricStatistics statistics = statisticsOf({0.0, -0.0, 0.0, -0.0});
    EXPECT_EQ(statistics.getSampleCount(), 4);
    EXPECT_TRUE(isSignedValue(statistics.getMinimum(), -0.0));
    EXPECT_TRUE(isSignedValue(statistics.getMaximum(), 0.0));
    EXPECT_TRUE(isSignedValue(statistics.getMean(), 0.0));
    EXPECT_TRUE(isSignedValue(statistics.getMedian(), 0.0));
    EXPECT_TRUE(isSignedValue(statistics.getStandardDeviation(), 0.0));
    EXPECT_TRUE(isSignedValue(statistics.getQuantile(0.25), -0.0));
    EXPECT_TRUE(isSignedValue(statistics.getQuantile(0.5), -0.0));
    EXPECT_TRUE(isSignedValue(statistics.getQuantile(0.75), 0.0));
    EXPECT_TRUE(isSignedValue(statistics.getQuantile(1.0), 0.0));
}

// A single finite value among infinities and NaNs: its standard deviation is 0 (n - 1 would be
// 0), every quantile is the value; the probe's "METRIC single".
TEST(MetricStatistics, ASingleFiniteValueHasNoSpread)
{
    const MetricStatistics statistics = statisticsOf({-kInfinity, 7.5, kNaN});
    EXPECT_EQ(statistics.getSampleCount(), 1);
    EXPECT_EQ(statistics.getMinimum(), 7.5);
    EXPECT_EQ(statistics.getMaximum(), 7.5);
    EXPECT_EQ(statistics.getMean(), 7.5);
    EXPECT_EQ(statistics.getMedian(), 7.5);
    EXPECT_TRUE(isSignedValue(statistics.getStandardDeviation(), 0.0));
    EXPECT_EQ(statistics.getQuantile(0.01), 7.5);
    EXPECT_EQ(statistics.getQuantile(1.0), 7.5);
}

// The sums run over the sorted values, as Java's: of 1e16, 1, -1e16, 1 the sum is 0 in sorted
// order (-1e16 + 1 rounds back to -1e16, twice), where the order given would sum to 1 (a mean of
// 0.25); the probe's "METRIC order".
TEST(MetricStatistics, TheSumsRunInSortedOrder)
{
    const MetricStatistics statistics = statisticsOf({1e16, 1.0, -1e16, 1.0});
    EXPECT_EQ(statistics.getMinimum(), -1e16);
    EXPECT_EQ(statistics.getMaximum(), 1e16);
    EXPECT_TRUE(isSignedValue(statistics.getMean(), 0.0));
    EXPECT_EQ(statistics.getMedian(), 1.0);
    EXPECT_EQ(statistics.getStandardDeviation(), 8.16496580927726E15);
    EXPECT_EQ(statistics.getQuantile(0.5), 1.0);
}

// Ten values: the nearest rank takes ceil(p * count) of the product as computed in doubles (0.3 *
// 10 is 3, 0.30000000000000004 * 10 a little above it), a tiny probability the smallest value;
// the probe's "METRIC ten".
TEST(MetricStatistics, TenValuesAreOpenRockets)
{
    const MetricStatistics statistics =
        statisticsOf({9.0, -1.5, 3.25, 7.0, 0.1, 2.2, -4.0, 5.5, 8.75, 6.0});
    EXPECT_EQ(statistics.getSampleCount(), 10);
    EXPECT_EQ(statistics.getMinimum(), -4.0);
    EXPECT_EQ(statistics.getMaximum(), 9.0);
    EXPECT_EQ(statistics.getMean(), 3.63);
    EXPECT_EQ(statistics.getMedian(), 4.375);
    EXPECT_EQ(statistics.getStandardDeviation(), 4.40587990959556);
    EXPECT_EQ(statistics.getQuantile(0.1), -4.0);
    EXPECT_EQ(statistics.getQuantile(0.3), 0.1);
    EXPECT_EQ(statistics.getQuantile(0.30000000000000004), 2.2);
    EXPECT_EQ(statistics.getQuantile(0.7), 6.0);
    EXPECT_EQ(statistics.getQuantile(1e-300), -4.0);
}

// Java's IllegalArgumentExceptions, with their messages, are BugErrors: no value, no finite
// value, a probability outside (0, 1] (NaN included).
TEST(MetricStatistics, RefusalsAreBugsWithJavasMessages)
{
    using testing::StartsWith;
    const std::string noValue = "BUG: At least one finite value is required (";
    EXPECT_THAT(fromBug({}), StartsWith(noValue));
    EXPECT_THAT(fromBug({kNaN}), StartsWith(noValue));
    EXPECT_THAT(fromBug({kInfinity, -kInfinity}), StartsWith(noValue));

    const MetricStatistics statistics  = statisticsOf({1.0, 2.0});
    const std::string      probability = "BUG: Probability must be in the range (0, 1] (";
    EXPECT_THAT(quantileBug(statistics, 0), StartsWith(probability));
    EXPECT_THAT(quantileBug(statistics, kNaN), StartsWith(probability));
    EXPECT_THAT(quantileBug(statistics, 1.0000000000000002), StartsWith(probability));
    EXPECT_EQ(quantileBug(statistics, 1.0), "no exception");
}
