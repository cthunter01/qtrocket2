#pragma once

#include <optional>

#include "QtRocket/optimization/SimulationDomain.h"

namespace QtRocket
{

/// The simulation domain that includes every simulation (OpenRocket's
/// optimization/rocketoptimization/domains/IdentitySimulationDomain): the distance -1 and no
/// reference.
class IdentitySimulationDomain final : public SimulationDomain
{
public:
    IdentitySimulationDomain() = default;

    /// The distance -1, no reference.
    [[nodiscard]] Distance getDistanceToDomain(const Simulation& /*simulation*/) const override
    {
        return Distance{.distance = -1.0, .reference = std::nullopt};
    }
};

}  // namespace QtRocket
