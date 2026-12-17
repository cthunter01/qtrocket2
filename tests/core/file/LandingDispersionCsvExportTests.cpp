// LandingDispersionCsvExport, the CSV export of a landing-dispersion (Monte Carlo) analysis
// (OpenRocket's Swing gui/simulation/LandingDispersionCsvExporter.java). Ports
// LandingDispersionCsvExporterTest (1 test: its analysis runs on a SimulationRunner, so its suite
// is LandingDispersionCsvExportThreading; QtRocket's own turbulence makes the flights other than
// Java's, and the test checks the structure only, as Java's does) and pins what OpenRocket writes
// for two hand-made results (the probe tools/openrocket-probes/monte-carlo-statistics, its CSV
// sections, byte for byte: OpenRocket wrote them with "\n" on Linux), then QtRocket's own rules:
// the file in binary mode, a failing stream, valid UTF-8.

#include "QtRocket/file/LandingDispersionCsvExport.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <ios>
#include <limits>
#include <map>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/MathUtil.h"
#include "TestTempDir.h"
#include "file/LimitedBuffer.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::ErrorCode;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingDispersionCsvExport;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloAnalysis;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::Result;
using QtRocket::Test::LimitedBuffer;
using QtRocket::Test::TempDir;
using Metrics = std::map<MonteCarloMetric, double>;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

// ===================================================================== OpenRocket's texts

// The probe's "== CSV branches" and "== CSV noBranches" (tools/openrocket-probes/
// monte-carlo-statistics/expected.txt), byte for byte.

constexpr std::string_view kBranchesCsv =
    "\"analysis_seed\",\"configured_run_count\",\"uncertainty_settings_si\",\"run\","
    "\"simulation_seed\",\"status\",\"failure_message\",\"branch_id\",\"branch_index\","
    "\"branch_name\",\"east_m\",\"north_m\",\"range_from_pad_m\",\"apogee_altitude_m\","
    "\"maximum_velocity_m_per_s\",\"maximum_mach_coefficient\","
    "\"maximum_acceleration_m_per_s2\",\"time_to_apogee_s\",\"flight_time_s\","
    "\"landing_velocity_m_per_s\",\"wind_speed_delta_m_per_s\",\"wind_direction_delta_rad\","
    "\"air_density_delta_relative\",\"launch_guide_angle_delta_rad\","
    "\"launch_guide_direction_delta_rad\",\"total_mass_delta_relative\",\"cg_axial_delta_m\","
    "\"axial_drag_delta_relative\",\"normal_force_delta_relative\",\"thrust_delta_relative\","
    "\"ignition_delay_delta_s\",\"recovery_drag_delta_relative\",\"deployment_delay_delta_s\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"0\",\"-7\",\"nominal\",\"\","
    "\"stage-a\",\"0\",\"Sustainer\",\"12.0\",\"-5.0\",\"13.0\",\"1234.5\",\"1.0E7\",\"0.75\","
    "\"3.0E-4\",\"9.25\",\"61.0\",\"4.5\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"0\",\"-7\",\"nominal\",\"\","
    "\"stage-b\",\"1\",\"Booster \"\"one\"\", left\",\"-0.75\",\"1.0\",\"1.25\",\"250.0\",\"\","
    "\"\",\"\",\"\",\"12.125\",\"\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"0\",\"-7\",\"missing_branch\","
    "\"\",\"stage-c\",\"\",\"Side \xC2\xB0 boosters\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\","
    "\"\",\"\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"1\",\"123456\",\"success\",\"\","
    "\"stage-a\",\"0\",\"Sustainer\",\"2.5\",\"-6.0\",\"6.5\",\"1200.0\",\"99.5\",\"0.3\","
    "\"120.0\",\"9.0\",\"60.0\",\"\",\"0.5\",\"-0.012\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.031\",\"0.0\",\"0.0\",\"-0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"1\",\"123456\",\"success\",\"\","
    "\"stage-b\",\"1\",\"Booster \"\"one\"\", left\",\"-40.0\",\"9.0\",\"41.0\",\"240.0\",\"\","
    "\"\",\"\",\"\",\"12.0\",\"\",\"0.5\",\"-0.012\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.031\",\"0.0\",\"0.0\",\"-0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"1\",\"123456\",\"missing_branch\","
    "\"\",\"stage-c\",\"\",\"Side \xC2\xB0 boosters\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\","
    "\"\",\"\",\"0.5\",\"-0.012\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.031\",\"0.0\",\"0.0\",\"-0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"2\",\"-2147483648\",\"failed\","
    "\"Motor \"\"C6-5\"\" failed, no thrust\",\"stage-a\",\"0\",\"Sustainer\",\"\",\"\",\"\","
    "\"15.0\",\"\",\"\",\"\",\"\",\"\",\"\",\"-1.5\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"2\",\"-2147483648\",\"failed\","
    "\"Motor \"\"C6-5\"\" failed, no thrust\",\"stage-b\",\"\",\"Booster \"\"one\"\", left\","
    "\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"-1.5\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"2\",\"-2147483648\",\"failed\","
    "\"Motor \"\"C6-5\"\" failed, no thrust\",\"stage-c\",\"\",\"Side \xC2\xB0 boosters\",\"\","
    "\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"-1.5\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"3\",\"2147483647\",\"failed\","
    "\"Stage began to tumble under thrust.\",\"stage-a\",\"0\",\"Sustainer\",\"\",\"\",\"\","
    "\"800.0\",\"\",\"\",\"\",\"7.5\",\"\",\"\",\"0.0\",\"1.0E-5\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"-0.04\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"3\",\"2147483647\","
    "\"missing_branch\",\"\",\"stage-b\",\"\",\"Booster \"\"one\"\", left\",\"\",\"\",\"\","
    "\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"0.0\",\"1.0E-5\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"-0.04\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"-7\",\"3\",\"WIND_SPEED:NORMAL:1.0;WIND_DIRECTION:UNIFORM:0.08726646259971647;"
    "THRUST:LOG_NORMAL:0.05;DEPLOYMENT_DELAY:NORMAL:0.25\",\"3\",\"2147483647\",\"success\","
    "\"\",\"stage-c\",\"2\",\"Side \xC2\xB0 boosters\",\"0.0\",\"-0.0\",\"0.0\",\"\",\"\",\"\","
    "\"\",\"\",\"30.0\",\"5.25\",\"0.0\",\"1.0E-5\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"-0.04\",\"0.0\",\"0.0\",\"0.0\"\n";

constexpr std::string_view kNoBranchesCsv =
    "\"analysis_seed\",\"configured_run_count\",\"uncertainty_settings_si\",\"run\","
    "\"simulation_seed\",\"status\",\"failure_message\",\"branch_id\",\"branch_index\","
    "\"branch_name\",\"east_m\",\"north_m\",\"range_from_pad_m\",\"apogee_altitude_m\","
    "\"maximum_velocity_m_per_s\",\"maximum_mach_coefficient\","
    "\"maximum_acceleration_m_per_s2\",\"time_to_apogee_s\",\"flight_time_s\","
    "\"landing_velocity_m_per_s\",\"wind_speed_delta_m_per_s\",\"wind_direction_delta_rad\","
    "\"air_density_delta_relative\",\"launch_guide_angle_delta_rad\","
    "\"launch_guide_direction_delta_rad\",\"total_mass_delta_relative\",\"cg_axial_delta_m\","
    "\"axial_drag_delta_relative\",\"normal_force_delta_relative\",\"thrust_delta_relative\","
    "\"ignition_delay_delta_s\",\"recovery_drag_delta_relative\",\"deployment_delay_delta_s\"\n"
    "\"0\",\"2\",\"\",\"0\",\"0\",\"missing_branch\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\","
    "\"\",\"\",\"\",\"\",\"\",\"\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"0\",\"2\",\"\",\"1\",\"42\",\"missing_branch\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\","
    "\"\",\"\",\"\",\"\",\"\",\"\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n"
    "\"0\",\"2\",\"\",\"2\",\"-42\",\"failed\",\"SimulationException\",\"\",\"\",\"\",\"\","
    "\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\","
    "\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\",\"0.0\"\n";

// ============================================================================ the results

/// The settings @p builder builds; a failure is a failed test (and the default settings).
[[nodiscard]] MonteCarloSettings csvSettings(const MonteCarloSettings::Builder& builder)
{
    auto built = builder.build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// The probe's booster branch name (quotes and a comma) and side booster branch name (a
/// non-ASCII character: U+00B0).
constexpr std::string_view kBooster = "Booster \"one\", left";
constexpr std::string_view kSide    = "Side \xC2\xB0 boosters";

/// The probe's nominal trajectory of the "branches" result: two branches, both landed, the
/// booster's metrics partly missing and its landing velocity NaN.
[[nodiscard]] MonteCarloRunResult branchesNominal()
{
    return {MonteCarloSample::nominal(-7),
            {LandingPoint("stage-a", 0, "Sustainer", 12.0, -5.0),
             LandingPoint("stage-b", 1, std::string(kBooster), -0.75, 1.0)},
            {},
            {MonteCarloBranchResult("stage-a", 0, "Sustainer",
                                    Metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 1234.5},
                                            {MonteCarloMetric::MAXIMUM_VELOCITY, 1.0e7},
                                            {MonteCarloMetric::MAXIMUM_MACH, 0.75},
                                            {MonteCarloMetric::MAXIMUM_ACCELERATION, 3.0e-4},
                                            {MonteCarloMetric::TIME_TO_APOGEE, 9.25},
                                            {MonteCarloMetric::FLIGHT_TIME, 61.0},
                                            {MonteCarloMetric::LANDING_VELOCITY, 4.5}},
                                    std::nullopt),
             MonteCarloBranchResult("stage-b", 1, std::string(kBooster),
                                    Metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 250.0},
                                            {MonteCarloMetric::FLIGHT_TIME, 12.125},
                                            {MonteCarloMetric::LANDING_VELOCITY, kNaN}},
                                    std::nullopt)},
            1234.5,
            61.0,
            std::nullopt};
}

/// The probe's run 1: both branches landed, an infinite landing velocity, a -0.0 variation.
[[nodiscard]] MonteCarloRunResult branchesRun1()
{
    const MonteCarloSample sample(1, 123456,
                                  {{MonteCarloParameter::WIND_SPEED, 0.5},
                                   {MonteCarloParameter::WIND_DIRECTION, -0.012},
                                   {MonteCarloParameter::THRUST, 0.031},
                                   {MonteCarloParameter::DEPLOYMENT_DELAY, -0.0}});
    return {sample,
            {LandingPoint("stage-a", 0, "Sustainer", 2.5, -6.0),
             LandingPoint("stage-b", 1, std::string(kBooster), -40.0, 9.0)},
            {},
            {MonteCarloBranchResult("stage-a", 0, "Sustainer",
                                    Metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 1200.0},
                                            {MonteCarloMetric::MAXIMUM_VELOCITY, 99.5},
                                            {MonteCarloMetric::MAXIMUM_MACH, 0.3},
                                            {MonteCarloMetric::MAXIMUM_ACCELERATION, 120.0},
                                            {MonteCarloMetric::TIME_TO_APOGEE, 9.0},
                                            {MonteCarloMetric::FLIGHT_TIME, 60.0},
                                            {MonteCarloMetric::LANDING_VELOCITY, kInfinity}},
                                    std::nullopt),
             MonteCarloBranchResult("stage-b", 1, std::string(kBooster),
                                    Metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 240.0},
                                            {MonteCarloMetric::FLIGHT_TIME, 12.0}},
                                    std::nullopt)},
            1200.0,
            60.0,
            std::nullopt};
}

/// The probe's run 2: a failed trajectory (quotes and a comma in its message) with a partial
/// result of one branch.
[[nodiscard]] MonteCarloRunResult branchesRun2()
{
    const MonteCarloSample sample(2, std::numeric_limits<std::int32_t>::min(),
                                  {{MonteCarloParameter::WIND_SPEED, -1.5}});
    return {
        sample,
        {},
        {},
        {MonteCarloBranchResult("stage-a", 0, "Sustainer",
                                Metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 15.0}}, std::nullopt)},
        15.0,
        2.5,
        "Motor \"C6-5\" failed, no thrust"};
}

/// The probe's run 3: the sustainer aborted, the booster missing, and a third branch (signed
/// zeros in its landing point) that only this run has.
[[nodiscard]] MonteCarloRunResult branchesRun3()
{
    const MonteCarloSample sample(
        3, std::numeric_limits<std::int32_t>::max(),
        {{MonteCarloParameter::THRUST, -0.04}, {MonteCarloParameter::WIND_DIRECTION, 1.0E-5}});
    return {sample,
            {LandingPoint("stage-c", 2, std::string(kSide), 0.0, -0.0)},
            {LandingBodyFailure("stage-a", 0, "Sustainer", "Stage began to tumble under thrust.")},
            {MonteCarloBranchResult("stage-a", 0, "Sustainer",
                                    Metrics{{MonteCarloMetric::APOGEE_ALTITUDE, 800.0},
                                            {MonteCarloMetric::TIME_TO_APOGEE, 7.5}},
                                    "Stage began to tumble under thrust."),
             MonteCarloBranchResult("stage-c", 2, std::string(kSide),
                                    Metrics{{MonteCarloMetric::FLIGHT_TIME, 30.0},
                                            {MonteCarloMetric::LANDING_VELOCITY, 5.25}},
                                    std::nullopt)},
            800.0,
            30.0,
            std::nullopt};
}

/// The probe's "branches" result: seed -7, three runs, four uncertainties given out of the
/// parameters' order.
[[nodiscard]] MonteCarloResult branchesResult()
{
    const MonteCarloSettings settings = csvSettings(
        MonteCarloSettings::builder(-7)
            .runCount(3)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::LOG_NORMAL, 0.05)
            .uncertainty(MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
                         QtRocket::MathUtil::javaToRadians(5))
            .uncertainty(MonteCarloParameter::DEPLOYMENT_DELAY, MonteCarloDistribution::NORMAL,
                         0.25)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 1.0));
    return {settings, branchesNominal(), {branchesRun1(), branchesRun2(), branchesRun3()}, 1234};
}

/// The probe's "noBranches" result: seed 0, two runs, no uncertainty, no trajectory with a
/// branch result (the second run failed).
[[nodiscard]] MonteCarloResult noBranchesResult()
{
    const MonteCarloSettings  settings = csvSettings(MonteCarloSettings::builder(0).runCount(2));
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(0), {}, kNaN, kNaN, std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 42, {}), {}, 10.0, 1.0, std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, -42, {}), {}, kNaN, kNaN,
                                     "SimulationException");
    return {settings, nominal, {first, second}, 5};
}

/// What LandingDispersionCsvExport::write() writes of @p result to a string stream; a failure
/// is a failed test.
[[nodiscard]] std::string csvTextOf(const MonteCarloResult& result)
{
    std::ostringstream stream;
    const Result<void> written = LandingDispersionCsvExport::write(stream, result);
    if (!written.has_value())
    {
        ADD_FAILURE() << written.error().toString();
    }
    return stream.str();
}

// ======================================================================== the port's fixture

/// LandingDispersionCsvExporterTest's analysis: TestRockets' Estes Alpha III in a new simulation
/// of TEST_FCID_0 with a launch rod of 3 m (the options' defaults otherwise), 2 runs of the seed
/// 1234 with a uniform wind direction of 5 degrees, run on a runner of 2 threads; the refusal of
/// the analysis when it fails.
[[nodiscard]] Result<MonteCarloResult> alphaAnalysis()
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    QtRocket::Simulation                    simulation(*alpha.rocket);
    simulation.setFlightConfigurationId(QtRocket::Test::testFcid(0));
    simulation.getOptions().setLaunchRodLength(3.0);
    const MonteCarloSettings settings =
        csvSettings(MonteCarloSettings::builder(1234).runCount(2).uncertainty(
            MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
            QtRocket::MathUtil::javaToRadians(5)));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(simulation, settings);
    if (!analysis.has_value())
    {
        return std::unexpected(analysis.error());
    }
    QtRocket::SimulationRunner runner(2);
    return analysis->runOn(runner);
}

}  // namespace

// The probe's three-branch result, byte for byte: the nominal trajectory first, then the runs;
// a row per flight branch of the result in its order of first appearance (the third branch only
// run 3 has gives "missing_branch" rows elsewhere); a failed trajectory fails every row of it, an
// aborted branch its own; quotes doubled; the uncertainties in the parameters' order; ints and
// Java's Double.toString(), non-finite metrics empty.
TEST(LandingDispersionCsvExport, TheExportIsOpenRockets)
{
    EXPECT_EQ(csvTextOf(branchesResult()), kBranchesCsv);
}

// Without any flight branch, one row per trajectory with empty branch fields, whose status is
// "missing_branch" (the nominal one's too) or "failed"; the probe's "noBranches".
TEST(LandingDispersionCsvExport, AResultWithoutBranchesHasARowPerTrajectory)
{
    EXPECT_EQ(csvTextOf(noBranchesResult()), kNoBranchesCsv);
}

// A file is written in binary mode, every line ending with '\n' on every platform, and replaces
// what the file held; a file that cannot be opened is an I/O error, and nothing is created.
TEST(LandingDispersionCsvExport, WritesAFileWithNewlinesOnly)
{
    const TempDir               dir;
    const std::filesystem::path file    = dir.write("runs.csv", std::string(5000, 'x'));
    const Result<void>          written = LandingDispersionCsvExport::write(file, branchesResult());
    ASSERT_TRUE(written.has_value()) << written.error().toString();
    const Result<std::string> text = QtRocket::readTextFile(file);
    ASSERT_TRUE(text.has_value());
    EXPECT_EQ(*text, kBranchesCsv);

    const std::filesystem::path missing = dir.resolve("missing") / "runs.csv";
    const Result<void> failed = LandingDispersionCsvExport::write(missing, branchesResult());
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error().code, ErrorCode::IO);
    EXPECT_EQ(failed.error().message,
              std::format("cannot open '{}' for writing", QtRocket::pathToUtf8(missing)));
    EXPECT_FALSE(std::filesystem::exists(missing));
}

// A stream that fails is an I/O error: one failed from the start, one that fills up part of the
// way (it holds what was written), and one that throws on failure, whose exception does not
// leave the call.
TEST(LandingDispersionCsvExport, AStreamThatFailsIsAnIoError)
{
    std::ostringstream failedStream;
    failedStream.setstate(std::ios::badbit);
    const Result<void> failed = LandingDispersionCsvExport::write(failedStream, branchesResult());
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error().code, ErrorCode::IO);
    EXPECT_EQ(failed.error().message, "error while writing the CSV data");

    LimitedBuffer      partBuffer(kBranchesCsv.size() - 3);
    std::ostream       part(&partBuffer);
    const Result<void> partResult = LandingDispersionCsvExport::write(part, branchesResult());
    ASSERT_FALSE(partResult.has_value());
    EXPECT_EQ(partResult.error().code, ErrorCode::IO);
    EXPECT_EQ(partBuffer.text(), kBranchesCsv.substr(0, kBranchesCsv.size() - 3));

    LimitedBuffer throwingBuffer(10);
    std::ostream  throwing(&throwingBuffer);
    throwing.exceptions(std::ios::badbit | std::ios::failbit);
    Result<void> throwingResult;
    EXPECT_NO_THROW(throwingResult = LandingDispersionCsvExport::write(throwing, branchesResult()));
    ASSERT_FALSE(throwingResult.has_value());
    EXPECT_EQ(throwingResult.error().code, ErrorCode::IO);
}

// Every text is written as valid UTF-8 (Java's Strings hold no malformed UTF-8): a malformed
// sequence in a branch's id or name, or in a failure, becomes U+FFFD.
TEST(LandingDispersionCsvExport, WritesValidUtf8)
{
    const MonteCarloSettings  settings = csvSettings(MonteCarloSettings::builder(0).runCount(2));
    const MonteCarloRunResult nominal(
        MonteCarloSample::nominal(0), {}, {},
        {MonteCarloBranchResult("id\xFF", 0, "name\xC3", Metrics{}, std::nullopt)}, kNaN, kNaN,
        std::nullopt);
    const MonteCarloRunResult failedRun(MonteCarloSample(1, 1, {}), {}, kNaN, kNaN, "bad\xE2\x82");
    const MonteCarloRunResult plainRun(MonteCarloSample(2, 2, {}), {}, kNaN, kNaN, std::nullopt);
    const std::string         text =
        csvTextOf(MonteCarloResult(settings, nominal, {failedRun, plainRun}, 0));
    EXPECT_THAT(text, testing::HasSubstr("\"nominal\",\"\",\"id\xEF\xBF\xBD\",\"0\","
                                         "\"name\xEF\xBF\xBD\","));
    EXPECT_THAT(text,
                testing::HasSubstr("\"failed\",\"bad\xEF\xBF\xBD\",\"id\xEF\xBF\xBD\",\"\","));
    EXPECT_EQ(text.find('\xFF'), std::string::npos);
}

// Port of LandingDispersionCsvExporterTest.
// testExportIncludesConfigurationSamplesMetricsAndEveryRunBranchPair.
TEST(LandingDispersionCsvExportThreading,
     ExportIncludesConfigurationSamplesMetricsAndEveryRunBranchPair)
{
    const Result<MonteCarloResult> result = alphaAnalysis();
    ASSERT_TRUE(result.has_value()) << result.error().toString();

    const std::string csv = csvTextOf(*result);

    EXPECT_THAT(csv, testing::HasSubstr("\"analysis_seed\""));
    EXPECT_THAT(csv, testing::HasSubstr("\"wind_direction_delta_rad\""));
    EXPECT_THAT(csv, testing::HasSubstr("\"apogee_altitude_m\""));
    EXPECT_THAT(csv, testing::HasSubstr("\"landing_velocity_m_per_s\""));
    EXPECT_THAT(csv, testing::HasSubstr("WIND_DIRECTION:UNIFORM:"));
    EXPECT_THAT(csv, testing::HasSubstr("\"nominal\""));
    EXPECT_EQ(std::ranges::count(csv, '\n'),
              1 + (3 * static_cast<std::ptrdiff_t>(result->getFlightBranches().size())));
}
