#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"

#include <string>
#include <utility>

namespace QtRocket
{

LandingBodyFailure::LandingBodyFailure(std::string bodyId, int branchIndex, std::string branchName,
                                       std::string message)
  : m_bodyId(std::move(bodyId)),
    m_branchIndex(branchIndex),
    m_branchName(std::move(branchName)),
    m_message(std::move(message))
{
}

}  // namespace QtRocket
