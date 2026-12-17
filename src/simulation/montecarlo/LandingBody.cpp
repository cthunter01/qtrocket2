#include "QtRocket/simulation/montecarlo/LandingBody.h"

#include <format>
#include <string>
#include <utility>

namespace QtRocket
{

LandingBody::LandingBody(std::string bodyId, int branchIndex, std::string branchName)
  : m_bodyId(std::move(bodyId)), m_branchIndex(branchIndex), m_branchName(std::move(branchName))
{
}

LandingBody::LandingBody(int branchIndex, std::string branchName)
  : LandingBody(legacyBodyId(branchIndex), branchIndex, std::move(branchName))
{
}

std::string LandingBody::legacyBodyId(int branchIndex)
{
    return std::format("legacy-branch:{}", branchIndex);
}

}  // namespace QtRocket
