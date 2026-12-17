#pragma once

#include <string>

namespace QtRocket
{

/// One independently simulated landing body of a landing-dispersion (Monte Carlo) analysis: a
/// flight data branch that reached the ground and that the analysis follows from trajectory to
/// trajectory (OpenRocket's simulation/montecarlo/LandingBody, a record): its stable identity,
/// the branch index in the first trajectory where it was observed, and the branch's name to
/// show (MonteCarloResult::getLandingBodies()).
///
/// The identity (bodyId()) is the id of the component the branch describes
/// (FlightDataBranch::getSourceComponentId(), Uuid::toString(): the top stage for the sustainer,
/// the separated stage for a booster), which every trajectory's copy of the rocket keeps, so a
/// body is the same body whatever its branch index in a trajectory; a branch without a source
/// component (imported or synthetic data) is known by its index, legacyBodyId().
///
/// An immutable value; operator== is Java's record equality (the components compared one by
/// one; no double among them).
class LandingBody
{
public:
    /// A body known by @p bodyId, first observed as the branch @p branchIndex named
    /// @p branchName.
    LandingBody(std::string bodyId, int branchIndex, std::string branchName);

    /// A body of a branch without a source component: legacyBodyId(@p branchIndex) (Java's
    /// second constructor).
    LandingBody(int branchIndex, std::string branchName);

    /// The identity of a body whose branch has no source component: "legacy-branch:" followed
    /// by @p branchIndex (Java: package-private; MonteCarloTrajectory uses it).
    [[nodiscard]] static std::string legacyBodyId(int branchIndex);

    /// The stable identity of the body across trajectories (see the class comment).
    [[nodiscard]] const std::string& bodyId() const noexcept { return m_bodyId; }

    /// The branch index in the first trajectory where the body was observed.
    [[nodiscard]] int branchIndex() const noexcept { return m_branchIndex; }

    /// The name to show: the branch's name (the stage's).
    [[nodiscard]] const std::string& branchName() const noexcept { return m_branchName; }

    /// Java's toString(): the branch name, what the results dialog's body combo shows.
    [[nodiscard]] const std::string& toString() const noexcept { return m_branchName; }

    [[nodiscard]] bool operator==(const LandingBody& other) const = default;

private:
    std::string m_bodyId;
    int         m_branchIndex;
    std::string m_branchName;
};

}  // namespace QtRocket
