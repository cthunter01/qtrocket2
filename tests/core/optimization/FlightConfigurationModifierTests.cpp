#include "QtRocket/optimization/FlightConfigurationModifier.h"

#include <tuple>

#include <gtest/gtest.h>

#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfigurableParameterSet.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorConfigurationSet.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::ComponentKind;
using QtRocket::DeploymentConfiguration;
using QtRocket::ErrorCode;
using QtRocket::FlightConfigurationId;
using QtRocket::FlightConfigurationModifier;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::UnitGroupId;
using QtRocket::Test::TestEstesAlphaIII;
using QtRocket::Test::testFcid;
using Parameter   = FlightConfigurationModifier::Parameter;
using DeployEvent = DeploymentConfiguration::DeployEvent;

/// The Estes Alpha III with a simulation of each test configuration that has a motor.
class FlightConfigurationModifierTest : public testing::Test
{
protected:
    FlightConfigurationModifierTest()
    {
        m_first.setFlightConfigurationId(testFcid(1));
        m_second.setFlightConfigurationId(testFcid(2));
    }

    [[nodiscard]] FlightConfigurationModifier ignitionDelay() const
    {
        return {Parameter::IGNITION_DELAY, ComponentKind::INNER_TUBE, m_estes.inner->getId()};
    }
    [[nodiscard]] FlightConfigurationModifier deployment(Parameter parameter) const
    {
        return {parameter, ComponentKind::PARACHUTE, m_estes.chute->getId()};
    }
    [[nodiscard]] QtRocket::FlightConfigurableParameterSet<DeploymentConfiguration>& deployments()
        const
    {
        return m_estes.chute->getDeploymentConfigurations();
    }

    TestEstesAlphaIII m_estes;
    Simulation        m_first{*m_estes.rocket};
    Simulation        m_second{*m_estes.rocket};
};

TEST_F(FlightConfigurationModifierTest, HasOpenRocketsTexts)
{
    const FlightConfigurationModifier delay = ignitionDelay();
    EXPECT_EQ(delay.getName(), "Motor ignition delay");
    EXPECT_EQ(delay.getNameKey(), "optimization.modifier.motormount.delay");
    EXPECT_EQ(delay.getDescription(), "Optimize the motor ignition delay.");
    EXPECT_EQ(delay.getDescriptionKey(), "optimization.modifier.motormount.delay.desc");
    EXPECT_EQ(delay.getUnitGroup(), UnitGroupId::SHORT_TIME);
    EXPECT_EQ(delay.getMultiplier(), 1.0);
    EXPECT_EQ(delay.getParameter(), Parameter::IGNITION_DELAY);
    EXPECT_EQ(delay.getRelatedComponent().kind, ComponentKind::INNER_TUBE);
    EXPECT_EQ(delay.getComponentId(), m_estes.inner->getId());

    const FlightConfigurationModifier deployDelay = deployment(Parameter::DEPLOYMENT_DELAY);
    EXPECT_EQ(deployDelay.getName(), "Deployment delay");
    EXPECT_EQ(deployDelay.getNameKey(), "optimization.modifier.recoverydevice.deployDelay");
    EXPECT_EQ(deployDelay.getDescription(),
              "Optimize the deployment delay of the recovery device.");
    EXPECT_EQ(deployDelay.getUnitGroup(), UnitGroupId::SHORT_TIME);

    const FlightConfigurationModifier altitude = deployment(Parameter::DEPLOYMENT_ALTITUDE);
    EXPECT_EQ(altitude.getName(), "Deployment altitude");
    EXPECT_EQ(altitude.getNameKey(), "optimization.modifier.recoverydevice.deployAltitude");
    EXPECT_EQ(altitude.getDescriptionKey(),
              "optimization.modifier.recoverydevice.deployAltitude.desc");
    EXPECT_EQ(altitude.getDescription(),
              "Optimize the deployment altitude of the recovery device.");
    EXPECT_EQ(altitude.getUnitGroup(), UnitGroupId::DISTANCE);
}

// FlightConfigurationModifier.java:463-464: the motor mount's MotorConfiguration of the
// simulation's configuration.
TEST_F(FlightConfigurationModifierTest, ModifiesTheIgnitionDelayOfTheSimulationsConfiguration)
{
    FlightConfigurationModifier delay = ignitionDelay();
    delay.setMinValue(0);
    delay.setMaxValue(5);
    EXPECT_EQ(delay.getCurrentSIValue(m_first).value_or(-1.0), 0.0);
    ASSERT_TRUE(delay.modify(m_first, 0.5).has_value());
    EXPECT_EQ(m_estes.inner->getMotorConfigurationSet().get(testFcid(1)).getIgnitionDelay(), 2.5);
    EXPECT_EQ(delay.getCurrentSIValue(m_first).value_or(-1.0), 2.5);
    EXPECT_EQ(delay.getCurrentSIValue(m_second).value_or(-1.0), 0.0);
    EXPECT_EQ(m_estes.inner->getMotorConfigurationSet().getDefault().getIgnitionDelay(), 0.0);
}

// FlightConfigurableParameterSet.get(fcid) gives the DEFAULT entry for a configuration that
// does not override it: a modification then changes every configuration without its own entry
// (OpenRocket's behaviour, kept).
TEST_F(FlightConfigurationModifierTest, ModifiesTheDefaultDeploymentOfAConfigurationWithoutItsOwn)
{
    const FlightConfigurationId own = testFcid(2);
    DeploymentConfiguration     ownDeployment;
    ownDeployment.setDeployDelay(4.0);
    deployments().set(own, ownDeployment);

    FlightConfigurationModifier delay = deployment(Parameter::DEPLOYMENT_DELAY);
    delay.setMinValue(0);
    delay.setMaxValue(10);
    ASSERT_TRUE(delay.modify(m_first, 0.25).has_value());
    EXPECT_EQ(deployments().getDefault().getDeployDelay(), 2.5);
    EXPECT_EQ(deployments().get(testFcid(3)).getDeployDelay(), 2.5);
    EXPECT_EQ(deployments().get(own).getDeployDelay(), 4.0);
    EXPECT_EQ(delay.getCurrentSIValue(m_second).value_or(-1.0), 4.0);

    ASSERT_TRUE(delay.modify(m_second, 0.75).has_value());
    EXPECT_EQ(deployments().get(own).getDeployDelay(), 7.5);
    EXPECT_EQ(deployments().getDefault().getDeployDelay(), 2.5);
}

TEST_F(FlightConfigurationModifierTest, ModifiesTheDeploymentAltitude)
{
    FlightConfigurationModifier altitude = deployment(Parameter::DEPLOYMENT_ALTITUDE);
    EXPECT_EQ(altitude.getCurrentSIValue(m_first).value_or(-1.0), 200.0);
    altitude.setMinValue(100);
    altitude.setMaxValue(400);
    ASSERT_TRUE(altitude.modify(m_first, 0.5).has_value());
    EXPECT_EQ(deployments().get(testFcid(1)).getDeployAltitude(), 250.0);
}

// DefaultSimulationModifierService.java:277-281: the deployment altitude's initialize() makes the
// entry's deployment event APOGEE (kept as OpenRocket has it); the other two do nothing.
TEST_F(FlightConfigurationModifierTest, InitializesTheDeploymentAltitudesEventToApogee)
{
    ASSERT_EQ(deployments().getDefault().getDeployEvent(), DeployEvent::EJECTION);
    ASSERT_TRUE(ignitionDelay().initialize(m_first).has_value());
    ASSERT_TRUE(deployment(Parameter::DEPLOYMENT_DELAY).initialize(m_first).has_value());
    EXPECT_EQ(deployments().getDefault().getDeployEvent(), DeployEvent::EJECTION);
    ASSERT_TRUE(deployment(Parameter::DEPLOYMENT_ALTITUDE).initialize(m_first).has_value());
    EXPECT_EQ(deployments().getDefault().getDeployEvent(), DeployEvent::APOGEE);
}

// FlightConfigurationModifier.java:457-461.
TEST_F(FlightConfigurationModifierTest, FailsForAComponentNotInTheRocket)
{
    const FlightConfigurationModifier altitude(Parameter::DEPLOYMENT_ALTITUDE,
                                               ComponentKind::PARACHUTE, QtRocket::Uuid::random());
    const Result<double>              read = altitude.getCurrentSIValue(m_first);
    ASSERT_FALSE(read.has_value());
    EXPECT_EQ(read.error().code, ErrorCode::NOT_FOUND);
    EXPECT_EQ(read.error().message, "Could not find component of type Parachute with correct ID");
    EXPECT_FALSE(altitude.modify(m_first, 0.5).has_value());
    const Result<void> initialized = altitude.initialize(m_first);
    ASSERT_FALSE(initialized.has_value());
    EXPECT_EQ(initialized.error().message, read.error().message);
}

// Java's reflection refuses a component without the configuration set: a BugError here.
TEST_F(FlightConfigurationModifierTest, RefusesAComponentWithoutTheParameter)
{
    const FlightConfigurationModifier delay(Parameter::IGNITION_DELAY, ComponentKind::NOSE_CONE,
                                            m_estes.nose->getId());
    EXPECT_THROW(std::ignore = delay.getCurrentSIValue(m_first), QtRocket::BugError);
    const FlightConfigurationModifier wrongKind(Parameter::DEPLOYMENT_DELAY,
                                                ComponentKind::STREAMER, m_estes.chute->getId());
    EXPECT_THROW(std::ignore = wrongKind.getCurrentSIValue(m_first), QtRocket::BugError);
}

}  // namespace
