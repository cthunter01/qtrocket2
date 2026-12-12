#include "QtRocket/optimization/MaximumAltitudeParameter.h"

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

std::string MaximumAltitudeParameter::getName() const
{
    return "Apogee altitude";
}

std::string_view MaximumAltitudeParameter::getNameKey() const
{
    return "MaximumAltitudeParameter.name";
}

UnitGroupId MaximumAltitudeParameter::getUnitGroup() const
{
    return UnitGroupId::DISTANCE;
}

std::vector<std::shared_ptr<SimulationListener>> MaximumAltitudeParameter::simulationListeners()
    const
{
    return {std::make_shared<ApogeeEndListener>()};
}

double MaximumAltitudeParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getMaximum(
        FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE));
}

}  // namespace QtRocket
