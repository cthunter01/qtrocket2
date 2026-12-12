#include "QtRocket/optimization/LandingDistanceParameter.h"

#include <string>
#include <string_view>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

std::string LandingDistanceParameter::getName() const
{
    return "Landing distance";
}

std::string_view LandingDistanceParameter::getNameKey() const
{
    return "LandingDistanceParameter.name";
}

UnitGroupId LandingDistanceParameter::getUnitGroup() const
{
    return UnitGroupId::DISTANCE;
}

double LandingDistanceParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getLast(
        FlightDataType::builtin(FlightDataTypeId::TYPE_POSITION_XY));
}

}  // namespace QtRocket
