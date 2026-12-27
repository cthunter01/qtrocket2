#include "QtRocket/file/rocksim/export/SimulationResultsDto.h"

// A simulation as a record of a RockSim file, rule by rule (OpenRocket's
// SimulationResultsDTO.java:143-367): the launch conditions, the wind tables, the engines with
// the stage each is filed under and the two delays RockSim stages by, and the recovery events.
// OpenRocket's JUnit tests pin this through RockSimSimulationExportTest
// (rocksim_simulation_export_tests.cpp); the other expectations are the Java source's. The
// list of the records, SimulationResultsListDto, has its tests at the end.
//
// A record is made here from a simulation and a context in which the serial numbers are filed by
// hand; the tests of a whole export let the design file them.

#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/rocksim/export/EngineSetDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/SimulationEventDto.h"
#include "QtRocket/file/rocksim/export/SimulationResultsListDto.h"
#include "QtRocket/models/MultiLevelPinkNoiseWindModel.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/util/Strings.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "file/rocksim/export/RockSimSimulationTestSupport.h"

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::EngineSetDto;
using QtRocket::FlightConfigurationId;
using QtRocket::IgnitionEvent;
using QtRocket::Motor;
using QtRocket::OpenRocketDocument;
using QtRocket::Rocket;
using QtRocket::RockSimExportContext;
using QtRocket::Simulation;
using QtRocket::SimulationEventDto;
using QtRocket::SimulationOptions;
using QtRocket::SimulationResultsDto;
using QtRocket::SimulationResultsListDto;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktAddSimulation;
using QtRocket::Test::rktConfigureDeployment;
using QtRocket::Test::rktConfigureMotor;
using QtRocket::Test::rktConfigureSeparation;
using QtRocket::Test::rktElementsNamed;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktEnginesOf;
using QtRocket::Test::rktEventsOf;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktMakeMotor;
using QtRocket::Test::rktSimulationsOf;
using QtRocket::Test::warningTexts;

using AltitudeReference = QtRocket::WindModel::AltitudeReference;
using DeployEvent       = QtRocket::DeploymentConfiguration::DeployEvent;
using SeparationEvent   = QtRocket::StageSeparationConfiguration::SeparationEvent;

/// A design of stages one below the other, "Stage 1" (the top) to "Stage N", each with the body
/// tube "Mount N", a motor mount; with boosters, the tube "Mount 1" carries the parallel stage
/// "Boosters" of two, each with the body tube "Booster mount", a motor mount. One flight
/// configuration in which every stage is active, the simulation "Flight" of it, and a context
/// in which the mount of stage N has the serial number 10 * N, filed by hand.
struct Flight
{
    std::unique_ptr<OpenRocketDocument> document;
    std::vector<AxialStage*>            stages;
    std::vector<BodyTube*>              mounts;
    QtRocket::ParallelStage*            boosters{nullptr};
    BodyTube*                           boosterMount{nullptr};
    FlightConfigurationId               configurationId;
    Simulation*                         simulation{nullptr};
    RockSimExportContext                context;

    explicit Flight(int stageCount, bool withBoosters = false)
    {
        auto rocket = std::make_unique<Rocket>();
        rocket->setName("Test rocket");
        for (int number = 1; number <= stageCount; ++number)
        {
            const std::string stageName = std::format("Stage {}", number);
            const std::string mountName = std::format("Mount {}", number);
            auto&             newStage  = rktAddNamed<AxialStage>(*rocket, stageName);
            auto&             newMount  = rktAddNamed<BodyTube>(newStage, mountName);
            newMount.setMotorMount(true);
            stages.push_back(&newStage);
            mounts.push_back(&newMount);
            if (withBoosters && number == 1)
            {
                boosters     = &rktAddNamed<QtRocket::ParallelStage>(newMount, "Boosters");
                boosterMount = &rktAddNamed<BodyTube>(*boosters, "Booster mount");
                boosterMount->setMotorMount(true);
            }
        }
        rocket->enableEvents();
        document = QtRocket::OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket));
        document->getRocket().createFlightConfiguration(configurationId).setAllStages();
        simulation = &rktAddSimulation(*document, "Flight", configurationId);
        for (std::size_t i = 0; i < mounts.size(); ++i)
        {
            context.registerMotorMount(mounts[i]->getId(), 10 * (static_cast<int>(i) + 1));
        }
    }

    /// The stage @p number, 1 the top.
    [[nodiscard]] AxialStage& stage(int number) const
    {
        return *stages.at(static_cast<std::size_t>(number - 1));
    }

    /// The mount of the stage @p number, 1 the top.
    [[nodiscard]] BodyTube& mount(int number) const
    {
        return *mounts.at(static_cast<std::size_t>(number - 1));
    }

    /// The simulation's flight configuration.
    [[nodiscard]] QtRocket::FlightConfiguration& configuration() const
    {
        return document->getRocket().getFlightConfiguration(configurationId);
    }

    /// The simulation's options.
    [[nodiscard]] SimulationOptions& options() const { return simulation->getOptions(); }

    /// Gives the mount of the stage @p number the motor "M<number>" of Estes, with its ejection
    /// delay, ignition delay and ignition event.
    void motor(int number, double ejectionDelay, double ignitionDelay, IgnitionEvent event) const
    {
        const std::string designation = std::format("M{}", number);
        rktConfigureMotor(mount(number), configurationId, rktMakeMotor("Estes", designation),
                          ejectionDelay, ignitionDelay, event);
    }

    /// Gives every mount its motor, each with an ejection delay of 3 s, ignited at once; the
    /// booster mount, when there is one, the motor "B1".
    void motorInEveryMount() const
    {
        for (std::size_t i = 0; i < mounts.size(); ++i)
        {
            motor(static_cast<int>(i) + 1, 3.0, 0.0, IgnitionEvent::AUTOMATIC);
        }
        if (boosterMount != nullptr)
        {
            rktConfigureMotor(*boosterMount, configurationId, rktMakeMotor("Estes", "B1"), 3.0, 0.0,
                              IgnitionEvent::AUTOMATIC);
        }
    }

    /// The separation of the stage @p number in the simulation's configuration.
    void separation(int number, SeparationEvent event, double delay) const
    {
        rktConfigureSeparation(stage(number), configurationId, event, delay);
    }

    /// The record of the simulation, made with the context filed by hand.
    [[nodiscard]] SimulationResultsDto results()
    {
        configuration().update();
        return {*simulation, context};
    }

    /// The warnings the records made so far gave.
    [[nodiscard]] std::vector<std::string> warnings() const
    {
        return warningTexts(context.warnings());
    }

    /// The whole export of the design: its own context, the serial numbers filed by the design.
    [[nodiscard]] RktExport exported() const
    {
        configuration().update();
        return rktExportOf(*document);
    }
};

/// The text of the element <SimulationResults> of @p results.
[[nodiscard]] std::string recordTextOf(const SimulationResultsDto& results)
{
    QtRocket::RockSimXmlWriter writer;
    writer.startElement("SimulationResults");
    results.write(writer);
    writer.endElement();
    return writer.text();
}

/// @p engines, each as "<code> in <mount serial number>: ignition <delay>, ejection <delay>".
[[nodiscard]] std::vector<std::string> describedEngines(const std::vector<EngineSetDto>& engines)
{
    std::vector<std::string> lines;
    lines.reserve(engines.size());
    for (const EngineSetDto& engine : engines)
    {
        lines.push_back(
            std::format("{} in {}: ignition {}, ejection {}", engine.getEngineCode(),
                        engine.getMountSerialNumber(),
                        QtRocket::Strings::javaDoubleToString(engine.getIgnitionDelay()),
                        QtRocket::Strings::javaDoubleToString(engine.getEjectionDelay())));
    }
    return lines;
}

/// The engines of the element @p element of the first record of the export @p text, each as
/// "<code> in <mount serial number>".
[[nodiscard]] std::vector<std::string> exportedEngines(std::string_view text,
                                                       std::string_view element)
{
    const std::vector<std::string> simulations = rktSimulationsOf(text);
    if (simulations.empty())
    {
        ADD_FAILURE() << "no simulation in\n" << text;
        return {};
    }
    std::vector<std::string> lines;
    for (const std::string& engine : rktEnginesOf(simulations.front(), element))
    {
        lines.push_back(std::format("{} in {}", rktElementText(engine, "EngineCode").value_or("-"),
                                    rktElementText(engine, "MountSerialNo").value_or("-")));
    }
    return lines;
}

/// The serial numbers of the body tubes named @p name of the export @p text, in the order the
/// tubes are written.
[[nodiscard]] std::vector<std::string> serialNumbersOfTubes(std::string_view text,
                                                            std::string_view name)
{
    std::vector<std::string> serialNumbers;
    for (const std::string& tube : rktElementsNamed(text, "BodyTube"))
    {
        if (rktElementText(tube, "Name") == name)
        {
            serialNumbers.push_back(rktElementText(tube, "SerialNo").value_or("-"));
        }
    }
    return serialNumbers;
}

/// One of RockSim's wind tables: @p values as Java writes doubles, then zeros up to 25 numbers.
[[nodiscard]] std::string windTableOf(const std::vector<double>& values)
{
    std::string table;
    for (std::size_t i = 0; i < 25; ++i)
    {
        if (i > 0)
        {
            table += ',';
        }
        table += QtRocket::Strings::javaDoubleToString(i < values.size() ? values[i] : 0.0);
    }
    return table;
}

/// Gives @p options a multi-level wind of @p count levels above @p reference: the level i, from
/// 1, at 10 i m with a speed of i m/s from 0.01 i rad.
void setWindLevels(SimulationOptions& options, int count, AltitudeReference reference)
{
    options.setWindModelType(QtRocket::WindModelType::MULTI_LEVEL);
    QtRocket::MultiLevelPinkNoiseWindModel& wind = options.getMultiLevelWindModel();
    wind.clearLevels();
    wind.setAltitudeReference(reference);
    for (int i = 1; i <= count; ++i)
    {
        EXPECT_TRUE(wind.addWindLevel(10.0 * i, 1.0 * i, 0.01 * i).has_value());
    }
}

/// The first @p count altitudes of setWindLevels(), each raised by @p raisedBy.
[[nodiscard]] std::vector<double> levelAltitudes(int count, double raisedBy)
{
    std::vector<double> altitudes;
    for (int i = 1; i <= count; ++i)
    {
        altitudes.push_back((10.0 * i) + raisedBy);
    }
    return altitudes;
}

/// The first @p count speeds of setWindLevels().
[[nodiscard]] std::vector<double> levelSpeeds(int count)
{
    std::vector<double> speeds;
    for (int i = 1; i <= count; ++i)
    {
        speeds.push_back(1.0 * i);
    }
    return speeds;
}

/// The first @p count directions of setWindLevels(), in degrees as Java's Math.toDegrees() gives
/// them: the radians times 57.29577951308232.
[[nodiscard]] std::vector<double> levelDirections(int count)
{
    std::vector<double> directions;
    for (int i = 1; i <= count; ++i)
    {
        directions.push_back(0.01 * i * 57.29577951308232);
    }
    return directions;
}

/// The ignition delay of the engine of the top stage of two, whose motor has the ignition delay
/// @p ignitionDelay at @p ignitionEvent, over a stage that separates at @p separationEvent with
/// the delay @p separationDelay.
[[nodiscard]] double ignitionDelayOver(IgnitionEvent ignitionEvent, double ignitionDelay,
                                       SeparationEvent separationEvent, double separationDelay)
{
    Flight flight(2);
    flight.motor(1, 3.0, ignitionDelay, ignitionEvent);
    flight.motor(2, 3.0, 0.0, IgnitionEvent::AUTOMATIC);
    flight.separation(2, separationEvent, separationDelay);
    const SimulationResultsDto results = flight.results();
    if (results.getStage3Engines().size() != 1)
    {
        ADD_FAILURE() << "the top stage has " << results.getStage3Engines().size() << " engines";
        return -1.0;
    }
    return results.getStage3Engines().front().getIgnitionDelay();
}

/// The ejection delay of the engine of the lower stage of two, whose motor has the ejection
/// delay @p ejectionDelay and whose stage separates at @p separationEvent with the delay
/// @p separationDelay.
[[nodiscard]] double ejectionDelayBelow(double ejectionDelay, SeparationEvent separationEvent,
                                        double separationDelay)
{
    Flight flight(2);
    flight.motor(1, 3.0, 0.0, IgnitionEvent::AUTOMATIC);
    flight.motor(2, ejectionDelay, 0.0, IgnitionEvent::AUTOMATIC);
    flight.separation(2, separationEvent, separationDelay);
    const SimulationResultsDto results = flight.results();
    if (results.getStage2Engines().size() != 1)
    {
        ADD_FAILURE() << "the lower stage has " << results.getStage2Engines().size() << " engines";
        return -1.0;
    }
    return results.getStage2Engines().front().getEjectionDelay();
}

// 25 zeros, as Java writes doubles.
constexpr std::string_view kZeroTable =
    "0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,"
    "0.0,0.0";

// ============================================================================== the record

// A record of no simulation: JAXB's constructor leaves the fields at their defaults, with the
// values every record has: not simulated (5), the custom presets (99), the multipliers 1.0,
// Runge-Kutta (1). The whole element, in JAXB's order; "MaxSimTim" is RockSim's own spelling.
TEST(SimulationResultsDto, ARecordOfNoSimulationHasTheDefaults)
{
    const SimulationResultsDto results;
    EXPECT_EQ(SimulationResultsDto::kMaxWindLevels, 25);
    EXPECT_EQ(results.getLaunchWindAltitudeTable(), kZeroTable);
    EXPECT_EQ(recordTextOf(results),
              std::format("<SimulationResults>\n"
                          "    <FinalState>5</FinalState>\n"
                          "    <LaunchGuideType>0</LaunchGuideType>\n"
                          "    <LaunchGuideLen>0.0</LaunchGuideLen>\n"
                          "    <LaunchWindDirection>0</LaunchWindDirection>\n"
                          "    <LaunchWindSpeed>0.0</LaunchWindSpeed>\n"
                          "    <LaunchDirection>0</LaunchDirection>\n"
                          "    <LaunchAngle>0.0</LaunchAngle>\n"
                          "    <LaunchGuideAzimuth>0.0</LaunchGuideAzimuth>\n"
                          "    <LaunchBarometer>0.0</LaunchBarometer>\n"
                          "    <LaunchLatitude>0.0</LaunchLatitude>\n"
                          "    <LaunchLongitude>0.0</LaunchLongitude>\n"
                          "    <LaunchHumidity>0.0</LaunchHumidity>\n"
                          "    <LaunchTemperature>0.0</LaunchTemperature>\n"
                          "    <LaunchAltitude>0.0</LaunchAltitude>\n"
                          "    <LaunchLandingAltitude>0.0</LaunchLandingAltitude>\n"
                          "    <LaunchWindPreset>99</LaunchWindPreset>\n"
                          "    <LaunchWindLowSpeed>0.0</LaunchWindLowSpeed>\n"
                          "    <LaunchWindHighSpeed>0.0</LaunchWindHighSpeed>\n"
                          "    <LaunchWindTurbulencePreset>99</LaunchWindTurbulencePreset>\n"
                          "    <LaunchUseRandomConditions>0</LaunchUseRandomConditions>\n"
                          "    <LaunchWindTableSize>0</LaunchWindTableSize>\n"
                          "    <LaunchWindAltTable>{0}</LaunchWindAltTable>\n"
                          "    <LaunchWindSpeedTable>{0}</LaunchWindSpeedTable>\n"
                          "    <LaunchWindDirectionTable>{0}</LaunchWindDirectionTable>\n"
                          "    <CNaMultiplier>1.0</CNaMultiplier>\n"
                          "    <CdMultiplier>1.0</CdMultiplier>\n"
                          "    <CPOffset>0.0</CPOffset>\n"
                          "    <MaxSimTim>0.0</MaxSimTim>\n"
                          "    <SimulationName></SimulationName>\n"
                          "    <Comments></Comments>\n"
                          "    <CalcResolution>1</CalcResolution>\n"
                          "    <SimulationType>1</SimulationType>\n"
                          "    <CalculationFlags>1</CalculationFlags>\n"
                          "    <SimulationEvents/>\n"
                          "    <Stage1Engines/>\n"
                          "    <Stage2Engines/>\n"
                          "    <Stage3Engines/>\n"
                          "</SimulationResults>",
                          kZeroTable));
}

// A simulation without motors: its name is the record's comment, the name RockSim shows, which
// is made of the engines, is empty, and the record holds neither an engine nor an event. The
// fixed values are those of every record.
TEST(SimulationResultsDto, ASimulationWithoutMotorsHasNoEngineAndNoName)
{
    Flight flight(1);
    flight.simulation->setName("A flight & <its> name");
    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getComments(), "A flight & <its> name");
    EXPECT_EQ(results.getSimulationName(), "");
    EXPECT_TRUE(results.getStage1Engines().empty());
    EXPECT_TRUE(results.getStage2Engines().empty());
    EXPECT_TRUE(results.getStage3Engines().empty());
    EXPECT_TRUE(results.getSimulationEvents().empty());
    EXPECT_EQ(flight.warnings(), std::vector<std::string>{});

    const std::string text = recordTextOf(results);
    EXPECT_EQ(rktFieldNames(text), (std::vector<std::string>{"FinalState",
                                                             "LaunchGuideType",
                                                             "LaunchGuideLen",
                                                             "LaunchWindDirection",
                                                             "LaunchWindSpeed",
                                                             "LaunchDirection",
                                                             "LaunchAngle",
                                                             "LaunchGuideAzimuth",
                                                             "LaunchBarometer",
                                                             "LaunchLatitude",
                                                             "LaunchLongitude",
                                                             "LaunchHumidity",
                                                             "LaunchTemperature",
                                                             "LaunchAltitude",
                                                             "LaunchLandingAltitude",
                                                             "LaunchWindPreset",
                                                             "LaunchWindLowSpeed",
                                                             "LaunchWindHighSpeed",
                                                             "LaunchWindTurbulencePreset",
                                                             "LaunchUseRandomConditions",
                                                             "LaunchWindTableSize",
                                                             "LaunchWindAltTable",
                                                             "LaunchWindSpeedTable",
                                                             "LaunchWindDirectionTable",
                                                             "CNaMultiplier",
                                                             "CdMultiplier",
                                                             "CPOffset",
                                                             "MaxSimTim",
                                                             "SimulationName",
                                                             "Comments",
                                                             "CalcResolution",
                                                             "SimulationType",
                                                             "CalculationFlags",
                                                             "SimulationEvents",
                                                             "Stage1Engines",
                                                             "Stage2Engines",
                                                             "Stage3Engines"}));
    EXPECT_EQ(rktElementText(text, "FinalState"), "5");
    EXPECT_EQ(rktElementText(text, "LaunchWindPreset"), "99");
    EXPECT_EQ(rktElementText(text, "LaunchWindTurbulencePreset"), "99");
    EXPECT_EQ(rktElementText(text, "CNaMultiplier"), "1.0");
    EXPECT_EQ(rktElementText(text, "CdMultiplier"), "1.0");
    EXPECT_EQ(rktElementText(text, "SimulationType"), "1");
    EXPECT_EQ(rktElementText(text, "SimulationName"), "");
    EXPECT_EQ(rktElementText(text, "Comments"), "A flight &amp; &lt;its&gt; name");
    EXPECT_TRUE(
        text.contains("    <SimulationEvents/>\n    <Stage1Engines/>\n"
                      "    <Stage2Engines/>\n    <Stage3Engines/>\n"));
}

// ============================================================================== the launch

// The launch conditions (copyLaunchConditions(), SimulationResultsDTO.java:151-170): the rod's
// length in mm, its angle in radians, its direction in degrees, the pressure in mm of mercury,
// the humidity in percent, the temperature in degrees Celsius, the altitude in m, which is the
// landing site's too, and the longest flight in s.
TEST(SimulationResultsDto, TheLaunchConditionsInRockSimsUnits)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    options.setLaunchRodLength(3.048);
    options.setLaunchRodAngle(0.0625);
    options.setLaunchIntoWind(false);
    options.setLaunchRodDirection(2.0);
    options.setLaunchAltitude(350.0);
    options.setIsaAtmosphere(false);
    options.setLaunchTemperature(285.15);
    options.setLaunchPressure(95000.0);
    options.setLaunchRelativeHumidity(0.65);
    options.setLaunchLatitude(50.9);
    options.setLaunchLongitude(-4.4);
    options.setMaxSimulationTime(600.0);

    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getLaunchGuideLength(), 3.048 * 1000);
    EXPECT_EQ(results.getLaunchAngle(), 0.0625);
    EXPECT_EQ(results.getLaunchGuideAzimuth(), 2.0 * 57.29577951308232);
    EXPECT_EQ(results.getLaunchBarometer(), 95000.0 / (101325.0 / 760.0));
    EXPECT_EQ(results.getLaunchLatitude(), 50.9);
    EXPECT_EQ(results.getLaunchLongitude(), -4.4);
    EXPECT_EQ(results.getLaunchHumidity(), 0.65 * 100.0);
    EXPECT_EQ(results.getLaunchTemperature(), 285.15 - 273.15);
    EXPECT_EQ(results.getLaunchAltitude(), 350.0);
    EXPECT_EQ(results.getLaunchLandingAltitude(), 350.0);
    EXPECT_EQ(results.getMaxSimulationTime(), 600.0);

    const std::string text = recordTextOf(results);
    EXPECT_EQ(rktElementText(text, "LaunchGuideLen"), "3048.0");
    EXPECT_EQ(rktElementText(text, "LaunchAngle"), "0.0625");
    EXPECT_EQ(rktElementText(text, "LaunchGuideAzimuth"), "114.59155902616465");
    EXPECT_EQ(rktElementText(text, "LaunchLatitude"), "50.9");
    EXPECT_EQ(rktElementText(text, "LaunchLongitude"), "-4.4");
    EXPECT_EQ(rktElementText(text, "LaunchHumidity"), "65.0");
    EXPECT_EQ(rktElementText(text, "LaunchAltitude"), "350.0");
    EXPECT_EQ(rktElementText(text, "LaunchLandingAltitude"), "350.0");
    EXPECT_EQ(rktElementText(text, "MaxSimTim"), "600.0");
}

// The rod's direction is the one the options give: that of the wind when the rocket is launched
// into the wind, whatever direction is stored (SimulationOptions::getLaunchRodDirection()).
TEST(SimulationResultsDto, ARodPointedIntoTheWindHasTheWindsDirection)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    options.setLaunchRodDirection(2.0);
    options.getAverageWindModel().setDirection(0.5);
    options.setLaunchIntoWind(true);
    EXPECT_EQ(flight.results().getLaunchGuideAzimuth(), 0.5 * 57.29577951308232);
    options.setLaunchIntoWind(false);
    EXPECT_EQ(flight.results().getLaunchGuideAzimuth(), 2.0 * 57.29577951308232);
}

/// Gives @p options a multi-level wind without deviations, its altitudes above @p reference: 5
/// m/s from 0.5 rad at 0 m and from 1.25 rad at 350 m.
void setTurningWind(SimulationOptions& options, AltitudeReference reference)
{
    options.setWindModelType(QtRocket::WindModelType::MULTI_LEVEL);
    QtRocket::MultiLevelPinkNoiseWindModel& wind = options.getMultiLevelWindModel();
    wind.clearLevels();
    wind.setAltitudeReference(reference);
    EXPECT_TRUE(wind.addWindLevel(0.0, 5.0, 0.5, 0.0).has_value());
    EXPECT_TRUE(wind.addWindLevel(350.0, 5.0, 1.25, 0.0).has_value());
}

// A launch into a multi-level wind takes the wind at the launch site: from a site at 350 m, with
// levels above sea level, the wind at 350 m, as in Java; with levels above the ground the wind at
// the ground, where Java takes the one 350 m above it (OpenRocket bug 39, which
// SimulationOptions::getLaunchRodDirection() fixes).
TEST(SimulationResultsDto, ARodPointedIntoAMultiLevelWindHasTheDirectionAtTheLaunchSite)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    options.setLaunchIntoWind(true);
    options.setLaunchAltitude(350.0);
    setTurningWind(options, AltitudeReference::MSL);
    EXPECT_NEAR(flight.results().getLaunchGuideAzimuth(), 1.25 * 57.29577951308232, 0.0001);
    setTurningWind(options, AltitudeReference::AGL);
    EXPECT_NEAR(flight.results().getLaunchGuideAzimuth(), 0.5 * 57.29577951308232, 0.0001);
}

// ============================================================================== the wind

// An average wind is RockSim's custom range from the average to the average: its deviation and
// direction have no place in the record, and the wind tables stay empty, 25 zeros each,
// whatever levels the options hold besides (copyAverageWind(), :172-177).
TEST(SimulationResultsDto, AnAverageWindIsARangeOfItsAverage)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    setWindLevels(options, 2, AltitudeReference::MSL);
    options.setWindModelType(QtRocket::WindModelType::AVERAGE);
    options.getAverageWindModel().setAverage(7.5);
    options.getAverageWindModel().setStandardDeviation(1.2);
    options.getAverageWindModel().setDirection(3.0);

    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getLaunchWindLowSpeed(), 7.5);
    EXPECT_EQ(results.getLaunchWindHighSpeed(), 7.5);
    EXPECT_EQ(results.getLaunchWindTableSize(), 0);
    EXPECT_EQ(results.getLaunchWindAltitudeTable(), kZeroTable);
    EXPECT_EQ(results.getLaunchWindSpeedTable(), kZeroTable);
    EXPECT_EQ(results.getLaunchWindDirectionTable(), kZeroTable);
    const std::string text = recordTextOf(results);
    EXPECT_EQ(rktElementText(text, "LaunchWindLowSpeed"), "7.5");
    EXPECT_EQ(rktElementText(text, "LaunchWindHighSpeed"), "7.5");
    EXPECT_EQ(rktElementText(text, "LaunchWindSpeed"), "0.0");
    EXPECT_EQ(rktElementText(text, "LaunchWindDirection"), "0");
}

// A multi-level wind without a level: no table and a range of 0, not the average wind's
// (copyMultiLevelWind(), :179-209).
TEST(SimulationResultsDto, AMultiLevelWindWithoutALevelHasEmptyTables)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    options.getAverageWindModel().setAverage(7.5);
    setWindLevels(options, 0, AltitudeReference::MSL);

    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getLaunchWindTableSize(), 0);
    EXPECT_EQ(results.getLaunchWindLowSpeed(), 0.0);
    EXPECT_EQ(results.getLaunchWindHighSpeed(), 0.0);
    EXPECT_EQ(results.getLaunchWindAltitudeTable(), kZeroTable);
    EXPECT_EQ(results.getLaunchWindSpeedTable(), kZeroTable);
    EXPECT_EQ(results.getLaunchWindDirectionTable(), kZeroTable);

    // Above the ground as above sea level: no level is raised by the launch site's altitude.
    options.setLaunchAltitude(350.0);
    setWindLevels(options, 0, AltitudeReference::AGL);
    const SimulationResultsDto aboveGround = flight.results();
    EXPECT_EQ(aboveGround.getLaunchWindTableSize(), 0);
    EXPECT_EQ(aboveGround.getLaunchWindLowSpeed(), 0.0);
    EXPECT_EQ(aboveGround.getLaunchWindAltitudeTable(), kZeroTable);
    EXPECT_EQ(aboveGround.getLaunchWindSpeedTable(), kZeroTable);
    EXPECT_EQ(aboveGround.getLaunchWindDirectionTable(), kZeroTable);
}

// Two levels above sea level: the tables begin with their altitudes in m, their speeds in m/s
// and their directions in degrees, each followed by zeros up to 25 numbers, and the range is the
// speed of the first level.
TEST(SimulationResultsDto, TheLevelsOfAWindAboveSeaLevelAreWrittenAsTheyAre)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    options.setLaunchAltitude(350.0);
    options.setWindModelType(QtRocket::WindModelType::MULTI_LEVEL);
    QtRocket::MultiLevelPinkNoiseWindModel& wind = options.getMultiLevelWindModel();
    wind.clearLevels();
    wind.setAltitudeReference(AltitudeReference::MSL);
    ASSERT_TRUE(wind.addWindLevel(100.0, 3.0, 0.0, 0.3).has_value());
    ASSERT_TRUE(wind.addWindLevel(1000.5, 9.25, 1.0, 0.9).has_value());

    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getLaunchWindTableSize(), 2);
    EXPECT_EQ(results.getLaunchWindLowSpeed(), 3.0);
    EXPECT_EQ(results.getLaunchWindHighSpeed(), 3.0);
    EXPECT_EQ(results.getLaunchWindAltitudeTable(), windTableOf({100.0, 1000.5}));
    EXPECT_EQ(results.getLaunchWindSpeedTable(), windTableOf({3.0, 9.25}));
    EXPECT_EQ(results.getLaunchWindDirectionTable(), windTableOf({0.0, 57.29577951308232}));
    const std::string text = recordTextOf(results);
    EXPECT_EQ(rktElementText(text, "LaunchWindTableSize"), "2");
    EXPECT_EQ(rktElementText(text, "LaunchWindAltTable").value_or("").substr(0, 21),
              "100.0,1000.5,0.0,0.0,");
    EXPECT_EQ(rktElementText(text, "LaunchWindDirectionTable").value_or("").substr(0, 26),
              "0.0,57.29577951308232,0.0,");
}

// RockSim's table altitudes are above sea level: those of a wind above the ground are raised by
// the launch site's altitude (:195-198); the speeds and directions are the same.
TEST(SimulationResultsDto, TheLevelsOfAWindAboveTheGroundAreRaisedByTheLaunchAltitude)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    options.setLaunchAltitude(350.0);
    setWindLevels(options, 2, AltitudeReference::AGL);

    const SimulationResultsDto aboveGround = flight.results();
    EXPECT_EQ(aboveGround.getLaunchWindTableSize(), 2);
    EXPECT_EQ(aboveGround.getLaunchWindAltitudeTable(), windTableOf({360.0, 370.0}));
    EXPECT_EQ(aboveGround.getLaunchWindSpeedTable(), windTableOf(levelSpeeds(2)));
    EXPECT_EQ(aboveGround.getLaunchWindDirectionTable(), windTableOf(levelDirections(2)));

    options.getMultiLevelWindModel().setAltitudeReference(AltitudeReference::MSL);
    const SimulationResultsDto aboveSeaLevel = flight.results();
    EXPECT_EQ(aboveSeaLevel.getLaunchWindAltitudeTable(), windTableOf({10.0, 20.0}));
    EXPECT_EQ(aboveSeaLevel.getLaunchWindSpeedTable(), aboveGround.getLaunchWindSpeedTable());
}

// 25 levels fill the tables.
TEST(SimulationResultsDto, TwentyFiveLevelsFillTheTables)
{
    Flight flight(1);
    flight.options().setLaunchAltitude(350.0);
    setWindLevels(flight.options(), 25, AltitudeReference::MSL);
    const SimulationResultsDto aboveSeaLevel = flight.results();
    EXPECT_EQ(aboveSeaLevel.getLaunchWindTableSize(), 25);
    EXPECT_EQ(aboveSeaLevel.getLaunchWindAltitudeTable(), windTableOf(levelAltitudes(25, 0.0)));
    EXPECT_EQ(aboveSeaLevel.getLaunchWindSpeedTable(), windTableOf(levelSpeeds(25)));
    EXPECT_EQ(aboveSeaLevel.getLaunchWindDirectionTable(), windTableOf(levelDirections(25)));
    EXPECT_TRUE(aboveSeaLevel.getLaunchWindAltitudeTable().starts_with("10.0,20.0,30.0,"));
    EXPECT_TRUE(aboveSeaLevel.getLaunchWindAltitudeTable().ends_with(",240.0,250.0"));

    setWindLevels(flight.options(), 25, AltitudeReference::AGL);
    const SimulationResultsDto aboveGround = flight.results();
    EXPECT_EQ(aboveGround.getLaunchWindTableSize(), 25);
    EXPECT_EQ(aboveGround.getLaunchWindAltitudeTable(), windTableOf(levelAltitudes(25, 350.0)));
    EXPECT_TRUE(aboveGround.getLaunchWindAltitudeTable().ends_with(",590.0,600.0"));
}

// RockSim's tables hold 25 levels: of 26 the last is left out, above sea level as above the
// ground (:182).
TEST(SimulationResultsDto, TheTwentySixthLevelIsLeftOut)
{
    Flight flight(1);
    flight.options().setLaunchAltitude(350.0);
    setWindLevels(flight.options(), 26, AltitudeReference::MSL);
    ASSERT_EQ(flight.options().getMultiLevelWindModel().getLevels().size(), 26U);
    const SimulationResultsDto aboveSeaLevel = flight.results();
    EXPECT_EQ(aboveSeaLevel.getLaunchWindTableSize(), 25);
    EXPECT_EQ(aboveSeaLevel.getLaunchWindAltitudeTable(), windTableOf(levelAltitudes(25, 0.0)));
    EXPECT_EQ(aboveSeaLevel.getLaunchWindSpeedTable(), windTableOf(levelSpeeds(25)));
    EXPECT_EQ(aboveSeaLevel.getLaunchWindDirectionTable(), windTableOf(levelDirections(25)));
    EXPECT_FALSE(aboveSeaLevel.getLaunchWindAltitudeTable().contains("260.0"));
    EXPECT_EQ(aboveSeaLevel.getLaunchWindLowSpeed(), 1.0);
    EXPECT_EQ(aboveSeaLevel.getLaunchWindHighSpeed(), 1.0);

    setWindLevels(flight.options(), 26, AltitudeReference::AGL);
    const SimulationResultsDto aboveGround = flight.results();
    EXPECT_EQ(aboveGround.getLaunchWindTableSize(), 25);
    EXPECT_EQ(aboveGround.getLaunchWindAltitudeTable(), windTableOf(levelAltitudes(25, 350.0)));
    EXPECT_FALSE(aboveGround.getLaunchWindAltitudeTable().contains("610.0"));
}

/// What the record of a wind of two levels above sea level says of its numbers, its second level
/// changed by @p change: the three tables' second numbers, "altitude, speed, direction", and
/// whether the record's writer knows of one that is none.
[[nodiscard]] std::string secondLevelWith(
    const std::function<void(QtRocket::MultiLevelPinkNoiseWindModel::LevelWindModel&)>& change)
{
    Flight             flight(1);
    SimulationOptions& options = flight.options();
    setWindLevels(options, 2, AltitudeReference::MSL);
    change(*options.getMultiLevelWindModel().getLevels().at(1));
    const SimulationResultsDto results = flight.results();
    QtRocket::RockSimXmlWriter writer;
    results.write(writer);
    // The second number of a table whose first and later numbers are @p first and 0.0.
    const auto second = [&writer](std::string_view element, std::string_view first) {
        const std::string table = rktElementText(writer.text(), element).value_or("?");
        EXPECT_TRUE(table.starts_with(std::format("{},", first))) << table;
        const std::size_t from = first.size() + 1;
        return table.substr(from, table.find(',', from) - from);
    };
    return std::format("{}, {}, {}: {}", second("LaunchWindAltTable", "10.0"),
                       second("LaunchWindSpeedTable", "1.0"),
                       second("LaunchWindDirectionTable", "0.5729577951308232"),
                       writer.wroteNonFinite() ? "not finite" : "finite");
}

// A number of a wind table that is NaN or an infinity (the wind editor's CSV import reads
// "Infinity") is written as Java writes it into its own text, "NaN" or "Infinity", and the writer
// knows of it, for the export's warning.
TEST(SimulationResultsDto, ANumberOfAWindTableThatIsNoneIsTold)
{
    using Level                = QtRocket::MultiLevelPinkNoiseWindModel::LevelWindModel;
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(secondLevelWith([](Level&) { }), "20.0, 2.0, 1.1459155902616465: finite");
    EXPECT_EQ(secondLevelWith([](Level& level) { level.setAltitude(kInfinity); }),
              "Infinity, 2.0, 1.1459155902616465: not finite");
    EXPECT_EQ(secondLevelWith([](Level& level) { level.setAltitude(kNaN); }),
              "NaN, 2.0, 1.1459155902616465: not finite");
    EXPECT_EQ(secondLevelWith([](Level& level) { level.setSpeed(kInfinity); }),
              "20.0, Infinity, 1.1459155902616465: not finite");
    EXPECT_EQ(secondLevelWith([](Level& level) { level.setDirection(kNaN); }),
              "20.0, 2.0, NaN: not finite");
}

// The whole export of such a wind has the warning once.
TEST(SimulationResultsDto, AWindTableThatIsNotFiniteGivesTheExportsWarning)
{
    const Flight flight(1);
    setWindLevels(flight.options(), 2, AltitudeReference::MSL);
    EXPECT_EQ(flight.exported().warnings, std::vector<std::string>{});
    for (QtRocket::MultiLevelPinkNoiseWindModel::LevelWindModel* const level :
         flight.options().getMultiLevelWindModel().getLevels())
    {
        level->setAltitude(std::numeric_limits<double>::infinity());
    }
    EXPECT_EQ(flight.exported().warnings,
              std::vector<std::string>{std::string{RockSimExportContext::kNonFiniteNumbers}});
}

// ============================================================================== the engines

// The engines are filed by the number of their mount's stage: 0, the top, under Stage3Engines,
// 1 under Stage2Engines and 2 under Stage1Engines (copyMotors(), :211-245), and the name RockSim
// shows lists them from the first stage that burns to the last, each group in brackets
// (formatMotorSummary(), :337-355).
TEST(SimulationResultsDto, TheEnginesAreFiledByTheNumberOfTheirStage)
{
    Flight flight(3);
    flight.motor(1, 5.0, 0.0, IgnitionEvent::AUTOMATIC);
    flight.motor(2, 0.0, 0.0, IgnitionEvent::AUTOMATIC);
    flight.motor(3, 0.0, 0.25, IgnitionEvent::LAUNCH);
    flight.separation(2, SeparationEvent::UPPER_IGNITION, 0.0);
    flight.separation(3, SeparationEvent::UPPER_IGNITION, 0.0);

    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(describedEngines(results.getStage3Engines()),
              (std::vector<std::string>{"M1 in 10: ignition 0.0, ejection 5.0"}));
    EXPECT_EQ(describedEngines(results.getStage2Engines()),
              (std::vector<std::string>{"M2 in 20: ignition 0.0, ejection 0.0"}));
    EXPECT_EQ(describedEngines(results.getStage1Engines()),
              (std::vector<std::string>{"M3 in 30: ignition 0.25, ejection 0.0"}));
    EXPECT_EQ(results.getSimulationName(), "[M3-0-0.25] [M2-0] [M1-5] ");
    EXPECT_EQ(flight.warnings(), std::vector<std::string>{});

    const std::string text = recordTextOf(results);
    EXPECT_EQ(rktElementText(text, "SimulationName"), "[M3-0-0.25] [M2-0] [M1-5] ");
    const std::vector<std::string> first = rktEnginesOf(text, "Stage1Engines");
    ASSERT_EQ(first.size(), 1U);
    EXPECT_EQ(rktElementText(first.front(), "EngineCode"), "M3");
    EXPECT_EQ(rktElementText(first.front(), "MountSerialNo"), "30");
    EXPECT_EQ(rktEnginesOf(text, "Stage2Engines").size(), 1U);
    EXPECT_EQ(rktEnginesOf(text, "Stage3Engines").size(), 1U);
}

// A mount that the file holds as several tubes, a cluster's, has an engine in each, and the
// engines of a stage follow the serial numbers of their mounts, whatever the order of the
// mounts in the design (the sort of :241-244).
TEST(SimulationResultsDto, AStagesEnginesAreOnePerMountInTheOrderOfTheSerialNumbers)
{
    Flight flight(1);
    auto&  second = rktAddNamed<BodyTube>(flight.stage(1), "Second mount");
    second.setMotorMount(true);
    flight.motor(1, 5.0, 0.0, IgnitionEvent::AUTOMATIC);
    rktConfigureMotor(second, flight.configurationId, rktMakeMotor("Estes", "C6"), 3.0, 0.0,
                      IgnitionEvent::AUTOMATIC);
    // The first mount, with the serial number 10 already, is three tubes; the second is two.
    flight.context.registerMotorMount(flight.mount(1).getId(), 40);
    flight.context.registerMotorMount(flight.mount(1).getId(), 25);
    flight.context.registerMotorMount(second.getId(), 30);
    flight.context.registerMotorMount(second.getId(), 5);

    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(describedEngines(results.getStage3Engines()),
              (std::vector<std::string>{
                  "C6 in 5: ignition 0.0, ejection 3.0", "M1 in 10: ignition 0.0, ejection 5.0",
                  "M1 in 25: ignition 0.0, ejection 5.0", "C6 in 30: ignition 0.0, ejection 3.0",
                  "M1 in 40: ignition 0.0, ejection 5.0"}));
    EXPECT_EQ(results.getSimulationName(), "[C6-3, M1-5, M1-5, C6-3, M1-5] ");
    EXPECT_EQ(flight.warnings(), std::vector<std::string>{});
}

// The engines are those of the stages that are active in the simulation's configuration.
TEST(SimulationResultsDto, TheEnginesOfAStageThatIsNotActiveAreNotInTheRecord)
{
    Flight flight(2);
    flight.motorInEveryMount();
    flight.configuration().clearStage(1);
    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getStage3Engines().size(), 1U);
    EXPECT_TRUE(results.getStage2Engines().empty());
    EXPECT_EQ(results.getSimulationName(), "[M1-3] ");
    EXPECT_EQ(flight.warnings(), std::vector<std::string>{});
}

// ============================================================================== the ejection delay

// The engines of the top stage keep the ejection delay of their motor, which is its own
// charge: the separation of the top stage, which has no stage above it, has no say
// (getRockSimEjectionDelay(), :247-252).
TEST(SimulationResultsDto, TheTopStagesEjectionDelayIsItsMotors)
{
    Flight flight(2);
    flight.motor(1, 7.0, 0.0, IgnitionEvent::AUTOMATIC);
    flight.motor(2, 3.0, 0.0, IgnitionEvent::AUTOMATIC);
    flight.separation(1, SeparationEvent::NEVER, 4.0);
    EXPECT_EQ(flight.results().getStage3Engines().front().getEjectionDelay(), 7.0);

    flight.motor(1, Motor::kPluggedDelay, 0.0, IgnitionEvent::AUTOMATIC);
    EXPECT_EQ(flight.results().getStage3Engines().front().getEjectionDelay(), -2.0);
    EXPECT_EQ(flight.results().getSimulationName(), "[M2-3] [M1-Plugged] ");
}

// RockSim stages a booster when its ejection delay expires, so the ejection delay of a lower
// stage's engines says when the stage separates (:254-279). At its motor's burnout, or at the
// ignition of the stage above: the separation's own delay, whatever the motor's is.
TEST(SimulationResultsDto, ALowerStageThatSeparatesAtBurnoutOrUpperIgnitionHasTheSeparationsDelay)
{
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::BURNOUT, 0.5), 0.5);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::BURNOUT, 0.0), 0.0);
    EXPECT_EQ(ejectionDelayBelow(Motor::kPluggedDelay, SeparationEvent::BURNOUT, 0.5), 0.5);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::UPPER_IGNITION, 0.25), 0.25);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::UPPER_IGNITION, 0.0), 0.0);
    EXPECT_EQ(ejectionDelayBelow(Motor::kPluggedDelay, SeparationEvent::UPPER_IGNITION, 0.25),
              0.25);
}

// At its ejection charge: the motor's delay and the separation's together, and never for a
// motor without a charge (:260-265).
TEST(SimulationResultsDto, ALowerStageThatSeparatesAtItsEjectionAddsTheSeparationsDelay)
{
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::EJECTION, 0.5), 7.5);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::EJECTION, 0.0), 7.0);
    EXPECT_EQ(ejectionDelayBelow(0.0, SeparationEvent::EJECTION, 1.5), 1.5);
    EXPECT_EQ(ejectionDelayBelow(Motor::kPluggedDelay, SeparationEvent::EJECTION, 0.5), -2.0);
}

// A stage that never separates, or separates at an event RockSim cannot stage on (the launch,
// its own ignition, an altitude or apogee), stays attached: its engines have no charge
// (:257-259 and :277-279).
TEST(SimulationResultsDto, ALowerStageRockSimCannotSeparateKeepsItsEnginesPlugged)
{
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::NEVER, 0.5), -2.0);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::LAUNCH, 0.5), -2.0);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::IGNITION, 0.5), -2.0);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::ALTITUDE_ASCENDING, 0.5), -2.0);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::APOGEE, 0.5), -2.0);
    EXPECT_EQ(ejectionDelayBelow(7.0, SeparationEvent::ALTITUDE_DESCENDING, 0.5), -2.0);
}

// The separation is the stage's own: that of the middle stage of three for its engines, and of
// the last for its own.
TEST(SimulationResultsDto, TheEjectionDelayOfEachLowerStageFollowsItsOwnSeparation)
{
    Flight flight(3);
    flight.motorInEveryMount();
    flight.separation(2, SeparationEvent::BURNOUT, 0.5);
    flight.separation(3, SeparationEvent::EJECTION, 1.0);
    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getStage3Engines().front().getEjectionDelay(), 3.0);
    EXPECT_EQ(results.getStage2Engines().front().getEjectionDelay(), 0.5);
    EXPECT_EQ(results.getStage1Engines().front().getEjectionDelay(), 4.0);
}

// ============================================================================== the ignition delay

// The engines of a stage without an active stage below it keep the ignition delay of their
// motor, whatever its ignition event (getRockSimIgnitionDelay(), :282-288).
TEST(SimulationResultsDto, TheIgnitionDelayOfTheLastStageIsItsMotors)
{
    Flight flight(1);
    flight.motor(1, 3.0, 1.25, IgnitionEvent::BURNOUT);
    EXPECT_EQ(flight.results().getStage3Engines().front().getIgnitionDelay(), 1.25);
    flight.motor(1, 3.0, 0.5, IgnitionEvent::LAUNCH);
    EXPECT_EQ(flight.results().getStage3Engines().front().getIgnitionDelay(), 0.5);

    // The lower of two stages too, whatever its own separation is.
    Flight two(2);
    two.motorInEveryMount();
    two.motor(2, 3.0, 0.3, IgnitionEvent::AUTOMATIC);
    two.separation(2, SeparationEvent::BURNOUT, 0.5);
    EXPECT_EQ(two.results().getStage2Engines().front().getIgnitionDelay(), 0.3);
}

// RockSim couples the ignition of an upper stage and the separation of the stage below it: over
// a stage that separates at the upper ignition, the delay is the motor's own (:294-296).
TEST(SimulationResultsDto, TheIgnitionDelayOverAStageThatSeparatesAtUpperIgnitionIsTheMotors)
{
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::UPPER_IGNITION, 0.5),
              1.25);
    EXPECT_EQ(
        ignitionDelayOver(IgnitionEvent::AUTOMATIC, 1.25, SeparationEvent::UPPER_IGNITION, 0.5),
        1.25);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::EJECTION_CHARGE, 0.0,
                                SeparationEvent::UPPER_IGNITION, 0.5),
              0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::LAUNCH, 2.0, SeparationEvent::UPPER_IGNITION, 0.0),
              2.0);
}

// A motor ignited at the burnout below, over a stage that separates at that burnout: the delay
// counts from the separation, so it is the motor's less the separation's, and never negative
// (:297-299).
TEST(SimulationResultsDto, TheIgnitionDelayAfterABurnoutSeparationIsTheRestOfTheMotors)
{
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::BURNOUT, 0.5), 0.75);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::BURNOUT, 0.0), 1.25);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 0.5, SeparationEvent::BURNOUT, 0.5), 0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 0.5, SeparationEvent::BURNOUT, 2.0), 0.0);
}

// A motor ignited at the ejection charge below, or automatically, over a stage that separates
// at that charge: the same rule (:300-303).
TEST(SimulationResultsDto, TheIgnitionDelayAfterAnEjectionSeparationIsTheRestOfTheMotors)
{
    EXPECT_EQ(
        ignitionDelayOver(IgnitionEvent::EJECTION_CHARGE, 1.25, SeparationEvent::EJECTION, 0.5),
        0.75);
    EXPECT_EQ(
        ignitionDelayOver(IgnitionEvent::EJECTION_CHARGE, 0.5, SeparationEvent::EJECTION, 2.0),
        0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::AUTOMATIC, 1.25, SeparationEvent::EJECTION, 0.5),
              0.75);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::AUTOMATIC, 0.5, SeparationEvent::EJECTION, 2.0),
              0.0);
}

// RockSim cannot ignite an upper stage's motor before the stage below separates: every other
// pair of an ignition and a separation gives no delay (:305-306).
TEST(SimulationResultsDto, TheIgnitionDelayOfEveryOtherPairIsZero)
{
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::EJECTION, 0.5), 0.0);
    EXPECT_EQ(
        ignitionDelayOver(IgnitionEvent::EJECTION_CHARGE, 1.25, SeparationEvent::BURNOUT, 0.5),
        0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::AUTOMATIC, 1.25, SeparationEvent::BURNOUT, 0.5),
              0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::LAUNCH, 1.25, SeparationEvent::BURNOUT, 0.5), 0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::LAUNCH, 1.25, SeparationEvent::EJECTION, 0.5), 0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::NEVER, 0.5), 0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::LAUNCH, 0.5), 0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::BURNOUT, 1.25, SeparationEvent::IGNITION, 0.5), 0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::AUTOMATIC, 1.25, SeparationEvent::APOGEE, 0.5), 0.0);
    EXPECT_EQ(
        ignitionDelayOver(IgnitionEvent::AUTOMATIC, 1.25, SeparationEvent::ALTITUDE_ASCENDING, 0.5),
        0.0);
    EXPECT_EQ(ignitionDelayOver(IgnitionEvent::AUTOMATIC, 1.25,
                                SeparationEvent::ALTITUDE_DESCENDING, 0.5),
              0.0);
}

// The stage below is the nearest active one (getLowerActiveStage(), :309-318): of three stages
// the middle one, the last when the middle one is not active, and none when neither is.
TEST(SimulationResultsDto, TheStageBelowIsTheNearestActiveOne)
{
    Flight flight(3);
    flight.motorInEveryMount();
    flight.motor(1, 3.0, 1.25, IgnitionEvent::BURNOUT);
    flight.separation(2, SeparationEvent::BURNOUT, 0.5);
    flight.separation(3, SeparationEvent::BURNOUT, 1.0);
    EXPECT_EQ(flight.results().getStage3Engines().front().getIgnitionDelay(), 0.75);

    flight.configuration().clearStage(1);
    EXPECT_EQ(flight.results().getStage3Engines().front().getIgnitionDelay(), 0.25);
    EXPECT_TRUE(flight.results().getStage2Engines().empty());

    flight.configuration().clearStage(2);
    EXPECT_EQ(flight.results().getStage3Engines().front().getIgnitionDelay(), 1.25);
}

// ============================================================================== the save warnings

// clang-format off
// OpenRocket bug (to be numbered): The export leaves motors out without telling (a fourth stage, a motor that never ignites)
// clang-format on
// RockSim has no motor that never ignites: the motor is left out of the record, as in Java, and
// the export says so, which Java does not.
TEST(SimulationResultsDto, AMotorThatNeverIgnitesIsLeftOutWithAWarning)
{
    Flight flight(2);
    flight.motorInEveryMount();
    flight.motor(1, 3.0, 0.0, IgnitionEvent::NEVER);
    const SimulationResultsDto results = flight.results();
    EXPECT_TRUE(results.getStage3Engines().empty());
    EXPECT_EQ(results.getStage2Engines().size(), 1U);
    EXPECT_EQ(results.getSimulationName(), "[M2-3] ");
    EXPECT_EQ(flight.warnings(),
              (std::vector<std::string>{"The motor M1 of 'Mount 1' in the simulation 'Flight' "
                                        "was left out of the RockSim file: it never ignites."}));
}

// A motor whose mount has no part in the file, here one filed under no serial number, is left
// out, as in Java, with a warning.
TEST(SimulationResultsDto, AMotorWhoseMountIsNotInTheFileIsLeftOutWithAWarning)
{
    Flight flight(1);
    auto&  other = rktAddNamed<BodyTube>(flight.stage(1), "Other mount");
    other.setMotorMount(true);
    flight.motorInEveryMount();
    rktConfigureMotor(other, flight.configurationId, rktMakeMotor("Estes", "C6"), 3.0, 0.0,
                      IgnitionEvent::AUTOMATIC);
    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(describedEngines(results.getStage3Engines()),
              (std::vector<std::string>{"M1 in 10: ignition 0.0, ejection 3.0"}));
    EXPECT_EQ(flight.warnings(),
              (std::vector<std::string>{RockSimExportContext::motorLeftOut(
                  "C6", "Other mount", "Flight", RockSimExportContext::kMotorMountNotInFile)}));
}

// RockSim has three stages: the engines of a stage with a number above 2 are left out, as in
// Java, with a warning.
TEST(SimulationResultsDto, AMotorOfAStageBeyondTheThirdIsLeftOutWithAWarning)
{
    Flight flight(4);
    flight.motorInEveryMount();
    const SimulationResultsDto results = flight.results();
    EXPECT_EQ(results.getStage3Engines().size(), 1U);
    EXPECT_EQ(results.getStage2Engines().size(), 1U);
    EXPECT_EQ(results.getStage1Engines().size(), 1U);
    EXPECT_FALSE(results.getSimulationName().contains("M4"));
    EXPECT_EQ(flight.warnings(),
              (std::vector<std::string>{RockSimExportContext::motorLeftOut(
                  "M4", "Mount 4", "Flight", RockSimExportContext::kMotorStageBeyondThird)}));
}

// The reasons are asked for in their order: a motor that never ignites is told as such, also
// when its mount is not in the file and its stage is beyond the third; then the mount.
TEST(SimulationResultsDto, TheReasonsOfAMotorLeftOutInTheirOrder)
{
    Flight flight(4);
    auto&  other = rktAddNamed<BodyTube>(flight.stage(4), "Other mount");
    other.setMotorMount(true);
    rktConfigureMotor(other, flight.configurationId, rktMakeMotor("Estes", "C6"), 3.0, 0.0,
                      IgnitionEvent::NEVER);
    EXPECT_TRUE(flight.results().getStage1Engines().empty());
    EXPECT_EQ(flight.warnings(),
              (std::vector<std::string>{RockSimExportContext::motorLeftOut(
                  "C6", "Other mount", "Flight", RockSimExportContext::kMotorNeverIgnites)}));

    Flight unfiled(4);
    auto&  unfiledMount = rktAddNamed<BodyTube>(unfiled.stage(4), "Other mount");
    unfiledMount.setMotorMount(true);
    rktConfigureMotor(unfiledMount, unfiled.configurationId, rktMakeMotor("Estes", "C6"), 3.0, 0.0,
                      IgnitionEvent::AUTOMATIC);
    EXPECT_TRUE(unfiled.results().getStage1Engines().empty());
    EXPECT_EQ(unfiled.warnings(),
              (std::vector<std::string>{RockSimExportContext::motorLeftOut(
                  "C6", "Other mount", "Flight", RockSimExportContext::kMotorMountNotInFile)}));
}

// In a whole export, the fourth stage of a design is not in the file, and neither are its
// mounts: the design's warning of the stage, then the simulation's of its motor.
TEST(SimulationResultsDto, TheMotorOfAFourthStageOfAnExportIsLeftOutWithAWarning)
{
    const Flight flight(4);
    flight.motorInEveryMount();
    const RktExport exported = flight.exported();
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(exportedEngines(exported.text, "Stage3Engines").size(), 1U);
    EXPECT_EQ(exportedEngines(exported.text, "Stage2Engines").size(), 1U);
    EXPECT_EQ(exportedEngines(exported.text, "Stage1Engines").size(), 1U);
    EXPECT_FALSE(exported.text.contains("<EngineCode>M4</EngineCode>"));
    EXPECT_EQ(exported.warnings,
              (std::vector<std::string>{
                  RockSimExportContext::stageLeftOut("Stage 4"),
                  "The motor M4 of 'Mount 4' in the simulation 'Flight' was left out of the "
                  "RockSim file: its mount is not in the file."}));
}

// Stages in a row, each with its engines: no warning.
TEST(SimulationResultsDto, StagesInARowAreFiledWithoutAWarning)
{
    const Flight flight(3);
    flight.motorInEveryMount();
    const RktExport exported = flight.exported();
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    EXPECT_EQ(exportedEngines(exported.text, "Stage3Engines"),
              (std::vector<std::string>{"M1 in " +
                                        serialNumbersOfTubes(exported.text, "Mount 1").at(0)}));
    EXPECT_EQ(exportedEngines(exported.text, "Stage2Engines"),
              (std::vector<std::string>{"M2 in " +
                                        serialNumbersOfTubes(exported.text, "Mount 2").at(0)}));
    EXPECT_EQ(exportedEngines(exported.text, "Stage1Engines"),
              (std::vector<std::string>{"M3 in " +
                                        serialNumbersOfTubes(exported.text, "Mount 3").at(0)}));
}

// clang-format off
// OpenRocket bug (to be numbered): A simulation's engines are filed by a stage number that counts parallel stages
// clang-format on
// Boosters between two stages in a row. The stage numbers count the boosters, 1, so the stage
// below them has the number 2: Java files the boosters' engines under Stage2Engines, though
// their mounts are parts of the top stage, Stage3Parts, and the engines of the second stage of
// the file, Stage2Parts, under Stage1Engines. The file is Java's (decision O4); the export warns
// of each motor, which Java does not.
TEST(SimulationResultsDto, EnginesFiledByAStageNumberThatCountsBoostersGiveAWarning)
{
    const Flight flight(2, true);
    flight.motorInEveryMount();
    ASSERT_EQ(flight.stage(1).getStageNumber(), 0);
    ASSERT_EQ(flight.boosters->getStageNumber(), 1);
    ASSERT_EQ(flight.stage(2).getStageNumber(), 2);

    const RktExport exported = flight.exported();
    ASSERT_EQ(exported.error, "");
    const std::vector<std::string> boosterSerials =
        serialNumbersOfTubes(exported.text, "Booster mount");
    const std::vector<std::string> topSerials   = serialNumbersOfTubes(exported.text, "Mount 1");
    const std::vector<std::string> lowerSerials = serialNumbersOfTubes(exported.text, "Mount 2");
    ASSERT_EQ(boosterSerials.size(), 2U);
    ASSERT_EQ(topSerials.size(), 1U);
    ASSERT_EQ(lowerSerials.size(), 1U);
    // Where the mounts are: the boosters' in the top stage, the lower one in the second.
    const std::vector<std::string> stage3Parts = rktElementsNamed(exported.text, "Stage3Parts");
    const std::vector<std::string> stage2Parts = rktElementsNamed(exported.text, "Stage2Parts");
    ASSERT_EQ(stage3Parts.size(), 1U);
    ASSERT_EQ(stage2Parts.size(), 1U);
    EXPECT_EQ(serialNumbersOfTubes(stage3Parts.front(), "Booster mount"), boosterSerials);
    EXPECT_EQ(serialNumbersOfTubes(stage2Parts.front(), "Mount 2"), lowerSerials);
    EXPECT_FALSE(exported.text.contains("<Stage1Parts>"));

    // Where Java files their engines.
    EXPECT_EQ(exportedEngines(exported.text, "Stage3Engines"),
              (std::vector<std::string>{"M1 in " + topSerials[0]}));
    EXPECT_EQ(
        exportedEngines(exported.text, "Stage2Engines"),
        (std::vector<std::string>{"B1 in " + boosterSerials[0], "B1 in " + boosterSerials[1]}));
    EXPECT_EQ(exportedEngines(exported.text, "Stage1Engines"),
              (std::vector<std::string>{"M2 in " + lowerSerials[0]}));
    EXPECT_EQ(exported.warnings,
              (std::vector<std::string>{
                  "The motor B1 of 'Booster mount' in the simulation 'Flight' is filed under "
                  "Stage2Engines, a RockSim stage that does not hold its mount.",
                  "The motor M2 of 'Mount 2' in the simulation 'Flight' is filed under "
                  "Stage1Engines, a RockSim stage that does not hold its mount."}));
}

// With boosters on the top stage, the third stage in a row is in the file, as Stage1Parts, but
// its number is 3: its engines are left out, as in Java, with the warning of a stage beyond the
// third.
TEST(SimulationResultsDto, TheThirdStageBelowBoostersIsBeyondTheThird)
{
    const Flight flight(3, true);
    flight.motorInEveryMount();
    ASSERT_EQ(flight.stage(3).getStageNumber(), 3);

    const RktExport exported = flight.exported();
    ASSERT_EQ(exported.error, "");
    ASSERT_EQ(serialNumbersOfTubes(exported.text, "Mount 3").size(), 1U);
    EXPECT_TRUE(exported.text.contains("<Stage1Parts>"));
    EXPECT_FALSE(exported.text.contains("<EngineCode>M3</EngineCode>"));
    EXPECT_EQ(exportedEngines(exported.text, "Stage1Engines"),
              (std::vector<std::string>{"M2 in " +
                                        serialNumbersOfTubes(exported.text, "Mount 2").at(0)}));
    EXPECT_EQ(
        exported.warnings,
        (std::vector<std::string>{
            RockSimExportContext::motorMisfiled("B1", "Booster mount", "Flight", "Stage2Engines"),
            RockSimExportContext::motorMisfiled("M2", "Mount 2", "Flight", "Stage1Engines"),
            RockSimExportContext::motorLeftOut("M3", "Mount 3", "Flight",
                                               RockSimExportContext::kMotorStageBeyondThird)}));
}

// The boosters of a design of one stage: their engines are under Stage2Engines too, the element
// of a stage the file does not have, with the warning.
TEST(SimulationResultsDto, TheBoostersOfASingleStageAreFiledUnderAStageTheFileLacks)
{
    const Flight flight(1, true);
    flight.motorInEveryMount();
    const RktExport exported = flight.exported();
    ASSERT_EQ(exported.error, "");
    const std::vector<std::string> boosterSerials =
        serialNumbersOfTubes(exported.text, "Booster mount");
    ASSERT_EQ(boosterSerials.size(), 2U);
    // Java's filing: the boosters have the stage number 1.
    EXPECT_FALSE(exported.text.contains("<Stage2Parts>"));
    EXPECT_EQ(
        exportedEngines(exported.text, "Stage2Engines"),
        (std::vector<std::string>{"B1 in " + boosterSerials[0], "B1 in " + boosterSerials[1]}));
    EXPECT_EQ(exported.warnings, (std::vector<std::string>{RockSimExportContext::motorMisfiled(
                                     "B1", "Booster mount", "Flight", "Stage2Engines")}));
}

// ============================================================================== the events

// The recovery events (copyRecoveryEvents(), :320-335): one for
// each part the file holds of each recovery device of the active stages, in the order of the
// design and then of the serial numbers, by the device's deployment in the simulation's
// configuration. A device without a part in the file has no event.
TEST(SimulationResultsDto, TheRecoveryEventsAreThoseOfTheDevicesInTheFile)
{
    Flight flight(2);
    auto&  mainChute = rktAddNamed<QtRocket::Parachute>(flight.mount(1), "Main");
    auto&  drogue    = rktAddNamed<QtRocket::Streamer>(flight.mount(1), "Drogue");
    auto&  unfiled   = rktAddNamed<QtRocket::Parachute>(flight.mount(1), "Not in the file");
    auto&  lower     = rktAddNamed<QtRocket::Parachute>(flight.mount(2), "Lower");
    rktConfigureDeployment(mainChute, flight.configurationId, DeployEvent::ALTITUDE, 0.0, 250.0);
    rktConfigureDeployment(drogue, flight.configurationId, DeployEvent::APOGEE, 2.0, 0.0);
    rktConfigureDeployment(unfiled, flight.configurationId, DeployEvent::APOGEE, 0.0, 0.0);
    rktConfigureDeployment(lower, flight.configurationId, DeployEvent::LAUNCH, 1.5, 0.0);
    // Another configuration's deployment is not the simulation's.
    rktConfigureDeployment(mainChute, FlightConfigurationId(), DeployEvent::NEVER, 9.0, 9.0);
    flight.context.registerRecoveryDevice(mainChute.getId(), 11);
    flight.context.registerRecoveryDevice(drogue.getId(), 12);
    flight.context.registerRecoveryDevice(drogue.getId(), 13);
    flight.context.registerRecoveryDevice(lower.getId(), 21);

    const SimulationResultsDto             results = flight.results();
    const std::vector<SimulationEventDto>& events  = results.getSimulationEvents();
    ASSERT_EQ(events.size(), 4U);
    EXPECT_EQ(events[0].getPartSerialNumber(), 11);
    EXPECT_EQ(events[0].getType(), 5);
    EXPECT_EQ(events[0].getDeployAltitude(), 250.0);
    EXPECT_EQ(events[0].getDeviceId(), 128);
    EXPECT_EQ(events[1].getPartSerialNumber(), 12);
    EXPECT_EQ(events[1].getType(), 3);
    EXPECT_EQ(events[1].getDeployTime(), 2.0);
    EXPECT_EQ(events[1].getDeviceId(), 256);
    EXPECT_EQ(events[2].getPartSerialNumber(), 13);
    EXPECT_EQ(events[2].getType(), 3);
    EXPECT_EQ(events[3].getPartSerialNumber(), 21);
    EXPECT_EQ(events[3].getType(), 2);
    EXPECT_EQ(events[3].getDeployTime(), 1.5);

    const std::vector<std::string> written = rktEventsOf(recordTextOf(results));
    ASSERT_EQ(written.size(), 4U);
    EXPECT_EQ(rktElementText(written[0], "PartSerialNo"), "11");
    EXPECT_EQ(rktElementText(written[3], "PartSerialNo"), "21");
    EXPECT_EQ(rktElementText(written[3], "DeplyTime"), "1.5");

    // The devices of a stage that is not active have no event.
    flight.configuration().clearStage(1);
    EXPECT_EQ(flight.results().getSimulationEvents().size(), 3U);
    EXPECT_EQ(flight.warnings(), std::vector<std::string>{});
}

// ============================================================================== the list

// The list of a document's records (SimulationResultsListDTO.java:35-39): one for each of its
// simulations, in their order; without a simulation it writes nothing, and its element stays
// empty.
TEST(SimulationResultsListDto, TheListHoldsARecordForEachSimulationInTheirOrder)
{
    Flight flight(1);
    flight.motorInEveryMount();
    rktAddSimulation(*flight.document, "Second flight", flight.configurationId);
    flight.configuration().update();
    const SimulationResultsListDto list(*flight.document, flight.context);
    ASSERT_EQ(list.getSimulationResults().size(), 2U);
    EXPECT_EQ(list.getSimulationResults()[0].getComments(), "Flight");
    EXPECT_EQ(list.getSimulationResults()[1].getComments(), "Second flight");
    EXPECT_EQ(list.getSimulationResults()[1].getSimulationName(), "[M1-3] ");

    QtRocket::RockSimXmlWriter writer;
    writer.startElement("SimulationResultsList");
    list.write(writer);
    writer.endElement();
    const std::vector<std::string> records = rktSimulationsOf(writer.text());
    ASSERT_EQ(records.size(), 2U);
    EXPECT_EQ(rktElementText(records[0], "Comments"), "Flight");
    EXPECT_EQ(rktElementText(records[1], "Comments"), "Second flight");
}

TEST(SimulationResultsListDto, AListWithoutASimulationWritesNothing)
{
    const SimulationResultsListDto none;
    EXPECT_TRUE(none.getSimulationResults().empty());
    QtRocket::RockSimXmlWriter writer;
    writer.startElement("SimulationResultsList");
    none.write(writer);
    writer.endElement();
    EXPECT_EQ(writer.text(), "<SimulationResultsList/>");

    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    RockSimExportContext                      context;
    const SimulationResultsListDto            ofTheDocument(*document, context);
    EXPECT_TRUE(ofTheDocument.getSimulationResults().empty());
}

}  // namespace
