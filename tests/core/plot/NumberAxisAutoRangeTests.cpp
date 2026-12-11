#include "QtRocket/plot/NumberAxisAutoRange.h"

#include <limits>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/util/BugError.h"

// The rules of JFreeChart's NumberAxis.autoAdjustRange() on small cases;
// NumberAxisAutoRangeGolden (m7_chart_pins_golden_tests.cpp) compares many more with what
// JFreeChart itself gives (each value here is a line of its table too).

namespace
{

using QtRocket::BoxAndWhiskerStatistics;
using QtRocket::BugError;
using QtRocket::HistogramBins;
using QtRocket::NumberAxisAutoRange;
using Range     = NumberAxisAutoRange::Range;
using RangeType = NumberAxisAutoRange::RangeType;
using Settings  = NumberAxisAutoRange::Settings;

constexpr double kInfinity = std::numeric_limits<double>::infinity();

[[nodiscard]] Range autoRange(double lower, double upper, const Settings& settings = Settings{})
{
    return NumberAxisAutoRange::autoRange(Range{.lower = lower, .upper = upper}, settings);
}

TEST(NumberAxisAutoRange, AddsFivePercentAndIncludesZero)
{
    // The scout's probe: the optimizer's one-dimensional y axis over [90, 120] is [0, 126].
    EXPECT_EQ(autoRange(90.0, 120.0), (Range{.lower = 0.0, .upper = 126.0}));
    EXPECT_EQ(autoRange(-5.0, -4.0), (Range{.lower = -5.25, .upper = 0.0}));
    EXPECT_EQ(autoRange(-3.0, 7.0), (Range{.lower = -3.5, .upper = 7.5}));
    // Without data: [0, 1] widened.
    EXPECT_EQ(NumberAxisAutoRange::autoRange(std::nullopt), (Range{.lower = 0.0, .upper = 1.05}));
}

TEST(NumberAxisAutoRange, AStickyZeroStopsTheMarginAtZero)
{
    const Settings noZero{.includesZero = false};
    EXPECT_EQ(autoRange(4.0, 5.0, noZero), (Range{.lower = 3.95, .upper = 5.05}));
    // 0.5 - 0.475 stays above zero; 0.1 - 0.495 stops at it.
    EXPECT_EQ(autoRange(0.5, 10.0, noZero).lower, 0.5 - (0.05 * 9.5));
    EXPECT_EQ(autoRange(0.1, 10.0, noZero).lower, 0.0);
    EXPECT_EQ(autoRange(-10.0, -0.1, noZero).upper, 0.0);
    // Without a sticky zero the margin crosses it.
    const Settings notSticky{.includesZero = false, .stickyZero = false};
    EXPECT_EQ(autoRange(0.1, 10.0, notSticky).lower, 0.1 - (0.05 * 9.9));
}

TEST(NumberAxisAutoRange, ARangeShorterThanTheMinimumIsWidened)
{
    // A flat range at zero widens by half of 1e-8 on each side; the margins of a zero range add
    // nothing.
    EXPECT_EQ(autoRange(0.0, 0.0), (Range{.lower = -5.0e-9, .upper = 5.0e-9}));
    // A flat range elsewhere: the width is lost in the last place, so each end moves by a tenth.
    const Settings noZero{.includesZero = false};
    EXPECT_EQ(autoRange(1.0e300, 1.0e300, noZero),
              (Range{.lower = 1.0e300 - (1.0e300 / 10.0), .upper = 1.0e300 + (1.0e300 / 10.0)}));
    // A larger minimum size: [4.5, 5.5] before the margins, which take 5 % of the empty range.
    const Settings two{.includesZero = false, .minimumSize = 2.0};
    EXPECT_EQ(autoRange(5.0, 5.0, two), (Range{.lower = 4.0, .upper = 6.0}));
    // A positive range is shifted to start at zero.
    const Settings positive{
        .includesZero = false, .rangeType = RangeType::POSITIVE, .minimumSize = 2.0};
    EXPECT_EQ(autoRange(0.25, 1.25, positive), (Range{.lower = 0.0, .upper = 2.05}));
}

TEST(NumberAxisAutoRange, TheMarginsCanDiffer)
{
    const Settings margins{.includesZero = false, .lowerMargin = 0.1, .upperMargin = 0.2};
    EXPECT_EQ(autoRange(-3.0, 7.0, margins), (Range{.lower = -4.0, .upper = 9.0}));
    const Settings none{.includesZero = false, .lowerMargin = 0.0, .upperMargin = 0.0};
    EXPECT_EQ(autoRange(-3.0, 7.0, none), (Range{.lower = -3.0, .upper = 7.0}));
}

TEST(NumberAxisAutoRange, AFixedAutoRangeEndsAtTheUpperEnd)
{
    const Settings fixed{.includesZero = false, .fixedAutoRange = 5.0};
    EXPECT_EQ(autoRange(1.0, 2.0, fixed), (Range{.lower = -3.0, .upper = 2.0}));
    // Lost in the last place of the upper end: Java's setRange() refuses the empty range.
    EXPECT_THROW(static_cast<void>(autoRange(1.0e300, 1.0e300, fixed)), BugError);
}

TEST(NumberAxisAutoRange, InfiniteDataGivesAnInfiniteRange)
{
    EXPECT_EQ(autoRange(-kInfinity, kInfinity), (Range{.lower = -kInfinity, .upper = kInfinity}));
    EXPECT_EQ(autoRange(3.0, kInfinity), (Range{.lower = 0.0, .upper = kInfinity}));
}

TEST(NumberAxisAutoRange, AMinimumSizeThatIsNotPositiveIsABug)
{
    EXPECT_THROW(static_cast<void>(autoRange(1.0, 2.0, Settings{.minimumSize = 0.0})), BugError);
}

TEST(NumberAxisAutoRange, TheMetricHistogramsAxes)
{
    // {100, 110, 120} in five bins of 4 from 100 to 120: x is [99, 121] (5 % of 20 on each side),
    // y [0, 1.05] (one value in each of three bins, zero included).
    const std::vector<double> values{100, 110, 120};
    const HistogramBins       bins = HistogramBins::forMetric(values);
    EXPECT_EQ(NumberAxisAutoRange::histogramDomainBounds(bins),
              (Range{.lower = 100.0, .upper = 120.0}));
    EXPECT_EQ(NumberAxisAutoRange::histogramDomainRange(bins),
              (Range{.lower = 99.0, .upper = 121.0}));
    EXPECT_EQ(NumberAxisAutoRange::histogramCountRange(bins), (Range{.lower = 0.0, .upper = 1.05}));
    // Only the bins whose middle lies in the x axis' range count.
    EXPECT_EQ(
        NumberAxisAutoRange::histogramCountBounds(bins, Range{.lower = 100.0, .upper = 103.0}),
        (Range{.lower = 1.0, .upper = 1.0}));
    EXPECT_EQ(
        NumberAxisAutoRange::histogramCountBounds(bins, Range{.lower = 104.0, .upper = 107.0}),
        (Range{.lower = 0.0, .upper = 0.0}));
    EXPECT_EQ(
        NumberAxisAutoRange::histogramCountBounds(bins, Range{.lower = 200.0, .upper = 300.0}),
        std::nullopt);
}

TEST(NumberAxisAutoRange, TheBoxPlotsValueAxisSpansTheWhiskersNotTheOutliers)
{
    // The whiskers end at 1 and 9; the mild outlier 17 is not in the range.
    const BoxAndWhiskerStatistics statistics(std::vector<double>{1, 2, 3, 4, 5, 6, 7, 8, 9, 17});
    EXPECT_EQ(NumberAxisAutoRange::boxValueBounds(statistics), (Range{.lower = 1.0, .upper = 9.0}));
    EXPECT_EQ(NumberAxisAutoRange::boxValueRange(statistics),
              (Range{.lower = 1.0 - (0.05 * 8.0), .upper = 9.0 + (0.05 * 8.0)}));
    // No values: no data, the default range.
    const BoxAndWhiskerStatistics none(std::vector<double>{});
    EXPECT_EQ(NumberAxisAutoRange::boxValueBounds(none), std::nullopt);
    EXPECT_EQ(NumberAxisAutoRange::boxValueRange(none), (Range{.lower = 0.0, .upper = 1.05}));
}

}  // namespace
