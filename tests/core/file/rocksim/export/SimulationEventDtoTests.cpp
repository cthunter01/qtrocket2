#include "QtRocket/file/rocksim/export/SimulationEventDto.h"

// A RockSim recovery event, rule by rule (OpenRocket's SimulationEventDTO.java:81-110): the
// eighteen elements of a <SimulationEvent>, the event type of each deploy event, and when the
// delay and the altitude are kept. OpenRocket's JUnit tests pin this through
// RockSimSimulationExportTest (rocksim_simulation_export_tests.cpp); the other expectations are
// the Java source's.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Streamer.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::DeploymentConfiguration;
using QtRocket::Parachute;
using QtRocket::SimulationEventDto;
using QtRocket::Streamer;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;

using DeployEvent = DeploymentConfiguration::DeployEvent;

/// The text of the element <SimulationEvent> of @p event.
[[nodiscard]] std::string eventTextOf(const SimulationEventDto& event)
{
    QtRocket::RockSimXmlWriter writer;
    writer.startElement("SimulationEvent");
    event.write(writer);
    writer.endElement();
    return writer.text();
}

/// A deployment at @p event with the delay @p delay (s) and the altitude @p altitude (m).
[[nodiscard]] DeploymentConfiguration deploymentOf(DeployEvent event, double delay, double altitude)
{
    DeploymentConfiguration configuration;
    configuration.setDeployEvent(event);
    configuration.setDeployDelay(delay);
    configuration.setDeployAltitude(altitude);
    return configuration;
}

/// The event of a parachute that deploys at @p event with the delay @p delay (s) and the
/// altitude @p altitude (m), its part having the serial number 7.
[[nodiscard]] SimulationEventDto parachuteEventOf(DeployEvent event, double delay, double altitude)
{
    const Parachute parachute;
    return {parachute, deploymentOf(event, delay, altitude), 7};
}

// An event of no part: JAXB's constructor leaves the fields at their defaults. The whole
// element, in JAXB's order; "DeplyTime" is RockSim's own spelling.
TEST(SimulationEventDto, AnEventOfNoPartHasTheDefaults)
{
    const SimulationEventDto event;
    EXPECT_EQ(event.getPartSerialNumber(), 0);
    EXPECT_EQ(event.getType(), 0);
    EXPECT_EQ(event.getDeployAltitude(), 0.0);
    EXPECT_EQ(event.getDeployTime(), 0.0);
    EXPECT_EQ(event.getDeviceId(), 0);
    EXPECT_EQ(eventTextOf(event),
              "<SimulationEvent>\n"
              "    <PartSerialNo>0</PartSerialNo>\n"
              "    <Type>0</Type>\n"
              "    <DeployAltitude>0.0</DeployAltitude>\n"
              "    <DeplyTime>0.0</DeplyTime>\n"
              "    <HasDeployed>0</HasDeployed>\n"
              "    <DeployedAt_Altitude>0.0</DeployedAt_Altitude>\n"
              "    <DeployedAt_Velocity>0.0</DeployedAt_Velocity>\n"
              "    <DeployedAt_Range>0.0</DeployedAt_Range>\n"
              "    <DeployedAt_Time>0.0</DeployedAt_Time>\n"
              "    <DeviceID>0</DeviceID>\n"
              "    <TestType>28,28,28</TestType>\n"
              "    <TestCondition>0,0,0</TestCondition>\n"
              "    <TestValueAltitude>0,0,0</TestValueAltitude>\n"
              "    <TestValueDegrees>0,0,0</TestValueDegrees>\n"
              "    <TestValuePressure>0,0,0</TestValuePressure>\n"
              "    <TestValueMach>0,0,0</TestValueMach>\n"
              "    <TestValueTime>0,0,0</TestValueTime>\n"
              "    <TestValueQ>0,0,0</TestValueQ>\n"
              "</SimulationEvent>");
}

// What an event takes from a deployment at an altitude: the part's serial number, the type 5,
// the altitude in m, the delay in s, and a parachute's device id.
TEST(SimulationEventDto, AnEventAtAnAltitudeKeepsTheAltitudeAndTheDelay)
{
    const SimulationEventDto event = parachuteEventOf(DeployEvent::ALTITUDE, 1.5, 250.0);
    EXPECT_EQ(event.getPartSerialNumber(), 7);
    EXPECT_EQ(event.getType(), 5);
    EXPECT_EQ(event.getDeployAltitude(), 250.0);
    EXPECT_EQ(event.getDeployTime(), 1.5);
    EXPECT_EQ(event.getDeviceId(), 128);

    const std::string text = eventTextOf(event);
    EXPECT_EQ(
        rktFieldNames(text),
        (std::vector<std::string>{
            "PartSerialNo", "Type", "DeployAltitude", "DeplyTime", "HasDeployed",
            "DeployedAt_Altitude", "DeployedAt_Velocity", "DeployedAt_Range", "DeployedAt_Time",
            "DeviceID", "TestType", "TestCondition", "TestValueAltitude", "TestValueDegrees",
            "TestValuePressure", "TestValueMach", "TestValueTime", "TestValueQ"}));
    EXPECT_EQ(rktElementText(text, "PartSerialNo"), "7");
    EXPECT_EQ(rktElementText(text, "Type"), "5");
    EXPECT_EQ(rktElementText(text, "DeployAltitude"), "250.0");
    EXPECT_EQ(rktElementText(text, "DeplyTime"), "1.5");
    EXPECT_EQ(rktElementText(text, "HasDeployed"), "0");
    EXPECT_EQ(rktElementText(text, "DeviceID"), "128");
    EXPECT_EQ(rktElementText(text, "TestType"), "28,28,28");
}

// The type of each deploy event (toRockSimType(), SimulationEventDTO.java:98-110). A device
// that deploys when the stage below separates has no event in RockSim, as one that never
// deploys.
TEST(SimulationEventDto, TheTypeOfEachDeployEvent)
{
    EXPECT_EQ(parachuteEventOf(DeployEvent::NEVER, 0.0, 200.0).getType(), 0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::EJECTION, 0.0, 200.0).getType(), 1);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LAUNCH, 0.0, 200.0).getType(), 2);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LAUNCH, 1.5, 200.0).getType(), 2);
    EXPECT_EQ(parachuteEventOf(DeployEvent::ALTITUDE, 0.0, 200.0).getType(), 5);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LOWER_STAGE_SEPARATION, 0.0, 200.0).getType(), 0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LOWER_STAGE_SEPARATION, 3.0, 200.0).getType(), 0);
}

// A deployment at apogee is "at apogee", 4, and with a delay above 0 "at a time after apogee",
// 3 (SimulationEventDTO.java:103).
TEST(SimulationEventDto, AnEventAtApogeeIsATimeAfterItWithADelay)
{
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 0.0, 200.0).getType(), 4);
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 2.0, 200.0).getType(), 3);
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 0.001, 200.0).getType(), 3);
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 2.0, 200.0).getDeployTime(), 2.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 0.0, 200.0).getDeployTime(), 0.0);
}

// RockSim's "at the maximum ejection" has no delay after the ejection: the delay of a
// deployment at the ejection is left out, and every other event keeps its delay, also those
// without an event in RockSim (SimulationEventDTO.java:88-92).
TEST(SimulationEventDto, TheDelayOfAnEventAtTheEjectionIsLeftOut)
{
    EXPECT_EQ(parachuteEventOf(DeployEvent::EJECTION, 3.0, 200.0).getDeployTime(), 0.0);
    EXPECT_EQ(rktElementText(eventTextOf(parachuteEventOf(DeployEvent::EJECTION, 3.0, 200.0)),
                             "DeplyTime"),
              "0.0");
    EXPECT_EQ(parachuteEventOf(DeployEvent::LAUNCH, 1.5, 200.0).getDeployTime(), 1.5);
    EXPECT_EQ(parachuteEventOf(DeployEvent::ALTITUDE, 3.0, 200.0).getDeployTime(), 3.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::NEVER, 3.0, 200.0).getDeployTime(), 3.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LOWER_STAGE_SEPARATION, 3.0, 200.0).getDeployTime(),
              3.0);
}

// The altitude is that of a deployment at an altitude alone: every other event has the altitude
// 0.0, whatever its configuration holds (SimulationEventDTO.java:93-95).
TEST(SimulationEventDto, TheAltitudeIsThatOfAnEventAtAnAltitudeAlone)
{
    EXPECT_EQ(parachuteEventOf(DeployEvent::ALTITUDE, 0.0, 250.0).getDeployAltitude(), 250.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::ALTITUDE, 0.0, 0.0).getDeployAltitude(), 0.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::NEVER, 0.0, 250.0).getDeployAltitude(), 0.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::EJECTION, 0.0, 250.0).getDeployAltitude(), 0.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LAUNCH, 0.0, 250.0).getDeployAltitude(), 0.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 0.0, 250.0).getDeployAltitude(), 0.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::APOGEE, 2.0, 250.0).getDeployAltitude(), 0.0);
    EXPECT_EQ(parachuteEventOf(DeployEvent::LOWER_STAGE_SEPARATION, 0.0, 250.0).getDeployAltitude(),
              0.0);
    EXPECT_EQ(rktElementText(eventTextOf(parachuteEventOf(DeployEvent::APOGEE, 0.0, 250.0)),
                             "DeployAltitude"),
              "0.0");
}

// The device id says what deploys: 256 a streamer, 128 a parachute
// (SimulationEventDTO.java:83).
TEST(SimulationEventDto, TheDeviceIdIsAStreamersOrAParachutes)
{
    const Parachute          parachute;
    const Streamer           streamer;
    const SimulationEventDto ofParachute(parachute, deploymentOf(DeployEvent::APOGEE, 0.0, 0.0), 3);
    const SimulationEventDto ofStreamer(streamer, deploymentOf(DeployEvent::APOGEE, 0.0, 0.0), 4);
    EXPECT_EQ(ofParachute.getDeviceId(), 128);
    EXPECT_EQ(ofStreamer.getDeviceId(), 256);
    EXPECT_EQ(ofStreamer.getPartSerialNumber(), 4);
    EXPECT_EQ(rktElementText(eventTextOf(ofStreamer), "DeviceID"), "256");
}

}  // namespace
