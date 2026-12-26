#pragma once

// What the tests of the RockSim export's simulations share: the motor, the motor mount and the
// configurations of OpenRocket's RockSimSimulationExportTest (its makeMotor(), makeBodyTube(),
// makeMotorMount(), configureMotor(), configureSeparation() and configureDeployment()), a
// simulation of a flight configuration, and the records of an export's text. Test-only,
// header-only.

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"

namespace QtRocket::Test
{

/// RockSimSimulationExportTest.makeMotor(): a reloadable motor of @p manufacturer with the
/// designation and common name @p designation and no code, the delays 0 s, 5 s and plugged,
/// 29 mm by 120 mm, 100 N at half of its second, 100 g falling to 60 g, and the digest
/// "<manufacturer>-<designation>". Null after a reported failure.
[[nodiscard]] inline std::shared_ptr<const ThrustCurveMotor> rktMakeMotor(
    std::string_view manufacturer, std::string_view designation)
{
    Result<ThrustCurveMotor> motor =
        ThrustCurveMotor::Builder()
            .setManufacturer(Manufacturer::getManufacturer(manufacturer))
            .setDesignation(std::string{designation})
            .setCommonName(std::string{designation})
            .setMotorType(Motor::Type::RELOAD)
            .setStandardDelays({0.0, 5.0, Motor::kPluggedDelay})
            .setDiameter(0.029)
            .setLength(0.12)
            .setTimePoints({0.0, 0.5, 1.0})
            .setThrustPoints({0.0, 100.0, 0.0})
            .setCGPoints({Coordinate(0.06, 0.0, 0.0, 0.1), Coordinate(0.06, 0.0, 0.0, 0.08),
                          Coordinate(0.06, 0.0, 0.0, 0.06)})
            .setDigest(std::string{manufacturer} + "-" + std::string{designation})
            .build();
    if (!motor)
    {
        ADD_FAILURE() << motor.error().toString();
        return nullptr;
    }
    return std::make_shared<const ThrustCurveMotor>(std::move(*motor));
}

/// RockSimSimulationExportTest.makeBodyTube(), added to @p parent: a body tube named @p name,
/// 500 mm long, 40 mm in outer radius, with a wall of 2 mm.
inline BodyTube& rktAddSimulationBodyTube(RocketComponent& parent, std::string_view name)
{
    auto& tube = rktAddNamed<BodyTube>(parent, name);
    tube.setLength(0.5);
    tube.setOuterRadius(0.04);
    tube.setThickness(0.002);
    return tube;
}

/// RockSimSimulationExportTest.makeMotorMount(), added to @p parent: an inner tube named
/// @p name, 150 mm long, 15 mm in outer radius, with a wall of 1 mm, a motor mount with the
/// overhang @p overhang.
inline InnerTube& rktAddMotorMount(RocketComponent& parent, std::string_view name, double overhang)
{
    auto& mount = rktAddNamed<InnerTube>(parent, name);
    mount.setLength(0.15);
    mount.setOuterRadius(0.015);
    mount.setThickness(0.001);
    mount.setMotorMount(true);
    mount.setMotorOverhang(overhang);
    return mount;
}

/// RockSimSimulationExportTest.configureMotor(): gives @p mount the motor @p motor in the flight
/// configuration @p configurationId, with its ejection delay, ignition delay and ignition event.
inline void rktConfigureMotor(MotorMount& mount, const FlightConfigurationId& configurationId,
                              std::shared_ptr<const Motor> motor, double ejectionDelay,
                              double ignitionDelay, IgnitionEvent ignitionEvent)
{
    MotorConfiguration configuration(mount, configurationId);
    configuration.setMotor(std::move(motor));
    configuration.setEjectionDelay(ejectionDelay);
    configuration.setIgnitionDelay(ignitionDelay);
    configuration.setIgnitionEvent(ignitionEvent);
    mount.setMotorConfig(configuration, configurationId);
}

/// RockSimSimulationExportTest.configureSeparation(): the separation of @p stage in the flight
/// configuration @p configurationId.
inline void rktConfigureSeparation(AxialStage& stage, const FlightConfigurationId& configurationId,
                                   StageSeparationConfiguration::SeparationEvent event,
                                   double                                        delay)
{
    StageSeparationConfiguration configuration;
    configuration.setSeparationEvent(event);
    configuration.setSeparationDelay(delay);
    stage.getSeparationConfigurations().set(configurationId, configuration);
}

/// RockSimSimulationExportTest.configureDeployment(): the deployment of @p device in the flight
/// configuration @p configurationId.
inline void rktConfigureDeployment(RecoveryDevice&                      device,
                                   const FlightConfigurationId&         configurationId,
                                   DeploymentConfiguration::DeployEvent event, double delay,
                                   double altitude)
{
    DeploymentConfiguration configuration;
    configuration.setDeployEvent(event);
    configuration.setDeployDelay(delay);
    configuration.setDeployAltitude(altitude);
    device.getDeploymentConfigurations().set(configurationId, configuration);
}

/// A new flight configuration of @p rocket in which every stage is active, as
/// RockSimSimulationExportTest makes its two: its id.
[[nodiscard]] inline FlightConfigurationId rktNewConfiguration(Rocket& rocket)
{
    FlightConfigurationId configurationId;
    rocket.createFlightConfiguration(configurationId).setAllStages();
    return configurationId;
}

/// Adds a simulation named @p name of the flight configuration @p configurationId to
/// @p document, with the built-in default options, and returns it.
inline Simulation& rktAddSimulation(OpenRocketDocument& document, std::string_view name,
                                    const FlightConfigurationId& configurationId)
{
    auto simulation = std::make_shared<Simulation>(&document, document.getRocket());
    simulation->setName(name);
    simulation->setFlightConfigurationId(configurationId);
    Simulation& added = *simulation;
    document.addSimulation(std::move(simulation));
    return added;
}

/// The records of the simulations of the export @p text, each as the text of its element
/// <SimulationResults>, in their order.
[[nodiscard]] inline std::vector<std::string> rktSimulationsOf(std::string_view text)
{
    return rktElementsNamed(text, "SimulationResults");
}

/// The engines of the element @p element (Stage1Engines, Stage2Engines or Stage3Engines) of the
/// record @p simulationText, each as the text of its element <EngineSet>, in their order; none
/// for an empty element.
[[nodiscard]] inline std::vector<std::string> rktEnginesOf(std::string_view simulationText,
                                                           std::string_view element)
{
    const std::vector<std::string> wrappers = rktElementsNamed(simulationText, element);
    if (wrappers.empty())
    {
        return {};
    }
    return rktElementsNamed(wrappers.front(), "EngineSet");
}

/// The recovery events of the record @p simulationText, each as the text of its element
/// <SimulationEvent>, in their order.
[[nodiscard]] inline std::vector<std::string> rktEventsOf(std::string_view simulationText)
{
    return rktElementsNamed(simulationText, "SimulationEvent");
}

}  // namespace QtRocket::Test
