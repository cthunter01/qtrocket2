#pragma once

#include <string>
#include <string_view>

#include "QtRocket/optimization/SimulationBasedParameter.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

class FlightData;

/// An optimizable parameter (OpenRocket's
/// optimization/rocketoptimization/parameters/LandingDistanceParameter): the distance from the
/// launch point at which the rocket lands: the last lateral distance
/// (FlightDataTypeId::TYPE_POSITION_XY) of the first branch of a whole flight. Its flight has no
/// listener of its own.
class LandingDistanceParameter final : public SimulationBasedParameter
{
public:
    LandingDistanceParameter() = default;

    /// "Landing distance".
    [[nodiscard]] std::string getName() const override;

    /// "LandingDistanceParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// UnitGroupId::DISTANCE.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

protected:
    /// The last FlightDataTypeId::TYPE_POSITION_XY of the first branch.
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override;
};

}  // namespace QtRocket
