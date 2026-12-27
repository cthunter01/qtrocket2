#include "QtRocket/print/MonteCarloReportData.h"

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "rocket/TestRockets.h"

// MonteCarloReportData, what the Monte Carlo report is made from (OpenRocket's swing
// gui/print/MonteCarloReportData.java). Java's Entry holds the simulation; QtRocket's holds the
// two names the report reads of it, which entryOf() takes.

namespace
{

using QtRocket::InMemoryPreferences;
using QtRocket::MonteCarloReportData;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::Simulation;
using QtRocket::Test::TestEstesAlphaIII;
using QtRocket::Test::testFcid;

/// A result of two runs in which nothing was observed.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> emptyResult()
{
    const MonteCarloSettings  settings = MonteCarloSettings::builder(7).runCount(2).build().value();
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(7), {}, 0.0, 0.0, {});
    const MonteCarloRunResult first(MonteCarloSample(1, 8, {}), {}, 0.0, 0.0, {});
    const MonteCarloRunResult second(MonteCarloSample(2, 9, {}), {}, 0.0, 0.0, {});
    return std::make_shared<const MonteCarloResult>(
        settings, nominal, std::vector<MonteCarloRunResult>{first, second}, 12);
}

}  // namespace

// MonteCarloReportData.EMPTY: no entry and no omitted simulation.
TEST(MonteCarloReportData, IsEmptyByDefault)
{
    const MonteCarloReportData data;
    EXPECT_TRUE(data.entries.empty());
    EXPECT_TRUE(data.omittedSimulations.empty());
}

// What MonteCarloReport reads of an entry's simulation: getName() and
// getActiveConfiguration().getName().
TEST(MonteCarloReportData, AnEntryTakesTheSimulationsAndItsConfigurationsNames)
{
    const TestEstesAlphaIII alpha;
    Simulation              simulation(*alpha.rocket);
    simulation.setName("Report simulation");
    simulation.setFlightConfigurationId(testFcid(0));
    const InMemoryPreferences                     preferences;
    const std::shared_ptr<const MonteCarloResult> result = emptyResult();

    const MonteCarloReportData::Entry entry =
        MonteCarloReportData::entryOf(simulation, preferences, result);
    EXPECT_EQ(entry.simulationName, "Report simulation");
    // The configuration's name is the default one, of its motor: OpenRocket prints the same
    // (the golden family monte-carlo-report's case junit-a4).
    EXPECT_EQ(entry.configurationName, "[A8-0]");
    EXPECT_EQ(entry.configurationName, simulation.getActiveConfiguration().getName(preferences));
    EXPECT_EQ(entry.result, result);
}

// The configuration is the simulation's own, not the rocket's selected one.
TEST(MonteCarloReportData, AnEntrysConfigurationIsTheSimulationsNotTheSelectedOne)
{
    const TestEstesAlphaIII alpha;
    Simulation              first(*alpha.rocket);
    first.setFlightConfigurationId(testFcid(0));
    Simulation second(*alpha.rocket);
    second.setFlightConfigurationId(testFcid(1));
    const InMemoryPreferences preferences;

    const std::string firstName =
        MonteCarloReportData::entryOf(first, preferences, emptyResult()).configurationName;
    const std::string secondName =
        MonteCarloReportData::entryOf(second, preferences, emptyResult()).configurationName;
    EXPECT_NE(firstName, secondName);
    EXPECT_EQ(secondName, second.getActiveConfiguration().getName(preferences));
}

// A user's name of the configuration is taken as it is.
TEST(MonteCarloReportData, AnEntryTakesAConfigurationsOwnName)
{
    const TestEstesAlphaIII alpha;
    Simulation              simulation(*alpha.rocket);
    simulation.setFlightConfigurationId(testFcid(0));
    simulation.getActiveConfiguration().setName("Club field, calm");
    const InMemoryPreferences preferences;

    EXPECT_EQ(
        MonteCarloReportData::entryOf(simulation, preferences, emptyResult()).configurationName,
        "Club field, calm");
}

// An entry shares its result: nothing of it is copied.
TEST(MonteCarloReportData, AnEntrySharesItsResult)
{
    const TestEstesAlphaIII                       alpha;
    const Simulation                              simulation(*alpha.rocket);
    const InMemoryPreferences                     preferences;
    const std::shared_ptr<const MonteCarloResult> result = emptyResult();

    MonteCarloReportData data;
    data.entries.push_back(MonteCarloReportData::entryOf(simulation, preferences, result));
    data.entries.push_back(MonteCarloReportData::entryOf(simulation, preferences, result));
    data.omittedSimulations = {"Simulation 3"};
    EXPECT_EQ(data.entries.front().result.get(), result.get());
    EXPECT_EQ(result.use_count(), 3);
    EXPECT_EQ(data.entries.back().result->getElapsedMillis(), 12);
}
