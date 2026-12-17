// The small value types of a landing-dispersion (Monte Carlo) analysis's results (OpenRocket's
// core simulation/montecarlo/ records LandingPoint, LandingBody, LandingBodyFailure,
// MonteCarloFlightBranch and MonteCarloBranchResult, and the enum MonteCarloMetric). OpenRocket
// has no JUnit test of them; these check what Java's records and enum define.

#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/unit/UnitGroup.h"

namespace
{

using QtRocket::LandingBody;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::UnitGroupId;

// Java's LandingPoint: Math.hypot for the range, LandingBody.legacyBodyId() for a point without
// a body id, and the record's equality (Double.compare for the coordinates).
TEST(LandingPoint, RangeLegacyIdAndEquality)
{
    const LandingPoint point("body", 2, "Booster", 3.0, -4.0);
    EXPECT_EQ(point.bodyId(), "body");
    EXPECT_EQ(point.branchIndex(), 2);
    EXPECT_EQ(point.branchName(), "Booster");
    EXPECT_EQ(point.east(), 3.0);
    EXPECT_EQ(point.north(), -4.0);
    EXPECT_EQ(point.rangeFromPad(), 5.0);

    const LandingPoint legacy(4, "Rocket", 1.0, 2.0);
    EXPECT_EQ(legacy.bodyId(), "legacy-branch:4");
    EXPECT_EQ(legacy.branchIndex(), 4);

    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(LandingPoint("a", 0, "A", kNaN, 1.0), LandingPoint("a", 0, "A", kNaN, 1.0));
    EXPECT_NE(LandingPoint("a", 0, "A", 0.0, 1.0), LandingPoint("a", 0, "A", -0.0, 1.0));
    EXPECT_NE(LandingPoint("a", 0, "A", 1.0, 1.0), LandingPoint("b", 0, "A", 1.0, 1.0));
}

// Java's LandingBody: the legacy id "legacy-branch:<index>" and toString(), the branch's name.
TEST(LandingBody, LegacyIdAndName)
{
    EXPECT_EQ(LandingBody::legacyBodyId(0), "legacy-branch:0");
    EXPECT_EQ(LandingBody::legacyBodyId(12), "legacy-branch:12");
    const LandingBody body(3, "Sustainer");
    EXPECT_EQ(body.bodyId(), "legacy-branch:3");
    EXPECT_EQ(body.branchIndex(), 3);
    EXPECT_EQ(body.toString(), "Sustainer");
    EXPECT_EQ(body, LandingBody("legacy-branch:3", 3, "Sustainer"));

    const LandingBodyFailure failure("booster", 1, "Booster", "Simulation aborted");
    EXPECT_EQ(failure.bodyId(), "booster");
    EXPECT_EQ(failure.branchIndex(), 1);
    EXPECT_EQ(failure.branchName(), "Booster");
    EXPECT_EQ(failure.message(), "Simulation aborted");

    const MonteCarloFlightBranch branch("stage", 1, "Booster stage");
    EXPECT_EQ(branch.branchId(), "stage");
    EXPECT_EQ(branch.branchIndex(), 1);
    EXPECT_EQ(branch.toString(), "Booster stage");
}

// Java's MonteCarloBranchResult: getMetric() is NaN for a metric that is not there; the record's
// equality compares the metrics as EnumMap.equals() over Doubles does.
TEST(MonteCarloBranchResult, MetricsAndEquality)
{
    const std::map<MonteCarloMetric, double> metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 120.0},
                                                     {MonteCarloMetric::FLIGHT_TIME, 9.5}};
    const MonteCarloBranchResult             result("b", 0, "Sustainer", metrics, std::nullopt);
    EXPECT_EQ(result.getMetric(MonteCarloMetric::APOGEE_ALTITUDE), 120.0);
    EXPECT_EQ(result.getMetric(MonteCarloMetric::FLIGHT_TIME), 9.5);
    EXPECT_TRUE(std::isnan(result.getMetric(MonteCarloMetric::MAXIMUM_MACH)));
    EXPECT_FALSE(
        result.metrics().at(QtRocket::ordinal(MonteCarloMetric::MAXIMUM_MACH)).has_value());

    MonteCarloBranchResult::Metrics array{};
    array.at(QtRocket::ordinal(MonteCarloMetric::APOGEE_ALTITUDE)) = 120.0;
    array.at(QtRocket::ordinal(MonteCarloMetric::FLIGHT_TIME))     = 9.5;
    EXPECT_EQ(result, MonteCarloBranchResult("b", 0, "Sustainer", array, std::nullopt));
    EXPECT_NE(result, MonteCarloBranchResult("b", 0, "Sustainer", array, "aborted"));

    // A NaN that is there differs from one that is not; a NaN equals a NaN; 0.0 is not -0.0.
    constexpr double             kNaN = std::numeric_limits<double>::quiet_NaN();
    const MonteCarloBranchResult present("b", 0, "S", {{MonteCarloMetric::MAXIMUM_MACH, kNaN}},
                                         std::nullopt);
    EXPECT_TRUE(std::isnan(present.getMetric(MonteCarloMetric::MAXIMUM_MACH)));
    EXPECT_NE(present, MonteCarloBranchResult("b", 0, "S", std::map<MonteCarloMetric, double>{},
                                              std::nullopt));
    EXPECT_EQ(present, MonteCarloBranchResult("b", 0, "S", {{MonteCarloMetric::MAXIMUM_MACH, kNaN}},
                                              std::nullopt));
    EXPECT_NE(
        MonteCarloBranchResult("b", 0, "S", {{MonteCarloMetric::FLIGHT_TIME, 0.0}}, std::nullopt),
        MonteCarloBranchResult("b", 0, "S", {{MonteCarloMetric::FLIGHT_TIME, -0.0}}, std::nullopt));
}

/// The names and the unit groups of the metrics, by ordinal().
struct MetricTable
{
    std::array<std::string_view, 7> names{};
    std::array<UnitGroupId, 7>      unitGroups{};
};

/// The table of every metric of kAllMonteCarloMetrics.
[[nodiscard]] MetricTable metricTable()
{
    MetricTable table;
    for (const MonteCarloMetric metric : QtRocket::kAllMonteCarloMetrics)
    {
        table.names.at(QtRocket::ordinal(metric)) = QtRocket::monteCarloMetricName(metric);
        table.unitGroups.at(QtRocket::ordinal(metric)) =
            QtRocket::monteCarloMetricUnitGroup(metric);
    }
    return table;
}

// Java's MonteCarloMetric: the seven constants in order, their names and unit groups.
TEST(MonteCarloMetric, OrderNamesAndUnitGroups)
{
    constexpr std::array<std::string_view, 7> kNames{
        "APOGEE_ALTITUDE", "MAXIMUM_VELOCITY", "MAXIMUM_MACH",    "MAXIMUM_ACCELERATION",
        "TIME_TO_APOGEE",  "FLIGHT_TIME",      "LANDING_VELOCITY"};
    constexpr std::array<UnitGroupId, 7> kUnitGroups{
        UnitGroupId::DISTANCE,     UnitGroupId::VELOCITY,  UnitGroupId::COEFFICIENT,
        UnitGroupId::ACCELERATION, UnitGroupId::LONG_TIME, UnitGroupId::LONG_TIME,
        UnitGroupId::VELOCITY};
    const MetricTable table = metricTable();
    EXPECT_EQ(table.names, kNames);
    EXPECT_EQ(table.unitGroups, kUnitGroups);
    EXPECT_EQ(QtRocket::kMonteCarloMetricCount, 7U);
    EXPECT_EQ(QtRocket::ordinal(MonteCarloMetric::LANDING_VELOCITY), 6U);
}

}  // namespace
