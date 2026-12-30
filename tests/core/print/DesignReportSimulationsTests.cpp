#include "QtRocket/print/DesignReportSimulations.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReport.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "print/DesignReportTestSupport.h"
#include "print/PrintedDesignState.h"
#include "print/ReportLayoutProbeTranscript.h"

// DesignReportSimulations: what OpenRocket's DesignReport.getSimulations() does with a simulation
// of each status, and which flight data the report prints for a configuration.
//
// The design is the golden family's report-no-data: three configurations, A8-3, B6-4 and C6-5.
// The first has the simulation "With data" (LOADED, apogee 60.5 m); the second "Never run"
// (NOT_SIMULATED, no data) and after it "Run" (OUTDATED, apogee 121 m); the third has no
// simulation.

namespace
{

using QtRocket::DesignReport;
using QtRocket::DesignReportSimulations;
using QtRocket::FlightConfigurationId;
using QtRocket::FlightData;
using QtRocket::InMemoryPreferences;
using QtRocket::LoadedDocument;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::designReportLetter;
using QtRocket::Test::designReportTextAfter;
using QtRocket::Test::designReportTextsOf;
using QtRocket::Test::loadDesignReportDesign;
using QtRocket::Test::removeMotorsOf;

using UpdateAction = DesignReportSimulations::UpdateAction;

/// The apogee of the data the report prints for the configuration @p index of @p document, its
/// simulations updated for it or not; -1 when it prints none.
[[nodiscard]] double printedApogeeOf(const OpenRocketDocument& document, std::size_t index,
                                     bool simulationsUpdated = false)
{
    const std::vector<FlightConfigurationId> ids = document.getRocket().getIds();
    if (index >= ids.size())
    {
        ADD_FAILURE() << "no configuration " << index;
        return -1.0;
    }
    const std::shared_ptr<const FlightData> data =
        DesignReportSimulations::flightDataOf(document, ids[index], simulationsUpdated);
    return data == nullptr ? -1.0 : data->getMaxAltitude();
}

/// The names of the simulations of @p document that have data, in its order.
[[nodiscard]] std::vector<std::string> simulationsWithData(const OpenRocketDocument& document)
{
    std::vector<std::string> names;
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        if (simulation->getSimulatedData() != nullptr)
        {
            names.push_back(simulation->getName());
        }
    }
    return names;
}

}  // namespace

// DesignReport.java:642-667: the switch over the status, and its default branch.
TEST(DesignReportSimulations, EveryStatusHasItsAction)
{
    constexpr std::array<std::pair<Simulation::Status, UpdateAction>, 7> kActions{{
        {Simulation::Status::CANT_RUN, UpdateAction::SKIP},
        {Simulation::Status::LOADED, UpdateAction::USE},
        {Simulation::Status::UPTODATE, UpdateAction::USE},
        {Simulation::Status::EXTERNAL, UpdateAction::USE},
        {Simulation::Status::NOT_SIMULATED, UpdateAction::RUN},
        {Simulation::Status::OUTDATED, UpdateAction::RUN},
        {Simulation::Status::ABORTED, UpdateAction::RUN_COPY},
    }};
    for (const auto& [status, action] : kActions)
    {
        EXPECT_EQ(DesignReportSimulations::updateActionOf(status), action)
            << static_cast<int>(status);
    }
}

TEST(DesignReportSimulations, ASimulationsActionIsItsStoredStatuss)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const OpenRocketDocument& document = *loaded->document;

    std::vector<UpdateAction> actions;
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        const Simulation& asked = *simulation;
        EXPECT_EQ(DesignReportSimulations::updateActionOf(asked),
                  DesignReportSimulations::updateActionOf(asked.getStoredStatus()))
            << asked.getName();
        actions.push_back(DesignReportSimulations::updateActionOf(asked));
    }
    // "With data" is LOADED, "Never run" NOT_SIMULATED and "Run" OUTDATED.
    EXPECT_EQ(actions,
              (std::vector<UpdateAction>{UpdateAction::USE, UpdateAction::RUN, UpdateAction::RUN}));
}

TEST(DesignReportSimulations, PrintsTheDataOfAConfigurationsSimulation)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();

    EXPECT_EQ(printedApogeeOf(*loaded->document, 0), 60.5);
}

// OpenRocket bug 237, "The first simulation of a configuration is taken even when it has no data"
// (DesignReportSimulations.h): the configuration's first simulation, "Never run", has no data, and
// OpenRocket prints none for the configuration.
TEST(DesignReportSimulations, PassesASimulationWithoutDataForALaterOneWithData)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const OpenRocketDocument& document = *loaded->document;

    ASSERT_EQ(simulationsWithData(document), (std::vector<std::string>{"With data", "Run"}));
    ASSERT_EQ(document.getSimulationCount(), 3U);
    const std::vector<FlightConfigurationId> ids = document.getRocket().getIds();
    ASSERT_EQ(ids.size(), 3U);
    // "Never run" comes first and is the same configuration's.
    EXPECT_EQ(document.getSimulation(1)->getName(), "Never run");
    EXPECT_EQ(document.getSimulation(1)->getId(), ids[1]);
    EXPECT_EQ(document.getSimulation(2)->getId(), ids[1]);

    EXPECT_EQ(printedApogeeOf(document, 1), 121.0);
}

// The rule of a report that ran the simulations that were out of date: one that is used wins over
// one that was run, whichever comes first (getSimulations(), updateActionOf()). The report of the
// document alone, OpenRocket's runOutOfDateSimulations off, has no such order: the first of the
// configuration in the document that has data, whatever its status.
TEST(DesignReportSimulations, TheFirstSimulationInTheDocumentWinsWhateverItsStatus)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    OpenRocketDocument&                      document = *loaded->document;
    const std::vector<FlightConfigurationId> ids      = document.getRocket().getIds();
    ASSERT_EQ(ids.size(), 3U);
    // "Run" (OUTDATED, 121 m) goes before "With data" (LOADED, 60.5 m), both of the first
    // configuration.
    const std::shared_ptr<Simulation> run = document.removeSimulation(2);
    ASSERT_NE(run, nullptr);
    run->setFlightConfigurationId(ids[0]);
    document.addSimulation(run, 0);
    ASSERT_EQ(simulationsWithData(document), (std::vector<std::string>{"Run", "With data"}));
    ASSERT_EQ(DesignReportSimulations::updateActionOf(*run), UpdateAction::RUN);
    ASSERT_EQ(DesignReportSimulations::updateActionOf(*document.getSimulation(1)),
              UpdateAction::USE);

    EXPECT_EQ(printedApogeeOf(document, 0), 121.0);
}

// ... and so the data of a simulation that cannot run is printed: its configuration has lost its
// motors since it flew. (A report that runs the simulations leaves it out, UpdateAction::SKIP.)
TEST(DesignReportSimulations, PrintsTheDataOfASimulationThatCannotRun)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    OpenRocketDocument&         document = *loaded->document;
    const FlightConfigurationId id       = document.getRocket().getIds().front();
    removeMotorsOf(document.getRocket(), id);
    Simulation& withData = *document.getSimulation(0);
    ASSERT_EQ(withData.getId(), id);
    ASSERT_EQ(withData.getStatus(), Simulation::Status::CANT_RUN);
    ASSERT_EQ(DesignReportSimulations::updateActionOf(withData), UpdateAction::SKIP);

    EXPECT_EQ(printedApogeeOf(document, 0), 60.5);
    // The design report: the configuration's heading and its flight data, without a motor.
    const InMemoryPreferences  preferences;
    const Result<DesignReport> report = DesignReport::create(document, designReportLetter(), 0.0,
                                                             preferences, bundledReportMeasurer());
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    EXPECT_EQ(designReportTextAfter(report->pages().front(), "Altitude"), "60.5 m");
}

// ... which is what "Update simulation data" does (DesignReport.java:640-643, CANT_RUN: the
// simulation is in no list that findSimulation() looks through): the same design's report has the
// configuration's heading and no flight data for it.
TEST(DesignReportSimulations, AnUpdatedReportLeavesOutTheDataOfASimulationThatCannotRun)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    OpenRocketDocument&         document = *loaded->document;
    const FlightConfigurationId id       = document.getRocket().getIds().front();
    removeMotorsOf(document.getRocket(), id);
    ASSERT_EQ(document.getSimulation(0)->getStatus(), Simulation::Status::CANT_RUN);

    EXPECT_EQ(printedApogeeOf(document, 0, true), -1.0);
    // The later configuration's data is printed as without the update.
    EXPECT_EQ(printedApogeeOf(document, 1, true), 121.0);

    const InMemoryPreferences  preferences;
    const Result<DesignReport> report = DesignReport::create(
        document, designReportLetter(), 0.0, preferences, bundledReportMeasurer(), {}, true);
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->configurations().size(), 3U);
    EXPECT_EQ(report->configurations().front().heading, "No motors");
    EXPECT_FALSE(report->configurations().front().flight.has_value());
    const std::vector<std::string> texts = designReportTextsOf(report->pages());
    EXPECT_EQ(std::ranges::count(texts, "No motors"), 1);
    EXPECT_EQ(std::ranges::count(texts, "60.5 m"), 0);
    // "Altitude" stands once, the second configuration's.
    EXPECT_EQ(std::ranges::count(texts, "Altitude"), 1);
    EXPECT_EQ(std::ranges::count(texts, "121 m"), 1);
}

// A simulation that can run has its data in an updated report, whatever its action: OpenRocket has
// the ones it used and the ones it ran in the list it prints from (:669-680).
TEST(DesignReportSimulations, AnUpdatedReportHasTheDataOfTheSimulationsThatCanRun)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const OpenRocketDocument& document = *loaded->document;
    ASSERT_EQ(document.getSimulation(0)->getStatus(), Simulation::Status::LOADED);
    ASSERT_EQ(document.getSimulation(2)->getStatus(), Simulation::Status::OUTDATED);

    EXPECT_EQ(printedApogeeOf(document, 0, true), 60.5);
    EXPECT_EQ(printedApogeeOf(document, 1, true), 121.0);
    EXPECT_EQ(printedApogeeOf(document, 2, true), -1.0);
}

// The status that counts is the stored one: flightDataOf() works none out, so that printing changes
// no simulation. Whoever updates the simulations has asked each for its status.
TEST(DesignReportSimulations, AnUpdatedReportGoesByTheStoredStatuses)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    OpenRocketDocument&         document = *loaded->document;
    const FlightConfigurationId id       = document.getRocket().getIds().front();
    removeMotorsOf(document.getRocket(), id);
    Simulation& withData = *document.getSimulation(0);

    EXPECT_EQ(printedApogeeOf(document, 0, true), 60.5);
    EXPECT_EQ(withData.getStoredStatus(), Simulation::Status::LOADED);
    ASSERT_EQ(withData.getStatus(), Simulation::Status::CANT_RUN);
    EXPECT_EQ(printedApogeeOf(document, 0, true), -1.0);
}

TEST(DesignReportSimulations, AConfigurationWithoutASimulationHasNoData)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const OpenRocketDocument& document = *loaded->document;

    EXPECT_EQ(printedApogeeOf(document, 2), -1.0);
    // Nor has an id that is no configuration's.
    EXPECT_EQ(DesignReportSimulations::flightDataOf(document, FlightConfigurationId{}), nullptr);
    EXPECT_EQ(DesignReportSimulations::flightDataOf(document, FlightConfigurationId::errorId()),
              nullptr);
}

TEST(DesignReportSimulations, ADesignWithoutSimulationsHasNoData)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-empty");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const OpenRocketDocument& document = *loaded->document;

    ASSERT_EQ(document.getSimulationCount(), 0U);
    EXPECT_EQ(DesignReportSimulations::flightDataOf(
                  document, document.getRocket().getSelectedConfiguration().getId()),
              nullptr);
}
