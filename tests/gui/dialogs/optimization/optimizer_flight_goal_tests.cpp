// The rocket optimizer's flight goals through its dialog (Milestone 7, plan section 14.6
// "Optimizer" and "GUI exits", 14.2 "Threads"; run 4's part Q2): "A simple model rocket" opened
// through File > Open of a New design's window (exit/OpenDesignWindows.h) as a user opens it, and
// the Rocket optimization dialog (GeneralOptimizationDialog) opened over it through the window's
// Tools > Rocket optimization, which main/OptimizationRequests answers (made over the windows here,
// as app/ApplicationSession makes it). OpenRocket's dialog flies its evaluations one after the
// other on one thread (OptimizationWorker.java's ParallelExecutorCache(1)); QtRocket's flies them
// as SimulationRuns of its worker, jobs of the design window on the services' SimulationExecutor,
// a batch at once, never adopted (dialogs/optimization/OptimizationWorker.h):
// - OptimizerFlightGoalGolden: the golden case maximize-apogee-nose-tube of the optimizer goldens
//   (GoldenOptimizer.h: "Apogee altitude" maximized over the nose cone's and the body tube's
//   lengths, at least 1 caliber stable, flown at 0.01 s without wind and with the fixed random seed
//   0, its first 10 steps), the design's simulation given the case's flight options in the
//   simulation settings dialog (Flight simulations > Edit simulation, the application's dialog; its
//   OK's run cancelled: the optimization copies the options, not the results), the case set up in
//   the dialog as a user sets it up (OptimizationDialogInput.h), Start, and every flight batch run
//   on the window's executor (the tests' ManualSimulationExecutor) when the test says. The golden
//   is a run that OpenRocket's controller ends after 10 steps; the dialog has no step limit, so the
//   test clicks Stop from the 10th step it hears (the dialog's hand-over of the step, before the
//   next batch is evaluated: a later click would let step 11's evaluations in), and the run
//   stopped there is OpenRocket's run of 10 steps: the steps, the lazy evaluations and what the
//   function's listener heard (goldenOptimizerDifferences(), the flights within the golden's flight
//   tolerance); the flights flown are the evaluations inside the stability domain, each a job of
//   the window with listeners of its own (the tests' executor refuses a listener of a live job)
//   that was never adopted (the design's and the working copy's simulations keep their data);
//   then Plot path (the path and the evaluations of the run), Apply optimization (the
//   design's lengths those of the optimum, one undo step, the window's Edit > Undo) and Reset (a
//   new working copy of the design as it is, the chosen modifiers mapped, the history cleared,
//   OpenRocket bug 165's figure of the new copy) after the run;
// - OptimizerFlightGoalThreadsTest (QTROCKET_GUI_THREADED_SUITES; run under tsan): the same case on
//   the application's executor (PollingSimulationExecutor, its flights on threads of their own),
//   stopped the same way, OpenRocket's first 10 steps; meanwhile the window's design view estimate
//   flies beside the modeless dialog, as in OpenRocket (the dialog pauses no estimate; a choice of
//   the design view's flight configuration during the run makes it fly the design's outdated
//   simulation), and its run is adopted by the design while the dialog is open;
// - OptimizerFlightGoalTest, the dialog's paths with flights (the worker's are run 3's
//   OptimizationWorkerTests): a Stop before the initial point's flight has given its value
//   (OpenRocket bug 161: OpenRocket's search then reads that value and shows its bug report dialog)
//   and one in a later batch (the flights still waiting abandoned, the dialog keeping what it
//   heard); Close and the design window's File > Close during a batch (OpenRocket bug 160: the run
//   stopped, its flights abandoned, nothing of it heard after the dialog has gone); a flight that
//   fails (the dialog's message "The optimization failed to run:") and one whose run throws (the
//   run ends, and Guard reports the exception after it), both from the fourth flight on, through
//   an executor of the tests that gives those flights a failing listener.
// The edge paths fly the design's simulation as it opens (OpenRocket's 0.05 s step and its wind):
// nothing of their flights is compared (the chaotic-flight rule), only how the dialog follows its
// run. Every run hands over at every turn of the event loop and the toggle's lock lasts no time
// (GeneralOptimizationDialog::setPurgeInterval() and setStartLockInterval(), 0 as in run 3's tests:
// the path and the values are the same, only sooner). The windows' environment is the optimizer
// exit's (DesignFileEnvironment: the six component presets of the examples over the bundled
// motors, OpenRocket's test preferences, whose Mach number 0.3 is the goldens'; OpenRocket's
// built-in materials; the scripted questions), the design view's estimate off but in the threaded
// test.
//
// Cost: the golden case flies 19 times at 0.01 s (in a debug build about 0.2 s a flight); each
// edge path a few flights at 0.05 s.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationPlotDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/simulation/RandomSeedControls.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConditionsPanel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/figure/BackgroundSimulation.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/plot/OptimizationPlot.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/simulation/SimulationColumns.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableModel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/plot/OptimizationPlotModel.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/listeners/RunSampleListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Strings.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "dialogs/optimization/OptimizationDialogInput.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "dialogs/plot/PlotDialogTestSupport.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenOptimizer.h"

namespace QtRocket::Gui
{

namespace
{

namespace ScenarioInput = Gui::Test::ScenarioInput;
using Gui::Test::ManualSimulationExecutor;
using Gui::Test::OptimizationRunRecord;
using Gui::Test::RunFailure;
using Gui::Test::ScriptedUserPrompts;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::GoldenOptimizerEvaluation;
using QtRocket::Test::GoldenOptimizerFlightOptions;
using Status = FunctionOptimizer::Status;

/// The golden case of the flight goal (the optimizer goldens' only case with flights).
constexpr std::string_view kFlightCase = "maximize-apogee-nose-tube";

/// The example of the tests.
constexpr std::string_view kSimpleModelRocket = "A simple model rocket.ork";

/// The most turns of the event loop a test waits for something (a failure, never a hang).
constexpr int kMaxTurns = 100000;

/// The safety net of the waits for real threads (ctest's TIMEOUT of the threaded suites is 600 s;
/// the golden case takes seconds, about a minute under the sanitizers).
constexpr int kThreadsSafetyNetMilliseconds = 300000;

/// The threads of the application's executor in the threaded test (the dialog keeps
/// OptimizationWorker::kFlightsPerThread times as many flights submitted).
constexpr std::size_t kApplicationsThreads = 3;

/// The first flight that fails in the tests of a failure (the first batch, the initial simplex of
/// the multidirectional search, flies three: the run fails in a later one).
constexpr std::size_t kFirstFailingFlight = 4;

/// The turns of the event loop a test gives a batch to be prepared (one point a turn).
constexpr int kPreparationTurns = 10;

// ======================================================================== the windows' services

/// The simulation dialogs of the windows: the application's settings dialog
/// (SimulationConfigDialog::edit() over the windows' services, as app/ApplicationContext's); no
/// test of the file plots a simulation or opens a Monte Carlo analysis (either fails it).
class SettingsDialogs final : public SimulationDialogs
{
public:
    /// The dialogs asking their questions through @p services, which outlive them.
    explicit SettingsDialogs(const GuiServices& services) : m_services(&services) { }

    void editSimulations(QWidget* parent, OpenRocketDocument& document,
                         const EditRequest& request) override
    {
        SimulationConfigDialog::edit(parent, *m_services, document, request);
    }

    void plotSimulation(QWidget* /*parent*/, std::shared_ptr<Simulation> /*simulation*/,
                        const SimulationPlotConfiguration& /*configuration*/) override
    {
        ADD_FAILURE() << "no test of the file plots a simulation";
    }

    void showLandingDispersion(QWidget* /*parent*/,
                               const LandingDispersionRequest& /*request*/) override
    {
        ADD_FAILURE() << "no test of the file opens a Monte Carlo analysis";
    }

private:
    const GuiServices* m_services;
};

/// An executor of the tests (ManualSimulationExecutor, STEPPED: a job runs when the test says)
/// whose jobs from the @p firstFailing-th submitted on get a listener that fails their run at its
/// first step as @p failure says (failingRunListener(), fresh for each job): an optimization's
/// flight that fails, or whose run throws.
class FailingFlightsExecutor final : public SimulationExecutor
{
public:
    FailingFlightsExecutor(RunFailure failure, std::size_t firstFailing)
      : m_failure(failure), m_firstFailing(firstFailing)
    {
    }

    [[nodiscard]] JobId submit(const QObject* window, std::shared_ptr<SimulationRun> run,
                               std::shared_ptr<RunSampleListener>               sampler,
                               std::vector<std::shared_ptr<SimulationListener>> extraListeners,
                               std::stop_source stopSource, Callbacks callbacks) override
    {
        ++m_submitted;
        if (m_submitted >= m_firstFailing)
        {
            extraListeners.push_back(Gui::Test::failingRunListener(m_failure));
        }
        return m_inner.submit(window, std::move(run), std::move(sampler), std::move(extraListeners),
                              std::move(stopSource), std::move(callbacks));
    }
    void               cancel(JobId job) override { m_inner.cancel(job); }
    void               cancelAll(const QObject* window) override { m_inner.cancelAll(window); }
    void               abandon(JobId job) override { m_inner.abandon(job); }
    void               abandonAll(const QObject* window) override { m_inner.abandonAll(window); }
    [[nodiscard]] bool isPending(JobId job) const override { return m_inner.isPending(job); }
    [[nodiscard]] bool isHandingOver() const override { return m_inner.isHandingOver(); }
    [[nodiscard]] std::size_t threadCount() const noexcept override
    {
        return m_inner.threadCount();
    }

    /// The executor that runs the jobs.
    [[nodiscard]] ManualSimulationExecutor& inner() noexcept { return m_inner; }

private:
    ManualSimulationExecutor m_inner{ManualSimulationExecutor::Mode::STEPPED};
    RunFailure               m_failure;
    std::size_t              m_firstFailing;
    std::size_t              m_submitted{0};
};

/// The services of the windows (see the top of the file), the simulations run on @p executor, the
/// design view's estimate on when @p estimate says so.
class FlightGoalServices
{
public:
    FlightGoalServices(const ThrustCurveMotorSetDatabase&  motors,
                       std::unique_ptr<SimulationExecutor> executor, bool estimate)
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES, motors),
        m_executor(std::move(executor)),
        m_services(m_environment.preferences(), m_materials, motors, m_environment.presets(),
                   m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, estimate);
        m_services.setSimulationExecutor(m_executor.get());
        m_services.setSimulationDialogs(&m_dialogs);
    }

    [[nodiscard]] const GuiServices&   services() const noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] SimulationExecutor&  executor() const noexcept { return *m_executor; }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    ScriptedUserPrompts                 m_prompts;
    std::unique_ptr<SimulationExecutor> m_executor;
    GuiServices                         m_services;
    SettingsDialogs                     m_dialogs{m_services};
};

// ======================================================================== the case's settings

/// The flight golden of the optimizer goldens (a test failure and an empty case when it cannot be
/// read or does not fly).
[[nodiscard]] GoldenOptimizerCase flightCaseGolden()
{
    std::optional<GoldenOptimizerCase> golden = Gui::Test::goldenOptimizerCaseNamed(kFlightCase);
    if (!golden.has_value() || !golden->flies() || !golden->flightOptions.has_value() ||
        !golden->maxSteps.has_value())
    {
        ADD_FAILURE() << kFlightCase << " is no flight case of a number of steps";
        return {};
    }
    return std::move(*golden);
}

/// @p value (SI) typed into the number field @p widgets named @p name, in the unit its selector
/// shows, as a user types it, when it does not show the value already; what went wrong (also a
/// value that the text does not give exactly), or "".
[[nodiscard]] std::string typeExactly(const ConfigFields::NumberWidgets& widgets, double value,
                                      std::string_view name)
{
    if (widgets.spinBox == nullptr || widgets.unitSelector == nullptr)
    {
        return std::format("{} has no field with a unit", name);
    }
    if (std::string shown = ScenarioInput::bringIntoView(*widgets.spinBox); !shown.empty())
    {
        return shown;
    }
    const DoubleBinding& binding = *widgets.spinBox->binding();
    if (binding.value() == value)
    {
        return {};
    }
    const Unit&       unit = widgets.unitSelector->getSelectedUnit();
    const std::string text = Strings::javaDoubleToString(unit.toUnit(value));
    if (std::string problem = ScenarioInput::typeValue(*widgets.spinBox, widgets.unitSelector,
                                                       unit.getUnit(), text, name);
        !problem.empty())
    {
        return problem;
    }
    return binding.value() == value ? std::string()
                                    : std::format("{} is {}, not {}", name, binding.value(), value);
}

/// The fixed random seed @p seed given in "Use fixed random seed:" of the simulation options as a
/// user gives it: the box ticked (a seed drawn), then the seed typed over it; what went wrong, or
/// "".
[[nodiscard]] std::string fixTheSeed(const SimulationConfigDialog& dialog, int seed)
{
    const RandomSeedControls& controls = dialog.optionsPanel().randomSeed();
    if (std::string shown = ScenarioInput::bringIntoView(controls.checkBox()); !shown.empty())
    {
        return shown;
    }
    if (!controls.checkBox().isChecked())
    {
        if (std::string problem =
                ScenarioInput::click(controls.checkBox(), "Use fixed random seed");
            !problem.empty())
        {
            return problem;
        }
        ScenarioInput::settle();
    }
    return ScenarioInput::typeText(controls.field(), "randomSeedField", std::to_string(seed));
}

/// What a user does in the settings dialog @p shown to give its simulation @p options: the wind's
/// average speed and standard deviation (Launch conditions), the time step and the fixed random
/// seed (Simulation options); what went wrong, or "".
[[nodiscard]] std::string giveTheFlightOptions(const SimulationConfigDialog&       dialog,
                                               const GoldenOptimizerFlightOptions& options)
{
    const SimulationConditionsPanel& conditions = dialog.conditionsPanel();
    if (std::string problem =
            typeExactly(conditions.averageWind(), options.windAverage, "Average windspeed");
        !problem.empty())
    {
        return problem;
    }
    if (std::string problem = typeExactly(conditions.standardDeviation(),
                                          options.windStandardDeviation, "Standard deviation");
        !problem.empty())
    {
        return problem;
    }
    if (std::string problem =
            typeExactly(dialog.optionsPanel().timeStep(), options.timeStep, "Time step");
        !problem.empty())
    {
        return problem;
    }
    return options.randomSeedFixed ? fixTheSeed(dialog, options.randomSeed) : std::string();
}

/// Whether @p simulation has the flight options @p wanted (and the average wind model).
[[nodiscard]] testing::AssertionResult hasTheFlightOptions(
    const Simulation& simulation, const GoldenOptimizerFlightOptions& wanted)
{
    const SimulationOptions&  options = simulation.getOptions();
    const PinkNoiseWindModel& wind    = options.getAverageWindModel();
    if (options.getTimeStep() != wanted.timeStep ||
        options.getWindModelType() != WindModelType::AVERAGE ||
        wind.getAverage() != wanted.windAverage ||
        wind.getStandardDeviation() != wanted.windStandardDeviation ||
        options.isRandomSeedFixed() != wanted.randomSeedFixed ||
        (wanted.randomSeedFixed && options.getRandomSeed() != wanted.randomSeed))
    {
        return testing::AssertionFailure()
               << simulation.getName() << ": the time step " << options.getTimeStep()
               << ", the wind " << wind.getAverage() << " +- " << wind.getStandardDeviation()
               << ", the seed " << options.getRandomSeed()
               << (options.isRandomSeedFixed() ? " fixed" : "");
    }
    return testing::AssertionSuccess();
}

/// The panel of @p window's Flight simulations tab (null with a test failure when there is none).
[[nodiscard]] SimulationPanel* simulationPanelOf(const MainWindow& window)
{
    auto* const panel = qobject_cast<SimulationPanel*>(window.simulationPanel());
    if (panel == nullptr)
    {
        ADD_FAILURE() << "the window has no Flight simulations tab";
    }
    return panel;
}

/// A click on the name of the simulation @p row of @p panel's table, as a user selects it; what
/// went wrong, or "".
[[nodiscard]] std::string clickSimulationRow(const SimulationPanel& panel, int row)
{
    SimulationTableView& table = panel.table();
    if (std::string shown = ScenarioInput::bringIntoView(table); !shown.empty())
    {
        return shown;
    }
    if (!ScenarioInput::activateWindowOf(table))
    {
        return "the window does not become active";
    }
    const QModelIndex cell =
        panel.tableModel().index(row, SimulationColumns::indexOf(SimulationColumns::Column::NAME));
    table.scrollTo(cell);
    const QRect rect = table.visualRect(cell);
    if (!table.viewport()->rect().contains(rect.center()))
    {
        return std::format("the simulation {} is out of view", row);
    }
    QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    ScenarioInput::settle();
    return table.selectedSimulations().size() == 1 ? std::string()
                                                   : std::string("the click selects no simulation");
}

/// The settings dialog @p shown answered: the flight options of @p options given and OK clicked
/// (Cancel, through reject(), when something went wrong); what went wrong goes into @p problem.
void answerTheSettings(QWidget& shown, const GoldenOptimizerFlightOptions& options,
                       std::string& problem)
{
    auto* const dialog = qobject_cast<SimulationConfigDialog*>(&shown);
    if (dialog == nullptr)
    {
        problem = "the button opened no settings dialog";
        if (auto* const other = qobject_cast<QDialog*>(&shown); other != nullptr)
        {
            other->reject();
        }
        return;
    }
    problem = giveTheFlightOptions(*dialog, options);
    if (problem.empty())
    {
        problem = ScenarioInput::click(dialog->okButton(), "OK");
    }
    if (!problem.empty() && dialog->isVisible())
    {
        dialog->reject();
    }
}

/// Gives the simulation @p golden optimizes (in @p window's design) the golden's flight options as
/// a user gives them: the Flight simulations tab shown, the simulation's row clicked, Edit
/// simulation, the options typed in the settings dialog (answerTheSettings()) and OK, whose run
/// the run dialog's Cancel ends (@p prompts' scripted answer: nothing runs; the optimization
/// copies the options, not the results). Whether the design's simulation has them then.
[[nodiscard]] testing::AssertionResult giveTheGoldensFlightOptions(
    const MainWindow& window, const GoldenOptimizerCase& golden, ScriptedUserPrompts& prompts)
{
    const SimulationPanel* const panel = simulationPanelOf(window);
    if (panel == nullptr || !golden.flightOptions.has_value())
    {
        return testing::AssertionFailure() << "no Flight simulations tab, or no flight options";
    }
    if (const std::string problem =
            clickSimulationRow(*panel, static_cast<int>(golden.simulationIndex));
        !problem.empty())
    {
        return testing::AssertionFailure() << problem;
    }
    prompts.answerRunSimulations(UserPrompts::RunSimulationsAnswer{.cancelled = true});
    IconButton* const edit = panel->editButton();
    if (edit == nullptr)
    {
        return testing::AssertionFailure() << "the tab has no Edit simulation button";
    }
    std::string                         options;
    const GoldenOptimizerFlightOptions& wanted = *golden.flightOptions;
    std::string                         clicked;
    {
        const Gui::Test::NextModalDialog answer(
            [&wanted, &options](QWidget& shown) { answerTheSettings(shown, wanted, options); });
        clicked = ScenarioInput::click(*edit, "Edit simulation");
        ScenarioInput::settleAndDelete();
        if (clicked.empty() && !answer.acted())
        {
            clicked = "Edit simulation opened no dialog";
        }
    }
    if (!clicked.empty() || !options.empty())
    {
        return testing::AssertionFailure() << clicked << options;
    }
    return hasTheFlightOptions(*window.document().getSimulation(golden.simulationIndex), wanted);
}

// ============================================================================ the fixture

/// The fixture: the windows of the application over FlightGoalServices with Tools > Rocket
/// optimization answered (OptimizationRequests), "A simple model rocket" opened through File > Open
/// of a New design's window (open()), and its Rocket optimization dialog opened through the
/// window's Tools menu (openTheDialog()).
class OptimizerFlightGoalFixture : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The requests, then the windows (with the documents and the dialogs), then the services
        // (their executor last).
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens "A simple model rocket" through File > Open of a New design's window, in windows
    /// whose simulations run on @p executor, the design view's estimate on when @p estimate says
    /// so; the window, or null (with a test failure).
    [[nodiscard]] MainWindow* open(std::unique_ptr<SimulationExecutor> executor,
                                   bool                                estimate = false)
    {
        const Gui::Test::OpenDesign* const design = exampleDesign();
        if (design == nullptr)
        {
            return nullptr;
        }
        m_services = std::make_unique<FlightGoalServices>(Gui::Test::openDesignMotors(*design),
                                                          std::move(executor), estimate);
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        // Tools > Rocket optimization as the application answers it (ApplicationSession makes the
        // request file over its windows before any opens).
        m_requests               = std::make_unique<OptimizationRequests>(m_windows->windows());
        MainWindow* const window = m_windows->openThroughFileOpen(design->file, prompts());
        m_window                 = window;
        return window;
    }

    /// Opens the design (open()) on the tests' executor, which runs a job when the test says
    /// (ManualSimulationExecutor's STEPPED mode); the window, or null (with a test failure).
    [[nodiscard]] MainWindow* openOnTheTestsExecutor()
    {
        return open(
            std::make_unique<ManualSimulationExecutor>(ManualSimulationExecutor::Mode::STEPPED));
    }

    /// Chooses Tools > Rocket optimization in the window open() opened, as a user does, and
    /// returns the dialog it opened over the window (its hand-overs at every turn, its toggle's
    /// lock of no time); null (with a test failure) when it opened none, or more than one.
    [[nodiscard]] GeneralOptimizationDialog* openTheDialog()
    {
        const MainWindow* const window = m_window.data();
        if (window == nullptr)
        {
            ADD_FAILURE() << "no window is open";
            return nullptr;
        }
        if (const std::string problem = ScenarioInput::triggerAction(
                window->menus().optimizationAction(), "Tools > Rocket optimization");
            !problem.empty())
        {
            ADD_FAILURE() << problem;
            return nullptr;
        }
        const QList<GeneralOptimizationDialog*> dialogs =
            window->findChildren<GeneralOptimizationDialog*>();
        if (dialogs.size() != 1)
        {
            ADD_FAILURE() << dialogs.size() << " Rocket optimization dialogs over the window";
            return nullptr;
        }
        GeneralOptimizationDialog* const dialog = dialogs.front();
        dialog->setPurgeInterval(std::chrono::milliseconds{0});
        dialog->setStartLockInterval(std::chrono::milliseconds{0});
        m_dialog = dialog;
        return dialog;
    }

    /// Opens the design on @p executor (open()), gives its simulation @p golden's flight options
    /// in the settings dialog (giveTheGoldensFlightOptions()), opens the optimization dialog over
    /// it (openTheDialog()) and sets @p golden up there as a user does; whether all went well.
    [[nodiscard]] testing::AssertionResult setUpTheFlightCase(
        const GoldenOptimizerCase& golden, std::unique_ptr<SimulationExecutor> executor,
        bool estimate = false)
    {
        if (golden.name.empty() || open(std::move(executor), estimate) == nullptr)
        {
            return testing::AssertionFailure() << "the design did not open";
        }
        if (const testing::AssertionResult given =
                giveTheGoldensFlightOptions(window(), golden, prompts());
            !given)
        {
            return given;
        }
        if (openTheDialog() == nullptr)
        {
            return testing::AssertionFailure() << "no dialog opened";
        }
        return Gui::Test::setUpTheGoldenCaseAsAUser(dialog(), golden);
    }

    /// Starts the dialog's run as a user does (startTheRunAsAUser(), heard into @p record) and has
    /// Stop clicked as the @p steps-th step is heard (the toggle clicked from the dialog's
    /// hand-over, after the dialog and @p record took the step); whether it started.
    [[nodiscard]] testing::AssertionResult startAndStopAfter(std::size_t            steps,
                                                             OptimizationRunRecord& record)
    {
        const GeneralOptimizationDialog& shown = dialog();
        if (const testing::AssertionResult started = Gui::Test::startTheRunAsAUser(shown, record);
            !started)
        {
            return started;
        }
        const OptimizationWorker* const worker = shown.worker();
        QObject::connect(worker, &OptimizationWorker::optimizationStepTaken, worker,
                         [this, steps, &record, &shown] {
                             if (!m_stopClicked && record.steps.size() >= steps)
                             {
                                 m_stopClicked = true;
                                 m_stopProblem =
                                     ScenarioInput::click(shown.startButton(), "Stop optimization");
                             }
                         });
        return testing::AssertionSuccess();
    }

    /// What went wrong with the Stop of startAndStopAfter() ("" for nothing), and whether it was
    /// clicked.
    [[nodiscard]] const std::string& stopProblem() const noexcept { return m_stopProblem; }
    [[nodiscard]] bool               stopClicked() const noexcept { return m_stopClicked; }

    /// The window open() opened (which must be open).
    [[nodiscard]] MainWindow& window() const
    {
        MainWindow* const window = m_window.data();
        QTROCKET_ASSERT(window != nullptr);
        return *window;
    }

    /// The dialog openTheDialog() opened (which must be open).
    [[nodiscard]] GeneralOptimizationDialog& dialog() const
    {
        GeneralOptimizationDialog* const dialog = m_dialog.data();
        QTROCKET_ASSERT(dialog != nullptr);
        return *dialog;
    }

    /// The dialog openTheDialog() opened, null once it has gone.
    [[nodiscard]] const QPointer<GeneralOptimizationDialog>& dialogPointer() const noexcept
    {
        return m_dialog;
    }

    [[nodiscard]] ScriptedUserPrompts& prompts() const { return m_services->prompts(); }
    [[nodiscard]] SimulationExecutor&  executor() const { return m_services->executor(); }

    /// The windows' executor of the tests (openOnTheTestsExecutor()'s; a test failure and a
    /// BugError when it is another).
    [[nodiscard]] ManualSimulationExecutor& manual() const
    {
        auto* const manual = dynamic_cast<ManualSimulationExecutor*>(&executor());
        QTROCKET_ASSERT(manual != nullptr);
        return *manual;
    }

private:
    /// The example's design of the exits (a test failure and null when there is none).
    [[nodiscard]] static const Gui::Test::OpenDesign* exampleDesign()
    {
        for (const Gui::Test::OpenDesign& design : Gui::Test::openDesigns())
        {
            if (design.source == Gui::Test::OpenDesignSource::EXAMPLE &&
                design.file.filename() == pathFromUtf8(kSimpleModelRocket))
            {
                return &design;
            }
        }
        ADD_FAILURE() << "no example " << kSimpleModelRocket;
        return nullptr;
    }

    std::unique_ptr<FlightGoalServices>           m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<OptimizationRequests>         m_requests;
    QPointer<MainWindow>                          m_window;
    QPointer<GeneralOptimizationDialog>           m_dialog;
    bool                                          m_stopClicked{false};
    std::string                                   m_stopProblem;
};

using OptimizerFlightGoalGolden      = OptimizerFlightGoalFixture;
using OptimizerFlightGoalThreadsTest = OptimizerFlightGoalFixture;
using OptimizerFlightGoalTest        = OptimizerFlightGoalFixture;

// ==================================================================================== the runs

/// Turns of the event loop, each followed by the run of every flight that waits in @p executor,
/// until @p record heard done() (at most kMaxTurns); whether it did.
[[nodiscard]] bool flyUntilTheEnd(const OptimizationRunRecord& record,
                                  ManualSimulationExecutor&    executor)
{
    for (int turn = 0; turn < kMaxTurns && record.doneCount == 0; ++turn)
    {
        QCoreApplication::processEvents();
        static_cast<void>(executor.runAll());
    }
    return record.doneCount > 0;
}

/// Turns of the event loop (no flight run) until @p record heard done() (at most kMaxTurns);
/// whether it did.
[[nodiscard]] bool turnUntilDone(const OptimizationRunRecord& record)
{
    return Gui::Test::turnUntilTheOptimizationEnds(record);
}

/// @p count turns of the event loop.
void processTurns(int count)
{
    for (int turn = 0; turn < count; ++turn)
    {
        QCoreApplication::processEvents();
    }
}

/// Flies @p dialog's run on @p executor until a step was heard and a later batch has been
/// prepared with a flight waiting (kPreparationTurns given to its preparations), then flies the
/// first flight that waits when two or more do: the run in the middle of a batch, a flight of it
/// ended (when there were two) and one waiting at least. Whether it got there.
[[nodiscard]] bool flyIntoALaterBatch(const GeneralOptimizationDialog& dialog,
                                      const OptimizationRunRecord&     record,
                                      ManualSimulationExecutor&        executor)
{
    for (int turn = 0; turn < kMaxTurns && record.doneCount == 0; ++turn)
    {
        const OptimizationWorker* const worker = dialog.worker();
        if (worker == nullptr)
        {
            return false;
        }
        if (!record.steps.empty() && !worker->pendingFlights().empty())
        {
            processTurns(kPreparationTurns);
            if (worker->pendingFlights().size() >= 2)
            {
                static_cast<void>(executor.runNext());
                QCoreApplication::processEvents();
            }
            return !worker->pendingFlights().empty();
        }
        QCoreApplication::processEvents();
        if (record.steps.empty())
        {
            static_cast<void>(executor.runAll());
        }
    }
    return false;
}

/// The run @p record heard, stopped by the test after @p golden's maxSteps steps, as the goldens
/// take a run that OpenRocket's controller ended there (a run that the controller ends is
/// FINISHED, one that is stopped STOPPED: the same steps and evaluations); a failure when it was
/// not stopped there.
[[nodiscard]] std::optional<QtRocket::Test::GoldenOptimizerRun> runStoppedAtTheGoldensEnd(
    const GoldenOptimizerCase& golden, const OptimizationRunRecord& record)
{
    if (record.doneCount != 1 || record.error.has_value() || record.run.status != Status::STOPPED ||
        !golden.maxSteps.has_value() ||
        record.steps.size() != static_cast<std::size_t>(*golden.maxSteps))
    {
        ADD_FAILURE() << "the run ended " << record.doneCount << " times after "
                      << record.steps.size() << " steps, "
                      << (record.error.has_value() ? record.error->message : "without an error");
        return std::nullopt;
    }
    QtRocket::Test::GoldenOptimizerRun run = record.run;
    run.status                             = Status::FINISHED;
    return run;
}

/// Whether the run @p record heard, stopped after @p golden's maxSteps steps, took @p golden's
/// path (takesTheGoldensPath() of the run as OpenRocket's controller ends it).
[[nodiscard]] testing::AssertionResult takesTheGoldensFirstSteps(
    const GoldenOptimizerCase& golden, const OptimizationRunRecord& record)
{
    const std::optional<QtRocket::Test::GoldenOptimizerRun> run =
        runStoppedAtTheGoldensEnd(golden, record);
    if (!run.has_value())
    {
        return testing::AssertionFailure() << "the run was not stopped at the golden's end";
    }
    OptimizationRunRecord stopped = record;
    stopped.run                   = *run;
    return Gui::Test::takesTheGoldensPath(golden, stopped);
}

/// The number of @p golden's evaluations inside its domain (those that fly).
[[nodiscard]] std::size_t flightsOf(const GoldenOptimizerCase& golden)
{
    return static_cast<std::size_t>(
        std::ranges::count_if(golden.evaluations, [](const GoldenOptimizerEvaluation& evaluation) {
            return evaluation.parameterValue.has_value();
        }));
}

/// Whether every job @p executor was given is one of @p window, and no job is pending.
[[nodiscard]] testing::AssertionResult areOverJobsOf(const ManualSimulationExecutor& executor,
                                                     const QObject&                  window)
{
    for (const ManualSimulationExecutor::SubmittedJob& job : executor.submittedJobs())
    {
        if (job.window != &window)
        {
            return testing::AssertionFailure() << "a flight is no job of the window";
        }
        if (executor.isPending(job.id))
        {
            return testing::AssertionFailure() << "a flight is pending";
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every job of @p jobs was abandoned by @p executor.
[[nodiscard]] testing::AssertionResult wereAbandoned(
    const ManualSimulationExecutor& executor, const std::vector<SimulationExecutor::JobId>& jobs)
{
    for (const SimulationExecutor::JobId job : jobs)
    {
        if (std::ranges::find(executor.abandonedJobs(), job) == executor.abandonedJobs().end() ||
            executor.isPending(job))
        {
            return testing::AssertionFailure() << "the flight " << job << " was not abandoned";
        }
    }
    return testing::AssertionSuccess();
}

/// The kinds of the questions and messages @p prompts was asked, in order.
[[nodiscard]] std::vector<ScriptedUserPrompts::Kind> askedKinds(const ScriptedUserPrompts& prompts)
{
    std::vector<ScriptedUserPrompts::Kind> kinds;
    kinds.reserve(prompts.prompts().size());
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        kinds.push_back(prompt.kind);
    }
    return kinds;
}

/// Whether @p dialog shows what @p record heard of its run, which has ended: no run going on, the
/// toggle "Start optimization", the step count, the evaluations and the path of the record, Plot
/// path and Save path enabled while there is a path and a history.
[[nodiscard]] testing::AssertionResult showsWhatItHeard(const GeneralOptimizationDialog& dialog,
                                                        const OptimizationRunRecord&     record)
{
    if (dialog.isRunning() || dialog.worker() != nullptr || dialog.startButton().isChecked() ||
        dialog.startButton().text() != GeneralOptimizationDialog::startText())
    {
        return testing::AssertionFailure() << "the run is not over";
    }
    const std::size_t pathLength = record.steps.empty() ? 0 : record.steps.size() + 1;
    if (dialog.stepCount() != static_cast<int>(record.steps.size()) ||
        dialog.evaluationCount() != static_cast<int>(record.heard.size()) ||
        dialog.optimizationPath().size() != pathLength)
    {
        return testing::AssertionFailure()
               << dialog.stepCount() << " steps, " << dialog.evaluationCount()
               << " evaluations and " << dialog.optimizationPath().size() << " points, of "
               << record.steps.size() << " steps and " << record.heard.size()
               << " evaluations heard";
    }
    if (dialog.plotButton().isEnabled() != (pathLength > 0) ||
        dialog.saveButton().isEnabled() != !record.heard.empty())
    {
        return testing::AssertionFailure() << "Plot path or Save path is not as the history";
    }
    return testing::AssertionSuccess();
}

/// The SI values of @p dialog's chosen modifiers in the simulation @p index of @p design.
[[nodiscard]] std::vector<double> designValuesOf(const GeneralOptimizationDialog& dialog,
                                                 const OpenRocketDocument&        design,
                                                 std::size_t                      index)
{
    const std::shared_ptr<Simulation> simulation = design.getSimulation(index);
    std::vector<double>               values;
    values.reserve(dialog.tableModel().modifiers().size());
    for (const std::shared_ptr<SimulationModifier>& modifier : dialog.tableModel().modifiers())
    {
        values.push_back(Gui::Test::modifierSIValueIn(*modifier, *simulation));
    }
    return values;
}

/// The SI values @p golden's modifiers have at its optimum (what its listener heard at the
/// optimum's point; none, with a test failure, when no evaluation is the optimum's).
[[nodiscard]] std::vector<double> optimumValuesOf(const GoldenOptimizerCase& golden)
{
    for (const GoldenOptimizerEvaluation& evaluation : golden.evaluations)
    {
        if (evaluation.point == golden.optimum)
        {
            return evaluation.state;
        }
    }
    ADD_FAILURE() << "no evaluation is the optimum's";
    return {};
}

/// The SI values @p golden's modifiers have in the design.
[[nodiscard]] std::vector<double> currentValuesOf(const GoldenOptimizerCase& golden)
{
    std::vector<double> values;
    values.reserve(golden.modifiers.size());
    for (const QtRocket::Test::GoldenOptimizerModifier& modifier : golden.modifiers)
    {
        values.push_back(modifier.current);
    }
    return values;
}

/// The plot dialog that Plot path showed over @p dialog (a test failure and null unless there is
/// exactly one), its readout silenced.
[[nodiscard]] OptimizationPlotDialog* plotShownOver(const GeneralOptimizationDialog& dialog)
{
    const QList<OptimizationPlotDialog*> plots = dialog.findChildren<OptimizationPlotDialog*>();
    if (plots.size() != 1)
    {
        ADD_FAILURE() << plots.size() << " plot dialogs";
        return nullptr;
    }
    plots.front()->plot().setReadoutHook(Gui::Test::silentReadout());
    return plots.front();
}

/// The data of the simulations of @p document, in order (to see that nothing was adopted).
[[nodiscard]] std::vector<const FlightData*> flightDataOf(const OpenRocketDocument& document)
{
    std::vector<const FlightData*> data;
    data.reserve(document.getSimulationCount());
    for (std::size_t index = 0; index < document.getSimulationCount(); ++index)
    {
        data.push_back(document.getSimulation(index)->getSimulatedData().get());
    }
    return data;
}

/// The index of the item of @p box that shows the configuration @p id (-1 for none).
[[nodiscard]] int itemOfConfiguration(const ConfigurationComboBox& box,
                                      const FlightConfigurationId& id)
{
    for (int item = 0; item < box.count(); ++item)
    {
        if (box.configurationIdAt(item) == id)
        {
            return item;
        }
    }
    return -1;
}

/// Starts the run of @p dialog's settings as a user does, heard into @p record, its flights
/// waiting in @p executor until the first of them is submitted; whether it got there.
[[nodiscard]] testing::AssertionResult startUntilAFlightWaits(
    const GeneralOptimizationDialog& dialog, OptimizationRunRecord& record,
    const ManualSimulationExecutor& executor)
{
    if (const testing::AssertionResult started = Gui::Test::startTheRunAsAUser(dialog, record);
        !started)
    {
        return started;
    }
    for (int turn = 0; turn < kMaxTurns && executor.submittedJobs().empty(); ++turn)
    {
        QCoreApplication::processEvents();
    }
    if (executor.submittedJobs().empty())
    {
        return testing::AssertionFailure() << "no flight was submitted";
    }
    return testing::AssertionSuccess();
}

/// Adds the case's modifiers (the nose cone's and the body tube's lengths) to @p dialog as a user
/// does, the dialog's other settings left as they are ("Apogee altitude" maximized, at least one
/// caliber stable: the golden's).
[[nodiscard]] testing::AssertionResult addTheFlightCasesModifiers(
    const GeneralOptimizationDialog& dialog, const GoldenOptimizerCase& golden)
{
    for (const QtRocket::Test::GoldenOptimizerModifier& wanted : golden.modifiers)
    {
        if (const std::string problem = Gui::Test::addGoldenModifierAsAUser(dialog, wanted);
            !problem.empty())
        {
            return testing::AssertionFailure() << problem;
        }
    }
    return testing::AssertionSuccess();
}

/// What a test hears of the design view's estimate (BackgroundSimulation::runEnded()): each
/// run's simulation, whether it succeeded, and whether the optimization dialog was open then.
struct EstimateRecord
{
    std::vector<const Simulation*> simulations;
    std::vector<bool>              succeeded;
    std::vector<bool>              withTheDialogOpen;
};

/// Hears the runs of @p estimate into @p record, @p dialog's state with each; the connection
/// lives as long as @p estimate, which @p record and @p dialog must outlive.
void hearTheEstimate(BackgroundSimulation& estimate, const GeneralOptimizationDialog& dialog,
                     EstimateRecord& record)
{
    QObject::connect(
        &estimate, &BackgroundSimulation::runEnded, &estimate,
        [&record, &dialog](const std::shared_ptr<Simulation>& simulation, bool succeeded) {
            record.simulations.push_back(simulation.get());
            record.succeeded.push_back(succeeded);
            record.withTheDialogOpen.push_back(dialog.isVisible() && !dialog.isClosed());
        });
}

/// Waits in the event loop until @p record heard the optimization's done() and @p estimated a run
/// of the estimate (at most kThreadsSafetyNetMilliseconds); whether both came.
[[nodiscard]] bool waitForBoth(const OptimizationRunRecord& record, const EstimateRecord& estimated)
{
    return QTest::qWaitFor(
        [&record, &estimated] { return record.doneCount > 0 && !estimated.simulations.empty(); },
        kThreadsSafetyNetMilliseconds);
}

/// Shows the configuration of @p simulation in the configuration box of @p panel (the design view)
/// as a user does: its tab chosen, its item chosen; what went wrong (also when it shows it
/// already), or "".
[[nodiscard]] std::string showConfigurationOf(const RocketPanel& panel,
                                              const Simulation&  simulation)
{
    ConfigurationComboBox& configurations = panel.configurationSelector();
    const int item = itemOfConfiguration(configurations, simulation.getFlightConfigurationId());
    if (item < 0)
    {
        return "the design view offers no configuration of the simulation";
    }
    if (std::string shown = ScenarioInput::bringIntoView(configurations); !shown.empty())
    {
        return shown;
    }
    return ScenarioInput::chooseComboItem(configurations, item, "Flight configuration");
}

/// The flights @p dialog's run waits for (OptimizationWorker::pendingFlights()); none, with a test
/// failure, when no run goes on.
[[nodiscard]] std::vector<SimulationExecutor::JobId> pendingFlightsOf(
    const GeneralOptimizationDialog& dialog)
{
    const OptimizationWorker* const worker = dialog.worker();
    if (worker == nullptr)
    {
        ADD_FAILURE() << "no run goes on";
        return {};
    }
    return worker->pendingFlights();
}

/// Whether no job @p executor was given is pending.
[[nodiscard]] testing::AssertionResult nothingIsPendingIn(const ManualSimulationExecutor& executor)
{
    for (const ManualSimulationExecutor::SubmittedJob& job : executor.submittedJobs())
    {
        if (executor.isPending(job.id))
        {
            return testing::AssertionFailure() << "the flight " << job.id << " is pending";
        }
    }
    return testing::AssertionSuccess();
}

/// How many of the evaluations @p record heard flew (those inside the domain: with the
/// parameter's value).
[[nodiscard]] std::size_t flownEvaluationsOf(const OptimizationRunRecord& record)
{
    return static_cast<std::size_t>(
        std::ranges::count_if(record.heard, [](const FunctionEvaluationData& evaluation) {
            return evaluation.parameterValue.has_value();
        }));
}

}  // namespace

// ================================================================================ the golden

TEST_F(OptimizerFlightGoalGolden, TheFirstTenStepsThroughTheDialogAreOpenRockets)
{
    const GoldenOptimizerCase golden = flightCaseGolden();
    ASSERT_TRUE(setUpTheFlightCase(golden, std::make_unique<ManualSimulationExecutor>(
                                               ManualSimulationExecutor::Mode::STEPPED)));
    const OpenRocketDocument&            design       = window().document();
    const std::vector<const FlightData*> designData   = flightDataOf(design);
    const std::vector<const FlightData*> copyData     = flightDataOf(dialog().workingCopy());
    const ModId                          rocketBefore = design.getRocket().getModId();
    OptimizationRunRecord                record;
    ASSERT_TRUE(startAndStopAfter(static_cast<std::size_t>(golden.maxSteps.value_or(0)), record));
    ASSERT_TRUE(flyUntilTheEnd(record, manual()));
    EXPECT_EQ(stopProblem(), "");

    // OpenRocket's first ten steps: the path, the lazy evaluations, what the listener heard.
    EXPECT_TRUE(takesTheGoldensFirstSteps(golden, record));
    EXPECT_TRUE(Gui::Test::showsTheEndOfTheGoldenRun(dialog(), golden, record));
    // The flights: the evaluations inside the domain, jobs of the window, each run's flight never
    // adopted (a flight of step 11 that was submitted before the Stop was abandoned).
    EXPECT_TRUE(areOverJobsOf(manual(), window()));
    EXPECT_EQ(manual().submittedJobs().size() - manual().abandonedJobs().size(), flightsOf(golden));
    EXPECT_EQ(flightDataOf(design), designData);
    EXPECT_EQ(flightDataOf(dialog().workingCopy()), copyData);
    EXPECT_EQ(design.getRocket().getModId(), rocketBefore);
    // Nothing asked but the file of File > Open and the run of the settings dialog's OK.
    EXPECT_EQ(askedKinds(prompts()),
              (std::vector<ScriptedUserPrompts::Kind>{ScriptedUserPrompts::Kind::OPEN_FILES,
                                                      ScriptedUserPrompts::Kind::RUN_SIMULATIONS}));
}

TEST_F(OptimizerFlightGoalGolden, PlotPathApplyAndResetFollowTheFlightRun)
{
    const GoldenOptimizerCase golden = flightCaseGolden();
    ASSERT_TRUE(setUpTheFlightCase(golden, std::make_unique<ManualSimulationExecutor>(
                                               ManualSimulationExecutor::Mode::STEPPED)));
    OptimizationRunRecord record;
    ASSERT_TRUE(startAndStopAfter(static_cast<std::size_t>(golden.maxSteps.value_or(0)), record));
    ASSERT_TRUE(flyUntilTheEnd(record, manual()));
    ASSERT_TRUE(takesTheGoldensFirstSteps(golden, record));
    const GeneralOptimizationDialog& shown  = dialog();
    const OpenRocketDocument&        design = window().document();

    // Plot path: the path of the two lengths over every evaluation, the apogee in metres.
    ASSERT_EQ(ScenarioInput::click(shown.plotButton(), "Plot path"), "");
    const OptimizationPlotDialog* const plot = plotShownOver(shown);
    ASSERT_NE(plot, nullptr);
    const OptimizationPlotModel& model = plot->plot().model();
    EXPECT_EQ(model.getDimension(), 2U);
    EXPECT_EQ(model.getTitle(), "Optimization path");
    EXPECT_EQ(model.getXLabel(), "Nose cone: Length / cm");
    EXPECT_EQ(model.getYLabel(), "Body tube: Length / cm");
    EXPECT_EQ(model.getColorLabel(), "Apogee altitude / m");
    EXPECT_EQ(model.getEvaluations().size(), golden.evaluations.size());
    EXPECT_FALSE(model.getPoints().empty());
    EXPECT_LE(model.getPoints().size(), shown.optimizationPath().size());
    ASSERT_EQ(ScenarioInput::click(plot->closeButton(), "Close"), "");
    ScenarioInput::settleAndDelete();
    EXPECT_TRUE(shown.findChildren<OptimizationPlotDialog*>().isEmpty());

    // Apply optimization: the optimum's lengths in the design, one undo step, which Edit > Undo
    // takes back.
    ASSERT_EQ(designValuesOf(shown, design, golden.simulationIndex), currentValuesOf(golden));
    ASSERT_EQ(ScenarioInput::click(shown.applyButton(), "Apply optimization"), "");
    ScenarioInput::settle();
    EXPECT_EQ(designValuesOf(shown, design, golden.simulationIndex), optimumValuesOf(golden));
    EXPECT_EQ(design.getUndoDescription(), std::optional<std::string>("Apply optimization"));
    ASSERT_EQ(ScenarioInput::triggerAction(window().menus().undoAction(), "Edit > Undo"), "");
    EXPECT_EQ(designValuesOf(shown, design, golden.simulationIndex), currentValuesOf(golden));

    // Reset: a new working copy of the design as it is now, the chosen modifiers its own with
    // their ranges, the history cleared, and the figure of the new copy (OpenRocket bug 165).
    const OpenRocketDocument* const copy = &shown.workingCopy();
    ASSERT_EQ(ScenarioInput::click(shown.resetButton(), "Reset"), "");
    ScenarioInput::settleAndDelete();
    EXPECT_NE(&shown.workingCopy(), copy);
    EXPECT_TRUE(Gui::Test::holdsTheGoldensModifiers(shown, golden));
    EXPECT_TRUE(shown.evaluationHistory().empty());
    EXPECT_TRUE(shown.optimizationPath().empty());
    EXPECT_EQ(shown.stepCount(), 0);
    EXPECT_FALSE(shown.plotButton().isEnabled());
    EXPECT_FALSE(shown.saveButton().isEnabled());
    EXPECT_EQ(&shown.figure().rocket(), &shown.workingCopy().getRocket());
    // The new copy flies with the design's options, the golden's.
    EXPECT_TRUE(hasTheFlightOptions(shown.selectedSimulation(),
                                    golden.flightOptions.value_or(GoldenOptimizerFlightOptions{})));
}

// ============================================================================== real threads

TEST_F(OptimizerFlightGoalThreadsTest, TheFirstTenStepsOnTheApplicationsExecutorBesideTheEstimate)
{
    const GoldenOptimizerCase golden = flightCaseGolden();
    ASSERT_TRUE(setUpTheFlightCase(
        golden, std::make_unique<PollingSimulationExecutor>(kApplicationsThreads), true));
    const RocketPanel* const panel = window().componentRocketPanel();
    ASSERT_NE(panel, nullptr);
    BackgroundSimulation& estimate = panel->backgroundSimulation();
    estimate.setDebounceInterval(std::chrono::milliseconds{0});
    const OpenRocketDocument&         design     = window().document();
    const std::shared_ptr<Simulation> simulation = design.getSimulation(golden.simulationIndex);
    const FlightData* const           before     = simulation->getSimulatedData().get();
    ASSERT_FALSE(Simulation::isStatusUpToDate(simulation->getStatus()));
    EstimateRecord estimated;
    hearTheEstimate(estimate, dialog(), estimated);

    OptimizationRunRecord record;
    ASSERT_TRUE(startAndStopAfter(static_cast<std::size_t>(golden.maxSteps.value_or(0)), record));
    // During the run, the design view shows the configuration of the simulation the settings
    // dialog left outdated: its estimate flies it, the modeless dialog pausing nothing.
    ASSERT_EQ(showConfigurationOf(*panel, *simulation), "");
    EXPECT_FALSE(estimate.isPaused());
    EXPECT_TRUE(dialog().isRunning());
    EXPECT_TRUE(waitForBoth(record, estimated));
    EXPECT_EQ(stopProblem(), "");

    // OpenRocket's first ten steps, whatever order the flights ended in.
    EXPECT_TRUE(takesTheGoldensFirstSteps(golden, record));
    EXPECT_TRUE(Gui::Test::showsTheEndOfTheGoldenRun(dialog(), golden, record));
    // The estimate's run of the simulation ended while the dialog was open, and the design's
    // simulation adopted it.
    EXPECT_EQ(estimated.simulations, (std::vector<const Simulation*>{simulation.get()}));
    EXPECT_EQ(estimated.succeeded, std::vector<bool>{true});
    EXPECT_EQ(estimated.withTheDialogOpen, std::vector<bool>{true});
    EXPECT_TRUE(Simulation::isStatusUpToDate(simulation->getStatus()));
    EXPECT_NE(simulation->getSimulatedData().get(), before);
    EXPECT_TRUE(dialog().isVisible());
    EXPECT_FALSE(estimate.isPaused());
}

// ================================================================================ the edge paths

TEST_F(OptimizerFlightGoalTest, AStopBeforeTheInitialValueIsInEndsQuietly)
{
    // OpenRocket bug 161, its flight path: the initial point's flight has ended, the others of the
    // first simplex wait, and Stop comes before the initial point has its value, which OpenRocket's
    // multidirectional search then reads ("... is not in function cache", its bug report dialog).
    // Here the run ends quietly: the waiting flights abandoned, the flown one's result dropped,
    // nothing heard, nothing shown.
    const GoldenOptimizerCase golden = flightCaseGolden();
    ASSERT_NE(openOnTheTestsExecutor(), nullptr);
    ASSERT_NE(openTheDialog(), nullptr);
    const GeneralOptimizationDialog& shown = dialog();
    ASSERT_TRUE(addTheFlightCasesModifiers(shown, golden));
    OptimizationRunRecord record;
    ASSERT_TRUE(startUntilAFlightWaits(shown, record, manual()));
    processTurns(kPreparationTurns);
    ASSERT_NE(shown.worker(), nullptr);
    ASSERT_EQ(pendingFlightsOf(shown).size(), 3U);
    ASSERT_TRUE(manual().runNext());
    const std::vector<SimulationExecutor::JobId> waiting = pendingFlightsOf(shown);
    ASSERT_EQ(waiting.size(), 2U);

    ASSERT_EQ(ScenarioInput::click(shown.startButton(), "Stop optimization"), "");
    EXPECT_TRUE(wereAbandoned(manual(), waiting));
    ASSERT_TRUE(turnUntilDone(record));
    EXPECT_EQ(record.doneCount, 1);
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(record.run.status, Status::STOPPED);
    EXPECT_FALSE(record.run.optimumValue.has_value());
    EXPECT_TRUE(record.heard.empty());
    EXPECT_TRUE(showsWhatItHeard(shown, record));
    EXPECT_EQ(manual().runAll(), 0U);
    EXPECT_TRUE(areOverJobsOf(manual(), window()));
    EXPECT_EQ(askedKinds(prompts()),
              std::vector<ScriptedUserPrompts::Kind>{ScriptedUserPrompts::Kind::OPEN_FILES});
}

TEST_F(OptimizerFlightGoalTest, AStopInALaterBatchKeepsWhatTheDialogHeard)
{
    const GoldenOptimizerCase golden = flightCaseGolden();
    ASSERT_NE(openOnTheTestsExecutor(), nullptr);
    ASSERT_NE(openTheDialog(), nullptr);
    const GeneralOptimizationDialog& shown = dialog();
    ASSERT_TRUE(addTheFlightCasesModifiers(shown, golden));
    OptimizationRunRecord record;
    ASSERT_TRUE(Gui::Test::startTheRunAsAUser(shown, record));
    ASSERT_TRUE(flyIntoALaterBatch(shown, record, manual()));
    const std::vector<SimulationExecutor::JobId> waiting = pendingFlightsOf(shown);
    const std::size_t                            heard   = record.heard.size();

    ASSERT_EQ(ScenarioInput::click(shown.startButton(), "Stop optimization"), "");
    EXPECT_TRUE(wereAbandoned(manual(), waiting));
    ASSERT_TRUE(turnUntilDone(record));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(record.run.status, Status::STOPPED);
    EXPECT_GE(record.heard.size(), heard);
    EXPECT_FALSE(record.steps.empty());
    // The dialog keeps the steps and evaluations of the run (its path can be plotted and saved).
    EXPECT_TRUE(showsWhatItHeard(shown, record));
    EXPECT_EQ(shown.evaluationHistory().size(), record.heard.size());
    EXPECT_EQ(manual().runAll(), 0U);
    EXPECT_TRUE(areOverJobsOf(manual(), window()));
    EXPECT_EQ(askedKinds(prompts()),
              std::vector<ScriptedUserPrompts::Kind>{ScriptedUserPrompts::Kind::OPEN_FILES});
}

TEST_F(OptimizerFlightGoalTest, CloseDuringAFlightBatchStopsTheRunAndNothingComesAfter)
{
    // OpenRocket bug 160 (Close stops the run in OpenRocket too; Escape and the close button of the
    // window are run 3's): the dialog closes and goes, its flights abandoned, and nothing of its
    // run is heard after it has gone.
    const GoldenOptimizerCase golden = flightCaseGolden();
    ASSERT_NE(openOnTheTestsExecutor(), nullptr);
    ASSERT_NE(openTheDialog(), nullptr);
    const GeneralOptimizationDialog& shown = dialog();
    ASSERT_TRUE(addTheFlightCasesModifiers(shown, golden));
    OptimizationRunRecord record;
    ASSERT_TRUE(Gui::Test::startTheRunAsAUser(shown, record));
    ASSERT_TRUE(flyIntoALaterBatch(shown, record, manual()));
    const std::vector<SimulationExecutor::JobId> waiting = pendingFlightsOf(shown);

    ASSERT_EQ(ScenarioInput::click(shown.closeButton(), "Close"), "");
    EXPECT_TRUE(wereAbandoned(manual(), waiting));
    ScenarioInput::settleAndDelete();
    EXPECT_TRUE(dialogPointer().isNull());
    const std::size_t heard     = record.heard.size();
    const std::size_t steps     = record.steps.size();
    const int         doneCount = record.doneCount;
    EXPECT_EQ(manual().runAll(), 0U);
    processTurns(kPreparationTurns);
    EXPECT_EQ(record.heard.size(), heard);
    EXPECT_EQ(record.steps.size(), steps);
    EXPECT_EQ(record.doneCount, doneCount);
    EXPECT_TRUE(areOverJobsOf(manual(), window()));
    EXPECT_EQ(askedKinds(prompts()),
              std::vector<ScriptedUserPrompts::Kind>{ScriptedUserPrompts::Kind::OPEN_FILES});
}

TEST_F(OptimizerFlightGoalTest, FileCloseOfTheWindowDuringAFlightBatchStopsTheRun)
{
    // OpenRocket bug 160: the design window's close closes its dialog, whose run stops; the
    // window's jobs go with it, and nothing of the run comes after.
    const GoldenOptimizerCase golden = flightCaseGolden();
    MainWindow* const         opened = openOnTheTestsExecutor();
    ASSERT_NE(opened, nullptr);
    ASSERT_NE(openTheDialog(), nullptr);
    const GeneralOptimizationDialog& shown = dialog();
    ASSERT_TRUE(addTheFlightCasesModifiers(shown, golden));
    OptimizationRunRecord record;
    ASSERT_TRUE(Gui::Test::startTheRunAsAUser(shown, record));
    ASSERT_TRUE(flyIntoALaterBatch(shown, record, manual()));
    const std::vector<SimulationExecutor::JobId> waiting = pendingFlightsOf(shown);
    const QPointer<MainWindow>                   openWindow(opened);

    ASSERT_EQ(ScenarioInput::triggerAction(opened->menus().closeAction(), "File > Close"), "");
    EXPECT_TRUE(wereAbandoned(manual(), waiting));
    ScenarioInput::settleAndDelete();
    EXPECT_TRUE(dialogPointer().isNull());
    EXPECT_TRUE(openWindow.isNull());
    const std::size_t heard = record.heard.size();
    EXPECT_EQ(manual().runAll(), 0U);
    processTurns(kPreparationTurns);
    EXPECT_EQ(record.heard.size(), heard);
    EXPECT_TRUE(nothingIsPendingIn(manual()));
    // The design was not changed: its window asks nothing.
    EXPECT_EQ(askedKinds(prompts()),
              std::vector<ScriptedUserPrompts::Kind>{ScriptedUserPrompts::Kind::OPEN_FILES});
}

TEST_F(OptimizerFlightGoalTest, AFailedFlightShowsOpenRocketsMessage)
{
    // A flight that fails otherwise than in a calculation: OpenRocket's OptimizationException out
    // of the function, its dialog's "The optimization failed to run:" with the message; the
    // dialog keeps what it heard before.
    const GoldenOptimizerCase golden = flightCaseGolden();
    auto failing = std::make_unique<FailingFlightsExecutor>(RunFailure::SIMULATION_EXCEPTION,
                                                            kFirstFailingFlight);
    FailingFlightsExecutor& executor = *failing;
    ASSERT_NE(open(std::move(failing)), nullptr);
    ASSERT_NE(openTheDialog(), nullptr);
    const GeneralOptimizationDialog& shown = dialog();
    ASSERT_TRUE(addTheFlightCasesModifiers(shown, golden));
    OptimizationRunRecord record;
    ASSERT_TRUE(Gui::Test::startTheRunAsAUser(shown, record));
    ASSERT_TRUE(flyUntilTheEnd(record, executor.inner()));

    ASSERT_TRUE(record.error.has_value());
    const QString message = QtStrings::fromUtf8(record.error.value_or(Error{}).message);
    EXPECT_TRUE(message.contains(QStringLiteral("the listener gave up")))
        << QtStrings::toUtf8(message);
    EXPECT_EQ(record.run.status, Status::FAILED);
    EXPECT_EQ(flownEvaluationsOf(record), kFirstFailingFlight - 1);
    EXPECT_TRUE(showsWhatItHeard(shown, record));
    EXPECT_EQ(executor.inner().runAll(), 0U);
    EXPECT_TRUE(areOverJobsOf(executor.inner(), window()));
    const std::vector<ScriptedUserPrompts::Prompt>& asked = prompts().prompts();
    ASSERT_EQ(asked.size(), 2U);
    EXPECT_EQ(asked.back().kind, ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(asked.back().title, QStringLiteral("Optimization failed"));
    EXPECT_EQ(asked.back().texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("The optimization failed to run:"), message}));
}

TEST_F(OptimizerFlightGoalTest, AFlightsExceptionIsReportedAfterTheRunEnds)
{
    // An exception out of a flight's run (a defect): OpenRocket's worker thread dies with it (its
    // bug report dialog) and its dialog hears done(null). Here the run ends, the dialog shows no
    // failure and keeps what it heard, and Guard reports the exception after the end.
    const Gui::Test::RecordingGuardHook hook;
    const GoldenOptimizerCase           golden = flightCaseGolden();
    auto                                failing =
        std::make_unique<FailingFlightsExecutor>(RunFailure::OTHER_EXCEPTION, kFirstFailingFlight);
    FailingFlightsExecutor& executor = *failing;
    ASSERT_NE(open(std::move(failing)), nullptr);
    ASSERT_NE(openTheDialog(), nullptr);
    const GeneralOptimizationDialog& shown = dialog();
    ASSERT_TRUE(addTheFlightCasesModifiers(shown, golden));
    OptimizationRunRecord record;
    ASSERT_TRUE(Gui::Test::startTheRunAsAUser(shown, record));
    ASSERT_TRUE(flyUntilTheEnd(record, executor.inner()));

    EXPECT_EQ(record.doneCount, 1);
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(record.run.status, Status::STOPPED);
    EXPECT_EQ(flownEvaluationsOf(record), kFirstFailingFlight - 1);
    EXPECT_TRUE(showsWhatItHeard(shown, record));
    EXPECT_TRUE(areOverJobsOf(executor.inner(), window()));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_TRUE(
        hook.failures().front().message.contains(QStringLiteral("not a simulation exception")));
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Rocket optimization"));
    EXPECT_EQ(askedKinds(prompts()),
              std::vector<ScriptedUserPrompts::Kind>{ScriptedUserPrompts::Kind::OPEN_FILES});
}

}  // namespace QtRocket::Gui
