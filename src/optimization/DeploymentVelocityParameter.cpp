#include "QtRocket/optimization/DeploymentVelocityParameter.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/simulation/listeners/system/RecoveryDeviceDeploymentEndListener.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

std::string DeploymentVelocityParameter::getName() const
{
    return "Velocity at parachute deployment";
}

std::string_view DeploymentVelocityParameter::getNameKey() const
{
    return "DeploymentVelocityParameter.name";
}

UnitGroupId DeploymentVelocityParameter::getUnitGroup() const
{
    return UnitGroupId::VELOCITY;
}

std::vector<std::shared_ptr<SimulationListener>> DeploymentVelocityParameter::simulationListeners()
    const
{
    return {std::make_shared<RecoveryDeviceDeploymentEndListener>()};
}

double DeploymentVelocityParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getLast(
        FlightDataType::builtin(FlightDataTypeId::TYPE_VELOCITY_TOTAL));
}

}  // namespace QtRocket
