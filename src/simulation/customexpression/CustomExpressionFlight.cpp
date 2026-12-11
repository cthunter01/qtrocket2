#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"

#include <memory>
#include <optional>
#include <vector>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

/// The branch of @p status, which must have one.
[[nodiscard]] const FlightDataBranch& branchOf(const SimulationStatus& status)
{
    const std::shared_ptr<FlightDataBranch>& branch = status.getFlightDataBranch();
    if (branch == nullptr)
    {
        bug("A custom expression is evaluated on a status without a flight data branch");
    }
    return *branch;
}

}  // namespace

CustomExpressionFlight::CustomExpressionFlight(const SimulationStatus& status)
  : CustomExpressionFlight(branchOf(status), timeStepOf(status))
{
}

CustomExpressionFlight::CustomExpressionFlight(const FlightDataBranch& branch,
                                               std::optional<double>   timeStep)
  : m_branch(&branch), m_timeStep(timeStep)
{
    // A branch without rows may have no types, of which getTypes() knows nothing; Java reads
    // the last value of each as NaN, which the expressions' own placeholders are anyway.
    if (branch.getLength() == 0)
    {
        return;
    }
    const std::vector<const FlightDataType*> types = branch.getTypes();
    m_lastValues.reserve(types.size());
    for (const FlightDataType* const type : types)
    {
        m_lastValues.emplace_back(type->getSymbol(), branch.getLast(*type));
    }
}

std::optional<double> CustomExpressionFlight::timeStepOf(const SimulationStatus& status)
{
    const Simulation* const simulation = status.getSimulationConditions()->getSimulation();
    if (simulation == nullptr)
    {
        return std::nullopt;
    }
    return simulation->getOptions().getTimeStep();
}

}  // namespace QtRocket
