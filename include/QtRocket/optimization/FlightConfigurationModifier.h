#pragma once

#include <string_view>

#include "QtRocket/optimization/GenericModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Simulation;

/// A simulation modifier of a value that a component keeps per flight configuration (OpenRocket's
/// optimization/rocketoptimization/modifiers/FlightConfigurationModifier, a GenericModifier whose
/// modified object is the component's entry of a FlightConfigurableParameterSet for the
/// simulation's flight configuration). OpenRocket's DefaultSimulationModifierService makes three,
/// which are the three kinds here:
/// - IGNITION_DELAY: "optimization.modifier.motormount.delay", "Motor ignition delay", the
///   ignition delay (UnitGroupId::SHORT_TIME) of the MotorConfiguration of a motor mount
///   (MotorMount::getMotorConfigurationSet());
/// - DEPLOYMENT_DELAY: "optimization.modifier.recoverydevice.deployDelay", "Deployment delay", the
///   deployment delay (SHORT_TIME) of the DeploymentConfiguration of a recovery device
///   (RecoveryDevice::getDeploymentConfigurations());
/// - DEPLOYMENT_ALTITUDE: "optimization.modifier.recoverydevice.deployAltitude", "Deployment
///   altitude", its deployment altitude (UnitGroupId::DISTANCE), whose initialize() sets the
///   entry's deployment event to APOGEE (the service's anonymous subclass).
/// The descriptions are the keys followed by ".desc"; the multiplier is 1.
///
/// The entry is the set's get() of the simulation's flight configuration id, as in Java: the
/// configuration's own entry when it overrides the default, else the DEFAULT entry, so a
/// modification then changes every flight configuration that does not override it. That is
/// OpenRocket's behaviour, kept.
///
/// The component is found by its id in the rocket of the simulation it is given
/// (Rocket::findComponent()). When there is none, readValue(), writeValue() and initialize() fail
/// with ErrorCode::NOT_FOUND "Could not find component of type <class> with correct ID" (Java's
/// OptimizationException; <class> is the Java class name of the component's kind, className()).
/// A component of the id that is not a motor mount (IGNITION_DELAY) or a recovery device (the
/// deployments) is a BugError (Java: its reflection refuses the configuration getter, a
/// BugException).
///
/// Kept as OpenRocket has it (not a numbered bug; for the user): DEPLOYMENT_ALTITUDE's
/// initialize() sets the deployment event to APOGEE, whose deployment does not depend on the
/// altitude (only the ALTITUDE event does, "Specific altitude during descent"), so optimizing the
/// deployment altitude changes nothing of the flight but the event.
///
/// Deviations from OpenRocket: Java's class is generic over the configuration's class and finds
/// the set's getter, the value's getter and setter by reflection from names; here the three kinds
/// know them. The deployment altitude is not a subclass but the kind DEPLOYMENT_ALTITUDE.
class FlightConfigurationModifier : public GenericModifier
{
public:
    /// What the modifier modifies (see the class comment).
    enum class Parameter
    {
        IGNITION_DELAY,
        DEPLOYMENT_DELAY,
        DEPLOYMENT_ALTITUDE,
    };

    /// The modifier of @p parameter for the component with the id @p componentId and the kind
    /// @p componentKind (a motor mount's for IGNITION_DELAY, a recovery device's otherwise), with
    /// the range [0, 1].
    FlightConfigurationModifier(Parameter parameter, ComponentKind componentKind,
                                const Uuid& componentId);

    /// What the modifier modifies.
    [[nodiscard]] Parameter getParameter() const noexcept { return m_parameter; }

    /// The id of the component the modifier modifies.
    [[nodiscard]] const Uuid& getComponentId() const noexcept { return getRelatedComponent().id; }

    /// For DEPLOYMENT_ALTITUDE, sets the deployment event of the entry to APOGEE; nothing for the
    /// others. The Error of a component that is not there.
    [[nodiscard]] Result<void> initialize(Simulation& simulation) const override;

    /// The translation key of the name of @p parameter ("optimization.modifier.motormount.delay").
    [[nodiscard]] static std::string_view nameKey(Parameter parameter) noexcept;

protected:
    /// The value of the entry of the simulation's flight configuration.
    [[nodiscard]] Result<double> readValue(const Simulation& simulation) const override;

    /// Sets the value of the entry of the simulation's flight configuration.
    [[nodiscard]] Result<void> writeValue(Simulation& simulation, double value) const override;

private:
    Parameter m_parameter;
};

}  // namespace QtRocket
