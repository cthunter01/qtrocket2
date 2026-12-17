#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"

#include <string>
#include <utility>

namespace QtRocket
{

MonteCarloFlightBranch::MonteCarloFlightBranch(std::string branchId, int branchIndex,
                                               std::string branchName)
  : m_branchId(std::move(branchId)), m_branchIndex(branchIndex), m_branchName(std::move(branchName))
{
}

}  // namespace QtRocket
