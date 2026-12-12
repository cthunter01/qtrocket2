#pragma once

#include "QtRocket/optimization/AbstractSimulationModifier.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class Simulation;

/// A simulation modifier that reads and writes one double of an object of the simulation through
/// a getter and a setter, with a multiplier between the stored value and the modifier's SI value
/// (OpenRocket's optimization/rocketoptimization/modifiers/GenericModifier: the stored value
/// times the multiplier is the modifier's value, so a radius with the multiplier 2 is optimized as
/// a diameter).
///
/// - getCurrentSIValue(): readValue() times the multiplier.
/// - modify(): writeValue() of the SI value the scaled value stands for, divided by the
///   multiplier.
///
/// A subclass implements readValue() and writeValue(): Java's getModifiedObject() (the object of
/// the simulation that is modified: a component found by its id, ComponentModifier; a flight
/// configuration's entry of it, FlightConfigurationModifier) together with the getter or the
/// setter that Java finds by reflection.
///
/// Deviations from OpenRocket: no reflection (Java's methodName and modifiedClass; the subclass
/// knows its getter and setter); Java's IllegalArgumentException for a multiplier of zero is a
/// BugError. Not ported: toString() (OpenRocket's log text only).
class GenericModifier : public AbstractSimulationModifier
{
public:
    /// The multiplier by which the stored value is multiplied to give the modifier's value.
    [[nodiscard]] double getMultiplier() const noexcept { return m_multiplier; }

    /// readValue() times the multiplier; readValue()'s Error.
    [[nodiscard]] Result<double> getCurrentSIValue(const Simulation& simulation) const override;

    /// writeValue() of the SI value @p scaledValue stands for, divided by the multiplier;
    /// writeValue()'s Error.
    [[nodiscard]] Result<void> modify(Simulation& simulation, double scaledValue) const override;

protected:
    /// A modifier as AbstractSimulationModifier's constructor makes it, with @p multiplier.
    /// @throws BugError when @p multiplier is zero within MathUtil::equals() (Java:
    ///         IllegalArgumentException "multiplier is zero")
    GenericModifier(Texts texts, RelatedComponent relatedComponent, UnitGroupId unitGroup,
                    double multiplier);

    /// The value the getter of the modified object of @p simulation gives (before the
    /// multiplier), or the Error that the object cannot be found.
    [[nodiscard]] virtual Result<double> readValue(const Simulation& simulation) const = 0;

    /// Sets @p value (the value as the object stores it: after the division by the multiplier)
    /// through the setter of the modified object of @p simulation, or gives the Error that the
    /// object cannot be found.
    [[nodiscard]] virtual Result<void> writeValue(Simulation& simulation, double value) const = 0;

private:
    double m_multiplier;
};

}  // namespace QtRocket
