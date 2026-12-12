#pragma once

#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/GenericModifier.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Simulation;

/// A simulation modifier of one value of one component of the rocket (OpenRocket's
/// optimization/rocketoptimization/modifiers/GenericComponentModifier, a GenericModifier whose
/// modified object is the component with a given id): a ComponentModifierDefinition applied to the
/// component with the id componentId. The value is read and written in the component with that id
/// in the rocket of the simulation it is given (Rocket::findComponent(), as Java's
/// simulation.getRocket().findComponent(componentId)); the modifier holds no pointer.
///
/// The related component is (componentId, the definition's componentKind); the texts, the unit
/// group and the multiplier are the definition's.
///
/// When the rocket of the simulation has no component with the id, readValue() and writeValue()
/// fail with ErrorCode::NOT_FOUND "Could not find component of type <class> with correct ID"
/// (Java's OptimizationException; <class> is the Java class name of the definition's kind,
/// className()). A component of the id but of another kind than the definition's is a BugError
/// (Java: the reflected method refuses it with an IllegalArgumentException, a BugException).
class ComponentModifier : public GenericModifier
{
public:
    /// The modifier of @p definition for the component with the id @p componentId, with the range
    /// [0, 1].
    /// @throws BugError when the definition has no getter or no setter, or a multiplier of zero
    ComponentModifier(ComponentModifierDefinition definition, const Uuid& componentId);

    /// The definition (its texts, unit group and multiplier are the modifier's).
    [[nodiscard]] const ComponentModifierDefinition& getDefinition() const noexcept
    {
        return m_definition;
    }

    /// The id of the component the modifier modifies.
    [[nodiscard]] const Uuid& getComponentId() const noexcept { return getRelatedComponent().id; }

protected:
    /// The definition's getter on the component of the id in @p simulation's rocket.
    [[nodiscard]] Result<double> readValue(const Simulation& simulation) const override;

    /// The definition's setter on the component of the id in @p simulation's rocket.
    [[nodiscard]] Result<void> writeValue(Simulation& simulation, double value) const override;

private:
    ComponentModifierDefinition m_definition;
};

}  // namespace QtRocket
