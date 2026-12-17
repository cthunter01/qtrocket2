#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"

namespace QtRocket
{

namespace
{

/// The first element of @p items for which @p matches holds, or null.
template <class T, class Predicate>
[[nodiscard]] const T* findFirst(const std::vector<T>& items, Predicate matches)
{
    const auto found = std::ranges::find_if(items, matches);
    return found == items.end() ? nullptr : &*found;
}

}  // namespace

MonteCarloRunResult::MonteCarloRunResult(MonteCarloSample                    sample,
                                         std::vector<LandingPoint>           landingPoints,
                                         std::vector<LandingBodyFailure>     bodyFailures,
                                         std::vector<MonteCarloBranchResult> branchResults,
                                         double maximumAltitude, double flightTime,
                                         std::optional<std::string> failureMessage)
  : m_sample(sample),
    m_landingPoints(std::move(landingPoints)),
    m_bodyFailures(std::move(bodyFailures)),
    m_branchResults(std::move(branchResults)),
    m_maximumAltitude(maximumAltitude),
    m_flightTime(flightTime),
    m_failureMessage(std::move(failureMessage))
{
}

MonteCarloRunResult::MonteCarloRunResult(MonteCarloSample                sample,
                                         std::vector<LandingPoint>       landingPoints,
                                         std::vector<LandingBodyFailure> bodyFailures,
                                         double maximumAltitude, double flightTime,
                                         std::optional<std::string> failureMessage)
  : MonteCarloRunResult(sample, std::move(landingPoints), std::move(bodyFailures), {},
                        maximumAltitude, flightTime, std::move(failureMessage))
{
}

MonteCarloRunResult::MonteCarloRunResult(MonteCarloSample          sample,
                                         std::vector<LandingPoint> landingPoints,
                                         double maximumAltitude, double flightTime,
                                         std::optional<std::string> failureMessage)
  : MonteCarloRunResult(sample, std::move(landingPoints), {}, maximumAltitude, flightTime,
                        std::move(failureMessage))
{
}

const MonteCarloBranchResult* MonteCarloRunResult::getBranchResult(std::string_view branchId) const
{
    return findFirst(m_branchResults, [branchId](const MonteCarloBranchResult& result) {
        return result.branchId() == branchId;
    });
}

const LandingPoint* MonteCarloRunResult::getLandingPoint(std::string_view bodyId) const
{
    return findFirst(m_landingPoints,
                     [bodyId](const LandingPoint& point) { return point.bodyId() == bodyId; });
}

const LandingPoint* MonteCarloRunResult::getLandingPoint(int branchIndex) const
{
    return findFirst(m_landingPoints, [branchIndex](const LandingPoint& point) {
        return point.branchIndex() == branchIndex;
    });
}

bool MonteCarloRunResult::hasLandingPoint(int branchIndex) const
{
    return getLandingPoint(branchIndex) != nullptr;
}

bool MonteCarloRunResult::hasLandingPoint(std::string_view bodyId) const
{
    return getLandingPoint(bodyId) != nullptr;
}

const LandingBodyFailure* MonteCarloRunResult::getBodyFailure(std::string_view bodyId) const
{
    return findFirst(m_bodyFailures, [bodyId](const LandingBodyFailure& failure) {
        return failure.bodyId() == bodyId;
    });
}

std::optional<std::string> MonteCarloRunResult::getFailureMessage(std::string_view bodyId) const
{
    if (m_failureMessage.has_value())
    {
        return m_failureMessage;
    }
    const LandingBodyFailure* failure = getBodyFailure(bodyId);
    return failure == nullptr ? std::nullopt : std::optional<std::string>(failure->message());
}

int MonteCarloRunResult::getBranchIndex(std::string_view bodyId) const
{
    if (const LandingPoint* point = getLandingPoint(bodyId); point != nullptr)
    {
        return point->branchIndex();
    }
    const LandingBodyFailure* failure = getBodyFailure(bodyId);
    return failure == nullptr ? -1 : failure->branchIndex();
}

}  // namespace QtRocket
