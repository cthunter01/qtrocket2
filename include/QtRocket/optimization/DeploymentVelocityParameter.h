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
/// optimization/rocketoptimization/parameters/DeploymentVelocityParameter): the velocity at the
/// deployment of a recovery device: the last total velocity (FlightDataTypeId::TYPE_VELOCITY_TOTAL)
/// of the first branch of a flight that ends when the first recovery device deploys. Its flight has
/// a new RecoveryDeviceDeploymentEndListener (fresh objects per flight).
class DeploymentVelocityParameter final : public SimulationBasedParameter
{
public:
    DeploymentVelocityParameter() = default;

    /// "Velocity at parachute deployment".
    [[nodiscard]] std::string getName() const override;

    /// "DeploymentVelocityParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// UnitGroupId::VELOCITY.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

    /// A new RecoveryDeviceDeploymentEndListener: the flight ends when a recovery device deploys.
    [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> simulationListeners()
        const override;

protected:
    /// The last FlightDataTypeId::TYPE_VELOCITY_TOTAL of the first branch.
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override;
};

}  // namespace QtRocket
