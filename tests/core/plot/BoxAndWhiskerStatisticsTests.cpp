#include "QtRocket/plot/BoxAndWhiskerStatistics.h"

#include <cmath>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"

// The rules of JFreeChart's BoxAndWhiskerCalculator on small cases;
// BoxAndWhiskerStatisticsGolden (m7_chart_pins_golden_tests.cpp) compares many more with what
// JFreeChart itself gives.

namespace
{

using QtRocket::BoxAndWhiskerStatistics;
using QtRocket::Unit;
using QtRocket::UnitGroupId;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

TEST(BoxAndWhiskerStatistics, UsesDisplayValues)
{
    // Port of MonteCarloMetricsPanelTest.testBoxPlotUsesDisplayValues: the values in the unit
    // shown (the SI unit of distance), the box of the row "Apogee" and the column "Rocket".
    const Unit&         unit = QtRocket::unitGroup(UnitGroupId::DISTANCE).getSIUnit();
    std::vector<double> displayValues;
    displayValues.reserve(3);
    for (const double value : {100.0, 110.0, 120.0})
    {
        displayValues.push_back(unit.toUnit(value));
    }
    const BoxAndWhiskerStatistics dataset(displayValues);

    EXPECT_EQ(110.0, dataset.getMedian());
    EXPECT_EQ(100.0, dataset.getMinRegularValue());
    EXPECT_EQ(120.0, dataset.getMaxRegularValue());
}

TEST(BoxAndWhiskerStatistics, QuartilesAreTukeysHinges)
{
    // The medians of the halves, the middle value in both for an odd count (rocketplot's
    // BoxStatistics::fromValues() takes R-7 quantiles: 1.75 and 3.25 for {1, 2, 3, 4}).
    const BoxAndWhiskerStatistics even(std::vector<double>{1, 2, 3, 4});
    EXPECT_EQ(even.getQ1(), 1.5);
    EXPECT_EQ(even.getQ3(), 3.5);
    EXPECT_EQ(even.getMedian(), 2.5);
    EXPECT_EQ(even.getMean(), 2.5);

    const BoxAndWhiskerStatistics odd(std::vector<double>{3, 1, 2});
    EXPECT_EQ(odd.getQ1(), 1.5);
    EXPECT_EQ(odd.getQ3(), 2.5);
    EXPECT_EQ(odd.getMedian(), 2.0);

    const BoxAndWhiskerStatistics single(std::vector<double>{5});
    EXPECT_EQ(single.getQ1(), 5.0);
    EXPECT_EQ(single.getQ3(), 5.0);
    EXPECT_EQ(single.getMedian(), 5.0);
    EXPECT_EQ(single.getMinOutlier(), 5.0);
    EXPECT_EQ(single.getMaxOutlier(), 5.0);
}

TEST(BoxAndWhiskerStatistics, OutliersBeyondOneAndAHalfRanges)
{
    // q1 3, q3 8, iqr 5: 17 lies beyond 15.5 but within the far-out fence 18, so it is both an
    // outlier and the outlier extreme; the whisker ends at 9.
    const BoxAndWhiskerStatistics mild(std::vector<double>{1, 2, 3, 4, 5, 6, 7, 8, 9, 17});
    EXPECT_EQ(mild.getQ1(), 3.0);
    EXPECT_EQ(mild.getQ3(), 8.0);
    EXPECT_EQ(mild.getOutliers(), std::vector<double>{17.0});
    EXPECT_EQ(mild.getMaxRegularValue(), 9.0);
    EXPECT_EQ(mild.getMaxOutlier(), 17.0);
    EXPECT_EQ(mild.getMinOutlier(), 1.0);

    // q1 3.5, q3 8.5: 40 and 100 lie beyond the far-out fence 18.5, so the outlier extreme stays
    // at the regular one.
    const BoxAndWhiskerStatistics far(std::vector<double>{100, 1, 2, 3, 4, 5, 6, 7, 8, 9, 40});
    EXPECT_EQ(far.getOutliers(), (std::vector<double>{40.0, 100.0}));
    EXPECT_EQ(far.getMaxRegularValue(), 9.0);
    EXPECT_EQ(far.getMaxOutlier(), 9.0);
    EXPECT_EQ(far.getMedian(), 6.0);
}

TEST(BoxAndWhiskerStatistics, DropsTheNaNs)
{
    const BoxAndWhiskerStatistics statistics(std::vector<double>{1, 2, kNaN, 3});
    EXPECT_EQ(statistics.getValueCount(), 3U);
    EXPECT_EQ(statistics.getMean(), 2.0);
    EXPECT_EQ(statistics.getMedian(), 2.0);
}

TEST(BoxAndWhiskerStatistics, NoValuesGiveNaNsAndInfiniteExtremes)
{
    const BoxAndWhiskerStatistics none(std::vector<double>{kNaN});
    EXPECT_EQ(none.getValueCount(), 0U);
    EXPECT_TRUE(std::isnan(none.getMean()));
    EXPECT_TRUE(std::isnan(none.getMedian()));
    EXPECT_TRUE(std::isnan(none.getQ1()));
    EXPECT_TRUE(std::isnan(none.getQ3()));
    EXPECT_EQ(none.getMinRegularValue(), kInfinity);
    EXPECT_EQ(none.getMaxRegularValue(), -kInfinity);
    EXPECT_EQ(none.getMinOutlier(), kInfinity);
    EXPECT_EQ(none.getMaxOutlier(), -kInfinity);
    EXPECT_TRUE(none.getOutliers().empty());
}

TEST(BoxAndWhiskerStatistics, SortsMinusZeroBeforeZero)
{
    // Double.compareTo: -0.0 is the smaller, so it is the lower quartile and the lowest regular
    // value; the sum in sorted order is 0.0.
    const BoxAndWhiskerStatistics zeros(std::vector<double>{0.0, -0.0});
    EXPECT_TRUE(std::signbit(zeros.getQ1()));
    EXPECT_FALSE(std::signbit(zeros.getQ3()));
    EXPECT_TRUE(std::signbit(zeros.getMinRegularValue()));
    EXPECT_FALSE(std::signbit(zeros.getMaxRegularValue()));
    EXPECT_FALSE(std::signbit(zeros.getMean()));
}

}  // namespace
