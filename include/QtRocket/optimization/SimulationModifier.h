#pragma once

#include <string>

#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Simulation;

/// What modifies one value of a rocket simulation from a scaled value in [0, 1]
/// (OpenRocket's optimization/rocketoptimization/SimulationModifier): the scaled value 0 is the
/// modifier's minimum, 1 its maximum, both in SI units. The rocket optimization's points are made
/// of such scaled values, one per modifier (RocketOptimizationFunction).
///
/// A modifier names the value of a component of a rocket by the component's id and kind
/// (getRelatedComponent()), never by a pointer: it reads and writes the value of the component
/// with that id in whatever simulation it is given (a copy of the rocket for every evaluation:
/// see RocketOptimizationFunction), and stays valid across a TREE or UNDO event of the design.
///
/// Texts: getName() and getDescription() are the English texts of OpenRocket's
/// messages.properties, getNameKey() and getDescriptionKey() their translation keys (the GUI
/// shows the translation, util/OptimizationText).
///
/// changed() is emitted when the minimum or the maximum changes, not when a value is modified
/// (Java: ChangeSource, "the implementation must fire change events when the minimum and maximum
/// ranges are modified").
///
/// Deviations from OpenRocket:
/// - getRelatedObject() (a RocketComponent in every modifier OpenRocket makes) is
///   getRelatedComponent(): the component's id and kind.
/// - getUnitGroup() gives the id of a process-wide group (unitGroup()), not the group object.
/// - Java's OptimizationException out of getCurrentSIValue(), getCurrentScaledValue(), modify()
///   and initialize() is the Error of their Result.
/// - Java's equals() is equals() (the modifier is no value type: no operator==); hashCode() is not
///   ported (no container hashes modifiers).
/// - initialize(), modify() and the getters are const: they change the simulation, not the
///   modifier.
class SimulationModifier
{
public:
    /// The component a modifier modifies: its id and its kind (Java: the related RocketComponent,
    /// whose equals() compares the class and the id).
    struct RelatedComponent
    {
        Uuid          id;
        ComponentKind kind{ComponentKind::ROCKET};

        [[nodiscard]] bool operator==(const RelatedComponent& other) const noexcept = default;
    };

    /// The texts of a modifier: the English name and description and their translation keys.
    struct Texts
    {
        std::string nameKey;         ///< "optimization.modifier.nosecone.length"
        std::string name;            ///< "Length"
        std::string descriptionKey;  ///< "optimization.modifier.nosecone.length.desc"
        std::string description;     ///< "Optimize the nose cone length."
    };

    virtual ~SimulationModifier() = default;

    SimulationModifier& operator=(const SimulationModifier&) = delete;
    SimulationModifier& operator=(SimulationModifier&&)      = delete;

    /// A short name of the modifier, in English ("Length").
    [[nodiscard]] virtual const std::string& getName() const = 0;

    /// The translation key of getName() ("optimization.modifier.nosecone.length").
    [[nodiscard]] virtual const std::string& getNameKey() const = 0;

    /// A longer description, in English ("Optimize the nose cone length.").
    [[nodiscard]] virtual const std::string& getDescription() const = 0;

    /// The translation key of getDescription() (getNameKey() followed by ".desc").
    [[nodiscard]] virtual const std::string& getDescriptionKey() const = 0;

    /// The component the modifier modifies (Java: getRelatedObject()), by which a GUI groups the
    /// modifiers.
    [[nodiscard]] virtual const RelatedComponent& getRelatedComponent() const = 0;

    /// The current value in @p simulation, in SI units; an Error when it cannot be read (the
    /// component is not in the simulation's rocket).
    [[nodiscard]] virtual Result<double> getCurrentSIValue(const Simulation& simulation) const = 0;

    /// The value of the scaled value 0, in SI units.
    [[nodiscard]] virtual double getMinValue() const = 0;

    /// Sets the value of the scaled value 0, in SI units.
    virtual void setMinValue(double value) = 0;

    /// The value of the scaled value 1, in SI units.
    [[nodiscard]] virtual double getMaxValue() const = 0;

    /// Sets the value of the scaled value 1, in SI units.
    virtual void setMaxValue(double value) = 0;

    /// The unit group of the values (getCurrentSIValue(), the minimum and the maximum).
    [[nodiscard]] virtual UnitGroupId getUnitGroup() const = 0;

    /// The current value in @p simulation, scaled: normally in [0, 1], outside when the current
    /// value lies outside the range; an Error when it cannot be read.
    [[nodiscard]] virtual Result<double> getCurrentScaledValue(
        const Simulation& simulation) const = 0;

    /// Sets the value in @p simulation to the one @p scaledValue (normally in [0, 1]) stands for;
    /// an Error when it cannot be set.
    [[nodiscard]] virtual Result<void> modify(Simulation& simulation, double scaledValue) const = 0;

    /// Called once at the start of an optimization, to configure @p simulation or its rocket as
    /// the modifier needs it (FlightConfigurationModifier's deployment altitude sets the
    /// deployment event, as OpenRocket does); the other modifiers do nothing.
    [[nodiscard]] virtual Result<void> initialize(Simulation& simulation) const = 0;

    /// Whether @p other is the equivalent modifier: the same modification, also of another rocket
    /// instance with a component of the same id (Java's equals()).
    [[nodiscard]] virtual bool equals(const SimulationModifier& other) const = 0;

    /// Emitted when the minimum or the maximum changes.
    [[nodiscard]] virtual Signal<>& changed() = 0;

protected:
    SimulationModifier()                          = default;
    SimulationModifier(const SimulationModifier&) = default;
    SimulationModifier(SimulationModifier&&)      = default;
};

}  // namespace QtRocket
