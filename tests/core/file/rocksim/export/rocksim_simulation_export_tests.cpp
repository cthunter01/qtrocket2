// Port of OpenRocket's RockSimSimulationExportTest: tests RockSim simulation,
// motor-configuration, and launch-condition export. Java unmarshals the exported text with JAXB
// and reads the data transfer objects; here pugixml reads the same elements of the text. The
// rules one by one are in SimulationResultsDtoTests.cpp, EngineSetDtoTests.cpp and
// SimulationEventDtoTests.cpp.

#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <pugixml.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/models/MultiLevelPinkNoiseWindModel.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimSimulationTestSupport.h"

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::FlightConfigurationId;
using QtRocket::IgnitionEvent;
using QtRocket::InnerTube;
using QtRocket::Motor;
using QtRocket::OpenRocketDocument;
using QtRocket::Rocket;
using QtRocket::SimulationOptions;
using QtRocket::Test::rktAddMotorMount;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktAddSimulation;
using QtRocket::Test::rktAddSimulationBodyTube;
using QtRocket::Test::rktConfigureDeployment;
using QtRocket::Test::rktConfigureMotor;
using QtRocket::Test::rktConfigureSeparation;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktMakeMotor;
using QtRocket::Test::rktNewConfiguration;

using DeployEvent     = QtRocket::DeploymentConfiguration::DeployEvent;
using SeparationEvent = QtRocket::StageSeparationConfiguration::SeparationEvent;

// Java: EPSILON.
constexpr double kEpsilon = 1.0e-9;

/// An export read back: Java's unmarshalled RockSimDocumentDTO.
struct ReadExport
{
    pugi::xml_document xml;
    /// The warnings the export gave (not Java's, which has none).
    std::vector<std::string> warnings;

    /// The element <RocketDesign>.
    [[nodiscard]] pugi::xml_node design() const
    {
        return xml.child("RockSimDocument").child("DesignInformation").child("RocketDesign");
    }

    /// The elements <SimulationResults>, in their order.
    [[nodiscard]] std::vector<pugi::xml_node> simulations() const
    {
        std::vector<pugi::xml_node> nodes;
        for (const pugi::xml_node node : xml.child("RockSimDocument")
                                             .child("SimulationResultsList")
                                             .children("SimulationResults"))
        {
            nodes.push_back(node);
        }
        return nodes;
    }
};

/// Java: marshalAndRead().
void marshalAndRead(const OpenRocketDocument& document, ReadExport& read)
{
    const RktExport result = rktExportOf(document);
    ASSERT_EQ(result.error, "");
    ASSERT_TRUE(result.text.contains("<SimulationResultsList>"));
    ASSERT_TRUE(read.xml.load_string(result.text.c_str()));
    read.warnings = result.warnings;
}

/// The engines of the element @p element of the record @p simulation, in their order.
[[nodiscard]] std::vector<pugi::xml_node> enginesOf(pugi::xml_node simulation, const char* element)
{
    std::vector<pugi::xml_node> engines;
    for (const pugi::xml_node engine : simulation.child(element).children("EngineSet"))
    {
        engines.push_back(engine);
    }
    return engines;
}

/// Java: collectMountSerials(), of the parts in @p parts: the body tubes that are motor mounts
/// and whose names start with @p namePrefix, and those among the parts attached to a body tube.
void collectMountSerials(pugi::xml_node parts, std::string_view namePrefix,
                         std::set<int>& serialNumbers)
{
    for (const pugi::xml_node tube : parts.children("BodyTube"))
    {
        if (tube.child("IsMotorMount").text().as_int() == 1 &&
            std::string_view{tube.child_value("Name")}.starts_with(namePrefix))
        {
            serialNumbers.insert(tube.child("SerialNo").text().as_int());
        }
        collectMountSerials(tube.child("AttachedParts"), namePrefix, serialNumbers);
    }
}

/// Java: findMountSerials().
[[nodiscard]] std::set<int> findMountSerials(const ReadExport& document,
                                             std::string_view  namePrefix)
{
    std::set<int>        serialNumbers;
    const pugi::xml_node design = document.design();
    collectMountSerials(design.child("Stage3Parts"), namePrefix, serialNumbers);
    collectMountSerials(design.child("Stage2Parts"), namePrefix, serialNumbers);
    collectMountSerials(design.child("Stage1Parts"), namePrefix, serialNumbers);
    return serialNumbers;
}

/// Java: serialsForMotor().
[[nodiscard]] std::set<int> serialsForMotor(const std::vector<pugi::xml_node>& engines,
                                            std::string_view                   designation)
{
    std::set<int> serialNumbers;
    for (const pugi::xml_node engine : engines)
    {
        if (designation == engine.child_value("EngineCode"))
        {
            serialNumbers.insert(engine.child("MountSerialNo").text().as_int());
        }
    }
    return serialNumbers;
}

/// Java: collectRecoverySerials(), of the parts in @p parts: the parachutes and streamers named
/// @p name, and those among the parts attached to a body tube.
void collectRecoverySerials(pugi::xml_node parts, std::string_view name,
                            std::set<int>& serialNumbers)
{
    for (const pugi::xml_node part : parts.children())
    {
        const std::string_view kind = part.name();
        if ((kind == "Parachute" || kind == "Streamer") && name == part.child_value("Name"))
        {
            serialNumbers.insert(part.child("SerialNo").text().as_int());
        }
        if (kind == "BodyTube")
        {
            collectRecoverySerials(part.child("AttachedParts"), name, serialNumbers);
        }
    }
}

/// Java: findRecoverySerials().
[[nodiscard]] std::set<int> findRecoverySerials(const ReadExport& document, std::string_view name)
{
    std::set<int>        serialNumbers;
    const pugi::xml_node design = document.design();
    collectRecoverySerials(design.child("Stage3Parts"), name, serialNumbers);
    collectRecoverySerials(design.child("Stage2Parts"), name, serialNumbers);
    collectRecoverySerials(design.child("Stage1Parts"), name, serialNumbers);
    return serialNumbers;
}

/// The number of the element @p name of @p parent, as Double.parseDouble() reads its text; NaN
/// after reporting that there is no such element or that its text is no number.
[[nodiscard]] double numberOf(pugi::xml_node parent, const char* name)
{
    const pugi::xml_node        element = parent.child(name);
    const std::optional<double> number  = QtRocket::Strings::javaParseDouble(element.child_value());
    if (element.empty() || !number.has_value())
    {
        ADD_FAILURE() << "no number in the element " << name;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return *number;
}

/// Java: assertEquals(expected, <the element @p name of @p parent>, EPSILON).
void assertNumber(double expected, pugi::xml_node parent, const char* name)
{
    EXPECT_NEAR(expected, numberOf(parent, name), kEpsilon) << name;
}

/// The events of the record @p simulation whose part is one of @p serials.
[[nodiscard]] std::vector<pugi::xml_node> eventsOfParts(pugi::xml_node       simulation,
                                                        const std::set<int>& serials)
{
    std::vector<pugi::xml_node> matching;
    for (const pugi::xml_node event :
         simulation.child("SimulationEvents").children("SimulationEvent"))
    {
        if (serials.contains(event.child("PartSerialNo").text().as_int()))
        {
            matching.push_back(event);
        }
    }
    return matching;
}

/// Java: assertRecoveryEvent().
void assertRecoveryEvent(const ReadExport& document, pugi::xml_node simulation,
                         std::string_view deviceName, int type, double altitude, double time)
{
    const std::set<int>               serials  = findRecoverySerials(document, deviceName);
    const std::vector<pugi::xml_node> matching = eventsOfParts(simulation, serials);
    ASSERT_EQ(1U, matching.size()) << deviceName;
    const pugi::xml_node event = matching.front();
    EXPECT_EQ(type, event.child("Type").text().as_int()) << deviceName;
    assertNumber(altitude, event, "DeployAltitude");
    assertNumber(time, event, "DeplyTime");
}

/// The engines of @p engines with the code @p designation.
[[nodiscard]] std::vector<pugi::xml_node> enginesWithCode(
    const std::vector<pugi::xml_node>& engines, std::string_view designation)
{
    std::vector<pugi::xml_node> matching;
    for (const pugi::xml_node engine : engines)
    {
        if (designation == engine.child_value("EngineCode"))
        {
            matching.push_back(engine);
        }
    }
    return matching;
}

/// Java: assertEngine().
void assertEngine(const std::vector<pugi::xml_node>& engines, std::string_view designation,
                  std::string_view manufacturer, double ignitionDelay, double ejectionDelay,
                  double overhang)
{
    const std::vector<pugi::xml_node> matching = enginesWithCode(engines, designation);
    EXPECT_FALSE(matching.empty()) << designation;
    for (const pugi::xml_node engine : matching)
    {
        EXPECT_EQ(1, engine.child("EngineCount").text().as_int()) << designation;
        EXPECT_EQ(manufacturer, engine.child_value("EngineMfg")) << designation;
        assertNumber(ignitionDelay, engine, "IgnitionDelay");
        assertNumber(ejectionDelay, engine, "EjectionDelay");
        assertNumber(overhang, engine, "EngineOverhang");
    }
}

/// Java: assertAverageWindLaunchConditions().
void assertAverageWindLaunchConditions(pugi::xml_node simulation)
{
    assertNumber(3048.0, simulation, "LaunchGuideLen");
    assertNumber(QtRocket::MathUtil::javaToRadians(5.0), simulation, "LaunchAngle");
    assertNumber(123.0, simulation, "LaunchGuideAzimuth");
    assertNumber(95000.0 / (101325.0 / 760.0), simulation, "LaunchBarometer");
    assertNumber(50.9, simulation, "LaunchLatitude");
    assertNumber(4.4, simulation, "LaunchLongitude");
    assertNumber(65.0, simulation, "LaunchHumidity");
    assertNumber(12.0, simulation, "LaunchTemperature");
    assertNumber(350.0, simulation, "LaunchAltitude");
    assertNumber(7.5, simulation, "LaunchWindLowSpeed");
    assertNumber(7.5, simulation, "LaunchWindHighSpeed");
    EXPECT_EQ(0, simulation.child("LaunchWindTableSize").text().as_int());
}

/// Java: table.split(","), of a table that does not end with a comma.
[[nodiscard]] std::vector<std::string_view> splitByCommas(std::string_view table)
{
    std::vector<std::string_view> values;
    while (true)
    {
        const std::size_t comma = table.find(',');
        values.push_back(table.substr(0, comma));
        if (comma == std::string_view::npos)
        {
            break;
        }
        table.remove_prefix(comma + 1);
    }
    return values;
}

/// Java: assertTableStartsWith(), of the table in the element @p name.
void assertTableStartsWith(pugi::xml_node simulation, const char* name, double first, double second)
{
    const std::vector<std::string_view> values = splitByCommas(simulation.child_value(name));
    ASSERT_EQ(25U, values.size()) << name;
    EXPECT_NEAR(first, QtRocket::Strings::javaParseDouble(values[0]).value_or(-1.0), kEpsilon)
        << name;
    EXPECT_NEAR(second, QtRocket::Strings::javaParseDouble(values[1]).value_or(-1.0), kEpsilon)
        << name;
}

/// Java: assertMultiLevelWindLaunchConditions().
void assertMultiLevelWindLaunchConditions(pugi::xml_node simulation)
{
    assertNumber(10.0, simulation, "LaunchGuideAzimuth");
    EXPECT_EQ(2, simulation.child("LaunchWindTableSize").text().as_int());
    assertTableStartsWith(simulation, "LaunchWindAltTable", 100.0, 1100.0);
    assertTableStartsWith(simulation, "LaunchWindSpeedTable", 3.0, 9.0);
    assertTableStartsWith(simulation, "LaunchWindDirectionTable", 45.0, 270.0);
}

/// Java: setAverageWindLaunchConditions().
void setAverageWindLaunchConditions(SimulationOptions& options)
{
    options.setLaunchRodLength(3.048);
    options.setLaunchRodAngle(QtRocket::MathUtil::javaToRadians(5.0));
    options.setLaunchIntoWind(false);
    options.setLaunchRodDirection(QtRocket::MathUtil::javaToRadians(123.0));
    options.setLaunchAltitude(350.0);
    options.setIsaAtmosphere(false);
    options.setLaunchTemperature(285.15);
    options.setLaunchPressure(95000.0);
    options.setLaunchRelativeHumidity(0.65);
    options.setLaunchLatitude(50.9);
    options.setLaunchLongitude(4.4);
    options.getAverageWindModel().setAverage(7.5);
    options.getAverageWindModel().setStandardDeviation(1.2);
    options.getAverageWindModel().setDirection(QtRocket::MathUtil::javaToRadians(210.0));
    options.setMaxSimulationTime(600.0);
}

/// Java: setMultiLevelWindLaunchConditions().
void setMultiLevelWindLaunchConditions(SimulationOptions& options)
{
    options.setLaunchAltitude(100.0);
    options.setLaunchIntoWind(false);
    options.setLaunchRodDirection(QtRocket::MathUtil::javaToRadians(10.0));
    options.setWindModelType(QtRocket::WindModelType::MULTI_LEVEL);
    QtRocket::MultiLevelPinkNoiseWindModel& wind = options.getMultiLevelWindModel();
    wind.clearLevels();
    wind.setAltitudeReference(QtRocket::WindModel::AltitudeReference::AGL);
    EXPECT_TRUE(
        wind.addWindLevel(0.0, 3.0, QtRocket::MathUtil::javaToRadians(45.0), 0.3).has_value());
    EXPECT_TRUE(
        wind.addWindLevel(1000.0, 9.0, QtRocket::MathUtil::javaToRadians(270.0), 0.9).has_value());
}

/// The design of Java's test: a sustainer with a cluster of two mounts, an auxiliary mount, a
/// parachute and a streamer, over a booster with one mount, and two simulations of two flight
/// configurations.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makeTwoStageDocument()
{
    std::unique_ptr<OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    Rocket&           rocket    = document->getRocket();
    AxialStage* const sustainer = rocket.getStage(0);
    if (sustainer == nullptr)
    {
        ADD_FAILURE() << "a new rocket has no stage";
        return document;
    }

    BodyTube&  sustainerBody  = rktAddSimulationBodyTube(*sustainer, "Sustainer body");
    InnerTube& clusteredMount = rktAddMotorMount(sustainerBody, "Cluster mount", 0.012);
    clusteredMount.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[1]);
    InnerTube& auxiliaryMount = rktAddMotorMount(sustainerBody, "Auxiliary mount", 0.004);
    auto&      mainChute      = rktAddNamed<QtRocket::Parachute>(sustainerBody, "Main");
    auto&      drogue         = rktAddNamed<QtRocket::Streamer>(sustainerBody, "Drogue");

    auto&      booster      = rktAddNamed<AxialStage>(rocket, "Booster");
    BodyTube&  boosterBody  = rktAddSimulationBodyTube(booster, "Booster body");
    InnerTube& boosterMount = rktAddMotorMount(boosterBody, "Booster mount", 0.008);

    const FlightConfigurationId firstConfiguration = rktNewConfiguration(rocket);
    rktConfigureMotor(clusteredMount, firstConfiguration, rktMakeMotor("AeroTech", "H148R"),
                      Motor::kPluggedDelay, 1.25, IgnitionEvent::BURNOUT);
    rktConfigureMotor(auxiliaryMount, firstConfiguration, rktMakeMotor("Estes", "C6"), 5.0, 0.0,
                      IgnitionEvent::LAUNCH);
    rktConfigureMotor(boosterMount, firstConfiguration, rktMakeMotor("Estes", "D12"), 7.0, 0.3,
                      IgnitionEvent::AUTOMATIC);
    rktConfigureSeparation(booster, firstConfiguration, SeparationEvent::BURNOUT, 0.5);
    rktConfigureDeployment(mainChute, firstConfiguration, DeployEvent::ALTITUDE, 0.0, 250.0);
    rktConfigureDeployment(drogue, firstConfiguration, DeployEvent::APOGEE, 2.0, 0.0);
    rocket.getFlightConfiguration(firstConfiguration).setAllStages();

    const FlightConfigurationId secondConfiguration = rktNewConfiguration(rocket);
    rktConfigureMotor(clusteredMount, secondConfiguration, rktMakeMotor("AeroTech", "I59WN"),
                      Motor::kPluggedDelay, 0.4, IgnitionEvent::BURNOUT);
    rktConfigureMotor(boosterMount, secondConfiguration, rktMakeMotor("AeroTech", "I357T"), 14.0,
                      0.0, IgnitionEvent::AUTOMATIC);
    rktConfigureSeparation(booster, secondConfiguration, SeparationEvent::UPPER_IGNITION, 0.0);
    rktConfigureDeployment(mainChute, secondConfiguration, DeployEvent::LOWER_STAGE_SEPARATION, 0.0,
                           0.0);
    rktConfigureDeployment(drogue, secondConfiguration, DeployEvent::LAUNCH, 1.5, 0.0);
    rocket.getFlightConfiguration(secondConfiguration).setAllStages();

    setAverageWindLaunchConditions(
        rktAddSimulation(*document, "Average wind configuration", firstConfiguration).getOptions());
    setMultiLevelWindLaunchConditions(
        rktAddSimulation(*document, "Multi-level wind configuration", secondConfiguration)
            .getOptions());
    return document;
}

/// The serial number of the first part of the top stage of @p document, 0 when there is none
/// (Java: getStage3().getExternalPart().get(0).getSerialNumber()).
[[nodiscard]] int firstComponentSerialOf(const ReadExport& document)
{
    return document.design().child("Stage3Parts").first_child().child("SerialNo").text().as_int();
}

// Port of RockSimSimulationExportTest
// .exportsPhysicalMotorMountsAndLaunchConditionsForEachSimulation().
TEST(RockSimSimulationExport, ExportsPhysicalMotorMountsAndLaunchConditionsForEachSimulation)
{
    const std::unique_ptr<OpenRocketDocument> document = makeTwoStageDocument();

    // Export twice because save dialogs commonly estimate size before writing the file. The
    // second document must retain valid, repeatable component references.
    ReadExport firstExport;
    ASSERT_NO_FATAL_FAILURE(marshalAndRead(*document, firstExport));
    ReadExport exported;
    ASSERT_NO_FATAL_FAILURE(marshalAndRead(*document, exported));
    const std::vector<pugi::xml_node> simulations = exported.simulations();
    ASSERT_EQ(2U, simulations.size());
    const int firstComponentSerial    = firstComponentSerialOf(firstExport);
    const int repeatedComponentSerial = firstComponentSerialOf(exported);
    EXPECT_EQ(firstComponentSerial, repeatedComponentSerial)
        << "Repeated exports must assign the same component serials.";
    EXPECT_GT(repeatedComponentSerial, 0)
        << "RockSim reserves component serial zero for an absent component reference.";

    const std::set<int> clusteredMountSerials = findMountSerials(exported, "Cluster mount");
    const std::set<int> auxiliaryMountSerials = findMountSerials(exported, "Auxiliary mount");
    const std::set<int> boosterMountSerials   = findMountSerials(exported, "Booster mount");
    EXPECT_EQ(2U, clusteredMountSerials.size())
        << "A two-motor cluster must export two physical mounts.";
    EXPECT_EQ(1U, auxiliaryMountSerials.size());
    EXPECT_EQ(1U, boosterMountSerials.size());

    const pugi::xml_node              first              = simulations[0];
    const std::vector<pugi::xml_node> firstStage3Engines = enginesOf(first, "Stage3Engines");
    const std::vector<pugi::xml_node> firstStage2Engines = enginesOf(first, "Stage2Engines");
    EXPECT_STREQ("[D12-0.5-0.30] [H148R-Plugged-0.75, H148R-Plugged-0.75, C6-5] ",
                 first.child_value("SimulationName"));
    EXPECT_STREQ("Average wind configuration", first.child_value("Comments"));
    EXPECT_EQ(3U, firstStage3Engines.size());
    EXPECT_EQ(1U, firstStage2Engines.size());
    EXPECT_EQ(clusteredMountSerials, serialsForMotor(firstStage3Engines, "H148R"));
    EXPECT_EQ(auxiliaryMountSerials, serialsForMotor(firstStage3Engines, "C6"));
    EXPECT_EQ(boosterMountSerials, serialsForMotor(firstStage2Engines, "D12"));
    assertEngine(firstStage3Engines, "H148R", "AeroTech", 0.75, -2.0, 12.0);
    assertEngine(firstStage2Engines, "D12", "Estes", 0.3, 0.5, 8.0);
    assertRecoveryEvent(exported, first, "Main", 5, 250.0, 0.0);
    assertRecoveryEvent(exported, first, "Drogue", 3, 0.0, 2.0);
    assertAverageWindLaunchConditions(first);

    const pugi::xml_node              second              = simulations[1];
    const std::vector<pugi::xml_node> secondStage3Engines = enginesOf(second, "Stage3Engines");
    const std::vector<pugi::xml_node> secondStage2Engines = enginesOf(second, "Stage2Engines");
    EXPECT_STREQ("[I357T-0] [I59WN-Plugged-0.40, I59WN-Plugged-0.40] ",
                 second.child_value("SimulationName"));
    EXPECT_STREQ("Multi-level wind configuration", second.child_value("Comments"));
    EXPECT_EQ(2U, secondStage3Engines.size());
    EXPECT_EQ(1U, secondStage2Engines.size());
    EXPECT_EQ(clusteredMountSerials, serialsForMotor(secondStage3Engines, "I59WN"));
    EXPECT_EQ(boosterMountSerials, serialsForMotor(secondStage2Engines, "I357T"));
    assertEngine(secondStage2Engines, "I357T", "AeroTech", 0.0, 0.0, 8.0);
    assertRecoveryEvent(exported, second, "Main", 0, 0.0, 0.0);
    assertRecoveryEvent(exported, second, "Drogue", 2, 0.0, 1.5);
    assertMultiLevelWindLaunchConditions(second);

    // Not Java's: two stages in a row, each with the engines of its own mounts, give no warning,
    // and neither export changed the document's simulations.
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    EXPECT_EQ(firstExport.warnings, std::vector<std::string>{});
    EXPECT_EQ(document->getSimulationCount(), 2U);
}

}  // namespace
