#pragma once

// What the tests of the Monte Carlo metrics panel (MonteCarloMetricsPanel) and its table
// (MonteCarloMetricTableModel) share: a hand-made landing-dispersion result whose metrics are
// simple numbers, and OpenRocket's own result of a monte-carlo golden case
// (GoldenMonteCarloCase::result()), never a fresh flight.

#include <memory>
#include <string_view>

namespace QtRocket
{
class MonteCarloResult;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// The branch of handMadeMetricsResult(): its id, and its name.
inline constexpr std::string_view kHandMadeBranchId   = "rocket";
inline constexpr std::string_view kHandMadeBranchName = "Rocket";

/// Four runs of the one flight branch "Rocket" (seed 7, 2500 ms):
/// - the nominal trajectory: apogee 100 m, maximum velocity 50 m/s, time to apogee 12 s;
/// - run 1: apogee 90 m, maximum velocity 45.5 m/s, flight time 20 s;
/// - run 2: apogee 110 m, maximum velocity 51.25 m/s;
/// - run 3: apogee 100.5 m;
/// - run 4: failed ("Motor CATO"), its apogee of 500 m left out.
/// So the metrics table lists the apogee (3 valid values), the maximum velocity (2), the time to
/// apogee (the nominal value alone) and the flight time (1, no nominal value).
[[nodiscard]] std::shared_ptr<const MonteCarloResult> handMadeMetricsResult();

/// A result of the one branch "Rocket" with no metric at all (a nominal trajectory and two runs
/// without values): the metrics table has no row.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> metricsFreeResult();

/// A result without flight branches (trajectories that recorded no branch, as a result of
/// trajectories that all failed): the branch combo box is empty.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> branchlessResult();

/// OpenRocket's own result of the monte-carlo golden case @p name
/// (GoldenMonteCarloCase::result()); null, with a failed test, without it.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> goldenMetricsResult(std::string_view name);

}  // namespace QtRocket::Gui::Test
