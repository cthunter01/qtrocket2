#include "QtRocket/optimization/DefaultSimulationModifierService.h"

#include <format>
#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/FlightConfigurationModifier.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/SimulationModifierDefinitions.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InternalComponent.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// The modifier of @p definition for @p component.
[[nodiscard]] std::shared_ptr<SimulationModifier> modifierOf(ComponentModifierDefinition definition,
                                                             const RocketComponent&      component)
{
    return std::make_shared<ComponentModifier>(std::move(definition), component.getId());
}

/// Adds @p modifier to @p modifiers with the range [@p min, @p max], set in that order.
void addWithRange(Modifiers& modifiers, std::shared_ptr<SimulationModifier> modifier, double min,
                  double max)
{
    modifier->setMinValue(min);
    modifier->setMaxValue(max);
    modifiers.push_back(std::move(modifier));
}

/// Adds @p modifier to @p modifiers with the default range in @p simulation.
void addWithDefaultRange(Modifiers& modifiers, std::shared_ptr<SimulationModifier> modifier,
                         const Simulation& simulation)
{
    DefaultSimulationModifierService::setDefaultMinMax(*modifier, simulation);
    modifiers.push_back(std::move(modifier));
}

/// The modifiers of the table for @p component (DefaultSimulationModifierService.java:132-151).
void addTableModifiers(Modifiers& modifiers, const RocketComponent& component,
                       const Simulation& simulation)
{
    for (const ComponentModifierDefinition& definition :
         SimulationModifierDefinitions::forKind(component.kind()))
    {
        // Ignore modifier if value is set to automatic
        if (definition.automatic != nullptr && definition.automatic(component))
        {
            continue;
        }
        addWithDefaultRange(modifiers, modifierOf(definition, component), simulation);
    }
}

/// The overridden mass and CG of @p component (DefaultSimulationModifierService.java:154-173).
void addOverrideModifiers(Modifiers& modifiers, const RocketComponent& component,
                          const Simulation& simulation)
{
    // Add override modifiers if mass/CG is overridden
    if (component.isMassOverridden())
    {
        addWithDefaultRange(
            modifiers,
            modifierOf(SimulationModifierDefinitions::overrideMass(component.kind()), component),
            simulation);
    }
    if (component.isCGOverridden())
    {
        addWithRange(
            modifiers,
            modifierOf(SimulationModifierDefinitions::overrideCg(component.kind()), component), 0.0,
            component.getLength());
    }
}

/// The motor overhang and ignition delay of a motor mount (DefaultSimulationModifierService.java:
/// 176-202).
void addMotorMountModifiers(Modifiers& modifiers, const RocketComponent& component,
                            const Simulation& simulation)
{
    // Conditional motor mount parameters
    const auto* const mount = dynamic_cast<const MotorMount*>(&component);
    if (mount == nullptr || !mount->isMotorMount())
    {
        return;
    }
    // Motor overhang
    addWithDefaultRange(
        modifiers,
        modifierOf(SimulationModifierDefinitions::motorOverhang(component.kind()), component),
        simulation);
    // Motor ignition delay
    addWithRange(modifiers,
                 std::make_shared<FlightConfigurationModifier>(
                     FlightConfigurationModifier::Parameter::IGNITION_DELAY, component.kind(),
                     component.getId()),
                 0.0, 5.0);
}

/// The positions of an internal component, a fin set and a launch lug, each in [0, the parent's
/// length] (DefaultSimulationModifierService.java:205-244).
void addPositionModifiers(Modifiers& modifiers, const RocketComponent& component)
{
    const RocketComponent* const parent      = component.getParent();
    const auto                   addPosition = [&modifiers, &component,
                                                parent](ComponentModifierDefinition definition) {
        QTROCKET_ASSERT(parent != nullptr);
        addWithRange(modifiers, modifierOf(std::move(definition), component), 0.0,
                     parent->getLength());
    };
    // Inner component positioning
    if (dynamic_cast<const InternalComponent*>(&component) != nullptr)
    {
        addPosition(SimulationModifierDefinitions::internalComponentPosition(component.kind()));
    }
    // Custom min/max for fin set position
    if (dynamic_cast<const FinSet*>(&component) != nullptr)
    {
        addPosition(SimulationModifierDefinitions::finSetPosition(component.kind()));
    }
    // Custom min/max for launch lug position
    if (dynamic_cast<const LaunchLug*>(&component) != nullptr)
    {
        addPosition(SimulationModifierDefinitions::launchLugPosition(component.kind()));
    }
}

/// The deployment delay and altitude of a recovery device (DefaultSimulationModifierService.java:
/// 247-286).
void addRecoveryDeviceModifiers(Modifiers& modifiers, const RocketComponent& component,
                                const Simulation& simulation)
{
    // Recovery device deployment altitude and delay
    if (dynamic_cast<const RecoveryDevice*>(&component) == nullptr)
    {
        return;
    }
    addWithRange(modifiers,
                 std::make_shared<FlightConfigurationModifier>(
                     FlightConfigurationModifier::Parameter::DEPLOYMENT_DELAY, component.kind(),
                     component.getId()),
                 0.0, 10.0);
    addWithDefaultRange(modifiers,
                        std::make_shared<FlightConfigurationModifier>(
                            FlightConfigurationModifier::Parameter::DEPLOYMENT_ALTITUDE,
                            component.kind(), component.getId()),
                        simulation);
}

/// The shape parameter of a transition whose shape uses one (DefaultSimulationModifierService.java:
/// 289-303).
void addShapeParameterModifier(Modifiers& modifiers, const RocketComponent& component)
{
    // Conditional shape parameter of Transition
    const auto* const transition = dynamic_cast<const Transition*>(&component);
    if (transition == nullptr)
    {
        return;
    }
    const TransitionShape shape = transition->getShapeType();
    if (usesParameter(shape))
    {
        addWithRange(
            modifiers,
            modifierOf(SimulationModifierDefinitions::shapeParameter(component.kind()), component),
            minParameter(shape), maxParameter(shape));
    }
}

}  // namespace

std::vector<std::shared_ptr<SimulationModifier>> DefaultSimulationModifierService::getModifiers(
    OpenRocketDocument& document)
{
    return getModifiers(document.getRocket());
}

std::vector<std::shared_ptr<SimulationModifier>> DefaultSimulationModifierService::getModifiers(
    Rocket& rocket)
{
    Modifiers modifiers;

    // Simulation is used to calculate default min/max values
    const Simulation simulation(rocket);

    rocket.forEach([&modifiers, &simulation](const RocketComponent& c) {
        // Attribute modifiers
        addTableModifiers(modifiers, c, simulation);
        addOverrideModifiers(modifiers, c, simulation);
        addMotorMountModifiers(modifiers, c, simulation);
        addPositionModifiers(modifiers, c);
        addRecoveryDeviceModifiers(modifiers, c, simulation);
        addShapeParameterModifier(modifiers, c);
    });

    return modifiers;
}

void DefaultSimulationModifierService::setDefaultMinMax(SimulationModifier& modifier,
                                                        const Simulation&   simulation)
{
    const Result<double> read = modifier.getCurrentSIValue(simulation);
    if (!read.has_value())
    {
        bug(std::format("Simulation modifier threw exception: {}", read.error().message));
    }
    const double current = *read;
    const double half    = current / kDefaultRangeMultiplier;
    const double twice   = current * kDefaultRangeMultiplier;
    if (current < 0.0)
    {
        // OpenRocket bug 167: Java sets the minimum v / 2 and then the maximum v * 2, which for a
        // negative v lies below the minimum and pulls it down: the singular range [2v, 2v]. The
        // smaller end first, then the larger: [2v, v / 2]. A v within MathUtil::equals()' zero
        // tolerance (|v| < 2.5e-9, a zero but for rounding) stays singular, as zero's [0, 0]:
        // setMinValue(2v) is a no-op from 0, and setMaxValue(v / 2) pulls the minimum to v / 2
        // (either order gives [v / 2, v / 2]).
        modifier.setMinValue(twice);
        modifier.setMaxValue(half);
        return;
    }
    modifier.setMinValue(half);
    modifier.setMaxValue(twice);
}

}  // namespace QtRocket
