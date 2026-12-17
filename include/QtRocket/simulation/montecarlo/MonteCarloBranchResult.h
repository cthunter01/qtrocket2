#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>

#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

namespace QtRocket
{

/// The scalar outputs and the status of one flight data branch of one trajectory of a
/// landing-dispersion (Monte Carlo) analysis (OpenRocket's simulation/montecarlo/
/// MonteCarloBranchResult, a record): the branch's stable identity (as MonteCarloFlightBranch's),
/// its index in this trajectory's flight data, its name, the metrics that were found (finite
/// values only, as MonteCarloTrajectory::extractBranchResults() takes them) and the description
/// of the branch's simulation abort, if it had one.
///
/// An immutable value. operator== is Java's record equality: the metrics compare as
/// EnumMap.equals() over Doubles does (the same metrics present, each pair of values equal as
/// Double.equals() has it).
///
/// Deviation: Java keeps the metrics in an EnumMap; here they are an array by ordinal() of the
/// metrics, empty for a metric that is not there (Metrics), the same thing without a node per
/// value (an analysis keeps one per branch and trajectory, up to 100000 trajectories).
class MonteCarloBranchResult
{
public:
    /// The metrics by ordinal() of their MonteCarloMetric; nullopt for one that is not there.
    using Metrics = std::array<std::optional<double>, kMonteCarloMetricCount>;

    /// The result of the branch @p branchId at index @p branchIndex named @p branchName, with
    /// the metrics @p metrics, and the abort @p failureMessage (nullopt: none; Java: null).
    MonteCarloBranchResult(std::string branchId, int branchIndex, std::string branchName,
                           const Metrics& metrics, std::optional<std::string> failureMessage);

    /// The same with the metrics given as Java's map (each one there is present).
    MonteCarloBranchResult(std::string branchId, int branchIndex, std::string branchName,
                           const std::map<MonteCarloMetric, double>& metrics,
                           std::optional<std::string>                failureMessage);

    /// The stable identity of the branch across trajectories.
    [[nodiscard]] const std::string& branchId() const noexcept { return m_branchId; }

    /// The branch index in this trajectory's flight data.
    [[nodiscard]] int branchIndex() const noexcept { return m_branchIndex; }

    /// The branch's name (the stage's).
    [[nodiscard]] const std::string& branchName() const noexcept { return m_branchName; }

    /// The metrics that are there (see Metrics).
    [[nodiscard]] const Metrics& metrics() const noexcept { return m_metrics; }

    /// The description of the branch's simulation abort; nullopt when it had none.
    [[nodiscard]] const std::optional<std::string>& failureMessage() const noexcept
    {
        return m_failureMessage;
    }

    /// The value of @p metric, or NaN when it is not there (Java: getOrDefault(metric, NaN)).
    [[nodiscard]] double getMetric(MonteCarloMetric metric) const;

    /// Java's record equality (see the class comment).
    [[nodiscard]] bool operator==(const MonteCarloBranchResult& other) const;

private:
    std::string                m_branchId;
    int                        m_branchIndex;
    std::string                m_branchName;
    Metrics                    m_metrics;
    std::optional<std::string> m_failureMessage;
};

}  // namespace QtRocket
