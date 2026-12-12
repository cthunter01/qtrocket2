#include "QtRocket/optimization/FlightConfigurationModifier.h"

#include <format>
#include <string>
#include <string_view>

#include "ModifierSupport.h"
#include "QtRocket/optimization/GenericModifier.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfigurableParameterSet.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorConfigurationSet.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

using Parameter = FlightConfigurationModifier::Parameter;

/// The English name of @p parameter (messages.properties).
[[nodiscard]] std::string_view englishName(Parameter parameter) noexcept
{
    switch (parameter)
    {
        case Parameter::IGNITION_DELAY:
            return "Motor ignition delay";
        case Parameter::DEPLOYMENT_DELAY:
            return "Deployment delay";
        case Parameter::DEPLOYMENT_ALTITUDE:
            return "Deployment altitude";
    }
    return "";
}

/// The English description of @p parameter (messages.properties).
[[nodiscard]] std::string_view englishDescription(Parameter parameter) noexcept
{
    switch (parameter)
    {
        case Parameter::IGNITION_DELAY:
            return "Optimize the motor ignition delay.";
        case Parameter::DEPLOYMENT_DELAY:
            return "Optimize the deployment delay of the recovery device.";
        case Parameter::DEPLOYMENT_ALTITUDE:
            return "Optimize the deployment altitude of the recovery device.";
    }
    return "";
}

/// The unit group of @p parameter (DefaultSimulationModifierService.java:194, 253, 269).
[[nodiscard]] UnitGroupId unitGroupOf(Parameter parameter) noexcept
{
    return parameter == Parameter::DEPLOYMENT_ALTITUDE ? UnitGroupId::DISTANCE
                                                       : UnitGroupId::SHORT_TIME;
}

[[nodiscard]] SimulationModifier::Texts textsOf(Parameter parameter)
{
    const std::string key{FlightConfigurationModifier::nameKey(parameter)};
    return SimulationModifier::Texts{.nameKey        = key,
                                     .name           = std::string{englishName(parameter)},
                                     .descriptionKey = key + ".desc",
                                     .description    = std::string{englishDescription(parameter)}};
}

/// @p component as a @p T (a MotorMount or a RecoveryDevice).
/// @throws BugError when it is none
template <class T, class C>
[[nodiscard]] T& as(C& component)
{
    T* const cast = dynamic_cast<T*>(&component);
    if (cast == nullptr)
    {
        bug(std::format("The component {} has no such flight configurable parameter",
                        component.getName()));
    }
    return *cast;
}

}  // namespace

FlightConfigurationModifier::FlightConfigurationModifier(Parameter     parameter,
                                                         ComponentKind componentKind,
                                                         const Uuid&   componentId)
  : GenericModifier(textsOf(parameter), RelatedComponent{.id = componentId, .kind = componentKind},
                    unitGroupOf(parameter), 1.0),
    m_parameter(parameter)
{
}

std::string_view FlightConfigurationModifier::nameKey(Parameter parameter) noexcept
{
    switch (parameter)
    {
        case Parameter::IGNITION_DELAY:
            return "optimization.modifier.motormount.delay";
        case Parameter::DEPLOYMENT_DELAY:
            return "optimization.modifier.recoverydevice.deployDelay";
        case Parameter::DEPLOYMENT_ALTITUDE:
            return "optimization.modifier.recoverydevice.deployAltitude";
    }
    return "";
}

Result<double> FlightConfigurationModifier::readValue(const Simulation& simulation) const
{
    const RelatedComponent&      related = getRelatedComponent();
    const RocketComponent* const component =
        ModifierSupport::findModifiedComponent(simulation.getRocket(), related.id, related.kind);
    if (component == nullptr)
    {
        return ModifierSupport::componentNotFound(related.kind);
    }
    const FlightConfigurationId& id = simulation.getFlightConfigurationId();
    switch (m_parameter)
    {
        case Parameter::IGNITION_DELAY:
            return as<const MotorMount>(*component)
                .getMotorConfigurationSet()
                .get(id)
                .getIgnitionDelay();
        case Parameter::DEPLOYMENT_DELAY:
            return as<const RecoveryDevice>(*component)
                .getDeploymentConfigurations()
                .get(id)
                .getDeployDelay();
        case Parameter::DEPLOYMENT_ALTITUDE:
            return as<const RecoveryDevice>(*component)
                .getDeploymentConfigurations()
                .get(id)
                .getDeployAltitude();
    }
    QTROCKET_UNREACHABLE();
}

Result<void> FlightConfigurationModifier::writeValue(Simulation& simulation, double value) const
{
    const RelatedComponent& related = getRelatedComponent();
    RocketComponent* const  component =
        ModifierSupport::findModifiedComponent(simulation.getRocket(), related.id, related.kind);
    if (component == nullptr)
    {
        return ModifierSupport::componentNotFound(related.kind);
    }
    const FlightConfigurationId& id = simulation.getFlightConfigurationId();
    switch (m_parameter)
    {
        case Parameter::IGNITION_DELAY:
            as<MotorMount>(*component).getMotorConfigurationSet().get(id).setIgnitionDelay(value);
            return {};
        case Parameter::DEPLOYMENT_DELAY:
            as<RecoveryDevice>(*component)
                .getDeploymentConfigurations()
                .get(id)
                .setDeployDelay(value);
            return {};
        case Parameter::DEPLOYMENT_ALTITUDE:
            as<RecoveryDevice>(*component)
                .getDeploymentConfigurations()
                .get(id)
                .setDeployAltitude(value);
            return {};
    }
    QTROCKET_UNREACHABLE();
}

Result<void> FlightConfigurationModifier::initialize(Simulation& simulation) const
{
    if (m_parameter != Parameter::DEPLOYMENT_ALTITUDE)
    {
        // Default is no-op.
        return {};
    }
    // DefaultSimulationModifierService.java:277-281: the anonymous subclass's initialize().
    const RelatedComponent& related = getRelatedComponent();
    RocketComponent* const  component =
        ModifierSupport::findModifiedComponent(simulation.getRocket(), related.id, related.kind);
    if (component == nullptr)
    {
        return ModifierSupport::componentNotFound(related.kind);
    }
    as<RecoveryDevice>(*component)
        .getDeploymentConfigurations()
        .get(simulation.getFlightConfigurationId())
        .setDeployEvent(DeploymentConfiguration::DeployEvent::APOGEE);
    return {};
}

}  // namespace QtRocket
