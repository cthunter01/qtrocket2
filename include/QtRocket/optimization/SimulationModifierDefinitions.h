#pragma once

#include <span>

#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/rocket/ComponentKind.h"

/// The kinds of component modifier of OpenRocket's DefaultSimulationModifierService
/// (optimization/services/DefaultSimulationModifierService.java) as ComponentModifierDefinitions:
/// its table of definitions per component class (forKind()) and the definitions of its conditional
/// modifiers, which every component of a class gets when a condition holds (the functions below).
/// DefaultSimulationModifierService makes the modifiers of a rocket from them; the three
/// conditional modifiers of a value a component keeps per flight configuration are
/// FlightConfigurationModifier's kinds.
///
/// The texts are the English of OpenRocket's messages.properties with their keys (Java's
/// trans.get() of the key and of the key followed by ".desc"); a getter and a setter are those
/// Java's reflection finds for the definition's method name ("get" and "set" followed by it,
/// GenericComponentModifier), called on the component as the class that declares them.
///
/// Deviation from OpenRocket: no reflection; a definition holds its getter, setter and automatic
/// gate as functions (ComponentModifierDefinition).
namespace QtRocket::SimulationModifierDefinitions
{

/// The definitions of OpenRocket's table for the concrete class @p kind, in the table's order
/// (Java's definitions.get(c.getClass()): the exact class, so a nose cone gets none of a
/// transition's): NOSE_CONE length, diameter (unless the base radius is automatic), thickness
/// (unless filled); TRANSITION length, fore and aft diameter (unless automatic), thickness
/// (unless filled); BODY_TUBE length, outer diameter (unless automatic), thickness (unless
/// filled); TRAPEZOID_FIN_SET root chord, tip chord, sweep, height, cant angle;
/// ELLIPTICAL_FIN_SET root chord, height, cant angle; FREEFORM_FIN_SET cant angle; LAUNCH_LUG
/// length, outer diameter, thickness; MASS_COMPONENT mass; PARACHUTE diameter, drag
/// coefficient; STREAMER length, width, aspect ratio, drag coefficient (unless automatic). Empty
/// for every other kind. The span stays valid for the whole run of the program.
[[nodiscard]] std::span<const ComponentModifierDefinition> forKind(ComponentKind kind);

/// "optimization.modifier.rocketcomponent.overrideMass", the overridden mass
/// (RocketComponent::getOverrideMass(), UnitGroupId::MASS) of a component of @p kind: the service
/// makes it for a component whose mass is overridden, with the default range.
[[nodiscard]] ComponentModifierDefinition overrideMass(ComponentKind kind);

/// "optimization.modifier.rocketcomponent.overrideCG", the overridden CG
/// (RocketComponent::getOverrideCGX(), UnitGroupId::LENGTH) of a component of @p kind: the service
/// makes it for a component whose CG is overridden, with the range [0, the component's length].
[[nodiscard]] ComponentModifierDefinition overrideCg(ComponentKind kind);

/// "optimization.modifier.motormount.overhang", the motor overhang (MotorMount's, LENGTH) of a
/// component of @p kind, a motor mount (BODY_TUBE or INNER_TUBE): the service makes it for a
/// component that is a mount (MotorMount::isMotorMount()), with the default range.
[[nodiscard]] ComponentModifierDefinition motorOverhang(ComponentKind kind);

/// "optimization.modifier.internalcomponent.position", the axial offset
/// (RocketComponent::getAxialOffset(), LENGTH) of an InternalComponent of @p kind, with the range
/// [0, the parent's length].
[[nodiscard]] ComponentModifierDefinition internalComponentPosition(ComponentKind kind);

/// "optimization.modifier.finset.position", the axial offset of a FinSet of @p kind, with the
/// range [0, the parent's length].
[[nodiscard]] ComponentModifierDefinition finSetPosition(ComponentKind kind);

/// "optimization.modifier.launchlug.position", the axial offset of a LaunchLug (@p kind), with
/// the range [0, the parent's length].
[[nodiscard]] ComponentModifierDefinition launchLugPosition(ComponentKind kind);

/// "optimization.modifier.nosecone.shapeparameter" or "...transition.shapeparameter" (Java's
/// "optimization.modifier." followed by the lower-case simple class name), the shape parameter
/// (Transition::getShapeParameter(), UnitGroupId::NONE) of a NOSE_CONE or TRANSITION: the service
/// makes it when the shape uses a parameter, with the shape's range.
/// @throws BugError for another kind
[[nodiscard]] ComponentModifierDefinition shapeParameter(ComponentKind kind);

}  // namespace QtRocket::SimulationModifierDefinitions
