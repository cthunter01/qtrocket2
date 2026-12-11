#include "QtRocket/plot/HistogramBins.h"

#include <cstddef>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

// The rules of JFreeChart's HistogramDataset and OpenRocket's MonteCarloMetricsPanel on small
// cases; HistogramBinsGolden (m7_chart_pins_golden_tests.cpp) compares many more with what
// JFreeChart itself gives.

namespace
{

using QtRocket::BugError;
using QtRocket::HistogramBins;
using QtRocket::Unit;
using QtRocket::UnitGroupId;
using Bin = HistogramBins::Bin;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// The counts of @p bins in order.
[[nodiscard]] std::vector<int> countsOf(const HistogramBins& bins)
{
    std::vector<int> counts;
    counts.reserve(bins.bins().size());
    for (const Bin& bin : bins.bins())
    {
        counts.push_back(bin.count);
    }
    return counts;
}

/// The values of @p values in the SI unit of distance (MonteCarloMetricsPanel converts each value
/// to the unit shown before it bins them).
[[nodiscard]] std::vector<double> inSiDistance(const std::vector<double>& values)
{
    const Unit&         unit = QtRocket::unitGroup(UnitGroupId::DISTANCE).getSIUnit();
    std::vector<double> converted;
    converted.reserve(values.size());
    for (const double value : values)
    {
        converted.push_back(unit.toUnit(value));
    }
    return converted;
}

TEST(HistogramBins, BinCountIsUsefulAndBounded)
{
    // Port of MonteCarloMetricsPanelTest.testHistogramBinCountIsUsefulAndBounded.
    EXPECT_EQ(5, HistogramBins::binsForSampleCount(2));
    EXPECT_EQ(10, HistogramBins::binsForSampleCount(100));
    EXPECT_EQ(50, HistogramBins::binsForSampleCount(100'000));
}

TEST(HistogramBins, AcceptsAZeroSpreadMetric)
{
    // Port of MonteCarloMetricsPanelTest.testHistogramAcceptsAZeroSpreadMetric (the flight times
    // in the SI unit of time, s, which is the value itself).
    const std::vector<double> values{10.0, 10.0, 10.0};
    const HistogramBins       dataset = HistogramBins::forMetric(values);

    double total = 0;
    for (const Bin& bin : dataset.bins())
    {
        total += bin.count;
    }
    EXPECT_EQ(3.0, total);
}

TEST(HistogramBins, UsesTheSelectedDisplayUnit)
{
    // Port of MonteCarloMetricsPanelTest.testHistogramUsesTheSelectedDisplayUnit: the values are
    // binned in the unit shown (here the SI unit of distance). A HistogramBins is the dataset's
    // one series (assertEquals(1, dataset.getSeriesCount())).
    const HistogramBins dataset = HistogramBins::forMetric(inSiDistance({100.0, 200.0}));

    ASSERT_FALSE(dataset.bins().empty());
    EXPECT_TRUE(dataset.bins().front().middle() >= 100.0);
    EXPECT_TRUE(dataset.bins().back().middle() <= 200.0);
}

TEST(HistogramBins, TheLastBinEndsAtTheMaximumItself)
{
    // {1, 2, 3, 4} in five bins of 0.6: the edges are 1 + (i + 1) * 0.6, the last one 4.
    const std::vector<double> values{1, 2, 3, 4};
    const HistogramBins       bins = HistogramBins::overValues(values, 5);
    ASSERT_EQ(bins.bins().size(), 5U);
    EXPECT_EQ(bins.binWidth(), 0.6);
    EXPECT_EQ(bins.bins()[0], (Bin{.start = 1.0, .end = 1.0 + (1 * 0.6), .count = 1}));
    EXPECT_EQ(bins.bins()[1].start, bins.bins()[0].end);
    EXPECT_EQ(bins.bins()[3].end, 1.0 + (4 * 0.6));
    EXPECT_EQ(bins.bins()[4].start, 1.0 + (4 * 0.6));
    EXPECT_EQ(bins.bins()[4].end, 4.0);
    EXPECT_EQ(countsOf(bins), (std::vector<int>{1, 1, 0, 1, 1}));
    EXPECT_EQ(bins.valueCount(), 4U);
    EXPECT_EQ(bins.minimum(), 1.0);
    EXPECT_EQ(bins.maximum(), 4.0);
}

TEST(HistogramBins, AValueOnAnEdgeGoesByItsFractionOfTheRange)
{
    // 0 to 10 in five bins: a value on an inner edge starts the bin above it, the maximum is in
    // the last bin.
    const std::vector<double> values{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    EXPECT_EQ(countsOf(HistogramBins::overValues(values, 5)), (std::vector<int>{2, 2, 2, 2, 3}));
    // One bin holds everything.
    EXPECT_EQ(countsOf(HistogramBins::overValues(values, 1)), (std::vector<int>{11}));
}

TEST(HistogramBins, AGivenRangeHoldsTheValuesOutsideItAtItsEnds)
{
    // Below the minimum: bin 0; at or above the maximum, and NaN: the last bin.
    const std::vector<double> values{-5, 0, 5, 9.999, 10, 15, kNaN};
    const HistogramBins       bins(values, 4, 0.0, 10.0);
    EXPECT_EQ(countsOf(bins), (std::vector<int>{2, 0, 1, 4}));
    // No values over a given range: empty bins, as in Java.
    EXPECT_EQ(countsOf(HistogramBins({}, 2, 0.0, 1.0)), (std::vector<int>{0, 0}));
}

TEST(HistogramBins, TheValuesOwnRangeSkipsTheNaNs)
{
    const std::vector<double> values{1, kNaN, 2, 3};
    const HistogramBins       bins = HistogramBins::overValues(values, 2);
    EXPECT_EQ(bins.minimum(), 1.0);
    EXPECT_EQ(bins.maximum(), 3.0);
    // The NaN is in the last bin.
    EXPECT_EQ(countsOf(bins), (std::vector<int>{1, 3}));
}

TEST(HistogramBins, AMetricsZeroSpreadIsPadded)
{
    // max(1e-9, |10| * 0.01) on both sides; the values are in the middle one of five bins.
    const std::vector<double> ten{10, 10, 10};
    const HistogramBins       padded = HistogramBins::forMetric(ten);
    EXPECT_EQ(padded.minimum(), 10.0 - 0.1);
    EXPECT_EQ(padded.maximum(), 10.0 + 0.1);
    EXPECT_EQ(countsOf(padded), (std::vector<int>{0, 0, 3, 0, 0}));
    // At zero, the smallest padding.
    const std::vector<double> zero{0.0};
    EXPECT_EQ(HistogramBins::forMetric(zero).minimum(), -1.0e-9);
    EXPECT_EQ(HistogramBins::forMetric(zero).maximum(), 1.0e-9);
    // A NaN makes Java's extremes NaN, so the spread is not zero: the values' own range.
    const std::vector<double> withNaN{2, 2, kNaN};
    EXPECT_EQ(HistogramBins::forMetric(withNaN).minimum(), 2.0);
    EXPECT_EQ(HistogramBins::forMetric(withNaN).maximum(), 2.0);
}

TEST(HistogramBins, AnInfiniteMaximumMakesInfiniteBins)
{
    // As JFreeChart: the width is infinite, every finite value in bin 0 and the infinity in the
    // last bin (which OpenRocket's chart then cannot draw).
    const std::vector<double> values{1, 2, kInfinity};
    const HistogramBins       bins = HistogramBins::forMetric(values);
    EXPECT_EQ(bins.binWidth(), kInfinity);
    EXPECT_EQ(countsOf(bins), (std::vector<int>{2, 0, 0, 0, 1}));
}

TEST(HistogramBins, NoBinsOrNoValuesAreBugs)
{
    const std::vector<double> values{1, 2};
    EXPECT_THROW(static_cast<void>(HistogramBins(values, 0, 0.0, 1.0)), BugError);
    EXPECT_THROW(static_cast<void>(HistogramBins::overValues(values, 0)), BugError);
    EXPECT_THROW(static_cast<void>(HistogramBins::overValues({}, 5)), BugError);
    EXPECT_THROW(static_cast<void>(HistogramBins::forMetric({})), BugError);
}

TEST(HistogramBins, ABinThatStartsAboveItsEndIsABug)
{
    // JFreeChart's HistogramBin refuses a start above the end ("HistogramBin():  startBoundary >
    // endBoundary."): a given minimum above the maximum, and values that are all NaN, whose range
    // stays at Double.MAX_VALUE and -Double.MAX_VALUE.
    const std::vector<double> values{1, 2};
    EXPECT_THROW(static_cast<void>(HistogramBins(values, 3, 5.0, 1.0)), BugError);
    EXPECT_THROW(static_cast<void>(HistogramBins(values, 1, 5.0, 1.0)), BugError);
    const std::vector<double> allNaN{kNaN, kNaN, kNaN};
    EXPECT_THROW(static_cast<void>(HistogramBins::forMetric(allNaN)), BugError);
    const std::vector<double> oneNaN{kNaN};
    EXPECT_THROW(static_cast<void>(HistogramBins::overValues(oneNaN, 3)), BugError);
    // A NaN or infinite boundary is no error (Java's comparison is false for a NaN): a NaN among
    // the values, an infinite minimum, and an empty range.
    const std::vector<double> someNaN{kNaN, 1, 2};
    EXPECT_EQ(HistogramBins::forMetric(someNaN).bins().size(), 5U);
    const std::vector<double> negativeInfinity{-kInfinity, 1};
    const HistogramBins       infinite = HistogramBins::forMetric(negativeInfinity);
    EXPECT_EQ(infinite.minimum(), -kInfinity);
    EXPECT_EQ(countsOf(infinite), (std::vector<int>{1, 0, 0, 0, 1}));
    EXPECT_EQ(countsOf(HistogramBins(values, 2, 1.0, 1.0)), (std::vector<int>{0, 2}));
}

TEST(HistogramBins, TheBinCountGrowsWithTheSquareRootOfTheSampleCount)
{
    EXPECT_EQ(HistogramBins::binsForSampleCount(-1), 5);
    EXPECT_EQ(HistogramBins::binsForSampleCount(0), 5);
    EXPECT_EQ(HistogramBins::binsForSampleCount(25), 5);
    EXPECT_EQ(HistogramBins::binsForSampleCount(26), 6);
    EXPECT_EQ(HistogramBins::binsForSampleCount(2401), 49);
    EXPECT_EQ(HistogramBins::binsForSampleCount(2402), 50);
    EXPECT_EQ(HistogramBins::binsForSampleCount(std::numeric_limits<int>::max()), 50);
    // A metric's histogram counts its values: 25 ones and a two.
    std::vector<double> spread(25, 1.0);
    spread.push_back(2.0);
    EXPECT_EQ(HistogramBins::forMetric(spread).bins().size(), std::size_t{6});
}

}  // namespace
