#pragma once

#include <string>
#include <string_view>

#include "QtRocket/optimization/SimulationBasedParameter.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

class FlightData;

/// An optimizable parameter (OpenRocket's
/// optimization/rocketoptimization/parameters/GroundHitVelocityParameter): the speed at which the
/// rocket hits the ground: the last total velocity (FlightDataTypeId::TYPE_VELOCITY_TOTAL) of the
/// first branch of a whole flight. Its flight has no listener of its own.
class GroundHitVelocityParameter final : public SimulationBasedParameter
{
public:
    GroundHitVelocityParameter() = default;

    /// "Ground hit speed".
    [[nodiscard]] std::string getName() const override;

    /// "GroundHitVelocityParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// UnitGroupId::VELOCITY.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

protected:
    /// The last FlightDataTypeId::TYPE_VELOCITY_TOTAL of the first branch.
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override;
};

}  // namespace QtRocket
