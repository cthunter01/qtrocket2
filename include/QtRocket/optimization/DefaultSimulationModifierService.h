#pragma once

#include <memory>
#include <vector>

namespace QtRocket
{

class OpenRocketDocument;
class Rocket;
class Simulation;
class SimulationModifier;

/// The simulation modifiers of a design (OpenRocket's
/// optimization/services/DefaultSimulationModifierService: what the Rocket optimization dialog
/// offers in its tree of available parameters).
///
/// getModifiers() goes through the rocket's components in pre-order, the rocket first (Java's
/// "for (RocketComponent c : rocket)"), and gives for each, in this order:
/// 1. a ComponentModifier of each definition of SimulationModifierDefinitions::forKind() for the
///    component's own kind, unless the definition's automatic gate says true for it (a base radius
///    that is automatic, a filled wall, an automatic drag coefficient), with the default range;
/// 2. the overridden mass when the mass is overridden (default range) and the overridden CG when
///    the CG is overridden (range [0, the component's length]);
/// 3. for a component that is a motor mount (MotorMount::isMotorMount()), the motor overhang
///    (default range) and the ignition delay (FlightConfigurationModifier IGNITION_DELAY, range
///    [0, 5]);
/// 4. the position of an InternalComponent, of a FinSet and of a LaunchLug, each with the range
///    [0, the parent's length];
/// 5. for a RecoveryDevice, the deployment delay (DEPLOYMENT_DELAY, range [0, 10]) and the
///    deployment altitude (DEPLOYMENT_ALTITUDE, default range);
/// 6. for a Transition (a NoseCone too) whose shape uses a parameter, the shape parameter, with
///    the shape's range [minParameter(), maxParameter()].
/// A conditional modifier's kind is the component's own (Java: c.getClass()).
///
/// The default range is made from the current value v of the modifier in a new simulation of the
/// rocket (its selected flight configuration; Java's new Simulation(document, rocket)):
/// setDefaultMinMax(). A range is set with setMinValue() first, then setMaxValue(), with the
/// coupling AbstractSimulationModifier keeps.
///
/// Fixed here, OpenRocket bug 167: OpenRocket's default range is setMinValue(v / 2), then
/// setMaxValue(v * 2); for a negative v the maximum v * 2 lies below the minimum v / 2 and pulls
/// it down, so the range is [2v, 2v], a singular range whose modifier changes nothing (a negative
/// cant angle of "Simulation extensions"). QtRocket's range is made of the smaller and the larger
/// of v / 2 and v * 2: [2v, v / 2]. A zero v keeps OpenRocket's [0, 0] (no sensible default: the
/// user edits it), and a positive one, a NaN and -0.0 keep OpenRocket's range. A negative v within
/// MathUtil::equals()' zero tolerance (|v| < 2.5e-9: a zero but for rounding) gets the singular
/// [v / 2, v / 2], as zero keeps [0, 0]: the setters' tolerance takes 2v and v / 2 for the same
/// value (OpenRocket's range there: [2v, 2v]).
///
/// Kept as OpenRocket has it: a position's range [0, the parent's length] assumes the component is
/// placed from the top of its parent, so the current value of a component placed otherwise can lie
/// outside its range (OpenRocket's examples have such centering rings).
///
/// Deviations from OpenRocket: no ServiceLoader (OptimizationServiceHelper and the interface
/// SimulationModifierService are not ported: this is the only service); the modifiers come as
/// std::shared_ptr (the dialog and the rocket optimization function share them); the methods are
/// static (the service has no state); Java's BugException for a modifier that cannot read its
/// current value is a BugError.
class DefaultSimulationModifierService
{
public:
    /// The factor of the default range (DEFAULT_RANGE_MULTIPLIER).
    static constexpr double kDefaultRangeMultiplier = 2.0;

    /// The modifiers of the rocket of @p document (see the class comment).
    [[nodiscard]] static std::vector<std::shared_ptr<SimulationModifier>> getModifiers(
        OpenRocketDocument& document);

    /// The modifiers of @p rocket (see the class comment). The rocket is not changed: a simulation
    /// of it is made and dropped.
    [[nodiscard]] static std::vector<std::shared_ptr<SimulationModifier>> getModifiers(
        Rocket& rocket);

    /// Gives @p modifier the default range for its current value in @p simulation (see the class
    /// comment, with the fix of OpenRocket bug 167).
    /// @throws BugError when the current value cannot be read (Java: BugException "Simulation
    ///         modifier threw exception")
    static void setDefaultMinMax(SimulationModifier& modifier, const Simulation& simulation);
};

}  // namespace QtRocket
