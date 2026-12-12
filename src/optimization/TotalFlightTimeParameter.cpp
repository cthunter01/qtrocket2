#include "QtRocket/optimization/TotalFlightTimeParameter.h"

#include <string>
#include <string_view>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

std::string TotalFlightTimeParameter::getName() const
{
    return "Total flight time";
}

std::string_view TotalFlightTimeParameter::getNameKey() const
{
    return "TotalFlightTimeParameter.name";
}

UnitGroupId TotalFlightTimeParameter::getUnitGroup() const
{
    return UnitGroupId::LONG_TIME;
}

double TotalFlightTimeParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getLast(FlightDataType::builtin(FlightDataTypeId::TYPE_TIME));
}

}  // namespace QtRocket
