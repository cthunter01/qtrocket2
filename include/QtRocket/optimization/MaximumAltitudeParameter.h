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
/// optimization/rocketoptimization/parameters/MaximumAltitudeParameter): the maximum altitude of a
/// flight: the largest altitude (FlightDataTypeId::TYPE_ALTITUDE) of its first branch, flown until
/// apogee. Its flight has a new ApogeeEndListener (fresh objects per flight).
class MaximumAltitudeParameter final : public SimulationBasedParameter
{
public:
    MaximumAltitudeParameter() = default;

    /// "Apogee altitude".
    [[nodiscard]] std::string getName() const override;

    /// "MaximumAltitudeParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// UnitGroupId::DISTANCE.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

    /// A new ApogeeEndListener: the flight ends at apogee.
    [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> simulationListeners()
        const override;

protected:
    /// The largest FlightDataTypeId::TYPE_ALTITUDE of the first branch.
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override;
};

}  // namespace QtRocket
