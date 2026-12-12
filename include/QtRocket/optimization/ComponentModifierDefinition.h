#pragma once

#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

class RocketComponent;

/// One kind of component modifier: what OpenRocket's DefaultSimulationModifierService knows of a
/// GenericComponentModifier it makes (its private ModifierDefinition, a row of its table of
/// definitions per component class, or one of its conditional modifiers), without reflection.
/// ComponentModifier modifies the value of one component with it.
///
/// - texts: the name, the description and their keys (Java's modifierNameKey and
///   modifierDescriptionKey, which is the name key followed by ".desc").
/// - unitGroup and multiplier: as GenericModifier's.
/// - componentKind: the concrete class whose value the definition reads and writes (Java's
///   componentClass: the key of the service's table, or the component's own class for a
///   conditional modifier). The modifier's related component has this kind, and the getter and
///   the setter may take the component as this class.
/// - getter and setter: the value as the component stores it (Java's "get" and "set" followed by
///   methodName: getLength(), setBaseRadius(), ...). A captureless lambda converts to them:
///   [](const RocketComponent& c) { return dynamic_cast<const NoseCone&>(c).getLength(); }.
/// - automatic: Java's autoMethod (isBaseRadiusAutomatic(), isFilled(), isCDAutomatic(), ...),
///   or null. The service makes no modifier of the definition for a component for which it says
///   true; ComponentModifier itself does not use it.
///
/// Deviation from OpenRocket: methodName and the reflection are the two functions.
struct ComponentModifierDefinition
{
    SimulationModifier::Texts texts;
    UnitGroupId               unitGroup{UnitGroupId::NONE};
    double                    multiplier{1.0};
    ComponentKind             componentKind{ComponentKind::ROCKET};
    double (*getter)(const RocketComponent& component){nullptr};
    void (*setter)(RocketComponent& component, double value){nullptr};
    bool (*automatic)(const RocketComponent& component){nullptr};
};

}  // namespace QtRocket
