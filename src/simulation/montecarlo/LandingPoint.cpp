#include "QtRocket/simulation/montecarlo/LandingPoint.h"

#include <cmath>
#include <string>
#include <utility>

#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

LandingPoint::LandingPoint(std::string bodyId, int branchIndex, std::string branchName, double east,
                           double north)
  : m_bodyId(std::move(bodyId)),
    m_branchIndex(branchIndex),
    m_branchName(std::move(branchName)),
    m_east(east),
    m_north(north)
{
}

LandingPoint::LandingPoint(int branchIndex, std::string branchName, double east, double north)
  : LandingPoint(LandingBody::legacyBodyId(branchIndex), branchIndex, std::move(branchName), east,
                 north)
{
}

double LandingPoint::rangeFromPad() const noexcept
{
    // Java's Math.hypot (not OpenRocket's MathUtil.hypot).
    return std::hypot(m_east, m_north);
}

bool LandingPoint::operator==(const LandingPoint& other) const noexcept
{
    return m_bodyId == other.m_bodyId && m_branchIndex == other.m_branchIndex &&
           m_branchName == other.m_branchName &&
           MathUtil::javaDoubleCompare(m_east, other.m_east) == 0 &&
           MathUtil::javaDoubleCompare(m_north, other.m_north) == 0;
}

}  // namespace QtRocket
