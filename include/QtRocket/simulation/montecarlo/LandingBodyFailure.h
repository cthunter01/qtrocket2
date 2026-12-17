#pragma once

#include <string>

namespace QtRocket
{

/// A simulation abort of one landing body of one trajectory of a landing-dispersion (Monte
/// Carlo) analysis (OpenRocket's simulation/montecarlo/LandingBodyFailure, a record): the body's
/// stable identity (see LandingBody), the branch index in this trajectory's flight data, the
/// branch's name, and the description of the abort (the text of the branch's first SIM_ABORT
/// event: MonteCarloTrajectory::extractBodyFailures()).
///
/// An immutable value; operator== is Java's record equality.
class LandingBodyFailure
{
public:
    /// The abort of the body @p bodyId, the branch @p branchIndex named @p branchName, described
    /// by @p message.
    LandingBodyFailure(std::string bodyId, int branchIndex, std::string branchName,
                       std::string message);

    /// The stable identity of the body across trajectories (LandingBody::bodyId()).
    [[nodiscard]] const std::string& bodyId() const noexcept { return m_bodyId; }

    /// The branch index in this trajectory's flight data.
    [[nodiscard]] int branchIndex() const noexcept { return m_branchIndex; }

    /// The name of the branch (the stage's).
    [[nodiscard]] const std::string& branchName() const noexcept { return m_branchName; }

    /// The description of the abort.
    [[nodiscard]] const std::string& message() const noexcept { return m_message; }

    [[nodiscard]] bool operator==(const LandingBodyFailure& other) const = default;

private:
    std::string m_bodyId;
    int         m_branchIndex;
    std::string m_branchName;
    std::string m_message;
};

}  // namespace QtRocket
