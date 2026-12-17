#pragma once

#include <string>

namespace QtRocket
{

/// Where one landing body of one trajectory of a landing-dispersion (Monte Carlo) analysis came
/// down, horizontally, in the launch pad's coordinate system (OpenRocket's
/// simulation/montecarlo/LandingPoint, a record): the body's stable identity (see LandingBody),
/// the branch index in this trajectory's flight data, the branch's name, and the eastward and
/// northward displacements from the pad, m (the last POSITION_X and POSITION_Y of the branch).
///
/// An immutable value. operator== is Java's record equality: the doubles compare as
/// Double.compare() does (a NaN equals a NaN, 0.0 does not equal -0.0).
class LandingPoint
{
public:
    /// The point of the body @p bodyId, the branch @p branchIndex named @p branchName, @p east
    /// and @p north of the pad, m.
    LandingPoint(std::string bodyId, int branchIndex, std::string branchName, double east,
                 double north);

    /// The point of a branch without a source component: the body
    /// LandingBody::legacyBodyId(@p branchIndex) (Java's second constructor).
    LandingPoint(int branchIndex, std::string branchName, double east, double north);

    /// The stable identity of the body across trajectories (LandingBody::bodyId()).
    [[nodiscard]] const std::string& bodyId() const noexcept { return m_bodyId; }

    /// The branch index in this trajectory's flight data.
    [[nodiscard]] int branchIndex() const noexcept { return m_branchIndex; }

    /// The name of the branch (the stage's).
    [[nodiscard]] const std::string& branchName() const noexcept { return m_branchName; }

    /// The eastward displacement from the pad, m.
    [[nodiscard]] double east() const noexcept { return m_east; }

    /// The northward displacement from the pad, m.
    [[nodiscard]] double north() const noexcept { return m_north; }

    /// The horizontal distance from the pad, m: Java's Math.hypot(east, north) (std::hypot; it
    /// may differ from Java's StrictMath in the last bit).
    [[nodiscard]] double rangeFromPad() const noexcept;

    /// Java's record equality (see the class comment).
    [[nodiscard]] bool operator==(const LandingPoint& other) const noexcept;

private:
    std::string m_bodyId;
    int         m_branchIndex;
    std::string m_branchName;
    double      m_east;
    double      m_north;
};

}  // namespace QtRocket
