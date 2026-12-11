#include "QtRocket/simulation/customexpression/FlightColumnInterpolator.h"

// Tests of the interpolation of a flight's column over its time, as OpenRocket's
// LinearInterpolator(time, data) interpolates (a TreeMap of the points): held outside the
// points, the last row of a time kept, the times sorted where they are not in order, and nothing
// where Java's TreeMap throws. util/LinearInterpolator, which ports the same Java class, agrees
// with it wherever Java gives a value.

#include <limits>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/LinearInterpolator.h"

namespace
{

using QtRocket::FlightColumnInterpolator;
using QtRocket::LinearInterpolator;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

TEST(FlightColumnInterpolator, InterpolatesBetweenThePointsAndHoldsOutside)
{
    const std::vector<double>      time{0.0, 1.0, 2.0};
    const std::vector<double>      data{10.0, 20.0, 40.0};
    const FlightColumnInterpolator interpolator(time, data);
    EXPECT_EQ(interpolator.valueAt(1.0), 20.0);
    EXPECT_EQ(interpolator.valueAt(0.5), 15.0);
    EXPECT_EQ(interpolator.valueAt(1.25), 25.0);
    EXPECT_EQ(interpolator.valueAt(-1.0), 10.0);
    EXPECT_EQ(interpolator.valueAt(3.0), 40.0);
    // NaN is after every number in Java's order: the last value.
    EXPECT_EQ(interpolator.valueAt(kNaN), 40.0);
}

// A TreeMap keeps one point per time, the value of the last put (the last row of that time).
TEST(FlightColumnInterpolator, TheLastRowOfATimeCounts)
{
    const std::vector<double>      time{0.0, 1.0, 1.0, 1.0, 2.0};
    const std::vector<double>      data{0.0, 5.0, 6.0, 10.0, 20.0};
    const FlightColumnInterpolator interpolator(time, data);
    EXPECT_EQ(interpolator.valueAt(1.0), 10.0);
    EXPECT_EQ(interpolator.valueAt(0.5), 5.0);
    EXPECT_EQ(interpolator.valueAt(1.5), 15.0);
}

// Times out of order are sorted, the rows of one time in their order.
TEST(FlightColumnInterpolator, TimesOutOfOrderAreSorted)
{
    const std::vector<double>      time{2.0, 0.0, 1.0, 0.0};
    const std::vector<double>      data{40.0, 10.0, 20.0, 12.0};
    const FlightColumnInterpolator interpolator(time, data);
    EXPECT_EQ(interpolator.valueAt(0.0), 12.0);
    EXPECT_EQ(interpolator.valueAt(0.5), 16.0);
    EXPECT_EQ(interpolator.valueAt(1.5), 30.0);
    EXPECT_EQ(interpolator.valueAt(5.0), 40.0);
}

// Where Java's TreeMap throws: no points (IllegalStateException), and -0.0 before a first point
// at 0.0, as subMap(0.0, -0.0) refuses its bounds (IllegalArgumentException).
TEST(FlightColumnInterpolator, NothingWhereJavaThrows)
{
    const std::vector<double> none;
    EXPECT_EQ(FlightColumnInterpolator(none, none).valueAt(1.0), std::nullopt);

    const std::vector<double>      time{0.0, 1.0};
    const std::vector<double>      data{10.0, 20.0};
    const FlightColumnInterpolator interpolator(time, data);
    EXPECT_EQ(interpolator.valueAt(-0.0), std::nullopt);
    // A first point at -0.0 is no problem for 0.0, which lies after it.
    const std::vector<double> negativeZero{-0.0, 1.0};
    EXPECT_EQ(FlightColumnInterpolator(negativeZero, data).valueAt(0.0), 10.0);
    EXPECT_EQ(FlightColumnInterpolator(negativeZero, data).valueAt(-0.0), 10.0);
}

// util/LinearInterpolator ports the same class with a std::map: both give the same bits at
// every point Java gives a value for.
TEST(FlightColumnInterpolator, AgreesWithLinearInterpolator)
{
    const std::vector<double>      time{0.0, 0.05, 0.1, 0.1, 0.15000000000000002, 0.2, 0.3, 0.7};
    const std::vector<double>      data{0.0, 0.3, 1.1, 1.2, 2.5182818, -4.0, 1e-9, 12.5};
    const FlightColumnInterpolator interpolator(time, data);
    const LinearInterpolator       reference(time, data);
    for (int i = 0; i < 80; ++i)
    {
        const double x = -0.1 + (0.0123 * i);
        EXPECT_EQ(interpolator.valueAt(x).value_or(kNaN), reference.getValue(x)) << x;
    }
}

TEST(FlightColumnInterpolator, ColumnsOfTwoLengthsAreABug)
{
    const std::vector<double> time{0.0, 1.0};
    const std::vector<double> data{1.0};
    EXPECT_THROW(static_cast<void>(FlightColumnInterpolator(time, data)), QtRocket::BugError);
}

}  // namespace
