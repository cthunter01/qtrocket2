#include "MonteCarloMetricsTestSupport.h"

#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenMonteCarlo.h"

namespace QtRocket::Gui::Test
{

namespace
{

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The settings of @p runs runs with the seed @p seed; a failure is a failed test.
[[nodiscard]] MonteCarloSettings metricsSettings(int runs, std::int32_t seed)
{
    auto built = MonteCarloSettings::builder(seed).runCount(runs).build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// The trajectory of @p sample with the branch "Rocket" of @p metrics, failed with @p failure.
[[nodiscard]] MonteCarloRunResult rocketRun(MonteCarloSample                          sample,
                                            const std::map<MonteCarloMetric, double>& metrics,
                                            std::optional<std::string> failure = std::nullopt)
{
    const MonteCarloBranchResult branch(std::string(kHandMadeBranchId), 0,
                                        std::string(kHandMadeBranchName), metrics, std::nullopt);
    return {sample, {}, {}, {branch}, kNaN, kNaN, std::move(failure)};
}

}  // namespace

std::shared_ptr<const MonteCarloResult> handMadeMetricsResult()
{
    using Metric = MonteCarloMetric;
    const MonteCarloRunResult nominal =
        rocketRun(MonteCarloSample::nominal(7), {{Metric::APOGEE_ALTITUDE, 100.0},
                                                 {Metric::MAXIMUM_VELOCITY, 50.0},
                                                 {Metric::TIME_TO_APOGEE, 12.0}});
    std::vector<MonteCarloRunResult> runs{
        rocketRun(MonteCarloSample(1, 11, {}), {{Metric::APOGEE_ALTITUDE, 90.0},
                                                {Metric::MAXIMUM_VELOCITY, 45.5},
                                                {Metric::FLIGHT_TIME, 20.0}}),
        rocketRun(MonteCarloSample(2, 12, {}),
                  {{Metric::APOGEE_ALTITUDE, 110.0}, {Metric::MAXIMUM_VELOCITY, 51.25}}),
        rocketRun(MonteCarloSample(3, 13, {}), {{Metric::APOGEE_ALTITUDE, 100.5}}),
        rocketRun(MonteCarloSample(4, 14, {}), {{Metric::APOGEE_ALTITUDE, 500.0}},
                  std::string("Motor CATO"))};
    return std::make_shared<const MonteCarloResult>(metricsSettings(4, 7), nominal, std::move(runs),
                                                    2500);
}

std::shared_ptr<const MonteCarloResult> metricsFreeResult()
{
    const MonteCarloRunResult        nominal = rocketRun(MonteCarloSample::nominal(3), {});
    std::vector<MonteCarloRunResult> runs{rocketRun(MonteCarloSample(1, 1, {}), {}),
                                          rocketRun(MonteCarloSample(2, 2, {}), {})};
    return std::make_shared<const MonteCarloResult>(metricsSettings(2, 3), nominal, std::move(runs),
                                                    0);
}

std::shared_ptr<const MonteCarloResult> branchlessResult()
{
    const MonteCarloRunResult        nominal(MonteCarloSample::nominal(5), {}, kNaN, kNaN,
                                             std::string("No motors"));
    std::vector<MonteCarloRunResult> runs{
        MonteCarloRunResult(MonteCarloSample(1, 1, {}), {}, kNaN, kNaN, std::string("No motors")),
        MonteCarloRunResult(MonteCarloSample(2, 2, {}), {}, kNaN, kNaN, std::string("No motors"))};
    return std::make_shared<const MonteCarloResult>(metricsSettings(2, 5), nominal, std::move(runs),
                                                    0);
}

std::shared_ptr<const MonteCarloResult> goldenMetricsResult(std::string_view name)
{
    const Result<QtRocket::Test::GoldenMonteCarloCase> golden =
        QtRocket::Test::loadGoldenMonteCarloCase(name);
    if (!golden.has_value())
    {
        ADD_FAILURE() << golden.error().toString();
        return nullptr;
    }
    return std::make_shared<const MonteCarloResult>(golden->result());
}

}  // namespace QtRocket::Gui::Test
