// GeneralOptimizationDialog (dialogs/optimization/: OpenRocket's Rocket optimization dialog,
// GeneralOptimizationDialog.java; Tools > Rocket optimization):
// - GeneralOptimizationDialogGolden: the dialog over the three examples of the optimizer pins
//   against the walk of OpenRocket's dialog before a modifier is added (OptimizerPins.h; the one
//   expected difference: the goal's tool tip, OpenRocket bug 168), and stability cases of the
//   optimizer goldens (GoldenOptimizer.h) driven through the widgets (the modifiers chosen in the
//   tree and added, the simulation, the parameter, the goal and the required stability chosen,
//   Start): OpenRocket's path (goldenOptimizerDifferences() empty), a stability evaluation needing
//   no flight (the run's exit, plan 14.7); and the walk of OpenRocket's dialog after the probe's
//   three modifiers were added and the table's first row selected;
// - GeneralOptimizationDialogTest: the message of a design without simulations, the simulations'
//   names, Add, Delete and Delete all with their enabling and the description, the sought value,
//   Start without a modifier, a run's states (what it disables, the counters, the working copy
//   following the steps, the design untouched), Stop in its two phases and the toggle's lock, a
//   failure's message, and OpenRocket bugs 160 (every close of the dialog stops its run), 164 (a
//   stability box or a range clears the history) and 168 (the goal's tool tip); and the results
//   (run 3's part P5): Plot path of a one and a two dimensional run, Save path's text with and
//   without its header line (its question, the options stored, an overwrite, a file that cannot
//   be written), Apply optimization (the design's rocket replaced in one undo step and one change
//   of the tree, Undo and Redo) and Reset (a new working copy, the chosen modifiers mapped with
//   their ranges, those of a component the design no longer has dropped, and OpenRocket bug 165:
//   the figure shows the new copy);
// - GeneralOptimizationDialogWindowTest: Apply optimization in a design window, across an open
//   configuration dialog, the window's 3D view and its selection, and the window's Undo.
// Flights: only "A simple model rocket" #1 asks for any, and they never fly (the tests' executor in
// its STEPPED mode, the chaotic-flight rule: nothing of a flight is compared here).

#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DSurface.h"
#include "HookedUserPrompts.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationPlotDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTable.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/UndoRedoActions.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/plot/OptimizationPlot.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/OptimizationText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationCache.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/SimulationModifierDefinitions.h"
#include "QtRocket/plot/OptimizationPlotModel.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "dialogs/plot/PlotDialogTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "figure/RocketPanel3DTestSupport.h"
#include "figure3d/SceneSynchronizerTestSupport.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenOptimizer.h"
#include "optimization/OptimizerPins.h"

namespace QtRocket::Gui
{

namespace
{

using GeneralOptimizationDialogGolden = Gui::Test::GuiTest;
using GeneralOptimizationDialogTest   = Gui::Test::GuiTest;
using Gui::Test::ManualSimulationExecutor;
using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::GoldenOptimizerRun;
using Mode      = ManualSimulationExecutor::Mode;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

constexpr std::string_view kSimpleModelRocket = "A simple model rocket.ork";
/// The evaluations of the golden case seek-2-cal-fin-height (setUpAFinHeightSeek()'s run).
constexpr std::size_t kFinHeightSeekEvaluations = 14;
/// OpenRocket bug 168: the goal's tool tip, which the pins hold as OpenRocket shows it.
constexpr std::string_view kJavasGoalTip     = "tip=Optimization goal:";
constexpr std::string_view kQtRocketsGoalTip = "tip=Select the goal of the optimization";
/// The most turns of the event loop a test waits for something (a failure, never a hang).
constexpr int kMaxTurns = 20000;

/// A Rocket optimization dialog over an example design with the tests' services (no parent: its
/// flights are its own jobs). Its runs hand over at the end of every turn, and its toggle's lock
/// lasts no time, unless @p defaults keeps the dialog's own intervals. The design goes after the
/// dialog, the services last.
class DialogSetup
{
public:
    explicit DialogSetup(std::string_view file, bool defaults = false)
      : m_design(Gui::Test::loadOptimizationDesign(file))
    {
        if (m_design == nullptr)
        {
            return;
        }
        m_dialog =
            std::make_unique<GeneralOptimizationDialog>(*m_design, m_services.services(), nullptr);
        if (!defaults)
        {
            m_dialog->setPurgeInterval(std::chrono::milliseconds{0});
            m_dialog->setStartLockInterval(std::chrono::milliseconds{0});
        }
    }

    [[nodiscard]] bool                       ready() const noexcept { return m_dialog != nullptr; }
    [[nodiscard]] GeneralOptimizationDialog& dialog() const noexcept { return *m_dialog; }
    [[nodiscard]] OpenRocketDocument&        design() const noexcept { return *m_design; }
    [[nodiscard]] ManualSimulationExecutor&  executor() noexcept { return m_services.executor(); }
    [[nodiscard]] const ManualSimulationExecutor& executor() const noexcept
    {
        return m_services.executor();
    }
    [[nodiscard]] const Gui::Test::ScriptedUserPrompts& prompts() const noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& scriptedPrompts() noexcept
    {
        return m_services.prompts();
    }

private:
    Gui::Test::TestGuiServices                 m_services;
    std::unique_ptr<OpenRocketDocument>        m_design;
    std::unique_ptr<GeneralOptimizationDialog> m_dialog;
};

/// What a test hears of a run: what the worker handed over and how it ended, read as the core's
/// goldens take a run (GoldenOptimizerRun), and the toggle's state when done() came.
struct RunRecord
{
    std::vector<OptimizationStepData>   steps;
    std::vector<FunctionEvaluationData> heard;
    int                                 doneCount{0};
    std::optional<Error>                error;
    GoldenOptimizerRun                  run;
    bool                                startEnabledAtDone{true};
    QString                             startTextAtDone;
};

/// Hears @p worker (after the dialog: its handlers have run when these run).
void hear(OptimizationWorker& worker, const GeneralOptimizationDialog& dialog, RunRecord& record)
{
    QObject::connect(&worker, &OptimizationWorker::functionEvaluated, &worker,
                     [&record](const std::vector<FunctionEvaluationData>& data) {
                         record.heard.insert(record.heard.end(), data.begin(), data.end());
                     });
    QObject::connect(&worker, &OptimizationWorker::optimizationStepTaken, &worker,
                     [&record](const std::vector<OptimizationStepData>& data) {
                         record.steps.insert(record.steps.end(), data.begin(), data.end());
                     });
    QObject::connect(&worker, &OptimizationWorker::done, &worker,
                     [&record, &worker, &dialog](const std::optional<Error>& error) {
                         ++record.doneCount;
                         record.error     = error;
                         record.run.error = error;
                         record.run.steps = record.steps;
                         record.run.heard = record.heard;
                         if (const FunctionOptimizer* const optimizer = worker.optimizer();
                             optimizer != nullptr)
                         {
                             record.run.status       = optimizer->status();
                             record.run.evaluations  = optimizer->cache().evaluations();
                             record.run.optimum      = optimizer->optimumPoint();
                             record.run.optimumValue = optimizer->optimumValue();
                         }
                         record.startEnabledAtDone = dialog.startButton().isEnabled();
                         record.startTextAtDone    = dialog.startButton().text();
                     });
}

/// The first coordinate of the optimum @p record heard (a test failure and NaN without one).
[[nodiscard]] double firstOptimumCoordinate(const RunRecord& record)
{
    if (!record.run.optimum.has_value())
    {
        ADD_FAILURE() << "the run has no optimum";
        return std::numeric_limits<double>::quiet_NaN();
    }
    return record.run.optimum->get(0);
}

/// The message of the error @p record heard (a test failure and none without one).
[[nodiscard]] QString errorMessageOf(const RunRecord& record)
{
    if (!record.error.has_value())
    {
        ADD_FAILURE() << "the run has no error";
        return {};
    }
    return QtStrings::fromUtf8(record.error->message);
}

/// Clicks Start and hears the run's worker; false (a test failure) when no worker runs.
[[nodiscard]] bool startAndHear(const GeneralOptimizationDialog& dialog, RunRecord& record)
{
    dialog.startButton().click();
    OptimizationWorker* const worker = dialog.worker();
    if (worker == nullptr)
    {
        ADD_FAILURE() << "Start made no worker";
        return false;
    }
    hear(*worker, dialog, record);
    return true;
}

/// Turns of the event loop until @p record heard done() (at most kMaxTurns); whether it did.
[[nodiscard]] bool runToTheEnd(const RunRecord& record)
{
    for (int turn = 0; turn < kMaxTurns && record.doneCount == 0; ++turn)
    {
        QCoreApplication::processEvents();
    }
    return record.doneCount > 0;
}

/// Turns of the event loop until the toggle of @p dialog is enabled (the lock's end).
[[nodiscard]] bool turnUntilStartEnabled(const GeneralOptimizationDialog& dialog)
{
    for (int turn = 0; turn < kMaxTurns && !dialog.startButton().isEnabled(); ++turn)
    {
        QCoreApplication::processEvents();
    }
    return dialog.startButton().isEnabled();
}

/// Turns of the event loop until @p executor was given a job (at most kMaxTurns); whether it was.
[[nodiscard]] bool turnUntilAFlightIsSubmitted(const ManualSimulationExecutor& executor)
{
    for (int turn = 0; turn < kMaxTurns && executor.submittedJobs().empty(); ++turn)
    {
        QCoreApplication::processEvents();
    }
    return !executor.submittedJobs().empty();
}

/// @p count turns of the event loop.
void processTurns(int count)
{
    for (int turn = 0; turn < count; ++turn)
    {
        QCoreApplication::processEvents();
    }
}

/// Delivers the deferred deletions.
void deliverTheDeletions()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The modifier of the dialog's tree of the component named @p component whose English name is
/// @p name (a test failure and null when there is none).
[[nodiscard]] std::shared_ptr<SimulationModifier> treeModifier(
    const GeneralOptimizationDialog& dialog, std::string_view component, std::string_view name)
{
    return Gui::Test::optimizationModifierOf(
        dialog.treeModel().modifiers(), Gui::Test::componentNamed(dialog.workingCopy(), component),
        name);
}

/// Selects @p modifier in the tree and clicks Add, as a user does; whether the table holds it.
[[nodiscard]] bool addThroughTheTree(const GeneralOptimizationDialog&           dialog,
                                     const std::shared_ptr<SimulationModifier>& modifier)
{
    if (modifier == nullptr)
    {
        return false;
    }
    dialog.tree().selectModifiers(std::span(&modifier, 1));
    if (!dialog.addButton().isEnabled())
    {
        ADD_FAILURE() << "Add is disabled with " << modifier->getName() << " selected";
        return false;
    }
    dialog.addButton().click();
    return dialog.tableModel().contains(*modifier);
}

/// Chooses the item @p text of @p combo as a user does; whether there is one.
[[nodiscard]] bool chooseText(QComboBox& combo, std::string_view text)
{
    const int index = combo.findText(QtStrings::fromUtf8(text));
    if (index < 0)
    {
        ADD_FAILURE() << "no item " << text << " in " << QtStrings::toUtf8(combo.objectName());
        return false;
    }
    Gui::Test::chooseItem(combo, index);
    return combo.currentIndex() == index;
}

/// Ticks or unticks @p box as a user does (a click), when it is not as @p checked says.
void setTicked(QCheckBox& box, bool checked)
{
    if (box.isChecked() != checked)
    {
        box.click();
    }
}

/// Sets a stability limit as a user does: ticks @p box unless @p value is NaN (unticks it then),
/// chooses metres in @p unit for an absolute limit (else the caliber, the default) and types the
/// value in that unit into @p spinBox.
[[nodiscard]] testing::AssertionResult setLimit(QCheckBox& box, const UnitSpinBox& spinBox,
                                                UnitSelector& unit, double value, bool absolute)
{
    setTicked(box, !std::isnan(value));
    if (std::isnan(value))
    {
        return testing::AssertionSuccess();
    }
    if (absolute)
    {
        const Unit* const metres = unit.getUnitGroup().getUnit("m");
        if (metres == nullptr)
        {
            return testing::AssertionFailure() << "the stability units have no metres";
        }
        unit.setSelectedUnit(*metres);
    }
    static_cast<void>(Gui::Test::enterText(spinBox, Strings::javaDoubleToString(value)));
    const DoubleBinding& binding = *spinBox.binding();
    const double         typed   = binding.getCurrentUnit().toUnit(binding.value());
    if (typed != value)
    {
        return testing::AssertionFailure() << "the limit is " << typed << ", not " << value;
    }
    return testing::AssertionSuccess();
}

// ==================================================================================== the goldens

/// The golden case @p name (a test failure and nullopt when it cannot be read).
[[nodiscard]] std::optional<GoldenOptimizerCase> goldenCase(std::string_view name)
{
    Result<GoldenOptimizerCase> golden = QtRocket::Test::loadGoldenOptimizerCase(name);
    if (!golden.has_value())
    {
        ADD_FAILURE() << "the optimizer golden " << name << ": " << golden.error().message;
        return std::nullopt;
    }
    return std::move(*golden);
}

/// Adds @p golden's modifiers through the tree, in order, each with the golden's range.
[[nodiscard]] testing::AssertionResult addTheGoldensModifiers(
    const GeneralOptimizationDialog& dialog, const GoldenOptimizerCase& golden)
{
    for (const QtRocket::Test::GoldenOptimizerModifier& wanted : golden.modifiers)
    {
        const RocketComponent* const component =
            QtRocket::Test::componentAtGoldenPath(dialog.workingCopy().getRocket(), wanted.path);
        if (component == nullptr)
        {
            return testing::AssertionFailure() << "no component at " << wanted.path;
        }
        const std::shared_ptr<SimulationModifier> modifier = Gui::Test::optimizationModifierOf(
            dialog.treeModel().modifiers(), *component, wanted.name);
        if (!addThroughTheTree(dialog, modifier))
        {
            return testing::AssertionFailure()
                   << wanted.component << ": " << wanted.name << " was not added";
        }
        if (modifier->getMinValue() != wanted.min || modifier->getMaxValue() != wanted.max)
        {
            return testing::AssertionFailure()
                   << wanted.component << ": " << wanted.name << " has the range ["
                   << modifier->getMinValue() << ", " << modifier->getMaxValue() << "]";
        }
    }
    return testing::AssertionSuccess();
}

/// Chooses @p golden's simulation, parameter, goal (and sought value) and required stability in
/// the dialog's widgets.
[[nodiscard]] testing::AssertionResult chooseTheGoldensOptions(
    const GeneralOptimizationDialog& dialog, const GoldenOptimizerCase& golden)
{
    const int simulation = static_cast<int>(golden.simulationIndex);
    if (dialog.simulationCombo().currentIndex() != simulation)
    {
        Gui::Test::chooseItem(dialog.simulationCombo(), simulation);
    }
    if (!chooseText(dialog.parameterCombo(), golden.parameterName))
    {
        return testing::AssertionFailure() << "no parameter " << golden.parameterName;
    }
    const int goal = static_cast<int>(golden.goal);
    if (dialog.goalCombo().currentIndex() != goal)
    {
        Gui::Test::chooseItem(dialog.goalCombo(), goal);
    }
    if (golden.goal == QtRocket::Test::GoldenOptimizerGoal::SEEK)
    {
        const Unit& unit = dialog.seekSpinBox().binding()->getCurrentUnit();
        static_cast<void>(Gui::Test::enterText(
            dialog.seekSpinBox(), Strings::javaDoubleToString(unit.toUnit(golden.seekValue))));
    }
    const QtRocket::Test::GoldenOptimizerDomain& domain  = golden.domain;
    const double                                 nan     = std::numeric_limits<double>::quiet_NaN();
    const double                                 minimum = domain.stability ? domain.minimum : nan;
    const double                                 maximum = domain.stability ? domain.maximum : nan;
    const testing::AssertionResult               limits =
        setLimit(dialog.minimumStabilityBox(), dialog.minimumStabilitySpinBox(),
                 dialog.minimumStabilityUnitSelector(), minimum, domain.minAbsolute);
    if (!limits)
    {
        return testing::AssertionFailure() << limits.message();
    }
    return setLimit(dialog.maximumStabilityBox(), dialog.maximumStabilitySpinBox(),
                    dialog.maximumStabilityUnitSelector(), maximum, domain.maxAbsolute);
}

/// What the dialog shows once a run of @p golden ended: the status, the history, the path, the
/// toggle, the buttons, and the best value (the parameter's value at the optimum).
[[nodiscard]] testing::AssertionResult showsTheEndOf(const GeneralOptimizationDialog& dialog,
                                                     const GoldenOptimizerCase&       golden,
                                                     const RunRecord&                 record)
{
    const std::size_t steps = golden.steps.size();
    if (dialog.isRunning() || dialog.worker() != nullptr ||
        dialog.startButton().text() != GeneralOptimizationDialog::startText() ||
        dialog.startButton().isChecked())
    {
        return testing::AssertionFailure() << "the run is not over";
    }
    if (dialog.stepCount() != static_cast<int>(steps) ||
        dialog.stepCountLabel().text() != QString::number(steps) ||
        dialog.evaluationCount() != static_cast<int>(golden.evaluations.size()) ||
        dialog.evaluationHistory().size() != golden.evaluations.size() ||
        dialog.optimizationPath().size() != steps + 1)
    {
        return testing::AssertionFailure()
               << "the counters: " << dialog.stepCount() << " steps, " << dialog.evaluationCount()
               << " evaluations, " << dialog.optimizationPath().size() << " points";
    }
    if (record.steps.empty() || dialog.stepSize() != record.steps.back().stepSize)
    {
        return testing::AssertionFailure() << "the step size is " << dialog.stepSize();
    }
    if (!dialog.plotButton().isEnabled() || !dialog.saveButton().isEnabled())
    {
        return testing::AssertionFailure() << "Plot path or Save path is disabled";
    }
    if (record.startEnabledAtDone ||
        record.startTextAtDone != GeneralOptimizationDialog::startText())
    {
        return testing::AssertionFailure() << "the toggle was not locked as the run ended";
    }
    return testing::AssertionSuccess();
}

/// Drives @p golden through the widgets of a dialog over its example and compares its run with
/// OpenRocket's.
[[nodiscard]] testing::AssertionResult drivesTheGoldenThroughTheWidgets(std::string_view name)
{
    const std::optional<GoldenOptimizerCase> golden = goldenCase(name);
    if (!golden.has_value())
    {
        return testing::AssertionFailure() << "no case " << name;
    }
    const DialogSetup setup(golden->example);
    if (!setup.ready())
    {
        return testing::AssertionFailure() << golden->example << " did not load";
    }
    const GeneralOptimizationDialog& dialog = setup.dialog();
    if (const testing::AssertionResult added = addTheGoldensModifiers(dialog, *golden); !added)
    {
        return testing::AssertionFailure() << added.message();
    }
    if (const testing::AssertionResult chosen = chooseTheGoldensOptions(dialog, *golden); !chosen)
    {
        return testing::AssertionFailure() << chosen.message();
    }
    RunRecord record;
    if (!startAndHear(dialog, record) || !runToTheEnd(record))
    {
        return testing::AssertionFailure() << name << " did not end";
    }
    if (!setup.executor().submittedJobs().empty())
    {
        return testing::AssertionFailure() << "a stability goal flew";
    }
    const std::vector<std::string> differences =
        QtRocket::Test::goldenOptimizerDifferences(*golden, record.run);
    if (!differences.empty())
    {
        testing::AssertionResult failure = testing::AssertionFailure();
        failure << name << "'s path differs from OpenRocket's in " << differences.size()
                << " ways:";
        for (const std::string& difference : differences)
        {
            failure << "\n  " << difference;
        }
        return failure;
    }
    return showsTheEndOf(dialog, *golden, record);
}

/// The dialog over @p file against the pins' walk before a modifier is added: the title, the
/// modality and the widgets, but for the goal's tool tip (OpenRocket bug 168).
void expectTheWalkOfThePins(std::string_view file)
{
    const Result<QtRocket::Test::OptimizerPins>& pins = QtRocket::Test::optimizerPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const QtRocket::Test::OptimizerDialogPin* const pin = pins->dialog(file);
    ASSERT_NE(pin, nullptr) << file;
    const DialogSetup setup(file);
    ASSERT_TRUE(setup.ready());
    EXPECT_EQ(QtStrings::toUtf8(setup.dialog().windowTitle()), pin->title);
    EXPECT_EQ(setup.dialog().isModal(), pin->modal);
    Gui::Test::expectSameLines(
        Gui::Test::optimizationDialogWalk(setup.dialog()),
        Gui::Test::replacedIn(Gui::Test::optimizationPinWalk(pin->before.walk), kJavasGoalTip,
                              kQtRocketsGoalTip, 2));
}

TEST_F(GeneralOptimizationDialogGolden, OverASimpleModelRocketIsOpenRocketsBeforeAnAdd)
{
    expectTheWalkOfThePins(kSimpleModelRocket);
}

TEST_F(GeneralOptimizationDialogGolden, OverTheTwoStageHighPowerRocketIsOpenRocketsBeforeAnAdd)
{
    expectTheWalkOfThePins("Two stage high power rocket.ork");
}

TEST_F(GeneralOptimizationDialogGolden, OverThePodsIsOpenRocketsBeforeAnAdd)
{
    expectTheWalkOfThePins("Pods--airframes and winglets.ork");
}

/// The first, the second and the last modifier of @p dialog's tree in pre-order (the probe's
/// choice); a test failure and none when the tree has fewer than three.
[[nodiscard]] Modifiers probesChoiceIn(const GeneralOptimizationDialog& dialog)
{
    const SimulationModifierTreeModel& model = dialog.treeModel();
    const std::vector<QModelIndex>     nodes = model.modifierIndexes();
    if (nodes.size() < 3)
    {
        ADD_FAILURE() << "fewer than three modifiers";
        return {};
    }
    return {model.modifierAt(nodes.at(0)), model.modifierAt(nodes.at(1)),
            model.modifierAt(nodes.at(nodes.size() - 1))};
}

/// The texts of the Parameter column of @p dialog's table, in its order.
[[nodiscard]] std::vector<std::string> parameterTextsOf(const GeneralOptimizationDialog& dialog)
{
    const ParameterSelectionTableModel& table = dialog.tableModel();
    std::vector<std::string>            texts;
    for (int row = 0; row < table.rowCount(); ++row)
    {
        texts.push_back(QtStrings::toUtf8(
            table.index(row, ParameterSelectionTableModel::kParameterColumn).data().toString()));
    }
    return texts;
}

/// The selected row of @p dialog's table, or nullopt.
[[nodiscard]] std::optional<int> selectedRowOf(const GeneralOptimizationDialog& dialog)
{
    const QModelIndexList rows = dialog.table().selectionModel()->selectedRows();
    return rows.size() == 1 ? std::optional<int>(rows.front().row()) : std::nullopt;
}

/// Selects the probe's three modifiers in @p dialog's tree, adds them with "Add" and selects the
/// table's first row, as OptimizerDialogProbe does.
[[nodiscard]] testing::AssertionResult addTheProbesChoice(const GeneralOptimizationDialog& dialog)
{
    const Modifiers chosen = probesChoiceIn(dialog);
    if (chosen.size() != 3)
    {
        return testing::AssertionFailure() << "no three modifiers to add";
    }
    dialog.tree().selectModifiers(chosen);
    if (!dialog.addButton().isEnabled())
    {
        return testing::AssertionFailure() << "Add is disabled with three modifiers selected";
    }
    dialog.addButton().click();
    dialog.table().selectRow(0);
    return testing::AssertionSuccess();
}

/// The dialog over @p file against the pins' walk after the probe's three modifiers were selected
/// in the tree and added with "Add", and the table's first row selected: the modifiers added, the
/// selected row and the widgets, but for the goal's tool tip (OpenRocket bug 168; the rows'
/// texts are SimulationModifierTreeGolden's).
void expectTheWalkOfThePinsAfterAnAdd(std::string_view file)
{
    const Result<QtRocket::Test::OptimizerPins>& pins = QtRocket::Test::optimizerPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const QtRocket::Test::OptimizerDialogPin* const pin = pins->dialog(file);
    ASSERT_NE(pin, nullptr) << file;
    const DialogSetup setup(file);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(addTheProbesChoice(dialog));
    EXPECT_EQ(parameterTextsOf(dialog), pin->after.added);
    EXPECT_EQ(selectedRowOf(dialog), pin->after.selectedRow);
    Gui::Test::expectSameLines(
        Gui::Test::optimizationDialogWalk(dialog),
        Gui::Test::replacedIn(Gui::Test::optimizationPinWalk(pin->after.walk), kJavasGoalTip,
                              kQtRocketsGoalTip, 2));
}

TEST_F(GeneralOptimizationDialogGolden, OverASimpleModelRocketIsOpenRocketsAfterAnAdd)
{
    expectTheWalkOfThePinsAfterAnAdd(kSimpleModelRocket);
}

TEST_F(GeneralOptimizationDialogGolden, OverTheTwoStageHighPowerRocketIsOpenRocketsAfterAnAdd)
{
    expectTheWalkOfThePinsAfterAnAdd("Two stage high power rocket.ork");
}

TEST_F(GeneralOptimizationDialogGolden, OverThePodsIsOpenRocketsAfterAnAdd)
{
    expectTheWalkOfThePinsAfterAnAdd("Pods--airframes and winglets.ork");
}

TEST_F(GeneralOptimizationDialogGolden, AGoldenSectionStabilityRunThroughTheWidgetsIsOpenRockets)
{
    // The fin height for 2 calibers, at least 1 (the default limit).
    EXPECT_TRUE(drivesTheGoldenThroughTheWidgets("seek-2-cal-fin-height"));
}

TEST_F(GeneralOptimizationDialogGolden, AMultidirectionalStabilityRunThroughTheWidgetsIsOpenRockets)
{
    // Two modifiers: the multidirectional search.
    EXPECT_TRUE(drivesTheGoldenThroughTheWidgets("seek-2-cal-fin-height-nose-length"));
}

TEST_F(GeneralOptimizationDialogGolden, AnAbsoluteStabilityRunThroughTheWidgetsIsOpenRockets)
{
    // Stability (cm) minimized within 20 to 50 cm: both limits ticked, in metres.
    EXPECT_TRUE(drivesTheGoldenThroughTheWidgets("minimize-cm-two-stage"));
}

// ====================================================================================== the dialog

TEST_F(GeneralOptimizationDialogTest, ADesignWithoutSimulationsGetsOpenRocketsMessageAndNoDialog)
{
    // checkExistingSimulations(): an information and no dialog.
    Gui::Test::TestGuiServices                services;
    const std::unique_ptr<OpenRocketDocument> design = OpenRocketDocumentFactory::createNewRocket();
    QWidget                                   window;
    EXPECT_EQ(GeneralOptimizationDialog::showDialog(*design, services.services(), window), nullptr);
    ASSERT_EQ(services.prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = services.prompts().prompts().front();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("No simulations"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("INFORMATION"),
                           QStringLiteral("No simulations created yet to optimize")}));
    EXPECT_TRUE(window.findChildren<GeneralOptimizationDialog*>().isEmpty());
    // The dialog itself refuses such a design.
    EXPECT_THROW(
        static_cast<void>(GeneralOptimizationDialog(*design, services.services(), nullptr)),
        BugError);
}

/// The combo box's text of "Simulation 1" with the configuration @p configuration.
[[nodiscard]] QString nameOfSimulation1(const char* configuration)
{
    return GeneralOptimizationDialog::simulationName(QStringLiteral("Simulation 1"),
                                                     QString::fromUtf8(configuration));
}

TEST_F(GeneralOptimizationDialogTest, NamesASimulationWithItsConfigurationAsOpenRocketDoes)
{
    // createSimulationName(): parentheses unless the configuration's name is in brackets or
    // parentheses already (Java's "^[\\[\\(].*[\\]\\)]$").
    EXPECT_EQ(nameOfSimulation1("[A8-3]"), QStringLiteral("Simulation 1 [A8-3]"));
    EXPECT_EQ(nameOfSimulation1("(A8-3)"), QStringLiteral("Simulation 1 (A8-3)"));
    EXPECT_EQ(nameOfSimulation1("[A8-3)"), QStringLiteral("Simulation 1 [A8-3)"));
    EXPECT_EQ(nameOfSimulation1("A8-3"), QStringLiteral("Simulation 1 (A8-3)"));
    EXPECT_EQ(nameOfSimulation1("[A8-3"), QStringLiteral("Simulation 1 ([A8-3)"));
    EXPECT_EQ(nameOfSimulation1("["), QStringLiteral("Simulation 1 ([)"));
    EXPECT_EQ(nameOfSimulation1("[]"), QStringLiteral("Simulation 1 []"));
    EXPECT_EQ(nameOfSimulation1("[a\nb]"), QStringLiteral("Simulation 1 ([a\nb])"));
    EXPECT_EQ(nameOfSimulation1(""), QStringLiteral("Simulation 1 ()"));
}

TEST_F(GeneralOptimizationDialogTest, AddDeleteAndDeleteAllFollowTheSelections)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    EXPECT_FALSE(dialog.addButton().isEnabled());
    EXPECT_FALSE(dialog.removeButton().isEnabled());
    EXPECT_FALSE(dialog.removeAllButton().isEnabled());

    // A modifier selected in the tree enables Add; added, it disables it again.
    const std::shared_ptr<SimulationModifier> length = treeModifier(dialog, "Nose cone", "Length");
    ASSERT_NE(length, nullptr);
    dialog.tree().selectModifiers(std::span(&length, 1));
    EXPECT_TRUE(dialog.addButton().isEnabled());
    dialog.addButton().click();
    EXPECT_EQ(dialog.tableModel().modifiers(), Modifiers{length});
    EXPECT_FALSE(dialog.addButton().isEnabled());
    EXPECT_TRUE(dialog.removeAllButton().isEnabled());
    EXPECT_FALSE(dialog.removeButton().isEnabled());
    EXPECT_TRUE(dialog.description().description().isEmpty());

    // A row selected enables Delete and shows its description.
    dialog.table().selectRow(0);
    EXPECT_TRUE(dialog.removeButton().isEnabled());
    EXPECT_EQ(dialog.description().description(), OptimizationText::modifierDescription(*length));
    dialog.removeButton().click();
    EXPECT_TRUE(dialog.tableModel().modifiers().empty());
    EXPECT_FALSE(dialog.removeButton().isEnabled());
    EXPECT_FALSE(dialog.removeAllButton().isEnabled());

    // A double-click with one modifier selected adds it (the tree's request); Delete all empties
    // the table.
    const std::shared_ptr<SimulationModifier> height =
        treeModifier(dialog, "Trapezoidal fin set", "Height");
    ASSERT_NE(height, nullptr);
    Q_EMIT dialog.tree().addRequested(Modifiers{height});
    EXPECT_TRUE(addThroughTheTree(dialog, length));
    EXPECT_EQ(dialog.tableModel().modifiers(), (Modifiers{height, length}));
    dialog.removeAllButton().click();
    EXPECT_TRUE(dialog.tableModel().modifiers().empty());
    EXPECT_FALSE(dialog.removeAllButton().isEnabled());
}

TEST_F(GeneralOptimizationDialogTest, TheSoughtValueShowsForSeekAndFollowsTheParameter)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    EXPECT_EQ(dialog.selectedGoal(), GeneralOptimizationDialog::Goal::MAXIMIZE);
    EXPECT_FALSE(dialog.seekSpinBox().isVisibleTo(&dialog));
    EXPECT_FALSE(dialog.seekUnitSelector().isVisibleTo(&dialog));

    Gui::Test::chooseItem(dialog.goalCombo(), 2);
    EXPECT_EQ(dialog.selectedGoal(), GeneralOptimizationDialog::Goal::SEEK);
    EXPECT_TRUE(dialog.seekSpinBox().isVisibleTo(&dialog));
    EXPECT_TRUE(dialog.seekUnitSelector().isVisibleTo(&dialog));
    EXPECT_EQ(dialog.seekUnitSelector().getSelectedUnit().getUnit(), "m");
    EXPECT_TRUE(Gui::Test::enterText(dialog.seekSpinBox(), "100"));
    EXPECT_EQ(dialog.seekSpinBox().binding()->value(), 100.0);

    // Another parameter: the sought value is 0 in its unit group, and the best value's unit too.
    ASSERT_TRUE(chooseText(dialog.parameterCombo(), "Maximum velocity"));
    EXPECT_EQ(dialog.seekSpinBox().binding()->value(), 0.0);
    EXPECT_EQ(dialog.seekUnitSelector().getSelectedUnit().getUnit(), "m/s");
    EXPECT_EQ(dialog.bestValueUnit().getUnit(), "m/s");
    EXPECT_EQ(dialog.bestValueLabel().text(), QStringLiteral("N/A"));
}

TEST_F(GeneralOptimizationDialogTest, StartWithoutAModifierShowsOpenRocketsErrorAndStaysStopped)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    dialog.startButton().click();
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_EQ(dialog.worker(), nullptr);
    EXPECT_FALSE(dialog.startButton().isChecked());
    EXPECT_EQ(dialog.startButton().text(), GeneralOptimizationDialog::startText());
    ASSERT_EQ(setup.prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = setup.prompts().prompts().front();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Select optimization parameters"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("First select some parameters to optimize from the "
                                          "available parameters.")}));
}

/// Whether the dialog that showDialog() shows over @p window for @p design with @p services, whose
/// prompts are @p prompts, is left alone by Start without a chosen modifier when the message
/// "Select optimization parameters" closes it (its window closed during the message's event loop,
/// the deletion delivered there): it is gone, and nothing touched it after (AddressSanitizer).
[[nodiscard]] testing::AssertionResult isLeftAloneWhenClosedDuringStartsMessage(
    OpenRocketDocument& design, const GuiServices& services, Gui::Test::HookedUserPrompts& prompts,
    QWidget& window)
{
    GeneralOptimizationDialog* const shown =
        GeneralOptimizationDialog::showDialog(design, services, window);
    if (shown == nullptr)
    {
        return testing::AssertionFailure() << "no dialog";
    }
    const QPointer<GeneralOptimizationDialog> alive(shown);
    prompts.beforeNextMessage([shown] {
        static_cast<void>(shown->close());
        deliverTheDeletions();
    });
    shown->startButton().click();
    if (!alive.isNull())
    {
        return testing::AssertionFailure() << "the dialog is still there";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogTest, ADialogClosedDuringTheMessageOfStartIsLeftAlone)
{
    const Gui::Test::TestGuiServices          services;
    Gui::Test::HookedUserPrompts              prompts;
    const GuiServices                         hooked = services.services().withPrompts(prompts);
    const std::unique_ptr<OpenRocketDocument> design =
        Gui::Test::loadOptimizationDesign(kSimpleModelRocket);
    ASSERT_NE(design, nullptr);
    QWidget window;
    EXPECT_TRUE(isLeftAloneWhenClosedDuringStartsMessage(*design, hooked, prompts, window));
    ASSERT_EQ(prompts.scripted().prompts().size(), 1U);
    EXPECT_EQ(prompts.scripted().prompts().front().title,
              QStringLiteral("Select optimization parameters"));
}

/// The widgets a run disables (Java's disableComponents), in no order.
[[nodiscard]] std::vector<const QWidget*> disabledByARun(const GeneralOptimizationDialog& dialog)
{
    return {&dialog.table(),
            &dialog.description(),
            &dialog.tree(),
            &dialog.addButton(),
            &dialog.removeButton(),
            &dialog.removeAllButton(),
            &dialog.simulationCombo(),
            &dialog.parameterCombo(),
            &dialog.goalCombo(),
            &dialog.minimumStabilityBox(),
            &dialog.minimumStabilitySpinBox(),
            &dialog.minimumStabilityUnitSelector(),
            &dialog.maximumStabilityBox(),
            &dialog.plotButton(),
            &dialog.saveButton(),
            &dialog.applyButton(),
            &dialog.resetButton()};
}

/// The widgets of @p dialog that a run disables and are enabled now; empty while a run goes on.
[[nodiscard]] std::vector<std::string> enabledDuringARun(const GeneralOptimizationDialog& dialog)
{
    std::vector<std::string> enabled;
    for (const QWidget* const widget : disabledByARun(dialog))
    {
        if (widget->isEnabled())
        {
            enabled.push_back(QtStrings::toUtf8(widget->objectName()));
        }
    }
    return enabled;
}

/// The widgets of @p dialog that a run disables and are disabled now.
[[nodiscard]] std::vector<std::string> disabledAfterARun(const GeneralOptimizationDialog& dialog)
{
    std::vector<std::string> disabled;
    for (const QWidget* const widget : disabledByARun(dialog))
    {
        if (!widget->isEnabled())
        {
            disabled.push_back(QtStrings::toUtf8(widget->objectName()));
        }
    }
    return disabled;
}

/// Sets @p dialog up for the golden section search of the fin height towards 2 calibers (the
/// golden "seek-2-cal-fin-height", no flight).
[[nodiscard]] bool setUpAFinHeightSeek(const GeneralOptimizationDialog& dialog)
{
    if (!addThroughTheTree(dialog, treeModifier(dialog, "Trapezoidal fin set", "Height")) ||
        !chooseText(dialog.parameterCombo(), "Stability (cal)"))
    {
        return false;
    }
    Gui::Test::chooseItem(dialog.goalCombo(), 2);
    return Gui::Test::enterText(dialog.seekSpinBox(), "2");
}

TEST_F(GeneralOptimizationDialogTest, ARunDisablesTheSettingsShowsItsProgressAndLeavesTheDesign)
{
    const DialogSetup setup(kSimpleModelRocket, true);
    ASSERT_TRUE(setup.ready());
    GeneralOptimizationDialog& dialog = setup.dialog();
    // Java's intervals: the hand-overs every 500 ms, the toggle locked for 750 ms.
    EXPECT_EQ(dialog.purgeInterval(), OptimizationWorker::kPurgeInterval);
    EXPECT_EQ(dialog.startLockInterval(), std::chrono::milliseconds{750});
    dialog.setPurgeInterval(std::chrono::milliseconds{0});
    dialog.setStartLockInterval(std::chrono::milliseconds{0});
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    const bool  savedBefore  = setup.design().isSaved();
    const ModId rocketBefore = setup.design().getRocket().getModId();

    RunRecord record;
    ASSERT_TRUE(startAndHear(dialog, record));
    EXPECT_TRUE(dialog.isRunning());
    EXPECT_TRUE(dialog.startButton().isChecked());
    EXPECT_EQ(dialog.startButton().text(), GeneralOptimizationDialog::stopText());
    EXPECT_TRUE(dialog.startButton().isEnabled());
    EXPECT_TRUE(dialog.closeButton().isEnabled());
    EXPECT_EQ(enabledDuringARun(dialog), std::vector<std::string>{});
    EXPECT_EQ(dialog.stepCountLabel().text(), QStringLiteral("0"));
    EXPECT_EQ(dialog.stepSizeLabel().text(), QStringLiteral("50 %"));

    ASSERT_TRUE(runToTheEnd(record));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_FALSE(record.startEnabledAtDone);
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_EQ(dialog.stepCountLabel().text(), QStringLiteral("11"));
    EXPECT_EQ(dialog.evaluationCountLabel().text(), QStringLiteral("14"));
    // The best value: the parameter's value at the newest point, in the sought value's unit.
    ASSERT_TRUE(record.run.optimum.has_value());
    EXPECT_EQ(dialog.bestValueUnit().getUnit(), "cal");
    EXPECT_FALSE(std::isnan(dialog.bestValue()));
    EXPECT_EQ(dialog.bestValueLabel().text(),
              QtStrings::fromUtf8(dialog.bestValueUnit().toStringUnit(dialog.bestValue())));
    // The working copy follows the optimum, the design not.
    const SimulationModifier& height = *dialog.tableModel().modifiers().front();
    const Result<double>      scaled = height.getCurrentScaledValue(dialog.selectedSimulation());
    ASSERT_TRUE(scaled.has_value());
    EXPECT_NEAR(*scaled, firstOptimumCoordinate(record), 1e-12);
    EXPECT_EQ(setup.design().isSaved(), savedBefore);
    EXPECT_EQ(setup.design().getRocket().getModId(), rocketBefore);
    // Everything enabled again but Add (the tree's selection is chosen) and Delete (no row
    // selected), and the toggle until the lock's end.
    EXPECT_EQ(disabledAfterARun(dialog), (std::vector<std::string>{"addButton", "removeButton"}));
    EXPECT_FALSE(dialog.startButton().isEnabled());
    EXPECT_TRUE(turnUntilStartEnabled(dialog));
}

/// Sets @p setup's dialog up for a flight goal ("Apogee altitude" of the nose cone's length,
/// maximized, the defaults) whose flights wait on the tests' executor, and starts it until a flight
/// was submitted.
[[nodiscard]] bool startAFlightRun(DialogSetup& setup, RunRecord& record)
{
    setup.executor().setMode(Mode::STEPPED);
    const GeneralOptimizationDialog& dialog = setup.dialog();
    return addThroughTheTree(dialog, treeModifier(dialog, "Nose cone", "Length")) &&
           startAndHear(dialog, record) && turnUntilAFlightIsSubmitted(setup.executor());
}

/// Whether every flight @p executor was given is no longer pending, abandoned (none flew).
[[nodiscard]] testing::AssertionResult everyFlightWasAbandoned(
    const ManualSimulationExecutor& executor)
{
    for (const ManualSimulationExecutor::SubmittedJob& job : executor.submittedJobs())
    {
        if (executor.isPending(job.id))
        {
            return testing::AssertionFailure() << "a flight is pending";
        }
    }
    if (executor.abandonedJobs().size() != executor.submittedJobs().size())
    {
        return testing::AssertionFailure()
               << executor.abandonedJobs().size() << " of " << executor.submittedJobs().size()
               << " flights were abandoned";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogTest, StopStopsTheWorkerAndTheToggleWaitsForItsEnd)
{
    // Java's stopOptimization() in two phases: the worker interrupted, then, once it is done, the
    // toggle reset and locked.
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    RunRecord                        record;
    ASSERT_TRUE(startAFlightRun(setup, record));
    dialog.startButton().click();
    EXPECT_TRUE(dialog.isRunning());
    EXPECT_EQ(dialog.worker(), nullptr);
    EXPECT_FALSE(dialog.startButton().isChecked());
    EXPECT_EQ(dialog.startButton().text(), GeneralOptimizationDialog::stopText());
    EXPECT_TRUE(everyFlightWasAbandoned(setup.executor()));

    ASSERT_TRUE(runToTheEnd(record));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_EQ(dialog.startButton().text(), GeneralOptimizationDialog::startText());
    EXPECT_FALSE(record.startEnabledAtDone);
    EXPECT_TRUE(turnUntilStartEnabled(dialog));
    EXPECT_TRUE(setup.prompts().prompts().empty());
}

TEST_F(GeneralOptimizationDialogTest, ASecondClickBeforeTheWorkerIsDoneResetsTheToggleAtOnce)
{
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    RunRecord                        record;
    ASSERT_TRUE(startAFlightRun(setup, record));
    dialog.startButton().click();
    dialog.startButton().click();
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_EQ(dialog.startButton().text(), GeneralOptimizationDialog::startText());
    EXPECT_FALSE(dialog.startButton().isChecked());
    // The stopped worker's end locks the toggle all the same.
    ASSERT_TRUE(runToTheEnd(record));
    EXPECT_FALSE(record.startEnabledAtDone);
    EXPECT_TRUE(turnUntilStartEnabled(dialog));
}

TEST_F(GeneralOptimizationDialogTest, AStoppedRunsLastHandOverStaysOutOfTheNextRun)
{
    // A stopped worker done only after the toggle started a new run (Stop, then the toggle twice
    // before its end): what it held back and hands over at its end is not the new run's (Java's
    // dialog added it to the new run's history and path).
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    GeneralOptimizationDialog& dialog = setup.dialog();
    // Every hand-over but the first of a run waits for its end.
    dialog.setPurgeInterval(std::chrono::hours{1});
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    RunRecord stopped;
    ASSERT_TRUE(startAndHear(dialog, stopped));
    processTurns(6);
    const std::size_t heardBeforeTheStop = stopped.heard.size();
    dialog.startButton().click();
    dialog.startButton().click();
    RunRecord next;
    ASSERT_TRUE(startAndHear(dialog, next));
    ASSERT_TRUE(runToTheEnd(next));
    ASSERT_EQ(stopped.doneCount, 1);
    EXPECT_GT(stopped.heard.size(), heardBeforeTheStop);
    // The history, the path and the counters are the new run's alone: the whole golden run.
    EXPECT_EQ(dialog.evaluationCount(), static_cast<int>(next.heard.size()));
    EXPECT_EQ(dialog.stepCount(), static_cast<int>(next.steps.size()));
    EXPECT_EQ(dialog.optimizationPath().size(), next.steps.size() + 1);
    EXPECT_EQ(dialog.evaluationHistory().size(), kFinHeightSeekEvaluations);
    EXPECT_EQ(dialog.stepCountLabel().text(), QStringLiteral("11"));
    EXPECT_EQ(dialog.evaluationCountLabel().text(), QStringLiteral("14"));
    EXPECT_FALSE(dialog.isRunning());
}

TEST_F(GeneralOptimizationDialogTest, AFailedRunShowsOpenRocketsMessage)
{
    // A modifier of a component the design does not have: its current value cannot be read.
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    const auto                       stray  = std::make_shared<ComponentModifier>(
        SimulationModifierDefinitions::forKind(ComponentKind::NOSE_CONE).front(), Uuid::random());
    dialog.tableModel().addModifiers(Modifiers{stray});
    RunRecord record;
    ASSERT_TRUE(startAndHear(dialog, record));
    ASSERT_TRUE(runToTheEnd(record));
    ASSERT_TRUE(record.error.has_value());
    EXPECT_FALSE(dialog.isRunning());
    ASSERT_EQ(setup.prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = setup.prompts().prompts().front();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Optimization failed"));
    EXPECT_EQ(message.texts, (QStringList{QStringLiteral("ERROR"),
                                          QStringLiteral("The optimization failed to run:"),
                                          errorMessageOf(record)}));
}

/// Whether closing @p setup's dialog, shown, during a flight run in the way @p close does stops the
/// run (OpenRocket bug 160): every flight abandoned, the dialog closed without a worker, nothing
/// submitted or shown again.
[[nodiscard]] testing::AssertionResult closingStopsTheRun(
    DialogSetup& setup, const std::function<void(GeneralOptimizationDialog&)>& close)
{
    GeneralOptimizationDialog& dialog = setup.dialog();
    dialog.layout()->activate();
    dialog.show();
    RunRecord record;
    if (!startAFlightRun(setup, record))
    {
        return testing::AssertionFailure() << "no flight waits";
    }
    const std::size_t submitted = setup.executor().submittedJobs().size();
    close(dialog);
    if (!dialog.isClosed() || dialog.isVisible() || dialog.worker() != nullptr)
    {
        return testing::AssertionFailure() << "the dialog is open, or has a worker";
    }
    if (!everyFlightWasAbandoned(setup.executor()))
    {
        return testing::AssertionFailure() << "a flight was not abandoned";
    }
    processTurns(10);
    if (setup.executor().submittedJobs().size() != submitted)
    {
        return testing::AssertionFailure() << "a flight was submitted after the close";
    }
    if (!setup.prompts().prompts().empty())
    {
        return testing::AssertionFailure() << "something was shown";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogTest, EscapeDuringARunStopsIt)
{
    // OpenRocket bug 160: Java's Escape disposes the dialog and leaves its run going.
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    EXPECT_TRUE(closingStopsTheRun(setup, [](GeneralOptimizationDialog& dialog) {
        QTest::keyClick(&dialog, Qt::Key_Escape);
    }));
}

TEST_F(GeneralOptimizationDialogTest, TheCloseButtonOfTheWindowDuringARunStopsIt)
{
    // OpenRocket bug 160: Java's window close button disposes the dialog and leaves its run going.
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    EXPECT_TRUE(closingStopsTheRun(
        setup, [](GeneralOptimizationDialog& dialog) { static_cast<void>(dialog.close()); }));
}

TEST_F(GeneralOptimizationDialogTest, CloseDuringARunStopsIt)
{
    // As in OpenRocket (Close stops, then disposes).
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    EXPECT_TRUE(closingStopsTheRun(
        setup, [](const GeneralOptimizationDialog& dialog) { dialog.closeButton().click(); }));
}

/// Runs @p dialog's settings to the end; whether the run ended with a history.
[[nodiscard]] bool runWithAHistory(const GeneralOptimizationDialog& dialog)
{
    RunRecord record;
    return startAndHear(dialog, record) && runToTheEnd(record) &&
           !dialog.evaluationHistory().empty() && dialog.saveButton().isEnabled() &&
           turnUntilStartEnabled(dialog);
}

/// Whether @p dialog's history was cleared: no evaluation, no path, the counters at 0, Plot path
/// and Save path disabled.
[[nodiscard]] testing::AssertionResult hasNoHistory(const GeneralOptimizationDialog& dialog)
{
    if (!dialog.evaluationHistory().empty() || !dialog.optimizationPath().empty() ||
        dialog.stepCount() != 0 || dialog.evaluationCount() != 0 ||
        dialog.stepCountLabel().text() != QStringLiteral("0") ||
        dialog.bestValueLabel().text() != QStringLiteral("N/A"))
    {
        return testing::AssertionFailure() << "the history is there";
    }
    if (dialog.plotButton().isEnabled() || dialog.saveButton().isEnabled())
    {
        return testing::AssertionFailure() << "Plot path or Save path is enabled";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogTest, TickingAStabilityLimitClearsTheHistory)
{
    // OpenRocket bug 164: a run without a stability limit, then "Minimum stability:" ticked. Java
    // keeps the evaluations without a stability, and Save path then throws (NullPointerException).
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    setTicked(dialog.minimumStabilityBox(), false);
    ASSERT_TRUE(runWithAHistory(dialog));
    EXPECT_FALSE(dialog.evaluationHistory().front().domainReference.has_value());
    setTicked(dialog.minimumStabilityBox(), true);
    EXPECT_TRUE(hasNoHistory(dialog));

    // And unticking it, after another run.
    ASSERT_TRUE(runWithAHistory(dialog));
    setTicked(dialog.minimumStabilityBox(), false);
    EXPECT_TRUE(hasNoHistory(dialog));
}

TEST_F(GeneralOptimizationDialogTest, AChangedRangeClearsTheHistory)
{
    // OpenRocket bug 164: Java's Minimum and Maximum leave the history of other ranges.
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    ASSERT_TRUE(runWithAHistory(dialog));
    ParameterSelectionTableModel& table = dialog.tableModel();
    EXPECT_TRUE(
        table.setData(table.index(0, ParameterSelectionTableModel::kMinColumn), 2.0, Qt::EditRole));
    EXPECT_TRUE(hasNoHistory(dialog));

    ASSERT_TRUE(runWithAHistory(dialog));
    EXPECT_TRUE(
        table.setData(table.index(0, ParameterSelectionTableModel::kMaxColumn), 5.0, Qt::EditRole));
    EXPECT_TRUE(hasNoHistory(dialog));
}

TEST_F(GeneralOptimizationDialogTest, TheGoalsToolTipIsItsOwnText)
{
    // OpenRocket bug 168: Java's tool tip is the label's text, "Optimization goal:".
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    EXPECT_EQ(dialog.goalLabel().text(), QStringLiteral("Optimization goal:"));
    EXPECT_EQ(dialog.goalLabel().toolTip(), QStringLiteral("Select the goal of the optimization"));
    EXPECT_EQ(dialog.goalCombo().toolTip(), QStringLiteral("Select the goal of the optimization"));
}

TEST_F(GeneralOptimizationDialogTest, TheSettingsClearTheHistory)
{
    // Java's clearHistory() of the simulation, the parameter, the goal, the sought value and the
    // stability limits.
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    ASSERT_TRUE(runWithAHistory(dialog));
    EXPECT_TRUE(Gui::Test::enterText(dialog.seekSpinBox(), "2.5"));
    EXPECT_TRUE(hasNoHistory(dialog));
    ASSERT_TRUE(runWithAHistory(dialog));
    EXPECT_TRUE(Gui::Test::enterText(dialog.minimumStabilitySpinBox(), "1.5"));
    EXPECT_TRUE(hasNoHistory(dialog));
    ASSERT_TRUE(runWithAHistory(dialog));
    Gui::Test::chooseItem(dialog.simulationCombo(), 1);
    EXPECT_TRUE(hasNoHistory(dialog));
}

// =================================================================================== the results

/// The plot dialog that Plot path showed over @p dialog (a test failure and null unless there is
/// exactly one), its readout silenced.
[[nodiscard]] OptimizationPlotDialog* plotShownBy(const GeneralOptimizationDialog& dialog)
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

/// How many evaluations of @p dialog's history lie inside the domain (have the parameter's value).
[[nodiscard]] std::size_t evaluationsInTheDomain(const GeneralOptimizationDialog& dialog)
{
    return static_cast<std::size_t>(std::ranges::count_if(
        dialog.evaluationHistory(), [](const FunctionEvaluationData& evaluation) {
            return evaluation.parameterValue.has_value();
        }));
}

/// Whether @p plot is shown as Plot path shows it: a window modal to the application.
[[nodiscard]] testing::AssertionResult isShownModal(const OptimizationPlotDialog& plot)
{
    if (!plot.isWindow() || !plot.isVisible() || plot.windowModality() != Qt::ApplicationModal)
    {
        return testing::AssertionFailure() << "the plot is not shown modal to the application";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogTest, PlotPathShowsTheResultOfAOneDimensionalRun)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    EXPECT_FALSE(dialog.plotButton().isEnabled());
    ASSERT_TRUE(runWithAHistory(dialog));
    ASSERT_TRUE(dialog.plotButton().isEnabled());
    dialog.plotButton().click();
    const OptimizationPlotDialog* const plot = plotShownBy(dialog);
    ASSERT_NE(plot, nullptr);
    EXPECT_TRUE(isShownModal(*plot));
    // The history's evaluations inside the domain, the parameter in the sought value's unit.
    const OptimizationPlotModel& model = plot->plot().model();
    EXPECT_EQ(model.getDimension(), 1U);
    EXPECT_EQ(model.getTitle(), "Optimization result");
    EXPECT_EQ(model.getXLabel(), "Trapezoidal fin set: Height / cm");
    EXPECT_EQ(model.getYLabel(), "Stability (cal) / cal");
    EXPECT_EQ(model.getPoints().size(), evaluationsInTheDomain(dialog));
    EXPECT_TRUE(model.getOptimum().has_value());
    plot->closeButton().click();
    deliverTheDeletions();
    EXPECT_TRUE(dialog.findChildren<OptimizationPlotDialog*>().isEmpty());
}

TEST_F(GeneralOptimizationDialogTest, PlotPathShowsThePathOfATwoDimensionalRun)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    ASSERT_TRUE(addThroughTheTree(dialog, treeModifier(dialog, "Nose cone", "Length")));
    ASSERT_TRUE(Gui::Test::enterText(dialog.seekSpinBox(), "2"));
    ASSERT_TRUE(runWithAHistory(dialog));
    dialog.plotButton().click();
    const OptimizationPlotDialog* const plot = plotShownBy(dialog);
    ASSERT_NE(plot, nullptr);
    EXPECT_TRUE(isShownModal(*plot));
    // The path's evaluated points and every evaluation of the history.
    const OptimizationPlotModel& model = plot->plot().model();
    EXPECT_EQ(model.getDimension(), 2U);
    EXPECT_EQ(model.getTitle(), "Optimization path");
    EXPECT_EQ(model.getXLabel(), "Trapezoidal fin set: Height / cm");
    EXPECT_EQ(model.getYLabel(), "Nose cone: Length / cm");
    EXPECT_EQ(model.getEvaluations().size(), dialog.evaluationHistory().size());
    EXPECT_FALSE(model.getPoints().empty());
    EXPECT_LE(model.getPoints().size(), dialog.optimizationPath().size());
    plot->closeButton().click();
    deliverTheDeletions();
}

/// The rows of the golden case seek-2-cal-fin-height (tests/data/goldens/analysis/optimizer/
/// seek-2-cal-fin-height.json: its 14 evaluations in their order, which the dialog's run gives
/// exactly, GeneralOptimizationDialogGolden), as OpenRocket's savePath() writes them: the fin
/// height in its unit, cm, then the stability in cal, each TextUtil.doubleToString() of the
/// golden's values (3 decimals, the trailing zeros trimmed). The stability is the domain's
/// reference and the parameter's value alike.
constexpr std::array<std::pair<std::string_view, std::string_view>, kFinHeightSeekEvaluations>
    kFinHeightSeekRows{{
        {"1.5", "1.154"},
        {"6", "3.904"},
        {"3.219", "3.426"},
        {"4.281", "3.768"},
        {"2.562", "2.968"},
        {"2.157", "2.5"},
        {"1.906", "2.095"},
        {"1.751", "1.785"},
        {"2.002", "2.263"},
        {"1.847", "1.983"},
        {"1.81", "1.91"},
        {"1.869", "2.027"},
        {"1.833", "1.956"},
        {"1.855", "2"},
    }};

/// The rows of kFinHeightSeekRows with @p separator: the fin height, the stability column when
/// @p stability (a stability box ticked), then the parameter's value.
[[nodiscard]] std::string finHeightSeekRows(std::string_view separator, bool stability)
{
    std::string text;
    for (const auto& [height, calibers] : kFinHeightSeekRows)
    {
        text.append(height).append(separator);
        if (stability)
        {
            text.append(calibers).append(separator);
        }
        text.append(calibers).append("\n");
    }
    return text;
}

/// Save path's answer: @p file with @p options.
[[nodiscard]] UserPrompts::SaveFileAnswer savePathAnswer(const std::filesystem::path& file,
                                                         const CsvOptionValues&       options)
{
    return {.file               = file,
            .directory          = file.parent_path(),
            .saveSimulationData = std::nullopt,
            .csvOptions         = options};
}

/// The CSV options of a Save path's answer: @p separator, @p comment and the header line or not.
[[nodiscard]] CsvOptionValues pathOptions(const char* separator, const char* comment, bool header)
{
    CsvOptionValues options;
    options.fieldSeparator   = QString::fromUtf8(separator);
    options.commentCharacter = QString::fromUtf8(comment);
    options.commentOptions   = {header};
    return options;
}

/// The text of the file @p file (a test failure and an empty text when it cannot be read).
[[nodiscard]] std::string textOfTheFile(const std::filesystem::path& file)
{
    const Result<std::string> text = readTextFile(file);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return *text;
}

/// Whether @p request is Save path's question (a SaveFileChooser's, the CSV options of
/// GeneralOptimizationDialog with "Include header line") with the options @p options.
[[nodiscard]] testing::AssertionResult isSavePathsQuestion(
    const UserPrompts::SaveFileRequest& request, const CsvOptionValues& options)
{
    // Named, not temporaries of the conditions (GCC's -Wdangling-pointer at -O3).
    const QStringList filters{FileNames::csvFilter(), FileNames::allFilesFilter()};
    const std::vector<UserPrompts::CsvCommentOption> header{
        {.text    = QStringLiteral("Include header line"),
         .toolTip = QStringLiteral("Include a header line as the first line containing the field "
                                   "descriptions.")}};
    // No title of its own (Java's SaveFileChooser is shown untitled): the file dialog's.
    if (!request.title.isEmpty() || request.nameFilters != filters || !request.refuseIllegalNames ||
        !request.fileName.isEmpty())
    {
        return testing::AssertionFailure() << "another file chooser";
    }
    if (request.csvBaseClassName != "GeneralOptimizationDialog" ||
        request.csvCommentOptions != header)
    {
        return testing::AssertionFailure() << "other CSV comment options";
    }
    if (request.csvOptions != options)
    {
        return testing::AssertionFailure() << "other CSV options";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogTest, SavePathWritesTheHistoryWithItsHeaderLine)
{
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    EXPECT_FALSE(dialog.saveButton().isEnabled());
    ASSERT_TRUE(runWithAHistory(dialog));
    const QtRocket::Test::TempDir directory;
    // The name without its extension: ".csv" is added (FileHelper.forceExtension()).
    setup.scriptedPrompts().answerSaveFile(
        savePathAnswer(directory.resolve("path"), pathOptions(",", "#", true)));
    dialog.saveButton().click();
    ASSERT_EQ(setup.prompts().saveFileRequests().size(), 1U);
    // The options stored for the panel, none yet: the defaults, the header line ticked.
    EXPECT_TRUE(isSavePathsQuestion(setup.prompts().saveFileRequests().front(),
                                    pathOptions(",", "#", true)));
    EXPECT_EQ(setup.prompts().prompts().size(), 1U);
    // The header line: each modifier, the stability (a stability box ticked), the parameter; then
    // OpenRocket's rows of the golden run.
    ASSERT_EQ(dialog.evaluationHistory().size(), kFinHeightSeekRows.size());
    EXPECT_EQ(textOfTheFile(directory.resolve("path.csv")),
              "#Trapezoidal fin set: Height / cm,Stability / cal,Stability (cal) / cal\n" +
                  finHeightSeekRows(",", true));
}

TEST_F(GeneralOptimizationDialogTest, SavePathWithoutItsHeaderLineWritesTheRowsAlone)
{
    DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    // No stability box ticked: no stability column.
    setTicked(dialog.minimumStabilityBox(), false);
    ASSERT_TRUE(runWithAHistory(dialog));
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.resolve("path.csv");
    ASSERT_TRUE(writeTextFile(file, "before").has_value());
    // FileHelper.confirmWrite(): the existing file is overwritten once the user agrees.
    setup.scriptedPrompts().answerSaveFile(savePathAnswer(file, pathOptions(";", "%", false)));
    setup.scriptedPrompts().answerOverwrite(true);
    dialog.saveButton().click();
    // No stability column: the golden run's evaluations, all above the limit not ticked, the same.
    ASSERT_EQ(dialog.evaluationHistory().size(), kFinHeightSeekRows.size());
    EXPECT_EQ(textOfTheFile(file), finHeightSeekRows(";", false));

    // The next Save path starts with the options stored; a file that cannot be written shows
    // FileHelper.errorWriting()'s message.
    setup.scriptedPrompts().answerSaveFile(
        savePathAnswer(directory.resolve("missing/path.csv"), pathOptions(";", "%", false)));
    dialog.saveButton().click();
    ASSERT_EQ(setup.prompts().saveFileRequests().size(), 2U);
    EXPECT_TRUE(isSavePathsQuestion(setup.prompts().saveFileRequests().back(),
                                    pathOptions(";", "%", false)));
    ASSERT_EQ(setup.prompts().prompts().size(), 4U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = setup.prompts().prompts().back();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Error writing file"));
    ASSERT_GE(message.texts.size(), 2);
    EXPECT_EQ(message.texts.at(1), QStringLiteral("An error occurred while writing to the file:"));
}

/// The value of @p modifier in @p simulation, SI (a test failure and NaN when it cannot be read).
[[nodiscard]] double siValueOf(const SimulationModifier& modifier, const Simulation& simulation)
{
    const Result<double> value = modifier.getCurrentSIValue(simulation);
    if (!value.has_value())
    {
        ADD_FAILURE() << value.error().message;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return *value;
}

/// The ids of @p component and its descendants, in pre-order.
void collectComponentIds(const RocketComponent& component, std::vector<Uuid>& ids)
{
    ids.push_back(component.getId());
    for (const auto& child : component.getChildren())
    {
        collectComponentIds(*child, ids);
    }
}

[[nodiscard]] std::vector<Uuid> componentIdsOf(const RocketComponent& rocket)
{
    std::vector<Uuid> ids;
    collectComponentIds(rocket, ids);
    return ids;
}

/// The change events a rocket fires, and those of its tree among them.
struct HeardChanges
{
    int events{0};
    int treeChanges{0};
};

/// Counts the change events of @p rocket into @p heard for as long as the connection lives.
[[nodiscard]] ComponentChangeSignal::Connection countChangesOf(Rocket& rocket, HeardChanges& heard)
{
    return rocket.addComponentChangeListener([&heard](const ComponentChangeEvent& event) {
        ++heard.events;
        heard.treeChanges += event.isTreeChange() ? 1 : 0;
    });
}

TEST_F(GeneralOptimizationDialogTest, ApplyReplacesTheDesignsRocketInOneUndoStep)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    ASSERT_TRUE(runWithAHistory(dialog));
    OpenRocketDocument&               design     = setup.design();
    const std::shared_ptr<Simulation> simulation = design.getSimulation(0);
    const SimulationModifier&         height     = *dialog.tableModel().modifiers().front();
    const double                      before     = siValueOf(height, *simulation);
    const double                      optimum    = siValueOf(height, dialog.selectedSimulation());
    ASSERT_NE(before, optimum);
    const std::vector<Uuid> ids = componentIdsOf(design.getRocket());

    HeardChanges                                  heard;
    const ComponentChangeSignal::ScopedConnection listening(
        countChangesOf(design.getRocket(), heard));
    dialog.applyButton().click();
    // One change of the tree (the rocket frozen meanwhile), the components with their ids, the
    // working copy's values.
    EXPECT_EQ(heard.events, 1);
    EXPECT_EQ(heard.treeChanges, 1);
    EXPECT_EQ(componentIdsOf(design.getRocket()), ids);
    EXPECT_EQ(siValueOf(height, *simulation), optimum);
    EXPECT_EQ(design.getUndoDescription(), std::optional<std::string>("Apply optimization"));
    // The working copy and the history stay.
    EXPECT_EQ(siValueOf(height, dialog.selectedSimulation()), optimum);
    EXPECT_FALSE(dialog.evaluationHistory().empty());

    // One undo step.
    design.undo();
    EXPECT_EQ(siValueOf(height, *simulation), before);
    EXPECT_EQ(design.getRedoDescription(), std::optional<std::string>("Apply optimization"));
    design.redo();
    EXPECT_EQ(siValueOf(height, *simulation), optimum);
}

TEST_F(GeneralOptimizationDialogTest, ResetMakesANewWorkingCopyOfTheDesignAndShowsIt)
{
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(setUpAFinHeightSeek(dialog));
    // A range of the user's own, which Reset keeps.
    ParameterSelectionTableModel& table = dialog.tableModel();
    ASSERT_TRUE(
        table.setData(table.index(0, ParameterSelectionTableModel::kMaxColumn), 9.0, Qt::EditRole));
    ASSERT_TRUE(runWithAHistory(dialog));
    const std::shared_ptr<SimulationModifier> before = table.modifiers().front();
    const OpenRocketDocument* const           copy   = &dialog.workingCopy();
    const double original = siValueOf(*before, *setup.design().getSimulation(0));
    ASSERT_NE(siValueOf(*before, dialog.selectedSimulation()), original);
    const QPointer<ScaleScrollArea> previousFigure(&dialog.figureScrollArea());

    dialog.resetButton().click();
    // A new working copy, of the design as it is.
    EXPECT_NE(&dialog.workingCopy(), copy);
    EXPECT_EQ(siValueOf(*before, dialog.selectedSimulation()), original);
    // The chosen modifier is the new copy's equal one, with the user's range.
    ASSERT_EQ(table.modifiers().size(), 1U);
    const std::shared_ptr<SimulationModifier> after = table.modifiers().front();
    EXPECT_NE(after, before);
    EXPECT_TRUE(after->equals(*before));
    EXPECT_EQ(after->getMinValue(), before->getMinValue());
    EXPECT_EQ(after->getMaxValue(), before->getMaxValue());
    EXPECT_EQ(dialog.treeModel().findModifier(*before), after);
    EXPECT_EQ(
        table.index(0, ParameterSelectionTableModel::kCurrentColumn).data(Qt::EditRole).toDouble(),
        table.unitOf(0).toUnit(original));
    // The history cleared; the simulation, the parameter and the goal kept, the sought value 0
    // (Java's setSelectedIndex() answers the parameter's choice).
    EXPECT_TRUE(hasNoHistory(dialog));
    EXPECT_EQ(dialog.simulationCombo().currentIndex(), 0);
    EXPECT_EQ(dialog.parameterCombo().currentText(), QStringLiteral("Stability (cal)"));
    EXPECT_EQ(dialog.selectedGoal(), GeneralOptimizationDialog::Goal::SEEK);
    EXPECT_EQ(dialog.seekSpinBox().binding()->value(), 0.0);

    // OpenRocket bug 165: the figure shows the new copy. OpenRocket's kept showing the previous
    // one (the optimized rocket), which no later run changed.
    EXPECT_EQ(&dialog.figure().rocket(), &dialog.workingCopy().getRocket());
    EXPECT_EQ(&dialog.figure().rocket(), &dialog.selectedSimulation().getRocket());
    ASSERT_FALSE(previousFigure.isNull());
    EXPECT_NE(previousFigure.data(), &dialog.figureScrollArea());
    EXPECT_FALSE(previousFigure->isVisibleTo(&dialog));
    EXPECT_TRUE(dialog.figureScrollArea().isVisibleTo(&dialog));
    deliverTheDeletions();
    EXPECT_TRUE(previousFigure.isNull());

    // A run after Reset moves the rocket the figure shows.
    ASSERT_TRUE(Gui::Test::enterText(dialog.seekSpinBox(), "2"));
    ASSERT_TRUE(runWithAHistory(dialog));
    EXPECT_NE(siValueOf(*after, dialog.selectedSimulation()), original);
    EXPECT_EQ(&dialog.figure().rocket(), &dialog.selectedSimulation().getRocket());
}

TEST_F(GeneralOptimizationDialogTest, ResetDropsTheModifiersOfAComponentTheDesignNoLongerHas)
{
    // Java: the list of the modifier's component is none in the new copy.
    const DialogSetup setup(kSimpleModelRocket);
    ASSERT_TRUE(setup.ready());
    const GeneralOptimizationDialog& dialog = setup.dialog();
    ASSERT_TRUE(addThroughTheTree(dialog, treeModifier(dialog, "Nose cone", "Length")));
    ASSERT_TRUE(addThroughTheTree(dialog, treeModifier(dialog, "Trapezoidal fin set", "Height")));
    RocketComponent& fins   = Gui::Test::componentNamed(setup.design(), "Trapezoidal fin set");
    const Uuid       finsId = fins.getId();
    ASSERT_NE(fins.getParent(), nullptr);
    static_cast<void>(fins.getParent()->removeChild(&fins));

    dialog.resetButton().click();
    EXPECT_EQ(parameterTextsOf(dialog), std::vector<std::string>{"Nose cone: Length"});
    EXPECT_FALSE(dialog.treeModel().indexOfComponent(finsId).isValid());
    EXPECT_EQ(dialog.workingCopy().getRocket().findComponent(finsId), nullptr);
}

// ===================================================================== in a design window

/// The windows of a window manager over the tests' services with OpenRocket's materials (the
/// configuration dialog's), and the configuration dialog's state forgotten before and after.
class GeneralOptimizationDialogWindowTest : public Gui::Test::ConfigDialogTest
{
protected:
    void TearDown() override
    {
        ComponentConfigDialog::disposeDialog();
        m_manager = nullptr;
        deliverTheDeletions();
        ConfigDialogTest::TearDown();
    }

    /// A window of "A simple model rocket" (null and a test failure when it cannot be loaded).
    [[nodiscard]] MainWindow* openSimpleModelRocket()
    {
        std::unique_ptr<OpenRocketDocument> design =
            Gui::Test::loadOptimizationDesign(kSimpleModelRocket);
        if (design == nullptr)
        {
            return nullptr;
        }
        MainWindow& window = m_manager->addDocument(std::move(design));
        settleTheWindow();
        return &window;
    }

    [[nodiscard]] const GuiServices& services() const noexcept { return m_services.services(); }

    /// Delivers the posted events: the layouts, the 3D view's rebuild and frames, the deletions.
    static void settleTheWindow()
    {
        processTurns(4);
        Gui::Test::settleSceneEvents();
    }

private:
    Gui::Test::ConfigDialogServices m_services;
    OpenRocketClipboard             m_clipboard;
    std::unique_ptr<WindowManager>  m_manager{std::make_unique<WindowManager>(
        m_services.services(), m_clipboard, WindowManager::LastWindowBehaviour::EXIT)};
};

/// Whether the 3D view of @p panel shows @p rocket: its objects those made afresh of it, and its
/// last frame outlines @p outlined.
[[nodiscard]] testing::AssertionResult showsInThreeD(const RocketPanel& panel, const Rocket& rocket,
                                                     const std::vector<Uuid>& outlined)
{
    const View3D* const view = panel.view3D();
    const auto* const   surface =
        view == nullptr ? nullptr
                        : dynamic_cast<const Gui::Test::HeadlessView3DSurface*>(view->surface());
    if (!panel.is3D() || surface == nullptr || view->orchestrator() == nullptr ||
        surface->lastFrame() == nullptr)
    {
        return testing::AssertionFailure() << "no live 3D view";
    }
    const Scene3DOrchestrator&     scene       = *view->orchestrator();
    const std::vector<std::string> differences = Gui::Test::sceneDifferencesFromAFreshBuild(
        scene.getObjects(), rocket, scene.getRenderingConfiguration(), scene.getRocketRotation(),
        surface->textureLoadCheck());
    if (!differences.empty())
    {
        return testing::AssertionFailure() << Gui::Test::sceneDifferenceText(differences);
    }
    if (Gui::Test::outlinedComponentsOf(*surface->lastFrame()) != outlined)
    {
        return testing::AssertionFailure() << "another outline";
    }
    return testing::AssertionSuccess();
}

TEST_F(GeneralOptimizationDialogWindowTest, ApplyGoesAcrossTheConfigurationDialogThe3DViewAndUndo)
{
    MainWindow* const window = openSimpleModelRocket();
    ASSERT_NE(window, nullptr);
    OpenRocketDocument& design = window->document();
    RocketPanel&        panel  = *window->componentRocketPanel();
    panel.setDesignViewType(DesignViewType::FIGURE_3D);
    settleTheWindow();
    // The fin set selected and its configuration dialog open.
    RocketComponent& fins   = Gui::Test::componentNamed(design.getRocket(), "Trapezoidal fin set");
    const Uuid       finsId = fins.getId();
    DocumentSelectionModel& selection = window->componentDesignPanel()->selection();
    selection.setSelectedComponent(fins);
    ComponentConfigDialog::showDialog(*window, services(), design, fins);
    settleTheWindow();
    ASSERT_TRUE(ComponentConfigDialog::isDialogVisible());
    ASSERT_TRUE(showsInThreeD(panel, design.getRocket(), {finsId}));

    // Tools > Rocket optimization, its working copy's fin set made higher (as a step of a run
    // writes it).
    const GeneralOptimizationDialog* const dialog =
        GeneralOptimizationDialog::showDialog(design, services(), *window);
    ASSERT_NE(dialog, nullptr);
    const std::shared_ptr<SimulationModifier> height = Gui::Test::optimizationModifierOf(
        dialog->treeModel().modifiers(),
        Gui::Test::componentNamed(dialog->workingCopy(), "Trapezoidal fin set"), "Height");
    ASSERT_NE(height, nullptr);
    const std::shared_ptr<Simulation> simulation = design.getSimulation(0);
    const double                      before     = siValueOf(*height, *simulation);
    ASSERT_TRUE(height->modify(dialog->selectedSimulation(), 0.75).has_value());
    const double applied = siValueOf(*height, dialog->selectedSimulation());
    ASSERT_NE(applied, before);

    dialog->applyButton().click();
    settleTheWindow();
    // The configuration dialog closed with the change of the tree; the fin set still selected (by
    // id: a new object), outlined, and the 3D view of the design as it is now.
    EXPECT_FALSE(ComponentConfigDialog::isDialogVisible());
    EXPECT_EQ(siValueOf(*height, *simulation), applied);
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{finsId});
    EXPECT_EQ(selection.selectedComponent(), design.getRocket().findComponent(finsId));
    EXPECT_TRUE(showsInThreeD(panel, design.getRocket(), {finsId}));

    // The window's Undo takes the whole step back.
    ASSERT_TRUE(window->undoRedoActions().undoAction()->isEnabled());
    EXPECT_EQ(window->undoRedoActions().undoAction()->text(),
              UndoRedoActions::undoText(std::optional<std::string>("Apply optimization")));
    window->undoRedoActions().undoAction()->trigger();
    settleTheWindow();
    EXPECT_EQ(siValueOf(*height, *simulation), before);
    EXPECT_EQ(selection.selectedComponentIds(), std::vector<Uuid>{finsId});
    EXPECT_TRUE(showsInThreeD(panel, design.getRocket(), {finsId}));
    dialog->closeButton().click();
}

}  // namespace

}  // namespace QtRocket::Gui
