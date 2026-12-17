#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

namespace QtRocket
{

/// The complete nominal and dispersed result set of one landing-dispersion (Monte Carlo)
/// analysis (OpenRocket's simulation/montecarlo/MonteCarloResult): the settings it ran with, the
/// nominal trajectory's result, the dispersed trajectories' results in run order (the result of
/// run n at index n - 1), and how long the analysis took. What the results dialog, the metrics
/// panel, the CSV export and the statistics read:
/// - the landing bodies and the flight branches, each the first appearance of its id, the
///   nominal trajectory first and then the runs in order (Java: a LinkedHashMap by id);
/// - a body's landing points and failure count, which leave out every trajectory whose failure
///   applies to the body (MonteCarloRunResult::getFailureMessage()): a failed trajectory stays in
///   getRunResults() but is excluded from the dispersion statistics;
/// - a branch's metric values (finite values only, as HistogramBins wants them) and the number
///   of runs without one.
///
/// An immutable value. The counts are ints, as Java's (at most MonteCarloSettings::kMaxRunCount
/// runs); the elapsed time is in std::int64_t milliseconds (Java's long). Deviation: the
/// lookups take a std::string_view.
class MonteCarloResult
{
public:
    /// The result of an analysis with @p settings, whose nominal trajectory gave @p nominalResult
    /// and whose dispersed ones gave @p runResults, in run order, after @p elapsedMillis ms.
    MonteCarloResult(MonteCarloSettings settings, MonteCarloRunResult nominalResult,
                     std::vector<MonteCarloRunResult> runResults, std::int64_t elapsedMillis);

    /// The settings the analysis ran with.
    [[nodiscard]] const MonteCarloSettings& getSettings() const noexcept { return m_settings; }

    /// The nominal trajectory's result (run 0, no variation).
    [[nodiscard]] const MonteCarloRunResult& getNominalResult() const noexcept
    {
        return m_nominalResult;
    }

    /// The dispersed trajectories' results, in run order.
    [[nodiscard]] const std::vector<MonteCarloRunResult>& getRunResults() const noexcept
    {
        return m_runResults;
    }

    /// How long the analysis took, ms.
    [[nodiscard]] std::int64_t getElapsedMillis() const noexcept { return m_elapsedMillis; }

    /// Every landing body observed in the nominal or the dispersed trajectories, by its landing
    /// points and its aborts (see the class comment for the order).
    [[nodiscard]] std::vector<LandingBody> getLandingBodies() const;

    /// The landing points of the body @p bodyId from the dispersed trajectories whose failure
    /// does not apply to it, in run order.
    [[nodiscard]] std::vector<LandingPoint> getLandingPoints(std::string_view bodyId) const;

    /// How many dispersed trajectories have no landing point of the body @p bodyId to count (a
    /// failure applies to it, or it did not land).
    [[nodiscard]] int getFailureCount(std::string_view bodyId) const;

    /// Every flight data branch observed in the nominal or the dispersed trajectories (see the
    /// class comment for the order).
    [[nodiscard]] std::vector<MonteCarloFlightBranch> getFlightBranches() const;

    /// The finite values of @p metric of the branch @p branchId, in run order, from the
    /// dispersed trajectories that did not fail and whose branch exists and did not abort.
    [[nodiscard]] std::vector<double> getMetricValues(std::string_view branchId,
                                                      MonteCarloMetric metric) const;

    /// How many dispersed trajectories give no value to getMetricValues().
    [[nodiscard]] int getMetricMissingCount(std::string_view branchId,
                                            MonteCarloMetric metric) const;

private:
    MonteCarloSettings               m_settings;
    MonteCarloRunResult              m_nominalResult;
    std::vector<MonteCarloRunResult> m_runResults;
    std::int64_t                     m_elapsedMillis;
};

}  // namespace QtRocket
