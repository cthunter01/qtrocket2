#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

namespace QtRocket
{

namespace
{

/// Java's Map.putIfAbsent() into a LinkedHashMap by id: appends @p body unless @p bodies has
/// one of its id.
void addBodyIfAbsent(std::vector<LandingBody>& bodies, LandingBody body)
{
    const bool present = std::ranges::any_of(
        bodies, [&body](const LandingBody& known) { return known.bodyId() == body.bodyId(); });
    if (!present)
    {
        bodies.push_back(std::move(body));
    }
}

/// Java's addBodies(): the bodies of @p result's landing points, then of its aborts.
void addBodies(std::vector<LandingBody>& bodies, const MonteCarloRunResult& result)
{
    for (const LandingPoint& point : result.landingPoints())
    {
        addBodyIfAbsent(bodies,
                        LandingBody(point.bodyId(), point.branchIndex(), point.branchName()));
    }
    for (const LandingBodyFailure& failure : result.bodyFailures())
    {
        addBodyIfAbsent(bodies,
                        LandingBody(failure.bodyId(), failure.branchIndex(), failure.branchName()));
    }
}

/// Java's addFlightBranches(): the branches of @p result's branch results that @p branches does
/// not have yet.
void addFlightBranches(std::vector<MonteCarloFlightBranch>& branches,
                       const MonteCarloRunResult&           result)
{
    for (const MonteCarloBranchResult& branch : result.branchResults())
    {
        const bool present =
            std::ranges::any_of(branches, [&branch](const MonteCarloFlightBranch& known) {
                return known.branchId() == branch.branchId();
            });
        if (!present)
        {
            branches.emplace_back(branch.branchId(), branch.branchIndex(), branch.branchName());
        }
    }
}

}  // namespace

MonteCarloResult::MonteCarloResult(MonteCarloSettings settings, MonteCarloRunResult nominalResult,
                                   std::vector<MonteCarloRunResult> runResults,
                                   std::int64_t                     elapsedMillis)
  : m_settings(std::move(settings)),
    m_nominalResult(std::move(nominalResult)),
    m_runResults(std::move(runResults)),
    m_elapsedMillis(elapsedMillis)
{
}

std::vector<LandingBody> MonteCarloResult::getLandingBodies() const
{
    std::vector<LandingBody> bodies;
    addBodies(bodies, m_nominalResult);
    for (const MonteCarloRunResult& result : m_runResults)
    {
        addBodies(bodies, result);
    }
    return bodies;
}

std::vector<LandingPoint> MonteCarloResult::getLandingPoints(std::string_view bodyId) const
{
    std::vector<LandingPoint> points;
    for (const MonteCarloRunResult& result : m_runResults)
    {
        if (result.getFailureMessage(bodyId).has_value())
        {
            continue;
        }
        if (const LandingPoint* point = result.getLandingPoint(bodyId); point != nullptr)
        {
            points.push_back(*point);
        }
    }
    return points;
}

int MonteCarloResult::getFailureCount(std::string_view bodyId) const
{
    const auto landed = std::ranges::count_if(m_runResults, [bodyId](const MonteCarloRunResult& r) {
        return !r.getFailureMessage(bodyId).has_value() && r.hasLandingPoint(bodyId);
    });
    return static_cast<int>(std::ssize(m_runResults) - landed);
}

std::vector<MonteCarloFlightBranch> MonteCarloResult::getFlightBranches() const
{
    std::vector<MonteCarloFlightBranch> branches;
    addFlightBranches(branches, m_nominalResult);
    for (const MonteCarloRunResult& result : m_runResults)
    {
        addFlightBranches(branches, result);
    }
    return branches;
}

std::vector<double> MonteCarloResult::getMetricValues(std::string_view branchId,
                                                      MonteCarloMetric metric) const
{
    std::vector<double> values;
    for (const MonteCarloRunResult& result : m_runResults)
    {
        if (result.failureMessage().has_value())
        {
            continue;
        }
        const MonteCarloBranchResult* branch = result.getBranchResult(branchId);
        if (branch == nullptr || branch->failureMessage().has_value())
        {
            continue;
        }
        const double value = branch->getMetric(metric);
        if (std::isfinite(value))
        {
            values.push_back(value);
        }
    }
    return values;
}

int MonteCarloResult::getMetricMissingCount(std::string_view branchId,
                                            MonteCarloMetric metric) const
{
    return static_cast<int>(std::ssize(m_runResults) -
                            std::ssize(getMetricValues(branchId, metric)));
}

}  // namespace QtRocket
