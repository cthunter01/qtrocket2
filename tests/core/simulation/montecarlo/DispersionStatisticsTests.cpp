// DispersionStatistics, the landing-dispersion statistics in the horizontal plane (OpenRocket's
// core simulation/montecarlo/DispersionStatistics.java). Ports DispersionStatisticsTest (2 tests,
// its tolerance 1e-12; Java's IllegalArgumentException is a BugError here) and pins the values
// OpenRocket gives for fixed points (the probe tools/openrocket-probes/monte-carlo-statistics, its
// DISPERSION lines; the scout's seven points are the M7 Monte Carlo scout's statistics pins):
// exactly where only + - * / are involved (the means and the covariances), within a relative
// 1e-12 where hypot, atan2, cos or sin are (O-M7-10: the C++ library's results may differ from
// Java's StrictMath in the last bit).

#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/util/BugError.h"

namespace
{

using QtRocket::BugError;
using QtRocket::DispersionStatistics;
using QtRocket::LandingPoint;
using Ellipse = DispersionStatistics::DispersionEllipse;

/// DispersionStatisticsTest's EPSILON.
constexpr double kEpsilon = 1.0e-12;

/// The relative tolerance of a value that goes through hypot, atan2, cos or sin (O-M7-10).
constexpr double kRelative = 1.0e-12;

/// The absolute floor of that tolerance, for a value that is zero but for rounding.
constexpr double kAbsoluteFloor = 1.0e-14;

/// Points of the body "body" at branch 0 named "Body", at the (east, north) pairs @p coordinates
/// (the probe's points()).
[[nodiscard]] std::vector<LandingPoint> pointsAt(
    std::initializer_list<std::pair<double, double>> coordinates)
{
    std::vector<LandingPoint> points;
    for (const auto& [east, north] : coordinates)
    {
        points.emplace_back("body", 0, "Body", east, north);
    }
    return points;
}

/// Java's test points: LandingPoint(0, "Rocket", east, north) at @p coordinates.
[[nodiscard]] std::vector<LandingPoint> rocketPointsAt(
    std::initializer_list<std::pair<double, double>> coordinates)
{
    std::vector<LandingPoint> points;
    for (const auto& [east, north] : coordinates)
    {
        points.emplace_back(0, "Rocket", east, north);
    }
    return points;
}

/// Whether @p actual is @p expected within the relative tolerance (and its absolute floor).
[[nodiscard]] testing::AssertionResult closeToJava(double actual, double expected)
{
    const double tolerance = std::max(kRelative * std::abs(expected), kAbsoluteFloor);
    if (std::abs(actual - expected) <= tolerance)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << std::format("{} differs from {} by more than {}", actual, expected, tolerance);
}

/// Whether @p value is +0.0 (a zero without its sign bit).
[[nodiscard]] testing::AssertionResult isPositiveZero(double value)
{
    if (value == 0.0 && !std::signbit(value))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << std::format("{} is not +0.0", value);
}

/// Whether @p value is -0.0.
[[nodiscard]] testing::AssertionResult isNegativeZero(double value)
{
    if (value == 0.0 && std::signbit(value))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << std::format("{} is not -0.0", value);
}

/// The message of the BugError @p call throws ("BUG: <message> (<file>:<line>)"), or "no
/// exception".
[[nodiscard]] std::string dispersionBugMessage(const std::function<void()>& call)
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

/// dispersionBugMessage() of DispersionStatistics::from() of no point.
[[nodiscard]] std::string noPointBug()
{
    return dispersionBugMessage([] { static_cast<void>(DispersionStatistics::from({})); });
}

/// dispersionBugMessage() of @p statistics' getContainmentRadius(@p probability).
[[nodiscard]] std::string containmentRadiusBug(const DispersionStatistics& statistics,
                                               double                      probability)
{
    return dispersionBugMessage([&statistics, probability] {
        static_cast<void>(statistics.getContainmentRadius(probability));
    });
}

/// dispersionBugMessage() of @p statistics' getEllipse(@p sigma).
[[nodiscard]] std::string ellipseBug(const DispersionStatistics& statistics, double sigma)
{
    return dispersionBugMessage(
        [&statistics, sigma] { static_cast<void>(statistics.getEllipse(sigma)); });
}

/// The statistics of the M7 Monte Carlo scout's seven points.
[[nodiscard]] DispersionStatistics scoutStatistics()
{
    return DispersionStatistics::from(pointsAt({{12.5, -3.25},
                                                {40.0, 7.0},
                                                {-5.5, 22.75},
                                                {18.0, 18.0},
                                                {3.0, -14.5},
                                                {27.25, 9.5},
                                                {9.0, 1.0}}));
}

/// The statistics of the probe's ten scattered points.
[[nodiscard]] DispersionStatistics tenPointStatistics()
{
    return DispersionStatistics::from(pointsAt({{-3.5, 1.25},
                                                {7.0, -2.0},
                                                {0.5, 0.5},
                                                {11.0, 4.0},
                                                {-8.25, -6.5},
                                                {2.0, 9.0},
                                                {5.5, -1.0},
                                                {-0.75, 3.5},
                                                {6.25, 6.0},
                                                {1.0, -4.0}}));
}

}  // namespace

// Port of DispersionStatisticsTest.testContainmentAndPrincipalAxes.
TEST(DispersionStatistics, ContainmentAndPrincipalAxes)
{
    const std::vector<LandingPoint> points = rocketPointsAt({{1, 0}, {-1, 0}, {0, 2}, {0, -2}});

    const DispersionStatistics statistics = DispersionStatistics::from(points);
    EXPECT_EQ(statistics.getSampleCount(), 4);
    EXPECT_NEAR(statistics.getMeanEast(), 0, kEpsilon);
    EXPECT_NEAR(statistics.getMeanNorth(), 0, kEpsilon);
    EXPECT_NEAR(statistics.getContainmentRadius(0.50), 1, kEpsilon);
    EXPECT_NEAR(statistics.getContainmentRadius(0.90), 2, kEpsilon);

    const Ellipse ellipse = statistics.getEllipse(1);
    EXPECT_NEAR(ellipse.semiMajor, std::sqrt(8.0 / 3.0), kEpsilon);
    EXPECT_NEAR(ellipse.semiMinor, std::sqrt(2.0 / 3.0), kEpsilon);
    EXPECT_NEAR(statistics.getMajorAxisBearing(), 0, kEpsilon);
}

// Port of DispersionStatisticsTest.testNearestRankContainmentActuallyContainsRequestedFraction.
TEST(DispersionStatistics, NearestRankContainmentActuallyContainsRequestedFraction)
{
    const std::vector<LandingPoint> points =
        rocketPointsAt({{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}});
    const DispersionStatistics statistics = DispersionStatistics::from(points);

    EXPECT_NEAR(statistics.getContainmentRadius(0.80), 2, kEpsilon);
    EXPECT_THROW(static_cast<void>(statistics.getContainmentRadius(0)), BugError);
}

// The scout's seven points: the means and the covariances are Java's bit for bit; the range, the
// bearings, the radii and the ellipses within 1e-12 (the probe's "DISPERSION scout").
TEST(DispersionStatistics, TheScoutsSevenPointsAreOpenRockets)
{
    const DispersionStatistics statistics = scoutStatistics();
    EXPECT_EQ(statistics.getSampleCount(), 7);
    EXPECT_EQ(statistics.getMeanEast(), 14.892857142857142);
    EXPECT_EQ(statistics.getMeanNorth(), 5.785714285714286);
    EXPECT_EQ(statistics.getCovarianceEastEast(), 231.74702380952385);
    EXPECT_EQ(statistics.getCovarianceNorthNorth(), 161.38392857142858);
    EXPECT_EQ(statistics.getCovarianceEastNorth(), 9.910714285714276);
    EXPECT_TRUE(closeToJava(statistics.getMeanRangeFromPad(), 15.977223903841034));
    EXPECT_TRUE(closeToJava(statistics.getMeanBearing(), 1.2002522601905028));
    EXPECT_TRUE(closeToJava(statistics.getMajorAxisBearing(), 1.4335031666472506));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.5), 12.9032901989835));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.9), 26.526507728023642));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.95), 26.526507728023642));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(1.0), 26.526507728023642));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.01), 7.5913652613092095));
}

// The scout's seven points' ellipses: centred on the mean, the semi-axes sigma times those of
// 1 sigma (an exact multiplication), the angle at every sigma the same; a sigma of 0 gives zero
// lengths and one of -0 negative zeros, as in Java.
TEST(DispersionStatistics, TheScoutsEllipsesAreOpenRockets)
{
    const DispersionStatistics statistics = scoutStatistics();
    const Ellipse              one        = statistics.getEllipse(1);
    EXPECT_EQ(one.centerEast, 14.892857142857142);
    EXPECT_EQ(one.centerNorth, 5.785714285714286);
    EXPECT_TRUE(closeToJava(one.semiMajor, 15.268146951920095));
    EXPECT_TRUE(closeToJava(one.semiMinor, 12.649689365179112));
    EXPECT_TRUE(closeToJava(one.angle, 0.13729316014764634));

    const Ellipse two = statistics.getEllipse(2);
    EXPECT_TRUE(closeToJava(two.semiMajor, 30.53629390384019));
    EXPECT_TRUE(closeToJava(two.semiMinor, 25.299378730358224));
    EXPECT_EQ(two.semiMajor, 2 * one.semiMajor);
    EXPECT_EQ(two.semiMinor, 2 * one.semiMinor);
    EXPECT_EQ(two.angle, one.angle);

    const Ellipse three = statistics.getEllipse(3);
    EXPECT_TRUE(closeToJava(three.semiMajor, 45.804440855760284));
    EXPECT_TRUE(closeToJava(three.semiMinor, 37.949068095537335));
    EXPECT_EQ(three.angle, one.angle);

    const Ellipse zero = statistics.getEllipse(0);
    EXPECT_EQ(zero.centerEast, 14.892857142857142);
    EXPECT_TRUE(isPositiveZero(zero.semiMajor));
    EXPECT_TRUE(isPositiveZero(zero.semiMinor));
    const Ellipse negativeZero = statistics.getEllipse(-0.0);
    EXPECT_TRUE(isNegativeZero(negativeZero.semiMajor));
    EXPECT_TRUE(isNegativeZero(negativeZero.semiMinor));
    EXPECT_EQ(negativeZero.angle, one.angle);
}

// A single point: its covariance is 0 (the denominator is 1, not 0), every radius and semi-axis
// 0, the angle 0 and the major axis' bearing pi/2 (east); the probe's "DISPERSION single".
TEST(DispersionStatistics, ASinglePointHasNoSpread)
{
    const DispersionStatistics statistics = DispersionStatistics::from(pointsAt({{3, 4}}));
    EXPECT_EQ(statistics.getSampleCount(), 1);
    EXPECT_EQ(statistics.getMeanEast(), 3.0);
    EXPECT_EQ(statistics.getMeanNorth(), 4.0);
    EXPECT_TRUE(isPositiveZero(statistics.getCovarianceEastEast()));
    EXPECT_TRUE(isPositiveZero(statistics.getCovarianceNorthNorth()));
    EXPECT_TRUE(isPositiveZero(statistics.getCovarianceEastNorth()));
    EXPECT_TRUE(closeToJava(statistics.getMeanRangeFromPad(), 5.0));
    EXPECT_TRUE(closeToJava(statistics.getMeanBearing(), 0.6435011087932843));
    EXPECT_TRUE(closeToJava(statistics.getMajorAxisBearing(), std::numbers::pi / 2));
    EXPECT_TRUE(isPositiveZero(statistics.getContainmentRadius(0.5)));
    EXPECT_TRUE(isPositiveZero(statistics.getContainmentRadius(1.0)));
    const Ellipse ellipse = statistics.getEllipse(1);
    EXPECT_TRUE(isPositiveZero(ellipse.semiMajor));
    EXPECT_TRUE(isPositiveZero(ellipse.semiMinor));
    EXPECT_TRUE(isPositiveZero(ellipse.angle));
}

// Two points north of the pad: the major axis points north (angle pi/2 counter-clockwise from
// east, bearing 0, through Java's normalisation of a tiny bearing to 0), the semi-minor axis is
// 0, and so is the mean's bearing; the probe's "DISPERSION northLine".
TEST(DispersionStatistics, ANorthLineHasItsMajorAxisNorth)
{
    const DispersionStatistics statistics = DispersionStatistics::from(pointsAt({{0, 0}, {0, 10}}));
    EXPECT_TRUE(isPositiveZero(statistics.getMeanEast()));
    EXPECT_EQ(statistics.getMeanNorth(), 5.0);
    EXPECT_TRUE(isPositiveZero(statistics.getCovarianceEastEast()));
    EXPECT_EQ(statistics.getCovarianceNorthNorth(), 50.0);
    EXPECT_TRUE(isPositiveZero(statistics.getCovarianceEastNorth()));
    EXPECT_TRUE(closeToJava(statistics.getMeanBearing(), 0.0));
    EXPECT_TRUE(closeToJava(statistics.getMajorAxisBearing(), 0.0));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.5), 5.0));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(1.0), 5.0));
    const Ellipse ellipse = statistics.getEllipse(1);
    EXPECT_TRUE(closeToJava(ellipse.semiMajor, 7.0710678118654755));
    EXPECT_TRUE(isPositiveZero(ellipse.semiMinor));
    EXPECT_TRUE(closeToJava(ellipse.angle, std::numbers::pi / 2));
}

// Ten scattered points: the statistics, and the nearest rank, which takes the rank
// ceil(p * count) of the product as it is computed in doubles: 0.3 * 10 is 3, while
// 0.30000000000000004 * 10 is a little above 3 and takes the fourth radius; a tiny probability
// takes the smallest radius. The probe's "DISPERSION ten".
TEST(DispersionStatistics, TenPointsAreOpenRockets)
{
    const DispersionStatistics statistics = tenPointStatistics();
    EXPECT_EQ(statistics.getSampleCount(), 10);
    EXPECT_EQ(statistics.getMeanEast(), 2.075);
    EXPECT_EQ(statistics.getMeanNorth(), 1.075);
    EXPECT_EQ(statistics.getCovarianceEastEast(), 31.37569444444445);
    EXPECT_EQ(statistics.getCovarianceNorthNorth(), 22.08402777777778);
    EXPECT_EQ(statistics.getCovarianceEastNorth(), 11.174305555555556);
    EXPECT_TRUE(closeToJava(statistics.getMeanRangeFromPad(), 2.3369317491103585));
    EXPECT_TRUE(closeToJava(statistics.getMeanBearing(), 1.09279563652027));
    EXPECT_TRUE(closeToJava(statistics.getMajorAxisBearing(), 0.9824074814793775));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.1), 1.6766782637107218));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.3), 4.0045286863749645));
    EXPECT_TRUE(
        closeToJava(statistics.getContainmentRadius(0.30000000000000004), 5.187605420615566));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(0.7), 6.456488983960245));
    EXPECT_TRUE(closeToJava(statistics.getContainmentRadius(1e-300), 1.6766782637107218));
    const Ellipse ellipse = statistics.getEllipse(1);
    EXPECT_TRUE(closeToJava(ellipse.semiMajor, 6.2314899731857185));
    EXPECT_TRUE(closeToJava(ellipse.semiMinor, 3.8246901752047946));
    EXPECT_TRUE(closeToJava(ellipse.angle, 0.5883888453155194));
}

// DispersionStatisticsTest's second set: 0.6000000000000001 * 5 is a little above 3 and takes
// the fourth radius (2), 0.2 the first (0); the probe's "DISPERSION eastLine".
TEST(DispersionStatistics, AnEastLineHasItsMajorAxisEast)
{
    const DispersionStatistics statistics =
        DispersionStatistics::from(pointsAt({{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}}));
    EXPECT_EQ(statistics.getCovarianceEastEast(), 2.5);
    EXPECT_TRUE(closeToJava(statistics.getMeanBearing(), std::numbers::pi / 2));
    EXPECT_TRUE(closeToJava(statistics.getMajorAxisBearing(), std::numbers::pi / 2));
    EXPECT_TRUE(isPositiveZero(statistics.getContainmentRadius(0.2)));
    EXPECT_EQ(statistics.getContainmentRadius(0.6000000000000001), 2.0);
    EXPECT_EQ(statistics.getContainmentRadius(0.8), 2.0);
    EXPECT_TRUE(closeToJava(statistics.getEllipse(1).semiMajor, 1.5811388300841898));
    EXPECT_TRUE(isPositiveZero(statistics.getEllipse(1).angle));
}

// Signed zeros: the sums start at +0, so the means of -0 points are +0, and the radii, all +0,
// sort in Java's order; the probe's "DISPERSION zeros".
TEST(DispersionStatistics, NegativeZerosGivePositiveMeans)
{
    const DispersionStatistics statistics =
        DispersionStatistics::from(pointsAt({{-0.0, -0.0}, {-0.0, 0.0}}));
    EXPECT_TRUE(isPositiveZero(statistics.getMeanEast()));
    EXPECT_TRUE(isPositiveZero(statistics.getMeanNorth()));
    EXPECT_TRUE(isPositiveZero(statistics.getCovarianceEastEast()));
    EXPECT_TRUE(isPositiveZero(statistics.getMeanRangeFromPad()));
    EXPECT_TRUE(isPositiveZero(statistics.getMeanBearing()));
    EXPECT_TRUE(closeToJava(statistics.getMajorAxisBearing(), std::numbers::pi / 2));
    EXPECT_TRUE(isPositiveZero(statistics.getContainmentRadius(0.5)));
    EXPECT_TRUE(isPositiveZero(statistics.getContainmentRadius(1.0)));
}

// Java's IllegalArgumentExceptions, with their messages, are BugErrors: no point, a probability
// outside (0, 1] (NaN and -0 included), a sigma that is negative or not finite.
TEST(DispersionStatistics, RefusalsAreBugsWithJavasMessages)
{
    using testing::StartsWith;
    constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    EXPECT_THAT(noPointBug(), StartsWith("BUG: At least one landing point is required ("));

    const DispersionStatistics statistics  = DispersionStatistics::from(pointsAt({{1, 2}, {3, 4}}));
    const std::string          probability = "BUG: Probability must be in the range (0, 1] (";
    EXPECT_THAT(containmentRadiusBug(statistics, 0), StartsWith(probability));
    EXPECT_THAT(containmentRadiusBug(statistics, -0.0), StartsWith(probability));
    EXPECT_THAT(containmentRadiusBug(statistics, kNaN), StartsWith(probability));
    EXPECT_THAT(containmentRadiusBug(statistics, 1.0000000000000002), StartsWith(probability));
    EXPECT_EQ(containmentRadiusBug(statistics, 1.0), "no exception");

    const std::string sigma = "BUG: Sigma must be finite and non-negative (";
    EXPECT_THAT(ellipseBug(statistics, -1), StartsWith(sigma));
    EXPECT_THAT(ellipseBug(statistics, kNaN), StartsWith(sigma));
    EXPECT_THAT(ellipseBug(statistics, kInfinity), StartsWith(sigma));
    EXPECT_EQ(ellipseBug(statistics, -0.0), "no exception");
}
