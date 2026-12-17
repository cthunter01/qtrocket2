// MonteCarloRunResult, one trajectory's result in a landing-dispersion (Monte Carlo) analysis
// (OpenRocket's core simulation/montecarlo/MonteCarloRunResult.java, a record). No JUnit test
// exists for the record itself (MonteCarloResultTest uses it); these check its lookups.

#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"

#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"

namespace
{

using QtRocket::LandingBodyFailure;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;

/// A run of two bodies: the sustainer landed (branch 0), the booster landed and aborted (branch
/// 2), the payload aborted without landing (branch 1); with the trajectory failure @p failure.
[[nodiscard]] MonteCarloRunResult twoBodyRun(std::optional<std::string> failure)
{
    return {MonteCarloSample(3, 8, {{MonteCarloParameter::THRUST, 0.02}}),
            {LandingPoint("sustainer", 0, "Sustainer", 1, 2),
             LandingPoint("booster", 2, "Booster", 3, 4)},
            {LandingBodyFailure("payload", 1, "Payload", "Payload aborted"),
             LandingBodyFailure("booster", 2, "Booster", "Booster aborted")},
            {MonteCarloBranchResult(
                "sustainer", 0, "Sustainer",
                std::map<MonteCarloMetric, double>{{MonteCarloMetric::FLIGHT_TIME, 30.0}},
                std::nullopt)},
            250.5,
            30.0,
            std::move(failure)};
}

// The lookups by body id and by branch index; null (Java: null) for what the run does not have.
TEST(MonteCarloRunResult, LooksUpItsBodiesAndBranches)
{
    const MonteCarloRunResult run = twoBodyRun(std::nullopt);
    EXPECT_EQ(run.sample().getRunNumber(), 3);
    EXPECT_EQ(run.maximumAltitude(), 250.5);
    EXPECT_EQ(run.flightTime(), 30.0);

    ASSERT_NE(run.getLandingPoint("booster"), nullptr);
    EXPECT_EQ(run.getLandingPoint("booster")->east(), 3);
    EXPECT_EQ(run.getLandingPoint(2), run.getLandingPoint("booster"));
    EXPECT_EQ(run.getLandingPoint("payload"), nullptr);
    EXPECT_EQ(run.getLandingPoint(1), nullptr);
    EXPECT_TRUE(run.hasLandingPoint(0));
    EXPECT_FALSE(run.hasLandingPoint(1));
    EXPECT_TRUE(run.hasLandingPoint("sustainer"));
    EXPECT_FALSE(run.hasLandingPoint("payload"));

    ASSERT_NE(run.getBodyFailure("payload"), nullptr);
    EXPECT_EQ(run.getBodyFailure("payload")->message(), "Payload aborted");
    EXPECT_EQ(run.getBodyFailure("sustainer"), nullptr);
    ASSERT_NE(run.getBranchResult("sustainer"), nullptr);
    EXPECT_EQ(run.getBranchResult("sustainer")->getMetric(MonteCarloMetric::FLIGHT_TIME), 30.0);
    EXPECT_EQ(run.getBranchResult("booster"), nullptr);
}

// A body's failure is the trajectory's, else its own abort; its branch index its landing
// point's, else its abort's, else -1.
TEST(MonteCarloRunResult, FailuresAndBranchIndicesOfABody)
{
    const MonteCarloRunResult succeeded = twoBodyRun(std::nullopt);
    EXPECT_FALSE(succeeded.failureMessage().has_value());
    EXPECT_FALSE(succeeded.getFailureMessage("sustainer").has_value());
    EXPECT_EQ(succeeded.getFailureMessage("booster"), "Booster aborted");
    EXPECT_EQ(succeeded.getFailureMessage("payload"), "Payload aborted");
    EXPECT_EQ(succeeded.getBranchIndex("sustainer"), 0);
    EXPECT_EQ(succeeded.getBranchIndex("booster"), 2);
    EXPECT_EQ(succeeded.getBranchIndex("payload"), 1);
    EXPECT_EQ(succeeded.getBranchIndex("unknown"), -1);

    const MonteCarloRunResult failed = twoBodyRun("Trajectory failed");
    EXPECT_EQ(failed.failureMessage(), "Trajectory failed");
    EXPECT_EQ(failed.getFailureMessage("sustainer"), "Trajectory failed");
    EXPECT_EQ(failed.getFailureMessage("booster"), "Trajectory failed");
    EXPECT_EQ(failed.getFailureMessage("unknown"), "Trajectory failed");
}

// Java's shorter constructors leave out the body failures and the branch results.
TEST(MonteCarloRunResult, TheShorterConstructorsHaveNoFailuresOrBranches)
{
    const MonteCarloRunResult points(MonteCarloSample::nominal(1),
                                     {LandingPoint(0, "Rocket", 1, 2)}, std::nan(""), 7.5,
                                     std::nullopt);
    EXPECT_TRUE(points.bodyFailures().empty());
    EXPECT_TRUE(points.branchResults().empty());
    EXPECT_TRUE(std::isnan(points.maximumAltitude()));
    EXPECT_EQ(points.landingPoints().size(), 1U);

    const MonteCarloRunResult failures(MonteCarloSample::nominal(1), {},
                                       {LandingBodyFailure("a", 0, "A", "Aborted")}, 1, 2,
                                       std::nullopt);
    EXPECT_EQ(failures.bodyFailures().size(), 1U);
    EXPECT_TRUE(failures.branchResults().empty());
}

}  // namespace
