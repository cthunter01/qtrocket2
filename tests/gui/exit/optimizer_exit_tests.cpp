// The exit suite of the rocket optimizer (Milestone 7, plan section 14.6's GUI exits,
// OptimizerExitGolden; the tests-exit scout's E5 and T7e): OpenRocket's example designs, each
// opened through File > Open of a New design's window (exit/OpenDesignWindows.h) as a user opens
// it, and the Rocket optimization dialog (GeneralOptimizationDialog) opened over it through the
// window's Tools > Rocket optimization, which main/OptimizationRequests answers (made over the
// windows here, as app/ApplicationSession makes it):
// - OptimizerExitGolden, for each of the sixteen examples: the dialog's tree of available
//   parameters against OpenRocket's simulation modifiers of the design (the optimizer pins,
//   OptimizerPins.h: the gui-pins family optimizer of tools/openrocket-gui-pins, which holds the
//   modifiers of the copy of each example that OpenRocket's dialog asks for): every component of
//   the working copy in tree order, named and of the class the pins name, its modifiers under
//   "Optimization Parameters" when it has children and else directly, sorted by their names as
//   OpenRocket's dialog sorts them (loadSimulationModifiers()), each with its description as its
//   tool tip and its default range (relative 1e-9, as the core's OptimizerModifiersGolden: the
//   pins hold QtRocket's fix of OpenRocket bug 167); every component's and group's row shown and
//   no modifier's (expandComponents()); the simulation combo box with the design's simulations as
//   "<name> (<configuration>)", the parameter combo box with the pins' nine parameters sorted by
//   their names and "Apogee altitude" chosen, the goal combo box with the goals of OpenRocket's
//   dialog (the pins' walk) and "Maximize value" chosen; for the three examples of the pins'
//   dialogs, the whole dialog widget by widget against the walk of OpenRocket's (the one expected
//   difference: the goal's tool tip, OpenRocket bug 168); opening the dialog leaves the design as
//   it was;
// - OptimizerExitGoldenRun, for each of the seven stability cases of the optimizer goldens (the
//   cases without flights, GoldenOptimizer.h): the case set up through the dialog's widgets as a
//   user sets it up (each modifier's row of the tree expanded into view by clicks on the expand
//   indicators, clicked and added with "<- Add"; the table's rows then show the golden's ranges
//   and current values: its ranges are the dialog's defaults, which a user leaves as they are,
//   and which a typed decimal would not give to the last bit, as 2.54 cm typed is not 0.0254 m;
//   the simulation, the parameter and the goal chosen in their combo boxes; the sought value
//   typed in its unit; each stability limit ticked or unticked, its unit chosen and its value
//   typed), Start, and the run on the window's executor to its end: OpenRocket's path
//   (goldenOptimizerDifferences() empty: the steps, the lazy evaluations and what the function's
//   listener heard, as run 3's dialog tests build the run from the worker's signals), no flight,
//   the dialog's counters, step size and buttons at the end, and the design untouched;
// - OptimizerExitGoldenResults: after the run of the golden case seek-2-cal-fin-height-nose-length
//   (two modifiers, a stability limit), Save path's file (a CSV file with its header line, chosen
//   in a temporary directory without the extension, which Save path adds) holds the history's
//   rows as OpenRocket's run made them (the golden's evaluations formatted as its savePath()
//   writes them; the text OpenRocket's own dialog writes is compared by run 4's part Q3),
//   and Apply optimization makes the design's values those of the optimum in one undo step
//   "Apply optimization", which the window's Edit > Undo takes back; OptimizerExitGoldenCases:
//   the suite's cases are the goldens' stability cases and its examples the sixteen.
// The flight goal is not here (the chaotic-flight rule: a fresh flight of an example at
// OpenRocket's settings is not OpenRocket's to the last bit; the dialog's flights are run 3's
// OptimizationWorker tests and run 4's Q2).
//
// The windows' environment is OpenDesignsExitGolden's (DesignFileEnvironment: the six component
// presets of the examples over the bundled motor database, OpenRocket's test preferences, whose
// default Mach number 0.3 the goldens' manifest names too; OpenRocket's built-in materials; the
// scripted questions); their executor is the tests' one that never runs a job (a stability goal
// flies nothing, and a flight would fail the test); the design view's estimate is off (O-M4-12).
// Each run hands over at every turn of the event loop and the toggle's lock lasts no time
// (GeneralOptimizationDialog::setPurgeInterval() and setStartLockInterval(), 0 as in run 3's tests:
// the path and the values are the same, only sooner).
//
// Cost: each test opens one design window; in one process of a debug build a test of
// OptimizerExitGolden takes 0.15 to 0.9 s and one of a run 0.6 to 1.7 s (its 14 to 48 stability
// evaluations, milliseconds each), the 25 tests 16 s; ctest runs each in a process of its own.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAction>
#include <QComboBox>
#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/optimization/OptimizationDialogInput.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenOptimizer.h"
#include "goldens/SwingEntryPin.h"
#include "optimization/OptimizerPins.h"

namespace QtRocket::Gui
{

namespace
{

namespace ScenarioInput = Gui::Test::ScenarioInput;
using Gui::Test::OpenDesign;
using Gui::Test::OptimizationRunRecord;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::GoldenOptimizerEvaluation;
using QtRocket::Test::GoldenOptimizerModifier;
using QtRocket::Test::GoldenOptimizerValue;
using QtRocket::Test::OptimizerDesignPin;
using QtRocket::Test::OptimizerModifierPin;
using QtRocket::Test::OptimizerPins;
using NodeKind = SimulationModifierTreeModel::NodeKind;

/// The goldens' stability cases (the manifest's cases without flights, in its order:
/// OptimizerExitGoldenCases holds the list to the manifest).
constexpr std::array<std::string_view, 7> kStabilityCases{
    "seek-2-cal-fin-height",     "seek-2-cal-fin-height-nose-length",
    "maximize-cal-fins-tube-3d", "minimize-cm-two-stage",
    "maximize-cal-pods",         "seek-15-cm-boosters",
    "minimize-cal-clustered",
};

/// The case of OptimizerExitGoldenResults: two modifiers (the multidirectional search) and a
/// stability limit, so that Save path writes every column.
constexpr std::string_view kResultsCase = "seek-2-cal-fin-height-nose-length";

/// The text of OpenRocket's group node (SimulationModifierTree.OptimizationParameters).
constexpr std::string_view kGroupText = "Optimization Parameters";

/// OpenRocket bug 168: the goal's tool tip, which the pins hold as OpenRocket shows it.
constexpr std::string_view kJavasGoalTip     = "tip=Optimization goal:";
constexpr std::string_view kQtRocketsGoalTip = "tip=Select the goal of the optimization";

/// The key of the goal combo box's first item in the pins' walk (its entry's keys).
constexpr std::string_view kGoalComboKey = "GeneralOptimizationDialog.goal.maximize";

/// The tolerances of the modifiers' ranges (the core's OptimizerModifiersGolden's).
constexpr double kRangeRelative = 1e-9;
constexpr double kRangeAbsolute = 1e-15;

// ======================================================================== the cases' parameters

/// A stability case of the optimizer goldens, the parameter of OptimizerExitGoldenRun.
struct OptimizerExitCase
{
    std::string_view name;
};

/// The name of the tests of @p stabilityCase: its name with '_' for '-'.
[[nodiscard]] std::string optimizerExitCaseName(const OptimizerExitCase& stabilityCase)
{
    std::string name(stabilityCase.name);
    std::ranges::replace(name, '-', '_');
    return name;
}

/// What GoogleTest prints for a case (the name of its tests, which ctest's names show too).
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const OptimizerExitCase& stabilityCase, std::ostream* out)
{
    *out << optimizerExitCaseName(stabilityCase);
}

/// The cases of OptimizerExitGoldenRun.
[[nodiscard]] std::vector<OptimizerExitCase> optimizerExitCases()
{
    std::vector<OptimizerExitCase> cases;
    cases.reserve(kStabilityCases.size());
    for (const std::string_view name : kStabilityCases)
    {
        cases.push_back({.name = name});
    }
    return cases;
}

/// The examples of the designs of the exits (exit/OpenDesigns.h), the parameters of
/// OptimizerExitGolden.
[[nodiscard]] std::vector<OpenDesign> optimizerExitExamples()
{
    std::vector<OpenDesign> examples;
    std::ranges::copy_if(Gui::Test::openDesigns(), std::back_inserter(examples),
                         [](const OpenDesign& design) {
                             return design.source == Gui::Test::OpenDesignSource::EXAMPLE;
                         });
    return examples;
}

/// The example whose file in data/examples is @p file; null, and a test failure, when there is
/// none.
[[nodiscard]] const OpenDesign* optimizerExitExample(std::string_view file)
{
    for (const OpenDesign& design : Gui::Test::openDesigns())
    {
        if (design.source == Gui::Test::OpenDesignSource::EXAMPLE &&
            pathToUtf8(design.file.filename()) == file)
        {
            return &design;
        }
    }
    ADD_FAILURE() << "no example " << file;
    return nullptr;
}

/// The file name of @p design ("A simple model rocket.ork"), by which the pins know it.
[[nodiscard]] std::string fileNameOf(const OpenDesign& design)
{
    return pathToUtf8(design.file.filename());
}

// ============================================================================ the windows

/// The services of the windows (see the top of the file): a DesignFileEnvironment with the six
/// component presets of the examples over @p motors, OpenRocket's built-in materials, the
/// environment's presets, the scripted questions, the simulations' executor that never runs a job
/// and the design view's estimate off.
class OptimizerExitServices
{
public:
    explicit OptimizerExitServices(const ThrustCurveMotorSetDatabase& motors)
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES, motors),
        m_services(m_environment.preferences(), m_materials, motors, m_environment.presets(),
                   m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] const Preferences&              preferences() const noexcept
    {
        return m_environment.preferences();
    }
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const noexcept
    {
        return m_executor;
    }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    Gui::Test::ScriptedUserPrompts      m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    GuiServices m_services;
};

/// The fixture: the windows of the application over OptimizerExitServices with Tools > Rocket
/// optimization answered (OptimizationRequests), a design opened through File > Open of a New
/// design's window (open()), and its Rocket optimization dialog opened through the window's Tools
/// menu (openTheDialog()).
class OptimizerExitFixture : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The requests, then the windows (with the documents and the dialogs), then the services.
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens @p design through File > Open of a New design's window (the file chooser answered
    /// with its file) and returns the window it opened in; null (with a test failure) when none
    /// did.
    [[nodiscard]] MainWindow* open(const OpenDesign& design)
    {
        m_services = std::make_unique<OptimizerExitServices>(Gui::Test::openDesignMotors(design));
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        // Tools > Rocket optimization as the application answers it (ApplicationSession makes the
        // request file over its windows before any opens).
        m_requests               = std::make_unique<OptimizationRequests>(m_windows->windows());
        MainWindow* const window = m_windows->openThroughFileOpen(design.file, prompts());
        m_window                 = window;
        return window;
    }

    /// Chooses Tools > Rocket optimization in the window open() opened, as a user does, and
    /// returns the dialog it opened over the window; null (with a test failure) when it opened
    /// none, or more than one.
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
        m_dialog = dialogs.front();
        return dialogs.front();
    }

    /// Opens the example of @p golden, a stability case, and the dialog over it (open(),
    /// openTheDialog()), sets the case up in the dialog as a user does and runs it to its end,
    /// heard into @p record (defined with the helpers below).
    [[nodiscard]] testing::AssertionResult runThroughTheDialog(const GoldenOptimizerCase& golden,
                                                               OptimizationRunRecord&     record);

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

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() const { return m_services->prompts(); }
    [[nodiscard]] const Preferences& preferences() const { return m_services->preferences(); }
    /// The windows' executor of the simulations (OptimizerExitServices).
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const
    {
        return m_services->executor();
    }

private:
    std::unique_ptr<OptimizerExitServices>        m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<OptimizationRequests>         m_requests;
    QPointer<MainWindow>                          m_window;
    QPointer<GeneralOptimizationDialog>           m_dialog;
};

// ====================================================================== the pins of a design

/// The optimizer pins (a test failure and null when they cannot be read).
[[nodiscard]] const OptimizerPins* optimizerExitPins()
{
    const Result<OptimizerPins>& pins = QtRocket::Test::optimizerPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The component of @p rocket at @p path (child indices from the rocket), or null.
[[nodiscard]] const RocketComponent* componentAtPinPath(const RocketComponent& rocket,
                                                        std::span<const int>   path)
{
    const RocketComponent* component = &rocket;
    for (const int index : path)
    {
        const std::vector<const RocketComponent*> children = component->getChildren();
        if (index < 0 || static_cast<std::size_t>(index) >= children.size())
        {
            return nullptr;
        }
        component = children.at(static_cast<std::size_t>(index));
    }
    return component;
}

/// @p depth levels of indentation.
[[nodiscard]] std::string treeIndent(int depth)
{
    std::string indent(static_cast<std::size_t>(2 * depth), ' ');
    return indent;
}

/// The line of a component of the tree: its name and Java class.
[[nodiscard]] std::string componentLine(int depth, std::string_view name, std::string_view kind)
{
    return std::format("{}component {} ({})", treeIndent(depth), name, kind);
}

/// The line of a modifier of the tree: its name and its tool tip (its description).
[[nodiscard]] std::string modifierLine(int depth, std::string_view name, std::string_view tip)
{
    return std::format("{}modifier {} tip={}", treeIndent(depth), name, tip);
}

/// The lines of the tree OpenRocket's dialog shows of the subtree of @p component (at @p path,
/// @p depth) with the modifiers @p pin holds of it, appended to @p lines (Java's populateTree()
/// over loadSimulationModifiers()' lists, each sorted by its names, a stable sort of the pins'
/// order); @p placed counts the pins' modifiers placed.
void appendPinnedTree(const RocketComponent& component, std::vector<int>& path, int depth,
                      const OptimizerDesignPin& pin, std::size_t& placed,
                      std::vector<std::string>& lines)
{
    std::vector<const OptimizerModifierPin*> own;
    for (const OptimizerModifierPin& modifier : pin.modifiers)
    {
        if (modifier.path == path)
        {
            own.push_back(&modifier);
        }
    }
    std::ranges::stable_sort(own, [](const OptimizerModifierPin* a, const OptimizerModifierPin* b) {
        return QString::compare(QtStrings::fromUtf8(a->name), QtStrings::fromUtf8(b->name),
                                Qt::CaseSensitive) < 0;
    });
    lines.push_back(own.empty()
                        ? componentLine(depth, component.getName(), className(component.kind()))
                        : componentLine(depth, own.front()->component, own.front()->className));
    int modifierDepth = depth + 1;
    if (!own.empty() && component.getChildCount() > 0)
    {
        lines.push_back(std::format("{}group {}", treeIndent(depth + 1), kGroupText));
        modifierDepth = depth + 2;
    }
    for (const OptimizerModifierPin* const modifier : own)
    {
        lines.push_back(modifierLine(modifierDepth, modifier->name, modifier->description));
    }
    placed += own.size();
    const std::vector<const RocketComponent*> children = component.getChildren();
    for (std::size_t index = 0; index < children.size(); ++index)
    {
        path.push_back(static_cast<int>(index));
        appendPinnedTree(*children.at(index), path, depth + 1, pin, placed, lines);
        path.pop_back();
    }
}

/// The lines of the tree OpenRocket's dialog shows of @p rocket (the working copy) with the
/// modifiers of @p pin; a test failure when a modifier of the pins has no component in @p rocket.
[[nodiscard]] std::vector<std::string> pinnedTreeLines(const RocketComponent&    rocket,
                                                       const OptimizerDesignPin& pin)
{
    std::vector<std::string> lines;
    std::vector<int>         path;
    std::size_t              placed = 0;
    appendPinnedTree(rocket, path, 0, pin, placed, lines);
    EXPECT_EQ(placed, pin.modifiers.size()) << "modifiers of the pins without their component";
    return lines;
}

/// The lines of the subtree at @p index of @p model, at @p depth, appended to @p lines (the
/// components' classes those of @p rocket's components).
void appendShownTree(const SimulationModifierTreeModel& model, const RocketComponent& rocket,
                     const QModelIndex& index, int depth, std::vector<std::string>& lines)
{
    const std::string text = QtStrings::toUtf8(index.data(Qt::DisplayRole).toString());
    switch (model.nodeKind(index))
    {
        case NodeKind::COMPONENT:
        {
            const RocketComponent* const component =
                rocket.findComponent(model.componentIdAt(index));
            lines.push_back(componentLine(
                depth, text, component == nullptr ? "?" : className(component->kind())));
            break;
        }
        case NodeKind::GROUP:
            lines.push_back(std::format("{}group {}", treeIndent(depth), text));
            break;
        case NodeKind::MODIFIER:
            lines.push_back(modifierLine(
                depth, text, QtStrings::toUtf8(index.data(Qt::ToolTipRole).toString())));
            break;
    }
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        appendShownTree(model, rocket, model.index(row, 0, index), depth + 1, lines);
    }
}

/// The lines of the tree @p model holds (of @p rocket, the working copy), in pre-order.
[[nodiscard]] std::vector<std::string> shownTreeLines(const SimulationModifierTreeModel& model,
                                                      const RocketComponent&             rocket)
{
    std::vector<std::string> lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        appendShownTree(model, rocket, model.index(row, 0), 0, lines);
    }
    return lines;
}

/// Whether @p actual is @p expected within the ranges' tolerances.
[[nodiscard]] bool closeRangeValue(double actual, double expected)
{
    return std::abs(actual - expected) <= (kRangeRelative * std::abs(expected)) + kRangeAbsolute;
}

/// Whether every modifier of @p pin has its range in @p dialog's tree (QtRocket's: the pins hold
/// the fix of OpenRocket bug 167).
[[nodiscard]] testing::AssertionResult offersThePinsRanges(const GeneralOptimizationDialog& dialog,
                                                           const OptimizerDesignPin&        pin)
{
    const RocketComponent& rocket = dialog.workingCopy().getRocket();
    for (const OptimizerModifierPin& wanted : pin.modifiers)
    {
        const RocketComponent* const component = componentAtPinPath(rocket, wanted.path);
        if (component == nullptr)
        {
            return testing::AssertionFailure() << wanted.component << " is not in the copy";
        }
        const std::shared_ptr<SimulationModifier> modifier = Gui::Test::optimizationModifierOf(
            dialog.treeModel().modifiers(), *component, wanted.name);
        if (modifier == nullptr)
        {
            return testing::AssertionFailure() << wanted.component << ": no " << wanted.name;
        }
        if (!closeRangeValue(modifier->getMinValue(), wanted.min) ||
            !closeRangeValue(modifier->getMaxValue(), wanted.max))
        {
            return testing::AssertionFailure()
                   << wanted.component << ": " << wanted.name << " has the range ["
                   << modifier->getMinValue() << ", " << modifier->getMaxValue() << "], not ["
                   << wanted.min << ", " << wanted.max << "]";
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p tree shows the row at @p index (each of its ancestors expanded).
[[nodiscard]] bool showsTreeRow(const SimulationModifierTree& tree, const QModelIndex& index)
{
    for (QModelIndex ancestor = index.parent(); ancestor.isValid(); ancestor = ancestor.parent())
    {
        if (!tree.isExpanded(ancestor))
        {
            return false;
        }
    }
    return true;
}

/// Whether @p tree shows the subtree at @p index as OpenRocket's expandComponents() leaves it:
/// every component's and group's row shown, no modifier's.
[[nodiscard]] testing::AssertionResult showsItsComponentsAlone(const SimulationModifierTree& tree,
                                                               const QModelIndex&            index)
{
    const SimulationModifierTreeModel& model = tree.modifierModel();
    if (showsTreeRow(tree, index) != (model.nodeKind(index) != NodeKind::MODIFIER))
    {
        return testing::AssertionFailure()
               << "the row of " << QtStrings::toUtf8(index.data().toString())
               << (showsTreeRow(tree, index) ? " shows" : " is hidden");
    }
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        if (const testing::AssertionResult child =
                showsItsComponentsAlone(tree, model.index(row, 0, index));
            !child)
        {
            return testing::AssertionFailure() << child.message();
        }
    }
    return testing::AssertionSuccess();
}

/// The items of @p combo.
[[nodiscard]] std::vector<std::string> itemsOf(const QComboBox& combo)
{
    std::vector<std::string> items;
    items.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        items.push_back(QtStrings::toUtf8(combo.itemText(index)));
    }
    return items;
}

/// The simulations of @p document as the simulation combo box names them (Java's
/// createSimulationName() of each name and active configuration).
[[nodiscard]] std::vector<std::string> simulationTextsOf(const OpenRocketDocument& document,
                                                         const Preferences&        preferences)
{
    std::vector<std::string> texts;
    texts.reserve(document.getSimulationCount());
    for (std::size_t index = 0; index < document.getSimulationCount(); ++index)
    {
        const std::shared_ptr<Simulation> simulation = document.getSimulation(index);
        texts.push_back(QtStrings::toUtf8(GeneralOptimizationDialog::simulationName(
            QtStrings::fromUtf8(simulation->getName()),
            QtStrings::fromUtf8(simulation->getActiveConfiguration().getName(preferences)))));
    }
    return texts;
}

/// The names of the pins' parameters as the parameter combo box orders them (Java's sort by
/// getName(), a stable sort by String.compareTo()).
[[nodiscard]] std::vector<std::string> sortedParameterNames(const OptimizerPins& pins)
{
    std::vector<std::string> names;
    names.reserve(pins.parameters.size());
    for (const QtRocket::Test::OptimizerParameterPin& parameter : pins.parameters)
    {
        names.push_back(parameter.name);
    }
    std::ranges::stable_sort(names, [](const std::string& a, const std::string& b) {
        return QString::compare(QtStrings::fromUtf8(a), QtStrings::fromUtf8(b), Qt::CaseSensitive) <
               0;
    });
    return names;
}

/// The goals of OpenRocket's dialog: the items of the goal combo box of the pins' first dialog's
/// walk (the same in every dialog); none, with a test failure, when the pins have no such entry.
[[nodiscard]] std::vector<std::string> pinnedGoalItems(const OptimizerPins& pins)
{
    if (!pins.dialogs.empty())
    {
        for (const QtRocket::Test::SwingEntryPin& entry : pins.dialogs.front().before.walk)
        {
            if (entry.kind == QtRocket::Test::SwingEntryKind::COMBO &&
                std::ranges::find(entry.keys, kGoalComboKey) != entry.keys.end())
            {
                return entry.items;
            }
        }
    }
    ADD_FAILURE() << "the pins' walk has no goal combo box";
    return {};
}

/// Whether @p dialog's combo boxes offer what OpenRocket's do over @p design (@p pin of @p pins):
/// the design's simulations (as many as the pins count), the pins' parameters sorted, "Apogee
/// altitude" chosen, and the goals of the pins' walk, "Maximize value" chosen.
[[nodiscard]] testing::AssertionResult offersOpenRocketsChoices(
    const GeneralOptimizationDialog& dialog, const OpenRocketDocument& design,
    const Preferences& preferences, const OptimizerPins& pins, const OptimizerDesignPin& pin)
{
    const std::vector<std::string> simulations = itemsOf(dialog.simulationCombo());
    if (simulations.size() != static_cast<std::size_t>(pin.simulations) ||
        simulations != simulationTextsOf(design, preferences) ||
        dialog.simulationCombo().currentIndex() != 0)
    {
        return testing::AssertionFailure() << "the simulations are " << simulations.size()
                                           << " others, or not the first chosen";
    }
    if (itemsOf(dialog.parameterCombo()) != sortedParameterNames(pins) ||
        dialog.parameterCombo().currentText() != QStringLiteral("Apogee altitude"))
    {
        return testing::AssertionFailure()
               << "the parameters are others, or "
               << QtStrings::toUtf8(dialog.parameterCombo().currentText()) << " is chosen";
    }
    if (itemsOf(dialog.goalCombo()) != pinnedGoalItems(pins) ||
        dialog.goalCombo().currentIndex() != 0)
    {
        return testing::AssertionFailure() << "the goals are others, or not the first chosen";
    }
    return testing::AssertionSuccess();
}

/// The dialog over @p file against the pins' walk of OpenRocket's dialog before a modifier is
/// added, when the pins hold one: its title, modality and widgets, but for the goal's tool tip
/// (OpenRocket bug 168).
void expectThePinsWalkIfAny(const GeneralOptimizationDialog& dialog, const OptimizerPins& pins,
                            std::string_view file)
{
    const QtRocket::Test::OptimizerDialogPin* const pin = pins.dialog(file);
    if (pin == nullptr)
    {
        return;
    }
    EXPECT_EQ(QtStrings::toUtf8(dialog.windowTitle()), pin->title);
    EXPECT_EQ(dialog.isModal(), pin->modal);
    Gui::Test::expectSameLines(
        Gui::Test::optimizationDialogWalk(dialog),
        Gui::Test::replacedIn(Gui::Test::optimizationPinWalk(pin->before.walk), kJavasGoalTip,
                              kQtRocketsGoalTip, 2));
}

// ============================================================ a case set up as a user does it
// (OptimizationDialogInput.h: setUpTheGoldenCaseAsAUser(), startTheRunAsAUser())

/// Clicks Start of @p dialog as a user does, hears the run's worker into @p record and turns the
/// event loop until the run is done.
[[nodiscard]] testing::AssertionResult runToItsEnd(const GeneralOptimizationDialog& dialog,
                                                   OptimizationRunRecord&           record)
{
    if (const testing::AssertionResult started = Gui::Test::startTheRunAsAUser(dialog, record);
        !started)
    {
        return started;
    }
    if (!Gui::Test::turnUntilTheOptimizationEnds(record))
    {
        return testing::AssertionFailure() << "the run does not end";
    }
    return testing::AssertionSuccess();
}

/// The case @p name of the goldens, which must be one of their stability cases (a test failure
/// and an empty case otherwise).
[[nodiscard]] GoldenOptimizerCase stabilityCaseNamed(std::string_view name)
{
    std::optional<GoldenOptimizerCase> golden = Gui::Test::goldenOptimizerCaseNamed(name);
    if (!golden.has_value())
    {
        return {};
    }
    if (golden->flies())
    {
        ADD_FAILURE() << name << " flies";
        return {};
    }
    return std::move(*golden);
}

/// Whether @p prompts asked nothing but the file of File > Open (open()'s question): neither the
/// dialog nor its run asked or showed anything.
[[nodiscard]] testing::AssertionResult askedOnlyForTheFile(
    const Gui::Test::ScriptedUserPrompts& prompts)
{
    const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& asked = prompts.prompts();
    if (asked.size() == 1 && asked.front().kind == Gui::Test::ScriptedUserPrompts::Kind::OPEN_FILES)
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    failure << asked.size() << " questions and messages";
    for (const Gui::Test::ScriptedUserPrompts::Prompt& prompt : asked)
    {
        failure << "\n  " << QtStrings::toUtf8(prompt.title) << ": "
                << QtStrings::toUtf8(prompt.texts.join(QStringLiteral(" | ")));
    }
    return failure;
}

// ==================================================================== Save path and Apply

/// The unit of a stability the function's listener heard (a domain's reference: in calibers or a
/// length, StabilityDomain's) whose text is @p text; a test failure and none's unit when there is
/// none.
[[nodiscard]] const Unit& stabilityUnitNamed(std::string_view text)
{
    const Unit* const caliber = unitGroup(UnitGroupId::STABILITY_CALIBERS).getUnit(text);
    const Unit* const length  = unitGroup(UnitGroupId::LENGTH).getUnit(text);
    if (caliber == nullptr && length == nullptr)
    {
        ADD_FAILURE() << "no stability unit " << text;
        return unitGroup(UnitGroupId::NONE).getDefaultUnit();
    }
    return caliber != nullptr ? *caliber : *length;
}

/// The default unit of the unit group whose Java field is UNITS_ followed by @p name (a test
/// failure and none's unit when there is none).
[[nodiscard]] const Unit& defaultUnitOfJavaGroup(std::string_view name)
{
    const std::optional<UnitGroupId> id = QtRocket::Test::unitGroupIdOfJavaName(name);
    if (!id.has_value())
    {
        ADD_FAILURE() << "no unit group " << name;
        return unitGroup(UnitGroupId::NONE).getDefaultUnit();
    }
    return unitGroup(*id).getDefaultUnit();
}

/// The text of a value of Save path (TextUtil.doubleToString()) of @p value (SI) in @p unit.
[[nodiscard]] std::string pathNumber(const Unit& unit, double value)
{
    return Strings::doubleToString(unit.toUnit(value));
}

/// The row Save path writes of @p evaluation of @p golden, as OpenRocket's savePath() writes the
/// evaluation its run heard: each modifier's value in its unit, the stability in its unit (a
/// stability limit is ticked), the parameter's value in the sought value's unit ("N/A" outside
/// the domain), separated by ','.
[[nodiscard]] std::string pathRowOf(const GoldenOptimizerCase&       golden,
                                    const GoldenOptimizerEvaluation& evaluation)
{
    std::string row;
    for (std::size_t index = 0; index < evaluation.state.size(); ++index)
    {
        const std::string_view group = index < golden.modifiers.size()
                                           ? std::string_view(golden.modifiers.at(index).unitGroup)
                                           : std::string_view("NONE");
        row += pathNumber(defaultUnitOfJavaGroup(group), evaluation.state.at(index)) + ",";
    }
    if (golden.domain.stability)
    {
        const std::optional<GoldenOptimizerValue>& stability = evaluation.domainReference;
        row += stability.has_value()
                   ? pathNumber(stabilityUnitNamed(stability->unit), stability->value)
                   : std::string("?");
        row += ',';
    }
    row += evaluation.parameterValue.has_value()
               ? pathNumber(defaultUnitOfJavaGroup(golden.parameterUnitGroup),
                            evaluation.parameterValue->value)
               : std::string("N/A");
    return row + "\n";
}

/// The text Save path writes after a run of @p golden, with its header line, the field separator
/// ',' and the comment character '#' (GeneralOptimizationDialog::pathText(), Java's savePath()):
/// the golden's evaluations, which are the history's, as OpenRocket's run heard them.
[[nodiscard]] std::string pathTextOf(const GoldenOptimizerCase& golden)
{
    std::string text = "#";
    for (const GoldenOptimizerModifier& modifier : golden.modifiers)
    {
        text += modifier.component + ": " + modifier.name + " / " +
                defaultUnitOfJavaGroup(modifier.unitGroup).getUnit() + ",";
    }
    if (golden.domain.stability && !golden.evaluations.empty() &&
        golden.evaluations.front().domainReference.has_value())
    {
        text += "Stability / " +
                stabilityUnitNamed(golden.evaluations.front().domainReference->unit).getUnit() +
                ",";
    }
    text += golden.parameterName + " / " +
            defaultUnitOfJavaGroup(golden.parameterUnitGroup).getUnit() + "\n";
    for (const GoldenOptimizerEvaluation& evaluation : golden.evaluations)
    {
        text += pathRowOf(golden, evaluation);
    }
    return text;
}

/// The CSV options of Save path's answer: ',', '#' and the header line.
[[nodiscard]] CsvOptionValues pathOptionsWithAHeader()
{
    CsvOptionValues options;
    options.fieldSeparator   = QStringLiteral(",");
    options.commentCharacter = QStringLiteral("#");
    options.commentOptions   = {true};
    return options;
}

/// The text of the file @p file (a test failure and an empty text when it cannot be read).
[[nodiscard]] std::string textOfThePathFile(const std::filesystem::path& file)
{
    const Result<std::string> text = readTextFile(file);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return *text;
}

/// The SI values the modifiers of @p golden have at its optimum (what its function's listener
/// heard at the optimum's point); a test failure and none when no evaluation is the optimum's.
[[nodiscard]] std::vector<double> optimumStateOf(const GoldenOptimizerCase& golden)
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

/// The SI values @p golden's modifiers have before the run (the design's).
[[nodiscard]] std::vector<double> currentStateOf(const GoldenOptimizerCase& golden)
{
    std::vector<double> state;
    state.reserve(golden.modifiers.size());
    for (const GoldenOptimizerModifier& modifier : golden.modifiers)
    {
        state.push_back(modifier.current);
    }
    return state;
}

/// The SI values of @p dialog's chosen modifiers in the simulation @p index of @p design (the
/// design's own rocket).
[[nodiscard]] std::vector<double> designStateOf(const GeneralOptimizationDialog& dialog,
                                                const OpenRocketDocument& design, std::size_t index)
{
    const std::shared_ptr<Simulation> simulation = design.getSimulation(index);
    std::vector<double>               state;
    for (const std::shared_ptr<SimulationModifier>& modifier : dialog.tableModel().modifiers())
    {
        state.push_back(Gui::Test::modifierSIValueIn(*modifier, *simulation));
    }
    return state;
}

/// The ids of @p component and its descendants, in pre-order.
void appendComponentIds(const RocketComponent& component, std::vector<Uuid>& ids)
{
    ids.push_back(component.getId());
    for (const RocketComponent* const child : component.getChildren())
    {
        appendComponentIds(*child, ids);
    }
}

[[nodiscard]] std::vector<Uuid> componentIdsOfTheDesign(const OpenRocketDocument& design)
{
    std::vector<Uuid> ids;
    appendComponentIds(design.getRocket(), ids);
    return ids;
}

// ============================================================================= the suites

testing::AssertionResult OptimizerExitFixture::runThroughTheDialog(
    const GoldenOptimizerCase& golden, OptimizationRunRecord& record)
{
    const OpenDesign* const example = optimizerExitExample(golden.example);
    if (example == nullptr || open(*example) == nullptr || openTheDialog() == nullptr)
    {
        return testing::AssertionFailure() << golden.example << " did not open";
    }
    // The windows' stability is the goldens' (StabilityParameter, StabilityDomain).
    const Result<QtRocket::Test::GoldenOptimizerManifest>& manifest =
        QtRocket::Test::goldenOptimizerManifest();
    if (!manifest.has_value() || preferences().getDefaultMach() != manifest->mach)
    {
        return testing::AssertionFailure() << "the stability is not of the goldens' Mach number";
    }
    GeneralOptimizationDialog& shown = dialog();
    // Runs hand over at every turn of the event loop; the toggle's lock lasts no time.
    shown.setPurgeInterval(std::chrono::milliseconds{0});
    shown.setStartLockInterval(std::chrono::milliseconds{0});
    if (const testing::AssertionResult setUp = Gui::Test::setUpTheGoldenCaseAsAUser(shown, golden);
        !setUp)
    {
        return testing::AssertionFailure() << setUp.message();
    }
    return runToItsEnd(shown, record);
}

/// OptimizerExitGolden: the dialog over each example.
class OptimizerExitGolden : public OptimizerExitFixture,
                            public ::testing::WithParamInterface<OpenDesign>
{
protected:
    /// Opens the test's example and the dialog over it (open(), openTheDialog()) and finds the
    /// example's pins; whether all went well.
    [[nodiscard]] testing::AssertionResult openTheExample()
    {
        const std::string file = fileNameOf(GetParam());
        m_pins                 = optimizerExitPins();
        m_pin                  = m_pins == nullptr ? nullptr : m_pins->design(file);
        if (m_pin == nullptr)
        {
            return testing::AssertionFailure() << file << " is not pinned";
        }
        if (open(GetParam()) == nullptr || openTheDialog() == nullptr)
        {
            return testing::AssertionFailure() << file << " did not open with its dialog";
        }
        return testing::AssertionSuccess();
    }

    /// The optimizer pins and the example's (openTheExample() found them).
    [[nodiscard]] const OptimizerPins& pins() const
    {
        QTROCKET_ASSERT(m_pins != nullptr);
        return *m_pins;
    }
    [[nodiscard]] const OptimizerDesignPin& designPin() const
    {
        QTROCKET_ASSERT(m_pin != nullptr);
        return *m_pin;
    }

private:
    const OptimizerPins*      m_pins{nullptr};
    const OptimizerDesignPin* m_pin{nullptr};
};

/// OptimizerExitGoldenRun: a stability case of the goldens run through the dialog.
class OptimizerExitGoldenRun : public OptimizerExitFixture,
                               public ::testing::WithParamInterface<OptimizerExitCase>
{ };

/// The name of the tests of a case of OptimizerExitGoldenRun.
[[nodiscard]] std::string optimizerExitCaseTestName(
    const ::testing::TestParamInfo<OptimizerExitCase>& testInfo)
{
    return optimizerExitCaseName(testInfo.param);
}

/// The suite's cases and examples.
using OptimizerExitGoldenCases = OptimizerExitFixture;

/// Save path and Apply optimization after a run.
using OptimizerExitGoldenResults = OptimizerExitFixture;

/// The names of the stability cases of the goldens' manifest, in its order.
[[nodiscard]] std::vector<std::string> manifestStabilityCases()
{
    const Result<QtRocket::Test::GoldenOptimizerManifest>& manifest =
        QtRocket::Test::goldenOptimizerManifest();
    if (!manifest.has_value())
    {
        ADD_FAILURE() << manifest.error().message;
        return {};
    }
    std::vector<std::string> names;
    for (const QtRocket::Test::GoldenOptimizerCaseEntry& entry : manifest->cases)
    {
        const std::optional<GoldenOptimizerCase> golden =
            Gui::Test::goldenOptimizerCaseNamed(entry.name);
        if (golden.has_value() && !golden->flies())
        {
            names.push_back(golden->name);
        }
    }
    return names;
}

}  // namespace

TEST_F(OptimizerExitGoldenCases, AreTheGoldensStabilityCasesAndTheSixteenExamples)
{
    EXPECT_EQ(manifestStabilityCases(),
              std::vector<std::string>(kStabilityCases.begin(), kStabilityCases.end()));
    EXPECT_EQ(optimizerExitExamples().size(), 16U);
}

TEST_P(OptimizerExitGolden, OffersOpenRocketsModifiersAndChoices)
{
    ASSERT_TRUE(openTheExample());
    const OpenRocketDocument&        design = window().document();
    const GeneralOptimizationDialog& shown  = dialog();
    const OptimizerPins&             pins   = this->pins();
    const OptimizerDesignPin&        pin    = designPin();

    // The tree: OpenRocket's components and modifiers, with their ranges; the components shown.
    const RocketComponent& rocket = shown.workingCopy().getRocket();
    Gui::Test::expectSameLines(shownTreeLines(shown.treeModel(), rocket),
                               pinnedTreeLines(rocket, pin));
    EXPECT_TRUE(offersThePinsRanges(shown, pin));
    EXPECT_TRUE(showsItsComponentsAlone(shown.tree(), shown.treeModel().index(0, 0)));
    // The combo boxes, and for the pins' dialogs the whole dialog.
    EXPECT_TRUE(offersOpenRocketsChoices(shown, design, preferences(), pins, pin));
    expectThePinsWalkIfAny(shown, pins, pin.file);
    // The dialog works on a copy: the design is as it was opened.
    EXPECT_NE(&shown.workingCopy(), &design);
    EXPECT_TRUE(design.isSaved());
    EXPECT_FALSE(design.isUndoAvailable());
    EXPECT_TRUE(askedOnlyForTheFile(prompts()));
}

TEST_P(OptimizerExitGoldenRun, ThroughTheWidgetsTakesOpenRocketsPath)
{
    const GoldenOptimizerCase golden = stabilityCaseNamed(GetParam().name);
    ASSERT_FALSE(golden.name.empty());
    OptimizationRunRecord record;
    ASSERT_TRUE(runThroughTheDialog(golden, record));
    EXPECT_TRUE(executor().submittedJobs().empty()) << "a stability goal flew";
    EXPECT_TRUE(Gui::Test::takesTheGoldensPath(golden, record));
    EXPECT_TRUE(Gui::Test::showsTheEndOfTheGoldenRun(dialog(), golden, record));
    // The run changes the working copy alone (OpenRocket bug 163's frozen base, bug 162's copy).
    EXPECT_TRUE(window().document().isSaved());
    EXPECT_FALSE(window().document().isUndoAvailable());
    EXPECT_TRUE(askedOnlyForTheFile(prompts()));
}

TEST_F(OptimizerExitGoldenResults, SavePathAndApplyOptimizationFollowTheRun)
{
    const GoldenOptimizerCase golden = stabilityCaseNamed(kResultsCase);
    ASSERT_FALSE(golden.name.empty());
    OptimizationRunRecord record;
    ASSERT_TRUE(runThroughTheDialog(golden, record));
    ASSERT_TRUE(Gui::Test::takesTheGoldensPath(golden, record));
    const GeneralOptimizationDialog& shown  = dialog();
    const OpenRocketDocument&        design = window().document();

    // Save path: the file chosen without its extension, the options with the header line.
    const QtRocket::Test::TempDir directory;
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory.resolve("path"),
                                                         .directory = directory.path(),
                                                         .saveSimulationData = std::nullopt,
                                                         .csvOptions = pathOptionsWithAHeader()});
    ASSERT_EQ(ScenarioInput::click(shown.saveButton(), "Save path"), "");
    ScenarioInput::settle();
    EXPECT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(textOfThePathFile(directory.resolve("path.csv")), pathTextOf(golden));

    // Apply optimization: the optimum's values in the design, one undo step, the same components.
    const std::vector<Uuid> ids = componentIdsOfTheDesign(design);
    ASSERT_EQ(designStateOf(shown, design, golden.simulationIndex), currentStateOf(golden));
    ASSERT_EQ(ScenarioInput::click(shown.applyButton(), "Apply optimization"), "");
    ScenarioInput::settle();
    EXPECT_EQ(designStateOf(shown, design, golden.simulationIndex), optimumStateOf(golden));
    EXPECT_EQ(componentIdsOfTheDesign(design), ids);
    EXPECT_FALSE(design.isSaved());
    EXPECT_EQ(design.getUndoDescription(), std::optional<std::string>("Apply optimization"));

    // Edit > Undo gives the design back, and nothing more is to undo.
    ASSERT_EQ(ScenarioInput::triggerAction(window().menus().undoAction(), "Edit > Undo"), "");
    EXPECT_EQ(designStateOf(shown, design, golden.simulationIndex), currentStateOf(golden));
    EXPECT_EQ(componentIdsOfTheDesign(design), ids);
    EXPECT_FALSE(design.isUndoAvailable());
    EXPECT_EQ(design.getRedoDescription(), std::optional<std::string>("Apply optimization"));
}

INSTANTIATE_TEST_SUITE_P(Examples, OptimizerExitGolden,
                         ::testing::ValuesIn(optimizerExitExamples()),
                         Gui::Test::openDesignTestName);
INSTANTIATE_TEST_SUITE_P(Cases, OptimizerExitGoldenRun, ::testing::ValuesIn(optimizerExitCases()),
                         optimizerExitCaseTestName);

}  // namespace QtRocket::Gui
