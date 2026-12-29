// The table of the choice of the Monte Carlo report's simulations (dialogs/print/
// MonteCarloReportTableModel) against OpenRocket's (swing gui/dialogs/
// MonteCarloReportOptionsPanel.java, its SimulationTableModel): what a row keeps and what it reads,
// ticks with and without settings, a new configuration, and the simulations chosen.
// monte_carlo_report_options_golden_tests.cpp compares it with OpenRocket's own over an example.

#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModelTester>
#include <QList>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/print/MonteCarloReportOptionsPins.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::monteCarloReportChosenNames;
using Gui::Test::monteCarloReportResult;
using Gui::Test::monteCarloReportRowLines;
using Gui::Test::monteCarloReportSettings;
using Model = MonteCarloReportTableModel;
using Lines = std::vector<std::string>;

using MonteCarloReportTableModelTest = Gui::Test::GuiTest;

/// The name of the configuration without a motor every simulation of these designs flies.
constexpr const char* kConfiguration = "[No motors]";

/// The line of the simulation @p name without settings.
[[nodiscard]] std::string unconfiguredLine(const std::string& name)
{
    return "[ ] " + name + " | " + kConfiguration + " |  | Not configured";
}

/// The line of the simulation @p name with settings of @p runs runs, ticked.
[[nodiscard]] std::string configuredLine(const std::string& name, int runs,
                                         const std::string& status = "Must be run")
{
    return "[x] " + name + " | " + kConfiguration + " | " + std::to_string(runs) + " | " + status;
}

/// A design whose simulations "A", "B", ... have settings of the run counts given, or none.
struct TableCase
{
    explicit TableCase(const std::vector<std::optional<int>>& runs)
      : document(OpenRocketDocumentFactory::createNewRocket())
    {
        char name = 'A';
        for (const std::optional<int>& count : runs)
        {
            auto simulation = std::make_shared<Simulation>(document->getRocket(), preferences);
            simulation->setName(std::string(1, name++));
            if (count.has_value())
            {
                simulation->setLandingDispersionSettings(monteCarloReportSettings(*count));
            }
            document->addSimulation(std::move(simulation));
        }
    }

    [[nodiscard]] std::shared_ptr<Simulation> simulation(std::size_t index) const
    {
        return document->getSimulations().at(index);
    }

    InMemoryPreferences                 preferences;
    std::unique_ptr<OpenRocketDocument> document;
    LandingDispersionAnalysisCache      cache;
};

/// Sets the tick of the row @p row; what setData() answers.
bool setTick(Model& model, int row, bool ticked)
{
    return model.setData(model.index(row, Model::kIncludeColumn),
                         static_cast<int>(ticked ? Qt::Checked : Qt::Unchecked),
                         Qt::CheckStateRole);
}

/// The cells of the dataChanged() signals of @p spy, as "row,column to row,column" each; takes
/// them.
[[nodiscard]] Lines takeChanges(QSignalSpy& spy)
{
    Lines lines;
    while (!spy.isEmpty())
    {
        const QList<QVariant> arguments = spy.takeFirst();
        const auto            from      = arguments.at(0).toModelIndex();
        const auto            to        = arguments.at(1).toModelIndex();
        lines.push_back(
            std::format("{},{} to {},{}", from.row(), from.column(), to.row(), to.column()));
    }
    return lines;
}

/// What the cell @p index has: "checkable" and "editable" by its flags, "tick" and "text" by its
/// data.
[[nodiscard]] std::string cellFacts(const QModelIndex& index)
{
    std::string facts;
    for (const auto& [has, name] :
         {std::pair{index.flags().testFlag(Qt::ItemIsUserCheckable), "checkable"},
          std::pair{index.flags().testFlag(Qt::ItemIsEditable), "editable"},
          std::pair{index.data(Qt::CheckStateRole).isValid(), "tick"},
          std::pair{index.data(Qt::DisplayRole).isValid(), "text"}})
    {
        if (has)
        {
            facts += facts.empty() ? "" : " ";
            facts += name;
        }
    }
    return facts;
}

/// cellFacts() of every cell of the row @p row.
[[nodiscard]] Lines rowFacts(const Model& model, int row)
{
    Lines facts;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        facts.push_back(cellFacts(model.index(row, column)));
    }
    return facts;
}

TEST_F(MonteCarloReportTableModelTest, ARowStartsTickedWhenItsSimulationHasSettings)
{
    TableCase   three({40, std::nullopt, 1500});
    const Model model(three.document->getSimulations(), three.cache, three.preferences);
    // The run count without grouping.
    EXPECT_EQ(monteCarloReportRowLines(model),
              (Lines{configuredLine("A", 40), unconfiguredLine("B"), configuredLine("C", 1500)}));
    EXPECT_EQ(monteCarloReportChosenNames(model), (Lines{"A", "C"}));
    EXPECT_EQ(model.simulationAt(1), three.simulation(1));
    EXPECT_THROW(static_cast<void>(model.simulationAt(3)), BugError);
    EXPECT_THROW(static_cast<void>(model.simulationAt(-1)), BugError);
}

TEST_F(MonteCarloReportTableModelTest, IsAProperTable)
{
    TableCase two({40, std::nullopt});
    Model     model(two.document->getSimulations(), two.cache, two.preferences);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(model.rowCount(), 2);
    EXPECT_EQ(model.columnCount(), 5);
    EXPECT_EQ(model.rowCount(model.index(0, 0)), 0);
    EXPECT_EQ(model.columnCount(model.index(0, 0)), 0);
    EXPECT_EQ(rowFacts(model, 0), (Lines{"checkable tick", "text", "text", "text", "text"}));
    EXPECT_EQ(model.index(0, Model::kRunsColumn).data(Qt::TextAlignmentRole).value<Qt::Alignment>(),
              Qt::AlignRight | Qt::AlignVCenter);
    EXPECT_EQ(model.headerData(Model::kConfigurationColumn, Qt::Horizontal).toString(),
              QStringLiteral("Flight configuration"));
}

TEST_F(MonteCarloReportTableModelTest, HasNoRowsWithoutSimulations)
{
    TableCase        none({});
    Model            model({}, none.cache, none.preferences);
    const QSignalSpy changes(&model, &Model::dataChanged);
    model.refresh();
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_TRUE(model.selectedSimulations().empty());
    EXPECT_EQ(changes.size(), 0);
}

TEST_F(MonteCarloReportTableModelTest, RefusesANullSimulation)
{
    TableCase none({});
    EXPECT_THROW(Model({nullptr}, none.cache, none.preferences), BugError);
}

TEST_F(MonteCarloReportTableModelTest, ATickChangesTheRowAlone)
{
    TableCase        two({40, 50});
    Model            model(two.document->getSimulations(), two.cache, two.preferences);
    QSignalSpy       changes(&model, &Model::dataChanged);
    const QSignalSpy requests(&model, &Model::configurationRequested);
    EXPECT_TRUE(setTick(model, 0, false));
    EXPECT_EQ(monteCarloReportChosenNames(model), Lines{"B"});
    EXPECT_TRUE(setTick(model, 0, true));
    EXPECT_EQ(monteCarloReportChosenNames(model), (Lines{"A", "B"}));
    EXPECT_EQ(takeChanges(changes), (Lines{"0,0 to 0,0", "0,0 to 0,0"}));
    EXPECT_EQ(requests.size(), 0);
    // Only the tick of the first column can be set.
    EXPECT_FALSE(model.setData(model.index(0, Model::kIncludeColumn), 0, Qt::EditRole));
    EXPECT_FALSE(model.setData(model.index(0, Model::kSimulationColumn), 0, Qt::CheckStateRole));
    EXPECT_FALSE(model.setData({}, 0, Qt::CheckStateRole));
    EXPECT_EQ(changes.size(), 0);
}

TEST_F(MonteCarloReportTableModelTest, ATickWithoutSettingsAsksForThem)
{
    TableCase        two({40, std::nullopt});
    Model            model(two.document->getSimulations(), two.cache, two.preferences);
    const QSignalSpy changes(&model, &Model::dataChanged);
    const QSignalSpy requests(&model, &Model::configurationRequested);
    EXPECT_FALSE(setTick(model, 1, true));
    ASSERT_EQ(requests.size(), 1);
    EXPECT_EQ(requests.at(0).at(0).toInt(), 1);
    EXPECT_EQ(changes.size(), 0);
    EXPECT_EQ(monteCarloReportRowLines(model),
              (Lines{configuredLine("A", 40), unconfiguredLine("B")}));
    // Nothing to ask for to untick it.
    EXPECT_TRUE(setTick(model, 1, false));
    EXPECT_EQ(requests.size(), 1);
}

TEST_F(MonteCarloReportTableModelTest, FirstSettingsTickTheRow)
{
    TableCase  two({std::nullopt, std::nullopt});
    Model      model(two.document->getSimulations(), two.cache, two.preferences);
    QSignalSpy changes(&model, &Model::dataChanged);
    // The setup dialog was closed without a change.
    model.configurationChanged(*two.simulation(1));
    EXPECT_EQ(monteCarloReportRowLines(model),
              (Lines{unconfiguredLine("A"), unconfiguredLine("B")}));
    EXPECT_EQ(takeChanges(changes), Lines{"1,0 to 1,4"});

    two.simulation(1)->setLandingDispersionSettings(monteCarloReportSettings(60));
    // The row reads the settings at once; its tick waits for configurationChanged().
    EXPECT_TRUE(model.selectedSimulations().empty());
    model.configurationChanged(*two.simulation(1));
    EXPECT_EQ(monteCarloReportRowLines(model),
              (Lines{unconfiguredLine("A"), configuredLine("B", 60)}));
    EXPECT_EQ(monteCarloReportChosenNames(model), Lines{"B"});
    EXPECT_EQ(takeChanges(changes), Lines{"1,0 to 1,4"});
}

TEST_F(MonteCarloReportTableModelTest, ARowTheUserUntickedStaysUntickedWithNewSettings)
{
    TableCase one({40});
    Model     model(one.document->getSimulations(), one.cache, one.preferences);
    EXPECT_TRUE(setTick(model, 0, false));
    one.simulation(0)->setLandingDispersionSettings(monteCarloReportSettings(90));
    model.configurationChanged(*one.simulation(0));
    EXPECT_EQ(monteCarloReportRowLines(model),
              Lines{"[ ] A | " + std::string(kConfiguration) + " | 90 | Must be run"});
    EXPECT_TRUE(model.selectedSimulations().empty());
}

TEST_F(MonteCarloReportTableModelTest, ATickWhoseSettingsWentStaysButDoesNotCount)
{
    TableCase one({40});
    Model     model(one.document->getSimulations(), one.cache, one.preferences);
    one.simulation(0)->setLandingDispersionSettings(std::nullopt);
    model.configurationChanged(*one.simulation(0));
    EXPECT_EQ(monteCarloReportRowLines(model),
              Lines{"[x] A | " + std::string(kConfiguration) + " |  | Not configured"});
    EXPECT_TRUE(model.selectedSimulations().empty());
    // Settings again are first settings: the row, unticked meanwhile, is ticked.
    EXPECT_TRUE(setTick(model, 0, false));
    one.simulation(0)->setLandingDispersionSettings(monteCarloReportSettings(20));
    model.configurationChanged(*one.simulation(0));
    EXPECT_EQ(monteCarloReportChosenNames(model), Lines{"A"});
}

TEST_F(MonteCarloReportTableModelTest, ASimulationWithoutARowChangesNothing)
{
    TableCase        two({40, std::nullopt});
    const TableCase  other({50});
    Model            model(two.document->getSimulations(), two.cache, two.preferences);
    const QSignalSpy changes(&model, &Model::dataChanged);
    model.configurationChanged(*other.simulation(0));
    EXPECT_EQ(changes.size(), 0);
}

TEST_F(MonteCarloReportTableModelTest, RefreshTellsOfEveryCell)
{
    TableCase  two({40, std::nullopt});
    Model      model(two.document->getSimulations(), two.cache, two.preferences);
    QSignalSpy changes(&model, &Model::dataChanged);
    model.refresh();
    EXPECT_EQ(takeChanges(changes), Lines{"0,0 to 1,4"});
}

TEST_F(MonteCarloReportTableModelTest, TheStatusIsTheCachesOfNow)
{
    TableCase   one({40});
    const Model model(one.document->getSimulations(), one.cache, one.preferences);
    EXPECT_EQ(monteCarloReportRowLines(model), Lines{configuredLine("A", 40)});
    one.cache.put(one.simulation(0), monteCarloReportResult(40));
    EXPECT_EQ(monteCarloReportRowLines(model), Lines{configuredLine("A", 40, "Cached")});
    // Other settings hide the result, and the same ones find it again.
    one.simulation(0)->setLandingDispersionSettings(monteCarloReportSettings(41));
    EXPECT_EQ(monteCarloReportRowLines(model), Lines{configuredLine("A", 41)});
    one.simulation(0)->setLandingDispersionSettings(monteCarloReportSettings(40));
    EXPECT_EQ(monteCarloReportRowLines(model), Lines{configuredLine("A", 40, "Cached")});
    // Any change of the rocket ends it.
    one.document->getRocket().setName("Another rocket");
    EXPECT_EQ(monteCarloReportRowLines(model), Lines{configuredLine("A", 40)});
}

TEST_F(MonteCarloReportTableModelTest, TheNamesAreThoseOfNow)
{
    TableCase   one({40});
    const Model model(one.document->getSimulations(), one.cache, one.preferences);
    one.simulation(0)->setName("Launch & landing");
    one.simulation(0)->getActiveConfiguration().setName("Sunday");
    EXPECT_EQ(monteCarloReportRowLines(model),
              Lines{"[x] Launch & landing | Sunday | 40 | Must be run"});
}

}  // namespace

}  // namespace QtRocket::Gui
