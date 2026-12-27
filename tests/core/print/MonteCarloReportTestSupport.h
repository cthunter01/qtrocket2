#pragma once

// Monte Carlo results made by hand, for the tests of the Monte Carlo report of Print design info
// (MonteCarloReportModel, MonteCarloReportCharts, TemplatePrintPlan): trajectories of a rocket
// with one landing body and flight branch, the sustainer, each a landing point and the metrics
// the test gives, and a report's data around their result. Nothing is flown.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Test
{

/// The one body and branch of the hand-made results ("Sustainer"), and a second body
/// ("Booster") that is lost.
inline constexpr std::string_view kHandMadeSustainerId = "sustainer-id";
inline constexpr std::string_view kHandMadeSustainer   = "Sustainer";
inline constexpr std::string_view kHandMadeBoosterId   = "booster-id";
inline constexpr std::string_view kHandMadeBooster     = "Booster";

/// One trajectory of a hand-made result.
struct HandMadeTrajectory
{
    /// Where the sustainer lands; nothing for a trajectory without its landing point.
    std::optional<Point2D> landing;
    /// The sustainer branch's metrics; without `branch` the trajectory has no branch result.
    std::map<MonteCarloMetric, double> metrics;
    bool                               branch{true};
    /// The message of the sustainer's failure as a landing body; nothing without one.
    std::optional<std::string> bodyFailure;
    /// Whether the booster is observed, as a body that failed.
    bool boosterLost{false};
};

/// A trajectory in which the sustainer lands at (@p east, @p north) with the apogee @p apogee.
[[nodiscard]] HandMadeTrajectory handMadeLandingAt(double east, double north,
                                                   double apogee = 100.0);

/// A trajectory in which nothing is observed.
[[nodiscard]] HandMadeTrajectory nothingObserved();

/// The result of @p nominal and @p runs (as many as the settings' run count) with the settings
/// of @p builder.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> handMadeResult(
    const HandMadeTrajectory& nominal, const std::vector<HandMadeTrajectory>& runs,
    const MonteCarloSettings::Builder& builder       = MonteCarloSettings::builder(1),
    std::int64_t                       elapsedMillis = 0);

/// The data of a report of one entry, @p result.
[[nodiscard]] MonteCarloReportData handMadeReportData(
    std::shared_ptr<const MonteCarloResult> result, std::string simulation = "Hand-made",
    std::string configuration = "Club field");

}  // namespace QtRocket::Test
