#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"

#include <algorithm>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// The metrics of Java's map @p metrics.
[[nodiscard]] MonteCarloBranchResult::Metrics metricsOf(
    const std::map<MonteCarloMetric, double>& metrics)
{
    MonteCarloBranchResult::Metrics array{};
    for (const auto& [metric, value] : metrics)
    {
        array.at(ordinal(metric)) = value;
    }
    return array;
}

/// Whether @p a and @p b are equal as two Java Doubles in a map are (Double.equals()).
[[nodiscard]] bool sameMetric(const std::optional<double>& a, const std::optional<double>& b)
{
    if (a.has_value() != b.has_value())
    {
        return false;
    }
    return !a.has_value() || MathUtil::javaDoubleCompare(*a, *b) == 0;
}

}  // namespace

MonteCarloBranchResult::MonteCarloBranchResult(std::string branchId, int branchIndex,
                                               std::string branchName, const Metrics& metrics,
                                               std::optional<std::string> failureMessage)
  : m_branchId(std::move(branchId)),
    m_branchIndex(branchIndex),
    m_branchName(std::move(branchName)),
    m_metrics(metrics),
    m_failureMessage(std::move(failureMessage))
{
}

MonteCarloBranchResult::MonteCarloBranchResult(std::string branchId, int branchIndex,
                                               std::string                               branchName,
                                               const std::map<MonteCarloMetric, double>& metrics,
                                               std::optional<std::string> failureMessage)
  : MonteCarloBranchResult(std::move(branchId), branchIndex, std::move(branchName),
                           metricsOf(metrics), std::move(failureMessage))
{
}

double MonteCarloBranchResult::getMetric(MonteCarloMetric metric) const
{
    return m_metrics.at(ordinal(metric)).value_or(std::numeric_limits<double>::quiet_NaN());
}

bool MonteCarloBranchResult::operator==(const MonteCarloBranchResult& other) const
{
    return m_branchId == other.m_branchId && m_branchIndex == other.m_branchIndex &&
           m_branchName == other.m_branchName && m_failureMessage == other.m_failureMessage &&
           std::ranges::equal(m_metrics, other.m_metrics, sameMetric);
}

}  // namespace QtRocket
