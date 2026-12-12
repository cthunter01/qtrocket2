#pragma once

#include <string>
#include <string_view>

#include "QtRocket/optimization/SimulationBasedParameter.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

class FlightData;

/// An optimizable parameter (OpenRocket's
/// optimization/rocketoptimization/parameters/TotalFlightTimeParameter): the time of a whole
/// flight: the last time (FlightDataTypeId::TYPE_TIME) of its first branch. Its flight has no
/// listener of its own.
class TotalFlightTimeParameter final : public SimulationBasedParameter
{
public:
    TotalFlightTimeParameter() = default;

    /// "Total flight time".
    [[nodiscard]] std::string getName() const override;

    /// "TotalFlightTimeParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// UnitGroupId::LONG_TIME.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

protected:
    /// The last FlightDataTypeId::TYPE_TIME of the first branch.
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override;
};

}  // namespace QtRocket
