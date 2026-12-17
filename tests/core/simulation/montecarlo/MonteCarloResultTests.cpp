// MonteCarloResult, the result set of a landing-dispersion (Monte Carlo) analysis (OpenRocket's
// core simulation/montecarlo/MonteCarloResult.java). Ports MonteCarloResultTest (4 tests: Java's
// MonteCarloSettings.builder().runCount(n).seed(17) is builder(17).runCount(n) here) and adds the
// order of the bodies and branches, the finite metric values and the accessors.

#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

namespace
{

using QtRocket::LandingBody;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;

/// Java's MonteCarloSettings.builder().runCount(@p runCount).seed(17).build(); a failure is a
/// failed test (and the settings of the default run count).
[[nodiscard]] MonteCarloSettings resultTestSettings(int runCount)
{
    auto built = MonteCarloSettings::builder(17).runCount(runCount).build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(17).build().value();
    }
    return *built;
}

/// Java's sample of run @p runNumber: the nominal one (seed 17) for 0, else seed 17 + the run
/// number without variations.
[[nodiscard]] MonteCarloSample resultTestSample(int runNumber)
{
    return runNumber == 0 ? MonteCarloSample::nominal(17)
                          : MonteCarloSample(runNumber, 17 + runNumber, {});
}

/// Java's metricRun(): the run @p runNumber with one branch @p branchId at @p branchIndex whose
/// apogee is @p apogee, the branch's failure @p branchFailure and the trajectory's
/// @p trajectoryFailure.
[[nodiscard]] MonteCarloRunResult metricRun(int runNumber, const std::string& branchId,
                                            int branchIndex, double apogee,
                                            std::optional<std::string> branchFailure,
                                            std::optional<std::string> trajectoryFailure)
{
    const MonteCarloBranchResult branch(
        branchId, branchIndex, "Sustainer",
        std::map<MonteCarloMetric, double>{{MonteCarloMetric::APOGEE_ALTITUDE, apogee}},
        std::move(branchFailure));
    return {resultTestSample(runNumber), {}, {}, {branch}, apogee, 10,
            std::move(trajectoryFailure)};
}

// Port of MonteCarloResultTest.testMetricValuesFollowStableBranchIdentityAndExcludeFailures.
TEST(MonteCarloResult, MetricValuesFollowStableBranchIdentityAndExcludeFailures)
{
    const std::string         branchId = "sustainer";
    const MonteCarloRunResult nominal  = metricRun(0, branchId, 0, 100, std::nullopt, std::nullopt);
    const MonteCarloRunResult successful =
        metricRun(1, branchId, 1, 110, std::nullopt, std::nullopt);
    const MonteCarloRunResult branchFailure =
        metricRun(2, branchId, 0, 120, "Branch aborted", std::nullopt);
    const MonteCarloRunResult trajectoryFailure =
        metricRun(3, branchId, 0, 130, std::nullopt, "Trajectory failed");
    const MonteCarloResult result(resultTestSettings(3), nominal,
                                  {successful, branchFailure, trajectoryFailure}, 1);

    EXPECT_EQ(std::vector<double>{110.0},
              result.getMetricValues(branchId, MonteCarloMetric::APOGEE_ALTITUDE));
    EXPECT_EQ(2, result.getMetricMissingCount(branchId, MonteCarloMetric::APOGEE_ALTITUDE));
    ASSERT_EQ(1U, result.getFlightBranches().size());
    EXPECT_EQ(branchId, result.getFlightBranches().front().branchId());
    // The nominal branch supplies the stable display order.
    EXPECT_EQ(0, result.getFlightBranches().front().branchIndex());
}

// Port of MonteCarloResultTest.testFailedTrajectoriesAreExcludedFromLandingStatistics.
TEST(MonteCarloResult, FailedTrajectoriesAreExcludedFromLandingStatistics)
{
    const LandingPoint        nominalPoint(0, "Rocket", 1, 2);
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(17), {nominalPoint}, 100, 10,
                                      std::nullopt);
    const MonteCarloRunResult successful(MonteCarloSample(1, 18, {}),
                                         {LandingPoint(0, "Rocket", 3, 4)}, 100, 10, std::nullopt);
    const MonteCarloRunResult failed(MonteCarloSample(2, 19, {}),
                                     {LandingPoint(0, "Rocket", 50, 60)}, 100, 10,
                                     "Simulation aborted");
    const MonteCarloResult    result(resultTestSettings(2), nominal, {successful, failed}, 1);

    ASSERT_EQ(1U, result.getLandingPoints(nominalPoint.bodyId()).size());
    EXPECT_EQ(3, result.getLandingPoints(nominalPoint.bodyId()).front().east());
    EXPECT_EQ(1, result.getFailureCount(nominalPoint.bodyId()));
}

// Port of MonteCarloResultTest.testStableBodyIdentitySurvivesBranchReordering.
TEST(MonteCarloResult, StableBodyIdentitySurvivesBranchReordering)
{
    const std::string         bodyId = "component-body";
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(17),
                                      {LandingPoint(bodyId, 0, "Rocket", 1, 2)}, 100, 10,
                                      std::nullopt);
    const MonteCarloRunResult reordered(MonteCarloSample(1, 18, {}),
                                        {LandingPoint("other-component", 0, "Booster", 50, 60),
                                         LandingPoint(bodyId, 1, "Rocket", 3, 4)},
                                        100, 10, std::nullopt);
    const MonteCarloResult    result(resultTestSettings(2), nominal, {reordered}, 1);

    ASSERT_EQ(1U, result.getLandingPoints(bodyId).size());
    EXPECT_EQ(3, result.getLandingPoints(bodyId).front().east());
    ASSERT_NE(reordered.getLandingPoint(bodyId), nullptr);
    EXPECT_EQ(1, reordered.getLandingPoint(bodyId)->branchIndex());
}

// Port of MonteCarloResultTest.testBodyFailureDoesNotDiscardSuccessfulSiblingLanding.
TEST(MonteCarloResult, BodyFailureDoesNotDiscardSuccessfulSiblingLanding)
{
    const std::string         sustainerId = "sustainer";
    const std::string         boosterId   = "booster";
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(17),
                                      {LandingPoint(sustainerId, 0, "Sustainer", 1, 2),
                                       LandingPoint(boosterId, 1, "Booster", 3, 4)},
                                      100, 10, std::nullopt);
    const MonteCarloRunResult partiallyFailed(
        MonteCarloSample(1, 18, {}),
        {LandingPoint(sustainerId, 0, "Sustainer", 5, 6),
         LandingPoint(boosterId, 1, "Booster", 7, 8)},
        {LandingBodyFailure(boosterId, 1, "Booster", "Simulation aborted")}, 100, 10, std::nullopt);
    const MonteCarloResult result(resultTestSettings(2), nominal, {partiallyFailed}, 1);

    EXPECT_EQ(1U, result.getLandingPoints(sustainerId).size());
    EXPECT_EQ(0, result.getFailureCount(sustainerId));
    EXPECT_EQ(0U, result.getLandingPoints(boosterId).size());
    EXPECT_EQ(1, result.getFailureCount(boosterId));
    EXPECT_EQ("Simulation aborted", partiallyFailed.getFailureMessage(boosterId));
    EXPECT_FALSE(partiallyFailed.getFailureMessage(sustainerId).has_value());
}

// Java's LinkedHashMap by id: each body at its first appearance, the nominal trajectory first,
// then the runs in order, a run's landing points before its aborts; a body seen only in an abort
// is a body too. Its branch index is that of its first appearance.
TEST(MonteCarloResult, BodiesAppearInTheOrderTheyAreFirstSeen)
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(5),
                                      {LandingPoint("sustainer", 0, "Sustainer", 1, 2)}, 100, 10,
                                      std::nullopt);
    const MonteCarloRunResult first(
        MonteCarloSample(1, 6, {}),
        {LandingPoint("booster", 2, "Booster", 3, 4),
         LandingPoint("sustainer", 0, "Sustainer", 5, 6)},
        {LandingBodyFailure("payload", 1, "Payload", "Simulation aborted")}, 100, 10, std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, 7, {}),
                                     {LandingPoint("booster", 1, "Booster", 7, 8)}, 100, 10,
                                     std::nullopt);
    const MonteCarloResult    result(resultTestSettings(2), nominal, {first, second}, 1234);

    const std::vector<LandingBody> expected{LandingBody("sustainer", 0, "Sustainer"),
                                            LandingBody("booster", 2, "Booster"),
                                            LandingBody("payload", 1, "Payload")};
    EXPECT_EQ(result.getLandingBodies(), expected);
    EXPECT_EQ(result.getFailureCount("payload"), 2);
    EXPECT_EQ(result.getFailureCount("booster"), 0);
    EXPECT_EQ(result.getElapsedMillis(), std::int64_t{1234});
    EXPECT_EQ(result.getSettings(), resultTestSettings(2));
    EXPECT_EQ(result.getNominalResult().sample().getRunNumber(), 0);
    ASSERT_EQ(result.getRunResults().size(), 2U);
    EXPECT_EQ(result.getRunResults().back().sample().getRunNumber(), 2);
}

/// A run @p runNumber whose branches @p branches give the apogees @p apogees (in order).
[[nodiscard]] MonteCarloRunResult branchesRun(int                             runNumber,
                                              const std::vector<std::string>& branches,
                                              const std::vector<double>&      apogees)
{
    std::vector<MonteCarloBranchResult> results;
    results.reserve(branches.size());
    for (std::size_t i = 0; i < branches.size(); ++i)
    {
        results.emplace_back(
            branches.at(i), static_cast<int>(i), "Branch " + branches.at(i),
            std::map<MonteCarloMetric, double>{{MonteCarloMetric::APOGEE_ALTITUDE, apogees.at(i)}},
            std::nullopt);
    }
    return {resultTestSample(runNumber), {}, {}, std::move(results), 0, 0, std::nullopt};
}

// The branches appear as the bodies do (the nominal run's first); a branch's values are its
// finite ones, in run order: a NaN or infinite value counts as missing, as a run without the
// branch does.
TEST(MonteCarloResult, MetricValuesAreTheFiniteOnes)
{
    constexpr double       kInfinity = std::numeric_limits<double>::infinity();
    constexpr double       kNaN      = std::numeric_limits<double>::quiet_NaN();
    const MonteCarloResult result(
        resultTestSettings(4), branchesRun(0, {"b"}, {1.0}),
        {branchesRun(1, {"a", "b"}, {2.0, 20.0}), branchesRun(2, {"b", "c"}, {kInfinity, 3.0}),
         branchesRun(3, {"b"}, {kNaN}), branchesRun(4, {"c", "b"}, {4.0, 40.0})},
        0);

    const std::vector<MonteCarloFlightBranch> expectedBranches{
        MonteCarloFlightBranch("b", 0, "Branch b"), MonteCarloFlightBranch("a", 0, "Branch a"),
        MonteCarloFlightBranch("c", 1, "Branch c")};
    EXPECT_EQ(result.getFlightBranches(), expectedBranches);
    EXPECT_EQ(result.getMetricValues("b", MonteCarloMetric::APOGEE_ALTITUDE),
              (std::vector<double>{20.0, 40.0}));
    EXPECT_EQ(result.getMetricMissingCount("b", MonteCarloMetric::APOGEE_ALTITUDE), 2);
    EXPECT_EQ(result.getMetricValues("c", MonteCarloMetric::APOGEE_ALTITUDE),
              (std::vector<double>{3.0, 4.0}));
    EXPECT_EQ(result.getMetricMissingCount("c", MonteCarloMetric::APOGEE_ALTITUDE), 2);
    EXPECT_TRUE(result.getMetricValues("b", MonteCarloMetric::FLIGHT_TIME).empty());
    EXPECT_EQ(result.getMetricMissingCount("d", MonteCarloMetric::APOGEE_ALTITUDE), 4);
}

}  // namespace
