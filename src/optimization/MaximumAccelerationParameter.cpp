#include "QtRocket/optimization/MaximumAccelerationParameter.h"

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

std::string MaximumAccelerationParameter::getName() const
{
    return "Maximum acceleration";
}

std::string_view MaximumAccelerationParameter::getNameKey() const
{
    return "MaximumAccelerationParameter.name";
}

UnitGroupId MaximumAccelerationParameter::getUnitGroup() const
{
    return UnitGroupId::ACCELERATION;
}

std::vector<std::shared_ptr<SimulationListener>> MaximumAccelerationParameter::simulationListeners()
    const
{
    return {std::make_shared<ApogeeEndListener>()};
}

double MaximumAccelerationParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getMaximum(
        FlightDataType::builtin(FlightDataTypeId::TYPE_ACCELERATION_TOTAL));
}

}  // namespace QtRocket
