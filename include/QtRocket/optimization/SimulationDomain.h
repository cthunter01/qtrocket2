#pragma once

#include <optional>

#include "QtRocket/unit/Value.h"

namespace QtRocket
{

class Simulation;

/// The domain of a rocket optimization: which simulations are allowed (OpenRocket's
/// optimization/rocketoptimization/SimulationDomain). IdentitySimulationDomain allows every one,
/// StabilityDomain those within limits of their stability.
///
/// A domain has no state: getDistanceToDomain() is const, and one object may check any number of
/// simulations.
///
/// Deviation from OpenRocket: Java's Pair<Double, Value> is Distance, with the Value optional
/// (Java: null).
class SimulationDomain
{
public:
    /// How far a simulation is from the domain.
    struct Distance
    {
        /// Negative or zero: the simulation is in the domain; positive: how far it is outside;
        /// NaN: it is outside.
        double distance{0.0};
        /// What the domain measured of the simulation (the stability), or none.
        std::optional<Value> reference;
    };

    virtual ~SimulationDomain() = default;

    SimulationDomain& operator=(const SimulationDomain&) = delete;
    SimulationDomain& operator=(SimulationDomain&&)      = delete;

    /// Whether @p simulation is in the domain (see Distance); @p simulation is not changed.
    [[nodiscard]] virtual Distance getDistanceToDomain(const Simulation& simulation) const = 0;

protected:
    SimulationDomain()                        = default;
    SimulationDomain(const SimulationDomain&) = default;
    SimulationDomain(SimulationDomain&&)      = default;
};

}  // namespace QtRocket
