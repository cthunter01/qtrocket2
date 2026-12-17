// MonteCarloTrajectory, the per-trajectory part of a landing-dispersion (Monte Carlo) analysis
// (OpenRocket's core simulation/montecarlo/MonteCarloSimulationRunner.java:156-356). Three of
// MonteCarloSimulationRunnerTest's tests are about these helpers and are ported here (each names
// its original); its other eight run whole analyses and are MonteCarloAnalysis's. The rest checks
// the helpers on hand-made branches and on a flight of 'A simple model rocket' #1 at the stable
// step (0.01 s, no turbulence), against its own flight data.

#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"

#include <cmath>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/logging/SimulationAbort.h"
#include "QtRocket/models/MultiLevelPinkNoiseWindModel.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/DampingMoment.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/util/Error.h"
#include "rocket/TestRockets.h"
#include "simulation/montecarlo/MonteCarloTestSupport.h"

namespace
{

using QtRocket::AxialStage;
using QtRocket::FlightData;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::FlightEvent;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloTrajectory;
using QtRocket::SimulationAbort;
using QtRocket::SimulationOptions;

/// The built-in flight data type @p id.
[[nodiscard]] const FlightDataType& type(FlightDataTypeId id)
{
    return FlightDataType::builtin(id);
}

/// An extension of the tests: the id and the name given, safe for an analysis or not.
class NamedExtension final : public QtRocket::AbstractSimulationExtension
{
public:
    NamedExtension(std::string id, std::string name, bool monteCarloSafe)
      : AbstractSimulationExtension(std::move(id), std::move(name)), m_safe(monteCarloSafe)
    {
    }

    [[nodiscard]] bool isMonteCarloSafe() const override { return m_safe; }

    void initialize(QtRocket::SimulationConditions& /*conditions*/) override { }

    [[nodiscard]] std::unique_ptr<QtRocket::SimulationExtension> clone() const override
    {
        return std::make_unique<NamedExtension>(*this);
    }

private:
    bool m_safe;
};

// Java's validateExtensions(): every unsafe extension by its name, or its id when the name is
// blank (String.isBlank(): Unicode's white space too, an em space and an ideographic space; a
// no-break space is no white space), in the simulation's order, and
// UnsafeSimulationExtensionException's text. CSVSave, PrintSimulation, StopSimulation and
// RollControl are unsafe, AirStart and DampingMoment safe, as in Java.
TEST(MonteCarloTrajectory, UnsafeExtensionsAreNamedAndRefused)
{
    QtRocket::Test::TestEstesAlphaIII alpha;
    QtRocket::Simulation              simulation(*alpha.rocket);
    auto&                             extensions = simulation.getSimulationExtensions();
    extensions.push_back(std::make_shared<QtRocket::AirStart>());
    EXPECT_TRUE(MonteCarloTrajectory::validateExtensions(simulation).has_value());

    extensions.push_back(std::make_shared<QtRocket::RollControl>());
    extensions.push_back(std::make_shared<NamedExtension>("test.Blank", " \t\n", false));
    extensions.push_back(
        std::make_shared<NamedExtension>("test.Spaces", "\xE2\x80\x83\xE3\x80\x80", false));
    extensions.push_back(std::make_shared<NamedExtension>("test.NoBreak", "\xC2\xA0", false));
    extensions.push_back(std::make_shared<QtRocket::DampingMoment>());
    extensions.push_back(
        std::make_shared<QtRocket::StopSimulation>(QtRocket::SimulationExtensionOutput::quiet()));
    extensions.push_back(std::make_shared<NamedExtension>("test.Safe", "Safe", true));

    const std::vector<std::string> names = MonteCarloTrajectory::unsafeExtensionNames(simulation);
    EXPECT_EQ(names, (std::vector<std::string>{"Roll Control", "test.Blank", "test.Spaces",
                                               "\xC2\xA0", "Stop Simulation"}));
    const std::string expected =
        "Landing-dispersion analysis cannot run extensions with possible external side effects: "
        "Roll Control, test.Blank, test.Spaces, \xC2\xA0, Stop Simulation. Disable them before "
        "starting the analysis.";
    EXPECT_EQ(MonteCarloTrajectory::unsafeExtensionMessage(names), expected);
    const QtRocket::Result<void> refused = MonteCarloTrajectory::validateExtensions(simulation);
    ASSERT_FALSE(refused.has_value());
    EXPECT_EQ(refused.error().code, QtRocket::ErrorCode::INVALID_ARGUMENT);
    EXPECT_EQ(refused.error().message, expected);
}

// Java's applySampledOptions() on options that launch into the wind: the seed fixed and set,
// the rod angle and the average wind varied (its standard deviation kept), and the rod turned
// into the varied wind, then by the guide's variation, with the launch into the wind turned off.
TEST(MonteCarloTrajectory, SampledOptionsLaunchIntoTheVariedWind)
{
    SimulationOptions options;
    options.setWindModelType(QtRocket::WindModelType::AVERAGE);
    options.getAverageWindModel().setAverage(2.0);
    options.getAverageWindModel().setStandardDeviation(0.4);
    options.getAverageWindModel().setDirection(1.0);
    options.setLaunchIntoWind(true);
    options.setLaunchRodAngle(0.05);
    options.setRandomSeedFixed(false);
    const MonteCarloSample sample(3, 77,
                                  {{MonteCarloParameter::LAUNCH_GUIDE_ANGLE, 0.01},
                                   {MonteCarloParameter::WIND_SPEED, 1.5},
                                   {MonteCarloParameter::WIND_DIRECTION, 0.2},
                                   {MonteCarloParameter::LAUNCH_GUIDE_DIRECTION, 0.03}});

    MonteCarloTrajectory::applySampledOptions(options, sample);
    EXPECT_TRUE(options.isRandomSeedFixed());
    EXPECT_EQ(options.getRandomSeed(), 77);
    EXPECT_EQ(options.getLaunchRodAngle(), 0.05 + 0.01);
    EXPECT_EQ(options.getAverageWindModel().getAverage(), 2.0 + 1.5);
    EXPECT_EQ(options.getAverageWindModel().getStandardDeviation(), 0.4);
    EXPECT_DOUBLE_EQ(options.getAverageWindModel().getDirection(), 1.0 + 0.2);
    EXPECT_FALSE(options.getLaunchIntoWind());
    EXPECT_DOUBLE_EQ(options.getLaunchRodDirection(), (1.0 + 0.2) + 0.03);
}

// Without the launch into the wind the stored rod direction is varied (and reduced to 0 ... 2 pi
// by the setter); the rod angle is clamped by the setter; the wind speed is never negative.
TEST(MonteCarloTrajectory, SampledOptionsKeepTheirBounds)
{
    SimulationOptions options;
    options.setWindModelType(QtRocket::WindModelType::AVERAGE);
    options.getAverageWindModel().setAverage(1.0);
    options.getAverageWindModel().setDirection(0.0);
    options.setLaunchIntoWind(false);
    options.setLaunchRodDirection(0.5);
    options.setLaunchRodAngle(1.0);
    const MonteCarloSample sample(1, -5,
                                  {{MonteCarloParameter::LAUNCH_GUIDE_ANGLE, 0.2},
                                   {MonteCarloParameter::WIND_SPEED, -3.0},
                                   {MonteCarloParameter::LAUNCH_GUIDE_DIRECTION, -0.7}});

    MonteCarloTrajectory::applySampledOptions(options, sample);
    EXPECT_EQ(options.getRandomSeed(), -5);
    EXPECT_EQ(options.getLaunchRodAngle(), SimulationOptions::kMaxLaunchRodAngle);
    EXPECT_EQ(options.getAverageWindModel().getAverage(), 0.0);
    EXPECT_NEAR(options.getLaunchRodDirection(), (2 * std::numbers::pi) - 0.2, 1e-12);
}

/// The speeds and standard deviations of the levels of @p options's multi-level wind model.
[[nodiscard]] std::vector<std::pair<double, double>> levelSpeedsAndDeviations(
    const SimulationOptions& options)
{
    std::vector<std::pair<double, double>> levels;
    for (const QtRocket::MultiLevelPinkNoiseWindModel::LevelWindModel* level :
         options.getMultiLevelWindModel().getLevels())
    {
        levels.emplace_back(level->getSpeed(), level->getStandardDeviation());
    }
    return levels;
}

// Port of
// MonteCarloSimulationRunnerTest.testWindSpeedVariationPreservesTurbulenceStandardDeviation.
TEST(MonteCarloTrajectory, WindSpeedVariationPreservesTurbulenceStandardDeviation)
{
    const MonteCarloSample sample(1, 13579, {{MonteCarloParameter::WIND_SPEED, 2.0}});

    SimulationOptions averageOptions;
    averageOptions.setWindModelType(QtRocket::WindModelType::AVERAGE);
    averageOptions.getAverageWindModel().setAverage(5.0);
    averageOptions.getAverageWindModel().setStandardDeviation(1.25);
    MonteCarloTrajectory::applyWindVariation(averageOptions, sample);

    EXPECT_EQ(7.0, averageOptions.getAverageWindModel().getAverage());
    EXPECT_EQ(1.25, averageOptions.getAverageWindModel().getStandardDeviation());

    SimulationOptions multiLevelOptions;
    multiLevelOptions.setWindModelType(QtRocket::WindModelType::MULTI_LEVEL);
    QtRocket::MultiLevelPinkNoiseWindModel& multiLevel = multiLevelOptions.getMultiLevelWindModel();
    multiLevel.clearLevels();
    ASSERT_TRUE(multiLevel.addWindLevel(0, 3.0, 0.25, 0.75).has_value());
    ASSERT_TRUE(multiLevel.addWindLevel(100, 6.0, 0.5, 1.5).has_value());
    MonteCarloTrajectory::applyWindVariation(multiLevelOptions, sample);

    const std::vector<std::pair<double, double>> expected{{5.0, 0.75}, {8.0, 1.5}};
    EXPECT_EQ(levelSpeedsAndDeviations(multiLevelOptions), expected);
}

/// Java's populateLandingBranch(): one row at @p groundHitTime with the position (@p east,
/// @p north), a deployment at @p deploymentTime when there is one, and the ground hit.
void populateLandingBranch(FlightDataBranch& branch, std::optional<double> deploymentTime,
                           double groundHitTime, double east, double north)
{
    branch.addPoint();
    branch.setValue(type(FlightDataTypeId::TYPE_TIME), groundHitTime);
    branch.setValue(type(FlightDataTypeId::TYPE_POSITION_X), east);
    branch.setValue(type(FlightDataTypeId::TYPE_POSITION_Y), north);
    if (deploymentTime.has_value())
    {
        branch.addEvent(
            FlightEvent(FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT, *deploymentTime));
    }
    branch.addEvent(FlightEvent(FlightEvent::Type::GROUND_HIT, groundHitTime));
}

/// Java's landingBranch(): a branch named @p name of @p stage (null: none) with the time and the
/// position, populated as populateLandingBranch() says.
[[nodiscard]] std::shared_ptr<FlightDataBranch> landingBranch(const std::string&    name,
                                                              const AxialStage*     stage,
                                                              std::optional<double> deploymentTime,
                                                              double groundHitTime, double east,
                                                              double north)
{
    auto branch = std::make_shared<FlightDataBranch>(
        name, stage,
        std::initializer_list<std::reference_wrapper<const FlightDataType>>{
            type(FlightDataTypeId::TYPE_TIME), type(FlightDataTypeId::TYPE_POSITION_X),
            type(FlightDataTypeId::TYPE_POSITION_Y)});
    populateLandingBranch(*branch, deploymentTime, groundHitTime, east, north);
    return branch;
}

// Port of MonteCarloSimulationRunnerTest.testLandingPointsRequireDeploymentBeforeGroundHit.
TEST(MonteCarloTrajectory, LandingPointsRequireDeploymentBeforeGroundHit)
{
    AxialStage recoveredStage;
    recoveredStage.setName("Recovered");
    const std::shared_ptr<FlightDataBranch> recovered =
        landingBranch(recoveredStage.getName(), &recoveredStage, 5.0, 10.0, 12.0, 34.0);
    const std::shared_ptr<FlightDataBranch> ballistic =
        landingBranch("Ballistic", nullptr, std::nullopt, 10.0, 56.0, 78.0);
    const std::shared_ptr<FlightDataBranch> lateDeployment =
        landingBranch("Late deployment", nullptr, 11.0, 10.0, 90.0, 12.0);

    const FlightData                data{recovered, ballistic, lateDeployment};
    const std::vector<LandingPoint> points = MonteCarloTrajectory::extractLandingPoints(&data);

    ASSERT_EQ(1U, points.size());
    EXPECT_EQ("Recovered", points.front().branchName());
    EXPECT_EQ(12.0, points.front().east());
    EXPECT_EQ(34.0, points.front().north());
    EXPECT_EQ(recoveredStage.getId().toString(), points.front().bodyId());
    EXPECT_EQ(recoveredStage.getId(), recovered->clone().getSourceComponentId());
}

/// A point of @p branch with the time @p time and the values of altitude, total velocity, Mach
/// number and total acceleration.
void addMetricRow(FlightDataBranch& branch, double time, double altitude, double velocity,
                  double mach, double acceleration)
{
    branch.addPoint();
    branch.setValue(type(FlightDataTypeId::TYPE_TIME), time);
    branch.setValue(type(FlightDataTypeId::TYPE_ALTITUDE), altitude);
    branch.setValue(type(FlightDataTypeId::TYPE_VELOCITY_TOTAL), velocity);
    branch.setValue(type(FlightDataTypeId::TYPE_MACH_NUMBER), mach);
    branch.setValue(type(FlightDataTypeId::TYPE_ACCELERATION_TOTAL), acceleration);
}

/// Java's metric branch: a branch of @p stage with two rows, an apogee at 9 s and the ground hit
/// at 12 s.
[[nodiscard]] std::shared_ptr<FlightDataBranch> metricBranch(const AxialStage& stage)
{
    auto branch = std::make_shared<FlightDataBranch>(
        stage.getName(), &stage,
        std::initializer_list<std::reference_wrapper<const FlightDataType>>{
            type(FlightDataTypeId::TYPE_TIME), type(FlightDataTypeId::TYPE_ALTITUDE),
            type(FlightDataTypeId::TYPE_VELOCITY_TOTAL), type(FlightDataTypeId::TYPE_MACH_NUMBER),
            type(FlightDataTypeId::TYPE_ACCELERATION_TOTAL)});
    addMetricRow(*branch, 0, 0, 20, 0.1, 30);
    addMetricRow(*branch, 12, 500, 8, 0.7, 45);
    branch->addEvent(FlightEvent(FlightEvent::Type::APOGEE, 9));
    branch->addEvent(FlightEvent(FlightEvent::Type::GROUND_HIT, 12));
    return branch;
}

// Port of MonteCarloSimulationRunnerTest.testScalarMetricsAreExtractedPerFlightBranch.
TEST(MonteCarloTrajectory, ScalarMetricsAreExtractedPerFlightBranch)
{
    AxialStage stage;
    stage.setName("Sustainer");
    const FlightData data{metricBranch(stage)};

    const std::vector<MonteCarloBranchResult> results =
        MonteCarloTrajectory::extractBranchResults(&data);
    ASSERT_EQ(results.size(), 1U);
    const MonteCarloBranchResult& result = results.front();
    EXPECT_EQ(stage.getId().toString(), result.branchId());
    EXPECT_EQ(500, result.getMetric(MonteCarloMetric::APOGEE_ALTITUDE));
    EXPECT_EQ(20, result.getMetric(MonteCarloMetric::MAXIMUM_VELOCITY));
    EXPECT_EQ(0.7, result.getMetric(MonteCarloMetric::MAXIMUM_MACH));
    EXPECT_EQ(45, result.getMetric(MonteCarloMetric::MAXIMUM_ACCELERATION));
    EXPECT_EQ(9, result.getMetric(MonteCarloMetric::TIME_TO_APOGEE));
    EXPECT_EQ(12, result.getMetric(MonteCarloMetric::FLIGHT_TIME));
    EXPECT_EQ(8, result.getMetric(MonteCarloMetric::LANDING_VELOCITY));
    EXPECT_FALSE(result.failureMessage().has_value());
}

// A metric of a branch without its column or event is missing: no apogee time without an APOGEE,
// no landing velocity without a GROUND_HIT; a branch without a source is known by its index.
TEST(MonteCarloTrajectory, MissingMetricsAreLeftOut)
{
    const std::shared_ptr<FlightDataBranch> positions =
        landingBranch("Plain", nullptr, std::nullopt, 4.0, 1.0, 2.0);
    const auto timeOnly = std::make_shared<FlightDataBranch>(
        "Coasting", nullptr,
        std::initializer_list<std::reference_wrapper<const FlightDataType>>{
            type(FlightDataTypeId::TYPE_TIME), type(FlightDataTypeId::TYPE_VELOCITY_TOTAL)});
    timeOnly->addPoint();
    timeOnly->setValue(type(FlightDataTypeId::TYPE_TIME), 3.0);
    timeOnly->setValue(type(FlightDataTypeId::TYPE_VELOCITY_TOTAL), 30.0);
    const FlightData data{positions, timeOnly};

    const std::vector<MonteCarloBranchResult> results =
        MonteCarloTrajectory::extractBranchResults(&data);
    MonteCarloBranchResult::Metrics expectedPlain{};
    expectedPlain.at(QtRocket::ordinal(MonteCarloMetric::FLIGHT_TIME)) = 4.0;
    MonteCarloBranchResult::Metrics expectedCoasting{};
    expectedCoasting.at(QtRocket::ordinal(MonteCarloMetric::MAXIMUM_VELOCITY)) = 30.0;
    expectedCoasting.at(QtRocket::ordinal(MonteCarloMetric::FLIGHT_TIME))      = 3.0;
    const std::vector<MonteCarloBranchResult> expected{
        MonteCarloBranchResult("legacy-branch:0", 0, "Plain", expectedPlain, std::nullopt),
        MonteCarloBranchResult("legacy-branch:1", 1, "Coasting", expectedCoasting, std::nullopt)};
    EXPECT_EQ(results, expected);
}

/// A branch of @p stage (null: none) named @p name that hits the ground at @p groundHitTime at
/// (@p east, @p north), after the separation of @p separated (null: none) at 1 s and, when it
/// has one, a deployment at @p deploymentTime.
[[nodiscard]] std::shared_ptr<FlightDataBranch> separationBranch(
    const std::string& name, const AxialStage* stage, const AxialStage* separated,
    std::optional<double> deploymentTime, double groundHitTime, double east, double north)
{
    auto branch = std::make_shared<FlightDataBranch>(
        name, stage,
        std::initializer_list<std::reference_wrapper<const FlightDataType>>{
            type(FlightDataTypeId::TYPE_TIME), type(FlightDataTypeId::TYPE_POSITION_X),
            type(FlightDataTypeId::TYPE_POSITION_Y)});
    if (separated != nullptr)
    {
        branch->addEvent(FlightEvent(FlightEvent::Type::STAGE_SEPARATION, 1.0, separated));
    }
    populateLandingBranch(*branch, deploymentTime, groundHitTime, east, north);
    return branch;
}

// Java's isSeparatedBody(): the branch of a separated stage lands as a body of its own without a
// recovery device; the sustainer's branch, which records the same separation of another stage,
// and a branch without a source component do not.
TEST(MonteCarloTrajectory, SeparatedStagesLandWithoutRecovery)
{
    AxialStage sustainerStage;
    sustainerStage.setName("Sustainer");
    AxialStage boosterStage;
    boosterStage.setName("Booster");
    const auto recoveredSustainer =
        separationBranch("Sustainer", &sustainerStage, &boosterStage, 8.0, 30.0, -10.0, 1.0);
    const auto tumblingBooster =
        separationBranch("Booster", &boosterStage, &boosterStage, std::nullopt, 9.0, 3.0, -4.0);
    const auto tumblingSustainer =
        separationBranch("Sustainer", &sustainerStage, &boosterStage, std::nullopt, 20.0, 5.0, 6.0);
    const auto sourceless =
        separationBranch("Imported", nullptr, &boosterStage, std::nullopt, 9.0, 7.0, 8.0);

    EXPECT_FALSE(MonteCarloTrajectory::isSeparatedBody(*recoveredSustainer));
    EXPECT_TRUE(MonteCarloTrajectory::descendsUnderRecoveryDevice(*recoveredSustainer));
    EXPECT_TRUE(MonteCarloTrajectory::isSeparatedBody(*tumblingBooster));
    EXPECT_FALSE(MonteCarloTrajectory::descendsUnderRecoveryDevice(*tumblingBooster));
    EXPECT_FALSE(MonteCarloTrajectory::isSeparatedBody(*tumblingSustainer));
    EXPECT_FALSE(MonteCarloTrajectory::isSeparatedBody(*sourceless));

    const FlightData data{recoveredSustainer, tumblingBooster, tumblingSustainer, sourceless};
    const std::vector<LandingPoint> expected{
        LandingPoint(sustainerStage.getId().toString(), 0, "Sustainer", -10.0, 1.0),
        LandingPoint(boosterStage.getId().toString(), 1, "Booster", 3.0, -4.0)};
    EXPECT_EQ(MonteCarloTrajectory::extractLandingPoints(&data), expected);
}

// A landing whose last position is not finite (no position columns) is left out.
TEST(MonteCarloTrajectory, ALandingWithoutAPositionIsLeftOut)
{
    const auto timeOnly = std::make_shared<FlightDataBranch>(
        "No position", nullptr,
        std::initializer_list<std::reference_wrapper<const FlightDataType>>{
            type(FlightDataTypeId::TYPE_TIME)});
    timeOnly->addPoint();
    timeOnly->setValue(type(FlightDataTypeId::TYPE_TIME), 10.0);
    timeOnly->addEvent(FlightEvent(FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT, 5.0));
    timeOnly->addEvent(FlightEvent(FlightEvent::Type::GROUND_HIT, 10.0));
    const FlightData data{timeOnly};

    EXPECT_TRUE(MonteCarloTrajectory::descendsUnderRecoveryDevice(*timeOnly));
    EXPECT_TRUE(MonteCarloTrajectory::extractLandingPoints(&data).empty());
}

/// A branch of @p stage (null: none) named @p name with the aborts @p causes at 2 s, 3 s, ...,
/// that lands under its parachute at (1, 2).
[[nodiscard]] std::shared_ptr<FlightDataBranch> abortedBranch(
    const std::string& name, const AxialStage* stage,
    const std::vector<SimulationAbort::Cause>& causes)
{
    std::shared_ptr<FlightDataBranch> branch = landingBranch(name, stage, 5.0, 10.0, 1.0, 2.0);
    double                            time   = 2.0;
    for (const SimulationAbort::Cause cause : causes)
    {
        branch->addEvent(
            FlightEvent(FlightEvent::Type::SIM_ABORT, time, nullptr, SimulationAbort(cause)));
        time += 1.0;
    }
    return branch;
}

// Java's extractBodyFailures(): a body for every branch with a SIM_ABORT, described by its first
// abort's text; the same failure on the branch's result. An aborted body that landed keeps its
// landing point (MonteCarloResult leaves it out of the statistics).
TEST(MonteCarloTrajectory, AbortsAreBodyFailures)
{
    AxialStage boosterStage;
    boosterStage.setName("Booster");
    const auto sustainer = abortedBranch("Sustainer", nullptr, {});
    const auto booster   = abortedBranch(
        "Booster", &boosterStage,
        {SimulationAbort::Cause::NO_LIFTOFF, SimulationAbort::Cause::NO_MOTORS_FIRED});
    const FlightData data{sustainer, booster};

    const std::string firstAbort = SimulationAbort(SimulationAbort::Cause::NO_LIFTOFF).toString();
    const std::vector<LandingBodyFailure> expected{
        LandingBodyFailure(boosterStage.getId().toString(), 1, "Booster", firstAbort)};
    EXPECT_EQ(MonteCarloTrajectory::extractBodyFailures(&data), expected);
    const std::vector<MonteCarloBranchResult> results =
        MonteCarloTrajectory::extractBranchResults(&data);
    ASSERT_EQ(results.size(), 2U);
    EXPECT_FALSE(results.front().failureMessage().has_value());
    EXPECT_EQ(results.back().failureMessage(), firstAbort);
    EXPECT_EQ(MonteCarloTrajectory::extractLandingPoints(&data).size(), 2U);
}

// Java's runTrajectory() without flight data (Java: null): nothing extracted, NaN maximum altitude
// and flight time, the failure kept.
TEST(MonteCarloTrajectory, WithoutFlightDataNothingIsExtracted)
{
    const MonteCarloSample sample(4, 99, {{MonteCarloParameter::THRUST, 0.1}});
    EXPECT_TRUE(MonteCarloTrajectory::extractLandingPoints(nullptr).empty());
    EXPECT_TRUE(MonteCarloTrajectory::extractBodyFailures(nullptr).empty());
    EXPECT_TRUE(MonteCarloTrajectory::extractBranchResults(nullptr).empty());

    const QtRocket::MonteCarloRunResult result =
        MonteCarloTrajectory::extractRunResult(sample, nullptr, "Simulation failed");
    EXPECT_EQ(result.sample().getRunNumber(), 4);
    EXPECT_EQ(result.sample().getVariation(MonteCarloParameter::THRUST), 0.1);
    EXPECT_TRUE(result.landingPoints().empty());
    EXPECT_TRUE(result.branchResults().empty());
    EXPECT_TRUE(std::isnan(result.maximumAltitude()));
    EXPECT_TRUE(std::isnan(result.flightTime()));
    EXPECT_EQ(result.failureMessage(), "Simulation failed");
}

/// What the run result @p result extracted from @p flight says otherwise than the flight data
/// itself: one landing body (the sustainer's branch, under its parachute) at its last position,
/// the branch's metrics, the flight's maximum altitude and flight time; "" when nothing. The
/// flight data come as a pointer, null for none (a helper, not a dereference after an ASSERT in
/// the TEST: GCC's -Wnull-dereference).
[[nodiscard]] std::string extractionMismatches(const FlightData*                    flight,
                                               const QtRocket::MonteCarloRunResult& result)
{
    if (flight == nullptr)
    {
        return "no flight data";
    }
    const FlightData& data = *flight;
    if (data.getBranchCount() != 1 || result.landingPoints().size() != 1 ||
        result.branchResults().size() != 1 || !result.bodyFailures().empty())
    {
        return "not one landing body";
    }
    const FlightDataBranch&              branch = data.getBranch(0);
    const std::optional<QtRocket::Uuid>& source = branch.getSourceComponentId();
    if (!source.has_value())
    {
        return "no source component";
    }
    const LandingPoint expectedPoint(source->toString(), 0, branch.getName(),
                                     branch.getLast(type(FlightDataTypeId::TYPE_POSITION_X)),
                                     branch.getLast(type(FlightDataTypeId::TYPE_POSITION_Y)));
    std::map<MonteCarloMetric, double> metrics{
        {MonteCarloMetric::APOGEE_ALTITUDE,
         branch.getMaximum(type(FlightDataTypeId::TYPE_ALTITUDE))},
        {MonteCarloMetric::MAXIMUM_VELOCITY,
         branch.getMaximum(type(FlightDataTypeId::TYPE_VELOCITY_TOTAL))},
        {MonteCarloMetric::MAXIMUM_MACH,
         branch.getMaximum(type(FlightDataTypeId::TYPE_MACH_NUMBER))},
        {MonteCarloMetric::MAXIMUM_ACCELERATION,
         branch.getMaximum(type(FlightDataTypeId::TYPE_ACCELERATION_TOTAL))},
        {MonteCarloMetric::FLIGHT_TIME, branch.getLast(type(FlightDataTypeId::TYPE_TIME))},
        {MonteCarloMetric::LANDING_VELOCITY,
         branch.getLast(type(FlightDataTypeId::TYPE_VELOCITY_TOTAL))}};
    if (const FlightEvent* apogee = branch.getFirstEvent(FlightEvent::Type::APOGEE);
        apogee != nullptr)
    {
        metrics.emplace(MonteCarloMetric::TIME_TO_APOGEE, apogee->getTime());
    }
    const MonteCarloBranchResult expectedBranch(source->toString(), 0, branch.getName(), metrics,
                                                std::nullopt);
    std::string                  mismatches;
    if (result.landingPoints().front() != expectedPoint)
    {
        mismatches += "the landing point; ";
    }
    if (result.branchResults().front() != expectedBranch || metrics.size() != 7)
    {
        mismatches += "the branch's metrics; ";
    }
    if (result.maximumAltitude() != data.getMaxAltitude() ||
        result.flightTime() != data.getFlightTime() || result.failureMessage().has_value())
    {
        mismatches += "the flight's values; ";
    }
    if (!MonteCarloTrajectory::descendsUnderRecoveryDevice(branch))
    {
        mismatches += "no descent under a recovery device; ";
    }
    return mismatches;
}

// 'A simple model rocket' #1 flown at the stable step as a trajectory: its result is what its
// flight data say, its one body the top stage (the sustainer's branch), which lands under its
// parachute.
TEST(MonteCarloTrajectory, TheResultOfAFlightIsItsFlightData)
{
    const QtRocket::Test::StableExampleSimulation example =
        QtRocket::Test::loadStableExampleSimulation("A simple model rocket.ork", 0);
    ASSERT_NE(example.simulation, nullptr);
    const QtRocket::Test::FlownTrajectory trajectory = QtRocket::Test::flyTrajectory(
        *example.simulation, MonteCarloSample(1, 5,
                                              {{MonteCarloParameter::WIND_DIRECTION, 0.3},
                                               {MonteCarloParameter::NORMAL_FORCE, 0.05}}));
    ASSERT_TRUE(trajectory.outcome.has_value());

    const QtRocket::MonteCarloRunResult result = trajectory.result();
    EXPECT_EQ(extractionMismatches(trajectory.data(), result), "");
    ASSERT_EQ(result.landingPoints().size(), 1U);
    EXPECT_EQ(result.landingPoints().front().bodyId(),
              example.document->getRocket().getChild(0).getId().toString());
}

}  // namespace
