#pragma once

#include <string>

namespace QtRocket
{

/// A flight data branch observed in at least one trajectory of a landing-dispersion (Monte
/// Carlo) analysis (OpenRocket's simulation/montecarlo/MonteCarloFlightBranch, a record): the
/// branch's stable identity across trajectories (as a LandingBody's: the source component's id,
/// or LandingBody::legacyBodyId()), its index in the first trajectory where it was observed, and
/// its name (MonteCarloResult::getFlightBranches(), the metrics panel's branch combo).
///
/// An immutable value; operator== is Java's record equality.
class MonteCarloFlightBranch
{
public:
    /// The branch @p branchId, first observed at index @p branchIndex, named @p branchName.
    MonteCarloFlightBranch(std::string branchId, int branchIndex, std::string branchName);

    /// The stable identity of the branch across trajectories.
    [[nodiscard]] const std::string& branchId() const noexcept { return m_branchId; }

    /// The branch index in the first trajectory where it was observed.
    [[nodiscard]] int branchIndex() const noexcept { return m_branchIndex; }

    /// The branch's name (the stage's).
    [[nodiscard]] const std::string& branchName() const noexcept { return m_branchName; }

    /// Java's toString(): the branch name, what the metrics panel's branch combo shows.
    [[nodiscard]] const std::string& toString() const noexcept { return m_branchName; }

    [[nodiscard]] bool operator==(const MonteCarloFlightBranch& other) const = default;

private:
    std::string m_branchId;
    int         m_branchIndex;
    std::string m_branchName;
};

}  // namespace QtRocket
