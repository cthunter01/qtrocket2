#include "print/MonteCarloReportTestSupport.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Test
{

namespace
{

/// The run @p number of @p trajectory; the nominal trajectory for 0.
[[nodiscard]] MonteCarloRunResult handMadeRun(int number, const HandMadeTrajectory& trajectory)
{
    std::vector<LandingPoint>           points;
    std::vector<LandingBodyFailure>     failures;
    std::vector<MonteCarloBranchResult> branches;
    if (trajectory.landing.has_value())
    {
        points.emplace_back(std::string(kHandMadeSustainerId), 0, std::string(kHandMadeSustainer),
                            trajectory.landing->x, trajectory.landing->y);
    }
    if (trajectory.bodyFailure.has_value())
    {
        failures.emplace_back(std::string(kHandMadeSustainerId), 0, std::string(kHandMadeSustainer),
                              *trajectory.bodyFailure);
    }
    if (trajectory.boosterLost)
    {
        failures.emplace_back(std::string(kHandMadeBoosterId), 1, std::string(kHandMadeBooster),
                              "lost");
    }
    if (trajectory.branch)
    {
        branches.emplace_back(std::string(kHandMadeSustainerId), 0, std::string(kHandMadeSustainer),
                              trajectory.metrics, std::nullopt);
    }
    const MonteCarloSample sample =
        number == 0 ? MonteCarloSample::nominal(1) : MonteCarloSample(number, number + 1, {});
    return {sample, std::move(points), std::move(failures), std::move(branches), 0.0,
            0.0,    std::nullopt};
}

/// Settings of @p runCount runs with what @p builder has.
[[nodiscard]] MonteCarloSettings handMadeSettings(MonteCarloSettings::Builder builder, int runCount)
{
    Result<MonteCarloSettings> settings = builder.runCount(runCount).build();
    if (!settings.has_value())
    {
        ADD_FAILURE() << settings.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *settings;
}

}  // namespace

HandMadeTrajectory handMadeLandingAt(double east, double north, double apogee)
{
    return {.landing     = Point2D{east, north},
            .metrics     = {{MonteCarloMetric::APOGEE_ALTITUDE, apogee}},
            .branch      = true,
            .bodyFailure = std::nullopt,
            .boosterLost = false};
}

HandMadeTrajectory nothingObserved()
{
    return {.landing     = std::nullopt,
            .metrics     = {},
            .branch      = false,
            .bodyFailure = std::nullopt,
            .boosterLost = false};
}

std::shared_ptr<const MonteCarloResult> handMadeResult(const HandMadeTrajectory& nominal,
                                                       const std::vector<HandMadeTrajectory>& runs,
                                                       const MonteCarloSettings::Builder& builder,
                                                       std::int64_t elapsedMillis)
{
    std::vector<MonteCarloRunResult> results;
    results.reserve(runs.size());
    for (std::size_t i = 0; i < runs.size(); ++i)
    {
        results.push_back(handMadeRun(static_cast<int>(i) + 1, runs[i]));
    }
    return std::make_shared<const MonteCarloResult>(
        handMadeSettings(builder, static_cast<int>(runs.size())), handMadeRun(0, nominal),
        std::move(results), elapsedMillis);
}

MonteCarloReportData handMadeReportData(std::shared_ptr<const MonteCarloResult> result,
                                        std::string simulation, std::string configuration)
{
    MonteCarloReportData data;
    data.entries.push_back({.simulationName    = std::move(simulation),
                            .configurationName = std::move(configuration),
                            .result            = std::move(result)});
    return data;
}

}  // namespace QtRocket::Test
