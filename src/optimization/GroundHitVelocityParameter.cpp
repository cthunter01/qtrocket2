#include "QtRocket/optimization/GroundHitVelocityParameter.h"

#include <string>
#include <string_view>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

std::string GroundHitVelocityParameter::getName() const
{
    return "Ground hit speed";
}

std::string_view GroundHitVelocityParameter::getNameKey() const
{
    return "GroundHitVelocityParameter.name";
}

UnitGroupId GroundHitVelocityParameter::getUnitGroup() const
{
    return UnitGroupId::VELOCITY;
}

double GroundHitVelocityParameter::getResultValue(const FlightData& simulatedData) const
{
    return simulatedData.getBranch(0).getLast(
        FlightDataType::builtin(FlightDataTypeId::TYPE_VELOCITY_TOTAL));
}

}  // namespace QtRocket
