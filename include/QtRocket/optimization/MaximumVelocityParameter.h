#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/optimization/SimulationBasedParameter.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

class FlightData;
class SimulationListener;

/// An optimizable parameter (OpenRocket's
/// optimization/rocketoptimization/parameters/MaximumVelocityParameter): the maximum velocity of a
/// flight: the largest total velocity (FlightDataTypeId::TYPE_VELOCITY_TOTAL) of its first branch,
/// flown until apogee. Its flight has a new ApogeeEndListener (fresh objects per flight).
class MaximumVelocityParameter final : public SimulationBasedParameter
{
public:
    MaximumVelocityParameter() = default;

    /// "Maximum velocity".
    [[nodiscard]] std::string getName() const override;

    /// "MaximumVelocityParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// UnitGroupId::VELOCITY.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

    /// A new ApogeeEndListener: the flight ends at apogee.
    [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> simulationListeners()
        const override;

protected:
    /// The largest FlightDataTypeId::TYPE_VELOCITY_TOTAL of the first branch.
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override;
};

}  // namespace QtRocket
