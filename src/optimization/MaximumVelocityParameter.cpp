#include "QtRocket/optimization/MaximumVelocityParameter.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/simulation/listeners/system/ApogeeEndListener.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

std::string MaximumVelocityParameter::getName() const
{
    return "Maximum velocity";
}

std::string_view MaximumVelocityParameter::getNameKey() const
{
    return "MaximumVelocityParameter.name";
}

UnitGroupId MaximumVelocityParameter::getUnitGroup() const
{
    return UnitGroupId::VELOCITY;
}

std::vector<std::shared_ptr<SimulationListener>> MaximumVelocityParameter::simulationListeners()
    const
{
    return {std::make_shared<ApogeeEndListener>()};
}

double MaximumVelocityParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getMaximum(
        FlightDataType::builtin(FlightDataTypeId::TYPE_VELOCITY_TOTAL));
}

}  // namespace QtRocket
