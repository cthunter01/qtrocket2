// The exit suite of the Monte Carlo landing-dispersion analysis (Milestone 7, run 4, part N5; plan
// 14.6 "GUI exits"): OpenRocket's Monte Carlo GUI in QtRocket's windows, as a user reaches it.
//
// Every design is opened through File > Open of a New design's window (OpenDesignWindows) over the
// services of the suite (MonteCarloServices): the example designs' environment, scripted
// questions, the tests' executor in its STEPPED mode (a job runs when the test says), the design
// view's estimate off, and the application's Monte Carlo setup dialog behind the Simulations tab's
// button (MonteCarloSimulationDialogs, as app/ApplicationContext's ApplicationSimulationDialogs).
//
// - MonteCarloExitGoldenExamples, per example design: the tab's Monte Carlo button and popup item
//   enabled as the simulation-table pins have OpenRocket's action for no row, the first row and
//   the first two; the setup dialog of the first simulation against the landing-dispersion pins
//   (goldens/LandingDispersionPins.h through dialogs/simulation/LandingDispersionPinChecks.h); its
//   settings changed, Close (which saves them into the simulation), File > Save as and the save
//   opened again through File > Open: the setup dialog shows the changed settings (the design's
//   <landingdispersion> through the GUI).
// - MonteCarloExitGoldenResults, per case of the Monte Carlo goldens: OpenRocket's own result of
//   the case (GoldenMonteCarloCase::result(); QtRocket's analyses draw their own samples, decision
//   U-M7-2) put into the window's cache for the case's simulation, the setup dialog's "Plot cached
//   analysis", and the results dialog it opens against the pins, text for text.
// - MonteCarloExitGolden: a 5-run analysis of "A simple model rocket" #1 (the only design a GUI
//   test flies Monte Carlo trajectories of, at its stored options: its structure only, the
//   chaotic-flight rule), run on the window's executor: the results dialog's bodies, ellipses,
//   histograms and boxes against the core's own statistics of the result, and its CSV export
//   (one header and one row per run and branch); the refusal of the RollControl simulations of
//   "Simulation extensions" (#2 and #3).

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QModelIndex>
#include <QObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LandingDispersionCsvExport.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricsPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/plot/LandingDispersionPlot.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/SimulationPlotConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/simulation/LandingDispersionPinChecks.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenMonteCarlo.h"
#include "goldens/LandingDispersionPins.h"
#include "motor/TestMotorDatabase.h"
#include "simulation/SimulationTablePins.h"

namespace
{

using QtRocket::LandingBody;
using QtRocket::LandingDispersionPlotModel;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloMetricPlotModel;
using QtRocket::MonteCarloResult;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::Gui::GuiServices;
using QtRocket::Gui::LandingDispersionDialog;
using QtRocket::Gui::LandingDispersionParameterModel;
using QtRocket::Gui::LandingDispersionResultsDialog;
using QtRocket::Gui::MainWindow;
using QtRocket::Gui::MonteCarloMetricsPanel;
using QtRocket::Gui::SimulationDialogs;
using QtRocket::Gui::SimulationPanel;
using QtRocket::Gui::UserPrompts;
using QtRocket::Gui::Test::ManualSimulationExecutor;
using QtRocket::Gui::Test::ScriptedUserPrompts;
using QtRocket::Gui::Test::ScenarioInput::click;
using QtRocket::Gui::Test::ScenarioInput::settleAndDelete;
using QtRocket::Gui::Test::ScenarioInput::showTab;
using QtRocket::Gui::Test::ScenarioInput::triggerAction;
using QtRocket::Gui::Test::ScenarioInput::typeText;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::GoldenMonteCarloCase;
using QtRocket::Test::LandingDispersionPins;

/// The simulation dialogs of the windows: the application's Monte Carlo setup dialog
/// (LandingDispersionDialog::showDialog() over the windows' services: a child of the window, shown,
/// the call returning at once, as app/ApplicationContext's ApplicationSimulationDialogs opens it);
/// no test of the suite edits or plots a simulation (a test failure).
class MonteCarloSimulationDialogs final : public SimulationDialogs
{
public:
    /// The dialogs over @p services, which outlive them.
    explicit MonteCarloSimulationDialogs(const GuiServices& services) : m_services(&services) { }

    void editSimulations(QWidget* /*parent*/, OpenRocketDocument& /*document*/,
                         const EditRequest& /*request*/) override
    {
        ADD_FAILURE() << "no test of the suite edits a simulation";
    }

    void plotSimulation(QWidget* /*parent*/, std::shared_ptr<Simulation> /*simulation*/,
                        const QtRocket::SimulationPlotConfiguration& /*configuration*/) override
    {
        ADD_FAILURE() << "no test of the suite plots a simulation";
    }

    void showLandingDispersion(QWidget* parent, const LandingDispersionRequest& request) override
    {
        if (parent == nullptr || request.cache == nullptr)
        {
            QtRocket::bug("MonteCarloSimulationDialogs: no window or no cache");
        }
        static_cast<void>(
            LandingDispersionDialog::showDialog(*m_services, request.simulation, *request.cache,
                                                request.pauseBackgroundRuns, *parent->window()));
    }

private:
    const GuiServices* m_services;
};

/// The services of the windows (see the top of the file): a DesignFileEnvironment with the six
/// component presets of the example designs over the bundled motors, OpenRocket's built-in
/// materials, the scripted questions, the tests' executor in its STEPPED mode and the design
/// view's estimate off (no window runs a flight of its own), and MonteCarloSimulationDialogs.
class MonteCarloServices
{
public:
    MonteCarloServices()
      : m_environment(QtRocket::Test::DesignFileEnvironment::Presets::EXAMPLES,
                      QtRocket::Test::bundledMotorDatabase()),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_prompts)
    {
        QtRocket::addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(QtRocket::Gui::GuiPreferenceKeys::kBackgroundFlight,
                                               false);
        m_services.setSimulationExecutor(&m_executor);
        m_services.setSimulationDialogs(&m_simulationDialogs);
    }

    [[nodiscard]] const GuiServices&           services() const noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts&         prompts() noexcept { return m_prompts; }
    [[nodiscard]] ManualSimulationExecutor&    executor() noexcept { return m_executor; }
    [[nodiscard]] const QtRocket::Preferences& preferences() const noexcept
    {
        return m_environment.preferences();
    }

private:
    QtRocket::Test::DesignFileEnvironment m_environment;
    QtRocket::MaterialStorage             m_materials;
    ScriptedUserPrompts                   m_prompts;
    ManualSimulationExecutor              m_executor{ManualSimulationExecutor::Mode::STEPPED};
    GuiServices                           m_services;
    MonteCarloSimulationDialogs           m_simulationDialogs{m_services};
};

/// The landing-dispersion pins, or null with a test failure.
[[nodiscard]] const LandingDispersionPins* monteCarloPins()
{
    const Result<LandingDispersionPins>& pins = QtRocket::Test::landingDispersionPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The Simulations tab of @p window.
[[nodiscard]] SimulationPanel& simulationPanelOf(const MainWindow& window)
{
    auto* const panel = qobject_cast<SimulationPanel*>(window.simulationPanel());
    if (panel == nullptr)
    {
        QtRocket::bug("a design window without its Simulations tab");
    }
    return *panel;
}

/// The simulations @p indices of @p window's document, selected in its Simulations tab.
void selectSimulations(const MainWindow& window, const std::vector<std::size_t>& indices)
{
    std::vector<std::shared_ptr<Simulation>> simulations;
    simulations.reserve(indices.size());
    for (const std::size_t index : indices)
    {
        simulations.push_back(window.document().getSimulation(index));
    }
    simulationPanelOf(window).table().selectSimulations(simulations);
    QCoreApplication::processEvents();
}

/// The dialog of @p T that is a child of @p window after the events are delivered, or null.
template <class T>
[[nodiscard]] T* dialogOf(const MainWindow& window)
{
    settleAndDelete();
    return window.findChild<T*>(QString(), Qt::FindDirectChildrenOnly);
}

/// The setup dialog of the simulation @p index of @p window's design, opened as a user opens
/// it: the simulation selected alone, the tab's Monte Carlo button clicked; null, with a test
/// failure, when none opens.
LandingDispersionDialog* openSetupDialog(const MainWindow& window, std::size_t index)
{
    if (const std::string problem = showTab(*window.tabs(), MainWindow::kSimulationTab);
        !problem.empty())
    {
        ADD_FAILURE() << problem;
        return nullptr;
    }
    selectSimulations(window, {index});
    if (const std::string problem =
            click(*simulationPanelOf(window).landingDispersionButton(), "Monte Carlo");
        !problem.empty())
    {
        ADD_FAILURE() << problem;
        return nullptr;
    }
    auto* const dialog = dialogOf<LandingDispersionDialog>(window);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "the Monte Carlo button opened no setup dialog";
    }
    return dialog;
}

/// The fixture: the windows over MonteCarloServices, a design opened in them through File > Open.
class MonteCarloExitGolden : public QtRocket::Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The windows (with their documents and dialogs) go before the services.
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens @p file through File > Open in new windows (over the services, made at the first
    /// open) and returns its window; null, with a test failure, when it does not open.
    MainWindow* open(const std::filesystem::path& file)
    {
        m_windows = nullptr;
        if (m_services == nullptr)
        {
            m_services = std::make_unique<MonteCarloServices>();
        }
        m_windows =
            std::make_unique<QtRocket::Gui::Test::OpenDesignWindows>(m_services->services());
        return m_windows->openThroughFileOpen(file, prompts());
    }

    /// Opens the example @p file of data/examples (open()).
    MainWindow* openExample(std::string_view file)
    {
        const GoldenExample* const example = QtRocket::Test::findGoldenExample(file);
        if (example == nullptr)
        {
            ADD_FAILURE() << file << ": no such example";
            return nullptr;
        }
        return open(example->original);
    }

    /// File > Save as of @p window into @p file; what went wrong, or "".
    [[nodiscard]] std::string saveAs(const MainWindow& window, const std::filesystem::path& file)
    {
        if (m_services->preferences().isShowSaveRocketInfo())
        {
            prompts().answerDesignInformation();
        }
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = file.parent_path(), .saveSimulationData = std::nullopt});
        if (const std::string problem =
                triggerAction(window.menus().saveAsAction(), "File > Save as");
            !problem.empty())
        {
            return problem;
        }
        settleAndDelete();
        return {};
    }

    /// Whether the setup dialog of @p window's simulation @p index, set to 2 runs, refuses to
    /// run with the message "Monte Carlo analysis failed" holding @p line (an ERROR), stays open at
    /// its setup card and runs nothing; the dialog is closed afterwards.
    [[nodiscard]] testing::AssertionResult refusesToRun(const MainWindow& window, std::size_t index,
                                                        std::string_view line)
    {
        const LandingDispersionDialog* const dialog = openSetupDialog(window, index);
        if (dialog == nullptr)
        {
            return testing::AssertionFailure() << "no setup dialog of simulation " << index;
        }
        dialog->runCountSpinner().setValue(2);
        const std::size_t asked = prompts().prompts().size();
        if (const std::string problem = click(dialog->runButton(), "Run analysis");
            !problem.empty())
        {
            return testing::AssertionFailure() << problem;
        }
        settleAndDelete();
        const std::vector<ScriptedUserPrompts::Prompt>& shown = prompts().prompts();
        const bool                                      refused =
            shown.size() == asked + 1 && shown.back().kind == ScriptedUserPrompts::Kind::MESSAGE &&
            shown.back().title == QStringLiteral("Monte Carlo analysis failed") &&
            shown.back().texts ==
                QStringList{QStringLiteral("ERROR"), QtRocket::Gui::QtStrings::fromUtf8(line)} &&
            !dialog->isRunning() &&
            dialog->cards().currentIndex() == LandingDispersionDialog::kSetupCard;
        if (const std::string problem = click(dialog->closeButton(), "Close"); !problem.empty())
        {
            return testing::AssertionFailure() << problem;
        }
        settleAndDelete();
        return refused ? testing::AssertionSuccess()
                       : testing::AssertionFailure() << "simulation " << index
                                                     << " was not refused as OpenRocket refuses it";
    }

    [[nodiscard]] ScriptedUserPrompts&      prompts() const { return m_services->prompts(); }
    [[nodiscard]] ManualSimulationExecutor& executor() const { return m_services->executor(); }

private:
    std::unique_ptr<MonteCarloServices>                     m_services;
    std::unique_ptr<QtRocket::Gui::Test::OpenDesignWindows> m_windows;
};

// ==================================================================== the examples

/// The examples, for the suite of each.
class MonteCarloExitGoldenExamples : public MonteCarloExitGolden,
                                     public ::testing::WithParamInterface<GoldenExample>
{ };

/// The simulation-table pins' design of @p example: its golden input's name with '_' for '-'
/// ("example_a_simple_model_rocket"); null with a test failure when they have none.
[[nodiscard]] const QtRocket::Gui::Test::SimulationTablePinDesign* tablePinsOf(
    const GoldenExample& example)
{
    const QtRocket::Gui::Test::SimulationTablePins* const pins =
        QtRocket::Gui::Test::simulationTablePinsOrFail();
    if (pins == nullptr)
    {
        return nullptr;
    }
    std::string name = example.name;
    std::ranges::replace(name, '-', '_');
    const QtRocket::Gui::Test::SimulationTablePinDesign* const design = pins->findDesign(name);
    if (design == nullptr)
    {
        ADD_FAILURE() << "the simulation-table pins have no " << name;
    }
    return design;
}

/// The simulations of OpenRocket's selection @p selection of the pins ("none", "row0", "rows01").
[[nodiscard]] std::vector<std::size_t> simulationsOfSelection(std::string_view selection)
{
    if (selection == "row0")
    {
        return {0};
    }
    if (selection == "rows01")
    {
        return {0, 1};
    }
    return {};
}

/// Whether the Monte Carlo action, button and popup item of @p window's Simulations tab are
/// enabled for each selection of @p pins as OpenRocket's action ("landingDispersion"), the popup
/// item right after Run.
[[nodiscard]] testing::AssertionResult monteCarloEntriesFollowThePins(
    const MainWindow& window, const QtRocket::Gui::Test::SimulationTablePinDesign& pins)
{
    const SimulationPanel& panel  = simulationPanelOf(window);
    const QAction* const   action = panel.landingDispersionAction();
    const QList<QAction*>  popup  = panel.popupMenu().actions();
    const qsizetype        run    = popup.indexOf(panel.runSimulationAction());
    if (action == nullptr || run < 0 || popup.indexOf(action) != run + 1)
    {
        return testing::AssertionFailure() << "the popup's Monte Carlo item is not after Run";
    }
    testing::AssertionResult result = testing::AssertionSuccess();
    for (const auto& [selection, states] : pins.actions)
    {
        selectSimulations(window, simulationsOfSelection(selection));
        const auto pinned = states.find("landingDispersion");
        if (pinned == states.end() || action->isEnabled() != pinned->second ||
            panel.landingDispersionButton()->isEnabled() != pinned->second)
        {
            result = testing::AssertionFailure()
                     << result.message() << " " << selection << ": enabled " << action->isEnabled();
        }
    }
    return result;
}

/// The settings the round trip sets: the run count and the seed, and the parameter rows changed
/// (Uniform wind speed, 3 degrees of wind direction, a log-normal air density of 4 %, a fixed
/// deployment timing).
constexpr int              kChangedRunCount       = 50;
constexpr std::string_view kChangedSeed           = "12345";
constexpr int              kWindSpeedRow          = 0;
constexpr int              kWindDirectionRow      = 1;
constexpr int              kAirDensityRow         = 2;
constexpr int              kDeploymentTimingRow   = 12;
constexpr std::string_view kChangedWindDirection  = "3";
constexpr std::string_view kChangedAirDensity     = "4";
constexpr std::string_view kFixedDeploymentTiming = "0";

/// Changes @p dialog's settings to the round trip's, as its widgets and the table's editors commit
/// them; what went wrong, or "".
[[nodiscard]] std::string changeSettings(const LandingDispersionDialog& dialog)
{
    dialog.runCountSpinner().setValue(kChangedRunCount);
    if (const std::string problem =
            typeText(dialog.seedField(), "Master seed", std::string(kChangedSeed));
        !problem.empty())
    {
        return problem;
    }
    LandingDispersionParameterModel& model = dialog.parameterModel();
    using Model                            = LandingDispersionParameterModel;
    const bool changed =
        model.setData(model.index(kWindSpeedRow, Model::kDistributionColumn),
                      static_cast<int>(MonteCarloDistribution::UNIFORM), Qt::EditRole) &&
        model.setData(model.index(kWindDirectionRow, Model::kSpreadColumn),
                      QtRocket::Gui::QtStrings::fromUtf8(kChangedWindDirection), Qt::EditRole) &&
        model.setData(model.index(kAirDensityRow, Model::kDistributionColumn),
                      static_cast<int>(MonteCarloDistribution::LOG_NORMAL), Qt::EditRole) &&
        model.setData(model.index(kAirDensityRow, Model::kSpreadColumn),
                      QtRocket::Gui::QtStrings::fromUtf8(kChangedAirDensity), Qt::EditRole) &&
        model.setData(model.index(kDeploymentTimingRow, Model::kSpreadColumn),
                      QtRocket::Gui::QtStrings::fromUtf8(kFixedDeploymentTiming), Qt::EditRole);
    return changed ? std::string() : std::string("a table edit was refused");
}

/// The table's rows the round trip's settings show: the pins' defaults with its changes (the
/// distributions' texts are those the pins' editors offer).
[[nodiscard]] std::vector<std::vector<std::string>> changedRows(
    const QtRocket::Test::LandingDispersionSetupPin& setup)
{
    std::vector<std::vector<std::string>> rows;
    rows.reserve(setup.rows.size());
    for (const QtRocket::Test::LandingDispersionParameterRowPin& row : setup.rows)
    {
        rows.push_back(row.cells);
    }
    const auto distribution = [&setup](int row, MonteCarloDistribution chosen) {
        return setup.rows.at(static_cast<std::size_t>(row))
            .distributions.at(static_cast<std::size_t>(chosen))
            .text;
    };
    using Model = LandingDispersionParameterModel;
    rows.at(kWindSpeedRow).at(Model::kDistributionColumn) =
        distribution(kWindSpeedRow, MonteCarloDistribution::UNIFORM);
    rows.at(kWindDirectionRow).at(Model::kSpreadColumn) = std::string(kChangedWindDirection);
    rows.at(kAirDensityRow).at(Model::kDistributionColumn) =
        distribution(kAirDensityRow, MonteCarloDistribution::LOG_NORMAL);
    rows.at(kAirDensityRow).at(Model::kSpreadColumn)       = std::string(kChangedAirDensity);
    rows.at(kDeploymentTimingRow).at(Model::kSpreadColumn) = std::string(kFixedDeploymentTiming);
    return rows;
}

/// Whether @p dialog shows the round trip's settings.
[[nodiscard]] testing::AssertionResult showsTheChangedSettings(
    const LandingDispersionDialog& dialog, const QtRocket::Test::LandingDispersionSetupPin& setup)
{
    std::vector<std::vector<std::string>>  rows;
    const LandingDispersionParameterModel& model = dialog.parameterModel();
    for (int row = 0; row < model.rowCount(); ++row)
    {
        std::vector<std::string> cells;
        for (int column = 0; column < model.columnCount(); ++column)
        {
            cells.push_back(QtRocket::Gui::QtStrings::toUtf8(
                model.index(row, column).data(Qt::DisplayRole).toString()));
        }
        rows.push_back(std::move(cells));
    }
    if (dialog.runCountSpinner().value() != kChangedRunCount ||
        dialog.seedField().text() != QtRocket::Gui::QtStrings::fromUtf8(kChangedSeed) ||
        rows != changedRows(setup))
    {
        return testing::AssertionFailure()
               << "the dialog shows " << dialog.runCountSpinner().value() << " runs, the seed "
               << dialog.seedField().text().toStdString() << " and other rows";
    }
    return testing::AssertionSuccess();
}

// Each example's Simulations tab offers OpenRocket's Monte Carlo button and popup item, enabled as
// OpenRocket's action for each of the pins' selections; its first simulation's setup dialog shows
// what OpenRocket's shows (landingDispersionSetupMatchesPins()); and the settings changed in it,
// closed (Close saves them into the simulation), saved and opened again through File > Open are
// the settings its setup dialog shows then (the design's <landingdispersion> through the GUI).
TEST_P(MonteCarloExitGoldenExamples, ShowsOpenRocketsSetupAndKeepsItsSettingsThroughASave)
{
    const LandingDispersionPins* const pins = monteCarloPins();
    ASSERT_NE(pins, nullptr);
    const QtRocket::Test::LandingDispersionDesignPin* const design = pins->design(GetParam().file);
    ASSERT_NE(design, nullptr) << GetParam().file;
    const QtRocket::Gui::Test::SimulationTablePinDesign* const tablePins = tablePinsOf(GetParam());
    ASSERT_NE(tablePins, nullptr);
    const QtRocket::Test::TempDir directory;

    const MainWindow* const window = openExample(GetParam().file);
    ASSERT_NE(window, nullptr);
    EXPECT_TRUE(monteCarloEntriesFollowThePins(*window, *tablePins));
    const LandingDispersionDialog* const dialog = openSetupDialog(*window, 0);
    ASSERT_NE(dialog, nullptr);
    EXPECT_TRUE(
        QtRocket::Gui::Test::landingDispersionSetupMatchesPins(*dialog, pins->setup, *design));
    EXPECT_FALSE(dialog->plotCachedButton().isVisibleTo(dialog));

    ASSERT_EQ(changeSettings(*dialog), "");
    ASSERT_EQ(click(dialog->closeButton(), "Close"), "");
    settleAndDelete();
    EXPECT_EQ(dialogOf<LandingDispersionDialog>(*window), nullptr);
    EXPECT_FALSE(window->document().isSaved());
    const std::filesystem::path saved = directory.resolve("monte-carlo.ork");
    ASSERT_EQ(saveAs(*window, saved), "");
    EXPECT_TRUE(window->document().isSaved());

    const MainWindow* const reopened = open(saved);
    ASSERT_NE(reopened, nullptr);
    const LandingDispersionDialog* const again = openSetupDialog(*reopened, 0);
    ASSERT_NE(again, nullptr);
    EXPECT_TRUE(showsTheChangedSettings(*again, pins->setup));
    ASSERT_EQ(click(again->closeButton(), "Close"), "");
    settleAndDelete();
    // Nothing changed: Close saved nothing.
    EXPECT_TRUE(reopened->document().isSaved());
}

INSTANTIATE_TEST_SUITE_P(Examples, MonteCarloExitGoldenExamples,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

// The suite's examples are the pins' sixteen, which the instantiation reads from the goldens'
// manifest.
TEST(MonteCarloExitGoldenDesigns, AreThePinsSixteenExamples)
{
    const LandingDispersionPins* const pins = monteCarloPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(QtRocket::Test::goldenExamples().size(), pins->designs.size());
}

// ==================================================================== OpenRocket's results

/// The cases of the Monte Carlo goldens, in the manifest's order (MonteCarloExitGoldenDesigns.
/// AreTheGoldensCases checks it).
constexpr std::array<std::string_view, 4> kGoldenCases{
    "simple-default-spreads", "simple-mixed-distributions", "two-stage-high-power",
    "dual-parachute-deployment"};

/// The name of a test of a golden case: the case's with '_' for '-'.
[[nodiscard]] std::string goldenCaseTestName(
    const ::testing::TestParamInfo<std::string_view>& param)
{
    std::string name(param.param);
    std::ranges::replace(name, '-', '_');
    return name;
}

/// The cases, for the suite of each.
class MonteCarloExitGoldenResults : public MonteCarloExitGolden,
                                    public ::testing::WithParamInterface<std::string_view>
{ };

TEST(MonteCarloExitGoldenDesigns, AreTheGoldensCases)
{
    const auto& manifest = QtRocket::Test::goldenMonteCarloManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().message;
    std::vector<std::string> cases;
    for (const QtRocket::Test::GoldenMonteCarloCaseEntry& entry : manifest->cases)
    {
        cases.push_back(entry.name);
    }
    EXPECT_EQ(cases, std::vector<std::string>(kGoldenCases.begin(), kGoldenCases.end()));
}

// OpenRocket's own result of each Monte Carlo golden case, put into the window's cache for the
// case's simulation, is offered by the setup dialog ("Plot cached analysis", with the result's
// settings shown, as the design has none of its own); the results dialog it opens shows that very
// result as OpenRocket's results dialog shows it, text for text, its charts as OpenRocket draws
// them (landingDispersionResultsMatchPins()).
TEST_P(MonteCarloExitGoldenResults, ShowOpenRocketsResultsThroughTheCache)
{
    const LandingDispersionPins* const pins = monteCarloPins();
    ASSERT_NE(pins, nullptr);
    const QtRocket::Test::LandingDispersionResultsPin* const pin = pins->resultsOf(GetParam());
    ASSERT_NE(pin, nullptr) << GetParam();
    const Result<GoldenMonteCarloCase> golden =
        QtRocket::Test::loadGoldenMonteCarloCase(GetParam());
    ASSERT_TRUE(golden.has_value()) << golden.error().message;

    MainWindow* const window = openExample(golden->example);
    ASSERT_NE(window, nullptr);
    const std::shared_ptr<Simulation> simulation =
        window->document().getSimulation(golden->simulationIndex);
    ASSERT_EQ(simulation->getName(), golden->simulationName);
    const auto result = std::make_shared<const MonteCarloResult>(golden->result());
    window->landingDispersionCache().put(simulation, result);

    const LandingDispersionDialog* const setup = openSetupDialog(*window, golden->simulationIndex);
    ASSERT_NE(setup, nullptr);
    EXPECT_EQ(setup->runCountSpinner().value(), pin->runCount);
    EXPECT_EQ(setup->seedField().text(), QString::number(pin->seed));
    ASSERT_EQ(click(setup->plotCachedButton(), "Plot cached analysis"), "");
    const LandingDispersionResultsDialog* const dialog =
        dialogOf<LandingDispersionResultsDialog>(*window);
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(&dialog->monteCarloResult(), result.get());
    EXPECT_TRUE(QtRocket::Gui::Test::landingDispersionResultsMatchPins(*dialog, *pin));
    ASSERT_EQ(click(dialog->closeButton(), "Close"), "");
    settleAndDelete();
    EXPECT_EQ(dialogOf<LandingDispersionResultsDialog>(*window), nullptr);
}

INSTANTIATE_TEST_SUITE_P(Cases, MonteCarloExitGoldenResults, ::testing::ValuesIn(kGoldenCases),
                         goldenCaseTestName);

// ==================================================================== an analysis of QtRocket's

/// The values of @p metric of @p branch in @p result in its default unit (the metrics panel's).
[[nodiscard]] std::vector<double> displayedValues(const MonteCarloResult&       result,
                                                  const MonteCarloFlightBranch& branch,
                                                  MonteCarloMetric              metric)
{
    const QtRocket::Unit& unit =
        QtRocket::unitGroup(QtRocket::monteCarloMetricUnitGroup(metric)).getDefaultUnit();
    std::vector<double> values;
    for (const double value : result.getMetricValues(branch.branchId(), metric))
    {
        values.push_back(unit.toUnit(value));
    }
    return values;
}

/// What differs between the charts @p dialog shows of its every landing body and what the core
/// makes of the result's own landing points (DispersionStatistics: the 97 points of each
/// covariance ellipse).
void addLandingDifferences(const LandingDispersionResultsDialog& dialog,
                           std::vector<std::string>&             differences)
{
    const MonteCarloResult&        result = dialog.monteCarloResult();
    const std::vector<LandingBody> bodies = result.getLandingBodies();
    const QtRocket::Unit&          unit =
        QtRocket::unitGroup(QtRocket::UnitGroupId::DISTANCE).getDefaultUnit();
    for (std::size_t i = 0; i < bodies.size(); ++i)
    {
        dialog.bodyCombo().setCurrentIndex(static_cast<int>(i));
        const auto&                       points = result.getLandingPoints(bodies[i].bodyId());
        const LandingDispersionPlotModel& model  = dialog.plot().model();
        using Kind                               = LandingDispersionPlotModel::SeriesKind;
        if (model.series(Kind::LANDINGS).points.size() != points.size() ||
            model.series(Kind::LAUNCH_PAD).points.size() != 1U || points.empty())
        {
            differences.push_back(std::format("body {}: other landings", i));
            continue;
        }
        const auto statistics = QtRocket::DispersionStatistics::from(points);
        for (const auto& [kind, sigma] :
             {std::pair{Kind::ONE_SIGMA, 1.0}, std::pair{Kind::TWO_SIGMA, 2.0},
              std::pair{Kind::THREE_SIGMA, 3.0}})
        {
            if (model.series(kind).points !=
                    LandingDispersionPlotModel::ellipsePolyline(statistics, sigma, unit) ||
                model.series(kind).points.size() != LandingDispersionPlotModel::kEllipsePoints)
            {
                differences.push_back(std::format("body {}: the {}-sigma ellipse", i, sigma));
            }
        }
    }
    dialog.bodyCombo().setCurrentIndex(0);
}

/// What differs between the histogram and box of the metrics panel's every row of @p dialog and
/// the core's own of the result's values (HistogramBins::forMetric(), BoxAndWhiskerStatistics).
void addMetricDifferences(const LandingDispersionResultsDialog& dialog,
                          std::vector<std::string>&             differences)
{
    const MonteCarloResult&                   result   = dialog.monteCarloResult();
    const MonteCarloMetricsPanel&             panel    = dialog.metricsPanel();
    const std::vector<MonteCarloFlightBranch> branches = result.getFlightBranches();
    for (std::size_t b = 0; b < branches.size(); ++b)
    {
        panel.branchCombo().setCurrentIndex(static_cast<int>(b));
        const std::vector<MonteCarloMetric> metrics =
            MonteCarloMetricPlotModel::tableMetrics(result, branches[b].branchId());
        for (std::size_t row = 0; row < metrics.size(); ++row)
        {
            panel.metricTable().selectRow(static_cast<int>(row));
            const std::vector<double> values = displayedValues(result, branches[b], metrics[row]);
            const std::optional<MonteCarloMetricPlotModel>& model = panel.plot().model();
            if (values.empty())
            {
                continue;
            }
            const QtRocket::BoxAndWhiskerStatistics box(values);
            if (!model.has_value() || !model->histogram().has_value() ||
                !model->box().has_value() ||
                model->histogram()->bins() != QtRocket::HistogramBins::forMetric(values).bins() ||
                model->box()->getMean() != box.getMean() ||
                model->box()->getMedian() != box.getMedian() ||
                model->box()->getQ1() != box.getQ1() || model->box()->getQ3() != box.getQ3() ||
                model->box()->getMinRegularValue() != box.getMinRegularValue() ||
                model->box()->getMaxRegularValue() != box.getMaxRegularValue())
            {
                differences.push_back(std::format("branch {}, row {}: another chart", b, row));
            }
        }
    }
    panel.branchCombo().setCurrentIndex(0);
}

/// Whether @p dialog shows the structure of its result: a run table of the nominal run and
/// @p runs runs, the charts of the core's own statistics.
[[nodiscard]] testing::AssertionResult showsTheResultsStructure(
    const LandingDispersionResultsDialog& dialog, int runs)
{
    std::vector<std::string> differences;
    const MonteCarloResult&  result = dialog.monteCarloResult();
    if (std::cmp_not_equal(result.getRunResults().size(), runs) ||
        result.getSettings().getRunCount() != runs || dialog.runModel().rowCount() != runs + 1 ||
        std::cmp_not_equal(dialog.bodyCombo().count(), result.getLandingBodies().size()) ||
        result.getLandingBodies().empty())
    {
        differences.emplace_back("another result");
    }
    addLandingDifferences(dialog, differences);
    addMetricDifferences(dialog, differences);
    if (differences.empty())
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    for (const std::string& difference : differences)
    {
        failure << "\n  " << difference;
    }
    return failure;
}

/// The number of rows the CSV export of @p result has: one per run (the nominal one and the
/// dispersed ones) and branch, one for a run without a branch.
[[nodiscard]] std::size_t csvRowCount(const MonteCarloResult& result)
{
    std::size_t rows = std::max<std::size_t>(1U, result.getNominalResult().branchResults().size());
    for (const QtRocket::MonteCarloRunResult& run : result.getRunResults())
    {
        rows += std::max<std::size_t>(1U, run.branchResults().size());
    }
    return rows;
}

/// The lines of @p text ('\n' line ends; the last ends one).
[[nodiscard]] std::vector<std::string> linesOf(std::string_view text)
{
    std::vector<std::string> lines;
    std::size_t              start = 0;
    while (start < text.size())
    {
        const std::size_t end = text.find('\n', start);
        lines.emplace_back(text.substr(
            start, end == std::string_view::npos ? std::string_view::npos : end - start));
        start = end == std::string_view::npos ? text.size() : end + 1;
    }
    return lines;
}

/// The CSV export of @p result as LandingDispersionCsvExport writes it, or "" with a failure.
[[nodiscard]] std::string csvOf(const MonteCarloResult& result)
{
    std::ostringstream stream;
    const Result<void> written = QtRocket::LandingDispersionCsvExport::write(stream, result);
    if (!written.has_value())
    {
        ADD_FAILURE() << written.error().message;
        return {};
    }
    return stream.str();
}

// A 5-run analysis of "A simple model rocket" #1 at its stored options, run through the setup
// dialog on the window's executor, opens the results dialog of its result, which the window's
// cache holds: its structure (the run table, the bodies, each body's 97-point ellipses as the core
// computes them of its landing points, each metric's histogram bins and box as the core computes
// them of its values) and its CSV export (OpenRocket's header and one row per run and branch, as
// the core writes the result). The flights are fresh at the design's 0.05 s and with its
// turbulence: nothing of them is pinned (the chaotic-flight rule).
TEST_F(MonteCarloExitGolden, AFiveRunAnalysisShowsItsResultsAndExportsThem)
{
    const QtRocket::Test::TempDir directory;
    MainWindow* const             window = openExample("A simple model rocket.ork");
    ASSERT_NE(window, nullptr);
    const LandingDispersionDialog* const setup = openSetupDialog(*window, 0);
    ASSERT_NE(setup, nullptr);
    constexpr int kRuns = 5;
    setup->runCountSpinner().setValue(kRuns);
    ASSERT_EQ(typeText(setup->seedField(), "Master seed", "13579"), "");
    ASSERT_EQ(click(setup->runButton(), "Run analysis"), "");
    EXPECT_TRUE(setup->isRunning());
    EXPECT_EQ(executor().runAll(), static_cast<std::size_t>(kRuns + 1));
    const LandingDispersionResultsDialog* const dialog =
        dialogOf<LandingDispersionResultsDialog>(*window);
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialogOf<LandingDispersionDialog>(*window), nullptr);
    const std::shared_ptr<Simulation> simulation = window->document().getSimulation(0);
    EXPECT_EQ(window->landingDispersionCache().get(*simulation).get(), &dialog->monteCarloResult());
    EXPECT_TRUE(showsTheResultsStructure(*dialog, kRuns));

    const std::filesystem::path file = directory.resolve("runs.csv");
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = file, .directory = directory.path(), .saveSimulationData = std::nullopt});
    ASSERT_EQ(click(dialog->exportRunsButton(), "Export all runs as CSV"), "");
    const Result<std::string> written = QtRocket::readTextFile(file);
    ASSERT_TRUE(written.has_value()) << written.error().message;
    const std::vector<std::string> lines = linesOf(*written);
    EXPECT_EQ(lines.size(), 1U + csvRowCount(dialog->monteCarloResult()));
    EXPECT_EQ(*written, csvOf(dialog->monteCarloResult()));
    const Result<GoldenMonteCarloCase> golden =
        QtRocket::Test::loadGoldenMonteCarloCase("simple-default-spreads");
    ASSERT_TRUE(golden.has_value()) << golden.error().message;
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines.front(), linesOf(golden->csv).front());

    ASSERT_EQ(click(dialog->closeButton(), "Close"), "");
    settleAndDelete();
}

/// OpenRocket's refusal of the RollControl extension, the "Monte Carlo analysis failed" message's
/// line (MonteCarloAnalysis::create()'s unsafe extension, Java's
/// UnsafeSimulationExtensionException).
constexpr std::string_view kRollControlRefusal =
    "Landing-dispersion analysis cannot run extensions with possible external side effects: Roll "
    "Control. Disable them before starting the analysis.";

// "Simulation extensions" #2 and #3 fly OpenRocket's RollControl extension, which may have side
// effects outside the flight: the setup dialog refuses to run their analysis at Run, with
// OpenRocket's message, submits nothing and stays at its setup card.
TEST_F(MonteCarloExitGolden, RefusesTheRollControlSimulationsOfSimulationExtensions)
{
    const MainWindow* const window = openExample("Simulation extensions.ork");
    ASSERT_NE(window, nullptr);
    EXPECT_TRUE(refusesToRun(*window, 1, kRollControlRefusal));
    EXPECT_TRUE(refusesToRun(*window, 2, kRollControlRefusal));
    EXPECT_TRUE(executor().submittedJobs().empty());
}

}  // namespace
