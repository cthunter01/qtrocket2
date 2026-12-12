#include "QtRocket/optimization/ComponentModifier.h"

#include <format>
#include <utility>

#include "ModifierSupport.h"
#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/GenericModifier.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

/// The texts of @p definition, which must have a getter and a setter.
[[nodiscard]] SimulationModifier::Texts textsOf(const ComponentModifierDefinition& definition)
{
    if (definition.getter == nullptr || definition.setter == nullptr)
    {
        bug(std::format("The modifier definition {} has no getter or no setter",
                        definition.texts.nameKey));
    }
    return definition.texts;
}

}  // namespace

ComponentModifier::ComponentModifier(ComponentModifierDefinition definition,
                                     const Uuid&                 componentId)
  : GenericModifier(textsOf(definition),
                    RelatedComponent{.id = componentId, .kind = definition.componentKind},
                    definition.unitGroup, definition.multiplier),
    m_definition(std::move(definition))
{
}

Result<double> ComponentModifier::readValue(const Simulation& simulation) const
{
    const RocketComponent* const component = ModifierSupport::findModifiedComponent(
        simulation.getRocket(), getComponentId(), m_definition.componentKind);
    if (component == nullptr)
    {
        return ModifierSupport::componentNotFound(m_definition.componentKind);
    }
    return m_definition.getter(*component);
}

Result<void> ComponentModifier::writeValue(Simulation& simulation, double value) const
{
    RocketComponent* const component = ModifierSupport::findModifiedComponent(
        simulation.getRocket(), getComponentId(), m_definition.componentKind);
    if (component == nullptr)
    {
        return ModifierSupport::componentNotFound(m_definition.componentKind);
    }
    m_definition.setter(*component, value);
    return {};
}

}  // namespace QtRocket
