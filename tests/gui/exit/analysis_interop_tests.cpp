// The interop check's saves of Milestone 7's analysis tools (plan section 14.6, "Interop"; the
// tests-exit scout's E8 and T11; the README of tools/openrocket-goldens, "Interop check"):
// DISABLED_ tests, which neither ctest nor CI runs, write QtRocket's saves of examples its GUI
// changed with the tools, and InteropCheck (interop.sh) has OpenRocket read them and compares each
// with its own load of the example changed the same way through its own API (its GuiEdit
// references, the inputs of kGuiEdits of tests/core/goldens/GuiInteropInputs.h):
// - ExtensionsInteropSave ("gui-extensions"): "Simulation extensions", each session a settings
//   dialog of its own (the Flight simulations tab's Edit, the Simulation options tab, OK): the
//   third simulation's Air-start configured (its launch altitude typed as 250 m) and its Roll
//   Control configured (its desired roll rate typed as -20 deg/s); the first simulation's "Copy
//   extension" of the third's Air-start (its configurator closed); the second simulation's Roll
//   Control deleted and a Stop Simulation added through "Add extension" (its stop time typed as
//   5 s). Each OK asks to run the edited simulation, which is out of date (OpenRocket bug 136):
//   the test cancels it ("Simulation extensions" is no design a GUI test may fly);
// - CustomExpressionsInteropSave ("gui-run-custom-expressions"): "A simple model rocket", the four
//   custom expressions of kGuiCustomExpressions made with Tools > Custom expressions (New
//   expression, the Expression Builder's fields typed, OK), the dialog closed, and the first
//   simulation run with the Run button on the application's executor (a fresh flight the GUI
//   tests may fly: its values are compared by InteropCheck with OpenRocket's reading of the file,
//   never pinned): its flight with the expressions' columns;
// - OptimizedInteropSave ("gui-optimized"): "A simple model rocket", Tools > Rocket optimization
//   with the case kGuiOptimizedCase of the optimizer goldens chosen in the dialog's widgets (its
//   modifiers added through the tree, the parameter, the goal, the sought value and the minimum
//   stability), Start, the run to its end (OpenRocket's path, goldenOptimizerDifferences()), Apply
//   optimization and Close: the design's new dimensions;
// - LandingDispersionInteropSave ("gui-landing-dispersion"): "A simple model rocket", the Flight
//   simulations tab's Monte Carlo button for its first simulation, the setup dialog's settings
//   changed as a user changes them (the run count kGuiLandingDispersionRuns typed into its spinner,
//   the seed kGuiLandingDispersionSeed into its field, and the rows of
//   kGuiLandingDispersionSpreads in the parameter table: a click on a distribution cell opens its
//   list, whose item is chosen; a double click on a spread cell opens its editor, whose text is
//   typed and committed with Enter), then Close, which keeps the settings in the simulation: no
//   analysis runs. The save's <landingdispersion>.
// Each runs in an application of its own (exit/InteropApplication.h: started as main() starts it,
// the Tools items served by its request files, the questions the test's script, the extensions'
// reports discarded) and ends with File > Save as (the storage option the chooser offers: the
// examples save their simulation data); the save is then copied into the directory of the interop
// check's saves as "<input>.zip-data.ork" (InteropSaves.h). The questions the steps do not answer
// fail the test. By hand, from the source tree, one command per line (the core's writer first: it
// removes the saves of an earlier run, these among them):
//
// clang-format off
//   build/<preset>/bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//   build/<preset>/bin/QtRocket_gui_tests --gtest_also_run_disabled_tests --gtest_filter='*InteropSave*'
//   tools/openrocket-goldens/interop.sh build/<preset>/interop-saves
// clang-format on

#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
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
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QSpinBox>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "CustomExpressionColumnChecks.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionList.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/main/CustomExpressionRequests.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationExtensionMenuTestSupport.h"
#include "exit/InteropApplication.h"
#include "exit/InteropSaves.h"
#include "exit/ScenarioInput.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenOptimizer.h"
#include "goldens/GuiInteropInputs.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::closeWithClick;
using Gui::Test::InteropApplication;
using QtRocket::Test::GuiEdit;
namespace Input = Gui::Test::ScenarioInput;

/// The unit of the roll rates of Roll Control's configurator in which the writer types the
/// desired roll rate (UnitGroup UNITS_ROLL's degrees per second).
constexpr std::string_view kDegreesPerSecond = "\u00b0/s";

/// The unit of a stability limit in calibers (the stability units' CaliberUnit).
constexpr std::string_view kCalibers = "cal";

/// How long a stability optimization may take before the test gives up waiting (a safety net
/// only a defect reaches: the run takes well under a second, under the sanitizers a few).
constexpr int kOptimizationSafetyNetMilliseconds = 300000;

/// The fixture of the writers: the test's directory, which holds the application's preferences
/// file and the save before it is copied.
class AnalysisInteropFixture : public Gui::Test::GuiTest
{
protected:
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    QtRocket::Test::TempDir m_directory;
};

using ExtensionsInteropSave        = AnalysisInteropFixture;
using CustomExpressionsInteropSave = AnalysisInteropFixture;
using OptimizedInteropSave         = AnalysisInteropFixture;
using LandingDispersionInteropSave = AnalysisInteropFixture;

/// The example of the edit of kGuiEdits of the input @p input: its original file of
/// data/examples; a test failure and an empty path when there is none.
[[nodiscard]] std::filesystem::path exampleOf(std::string_view input)
{
    const GuiEdit* const edit = QtRocket::Test::findGuiEdit(input);
    if (edit == nullptr)
    {
        ADD_FAILURE() << input << " is no input of kGuiEdits";
        return {};
    }
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(edit->example);
    if (example == nullptr)
    {
        ADD_FAILURE() << edit->example << " is no example of the goldens";
        return {};
    }
    return example->original;
}

/// Save as of @p window in @p application to the test's file of @p input in @p directory, with
/// the storage option the chooser offers (the simulation data, the examples' default), then the
/// save copied into the directory of the interop check's saves as "<input>.zip-data.ork"; what
/// went wrong, or "".
[[nodiscard]] std::string saveForTheInteropCheck(InteropApplication&            application,
                                                 const MainWindow&              window,
                                                 const QtRocket::Test::TempDir& directory,
                                                 std::string_view               input)
{
    const std::filesystem::path file = directory.resolve(std::format("{}.ork", input));
    if (std::string problem = application.saveAs(window, file); !problem.empty())
    {
        return problem;
    }
    if (application.prompts().offeredStorage() != std::vector<std::optional<bool>>{true})
    {
        return "Save as did not offer the simulation data once";
    }
    if (!window.document().isSaved())
    {
        return "the design is not saved";
    }
    const Result<std::filesystem::path> written =
        Gui::Test::writeInteropSave(file, Gui::Test::interopArchiveName(input, true));
    return written.has_value() ? std::string() : written.error().message;
}

// =================================================================================== extensions

/// What a session does in the settings dialog's Simulation options tab; what went wrong, or "".
using SessionSteps = std::function<std::string(SimulationOptionsPanel& panel)>;

/// The settings dialog that Edit opens: its Simulation options tab shown, @p steps made there,
/// then OK; what went wrong into @p problems.
class InTheSettingsDialog
{
public:
    InTheSettingsDialog(SessionSteps steps, std::string& problems)
      : m_steps(std::move(steps)), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationConfigDialog*>(&shown);
        if (dialog == nullptr)
        {
            *m_problems += "Edit opened no settings dialog\n";
            shown.close();
            return;
        }
        *m_problems +=
            Input::showTab(dialog->tabs(), SimulationConfigDialog::kSimulationOptionsTab);
        *m_problems += m_steps(dialog->optionsPanel());
        *m_problems += closeWithClick(*dialog, dialog->okButton(), "OK");
    }

private:
    SessionSteps m_steps;
    std::string* m_problems;
};

/// A session: Edit of @p simulation in @p window's Flight simulations tab, @p steps in its settings
/// dialog, OK; what went wrong, or "".
[[nodiscard]] std::string session(const MainWindow&                  window,
                                  const std::shared_ptr<Simulation>& simulation, SessionSteps steps)
{
    std::string problems;
    {
        const Gui::Test::NextModalDialog dialog{InTheSettingsDialog(std::move(steps), problems)};
        problems +=
            Gui::Test::clickForSimulation(window, simulation, &SimulationPanel::editButton, "Edit");
        if (!dialog.acted())
        {
            problems += "Edit opened no dialog\n";
        }
    }
    Input::settleAndDelete();
    return problems;
}

/// The configurator a Configure, a "Copy extension" or an "Add extension" opens: @p text typed
/// into its number field @p field in @p unit (none: nothing typed), then Close; what went wrong
/// into @p problems.
class TypeIntoTheNumberField
{
public:
    TypeIntoTheNumberField(QString field, std::string unit, std::string text, std::string& problems)
      : m_field(std::move(field)),
        m_unit(std::move(unit)),
        m_text(std::move(text)),
        m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        if (dialog == nullptr)
        {
            *m_problems += "not a configurator\n";
            shown.close();
            return;
        }
        if (!m_field.isEmpty())
        {
            const ConfigFields::NumberWidgets row = Gui::Test::numberRowOf(*dialog, m_field);
            if (row.spinBox == nullptr)
            {
                *m_problems += std::format("no field {}\n", QtStrings::toUtf8(m_field));
            }
            else
            {
                *m_problems += Input::typeValue(*row.spinBox, row.unitSelector, m_unit, m_text,
                                                QtStrings::toUtf8(m_field));
            }
        }
        *m_problems += closeWithClick(*dialog, dialog->closeButton(), "Close");
    }

private:
    QString      m_field;
    std::string  m_unit;
    std::string  m_text;
    std::string* m_problems;
};

/// The configurator of a Stop Simulation that "Add extension" opens: its Stop Time typed as
/// @p seconds, then Close; what went wrong into @p problems.
class TypeTheStopTime
{
public:
    TypeTheStopTime(std::string seconds, std::string& problems)
      : m_seconds(std::move(seconds)), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        if (dialog == nullptr)
        {
            *m_problems += "not a configurator\n";
            shown.close();
            return;
        }
        const SimulationExtensionConfiguratorDialog::CountWidgets stopTime =
            Gui::Test::countRowOf(*dialog, QStringLiteral("StopTime"));
        if (stopTime.spinBox == nullptr)
        {
            *m_problems += "no field StopTime\n";
        }
        else
        {
            *m_problems += Input::typeNumber(*stopTime.spinBox, "Stop Time", m_seconds);
        }
        *m_problems += closeWithClick(*dialog, dialog->closeButton(), "Close");
    }

private:
    std::string  m_seconds;
    std::string* m_problems;
};

/// The Configure button of the row @p row of @p panel's list clicked, the configurator it opens
/// answered by @p answer; what went wrong, or "".
[[nodiscard]] std::string configureRow(const SimulationOptionsPanel& panel, std::size_t row,
                                       const Gui::Test::NextModalDialog::Action& answer)
{
    const SimulationExtensionList& list = panel.extensionList();
    QPushButton* const             configure =
        row < list.extensionCount() ? list.configureButton(row) : nullptr;
    if (configure == nullptr)
    {
        return std::format("the row {} has no Configure\n", row);
    }
    std::string                      problems;
    const Gui::Test::NextModalDialog dialog{answer};
    problems += Input::click(*configure, "Configure");
    if (!dialog.acted())
    {
        problems += "Configure opened no configurator\n";
    }
    Input::settle();
    return problems;
}

/// "Add extension" of @p panel clicked, its menu's item at @p path chosen as a click on it does
/// (the menu closed, the item triggered); the configurator it opens answered by @p answer. What
/// went wrong, or "".
[[nodiscard]] std::string chooseFromTheMenu(const SimulationOptionsPanel&             panel,
                                            std::string_view                          path,
                                            const Gui::Test::NextModalDialog::Action& answer)
{
    std::string problems;
    {
        const Gui::Test::OffscreenPopupWarnings popup;
        problems += Input::click(panel.addExtensionButton(), "Add extension");
    }
    SimulationExtensionMenu& menu = panel.extensionMenu();
    if (!menu.isVisible())
    {
        problems += "Add extension shows no menu\n";
    }
    QAction* const item = Gui::Test::menuItem(menu, path);
    menu.hide();
    if (item == nullptr)
    {
        return problems + std::format("the menu has no {}\n", path);
    }
    const Gui::Test::NextModalDialog dialog{answer};
    item->trigger();
    if (!dialog.acted())
    {
        problems += std::format("{} opened no configurator\n", path);
    }
    Input::settle();
    return problems;
}

/// The first session's steps, in the third simulation's tab: its Air-start (the second row)
/// configured, the launch altitude 250 m, and its Roll Control (the first row) configured, the
/// desired roll rate -20 deg/s.
[[nodiscard]] std::string configureTheThird(const SimulationOptionsPanel& panel)
{
    std::string problems;
    problems += configureRow(
        panel, 1, TypeIntoTheNumberField(QStringLiteral("LaunchAltitude"), "m", "250", problems));
    problems +=
        configureRow(panel, 0,
                     TypeIntoTheNumberField(QStringLiteral("SetPoint"),
                                            std::string(kDegreesPerSecond), "-20", problems));
    return problems;
}

/// The second session's step, in the first simulation's tab: "Copy extension" of the third
/// simulation's Air-start, its configurator closed.
[[nodiscard]] std::string copyTheAirStart(const SimulationOptionsPanel& panel)
{
    std::string problems;
    problems += chooseFromTheMenu(
        panel, "Copy extension > Roll control + air-start > Air-start (250 m, 50 m/s)",
        TypeIntoTheNumberField(QString(), {}, {}, problems));
    return problems;
}

/// The third session's steps, in the second simulation's tab: its Roll Control (the only row)
/// deleted, then "Add extension" of a Stop Simulation, its stop time typed as 5 s.
[[nodiscard]] std::string replaceTheRollControl(const SimulationOptionsPanel& panel)
{
    const SimulationExtensionList& list = panel.extensionList();
    if (list.extensionCount() != 1)
    {
        return std::format("{} rows, not one\n", list.extensionCount());
    }
    std::string problems = Input::click(list.deleteButton(0), "Delete");
    Input::settle();
    problems += chooseFromTheMenu(panel, "Simulation Conditions > Stop Simulation",
                                  TypeTheStopTime("5", problems));
    return problems;
}

/// @p simulation's extensions as their ids' last part and names ("AirStart: Air-start (250 m, 50
/// m/s)"), with the simulation's status (getStatus() works it out, so the simulation is not
/// const): what the test compares after the sessions.
[[nodiscard]] std::vector<std::string> extensionLines(Simulation& simulation)
{
    std::vector<std::string> lines{std::format("status {}", name(simulation.getStatus()))};
    for (const std::shared_ptr<SimulationExtension>& extension :
         simulation.getSimulationExtensions())
    {
        const std::string id = extension->getId();
        lines.push_back(std::format("{}: {}", id.substr(id.rfind('.') + 1), extension->getName()));
    }
    return lines;
}

/// The names of the simulations of every run question @p script was asked, in order.
[[nodiscard]] std::vector<QStringList> runQuestions(const Gui::Test::ScriptedUserPrompts& script)
{
    std::vector<QStringList> questions;
    questions.reserve(script.runSimulationsQuestions().size());
    for (const Gui::Test::ScriptedUserPrompts::RunSimulationsQuestion& question :
         script.runSimulationsQuestions())
    {
        questions.push_back(question.simulationNames);
    }
    return questions;
}

// The save of the extensions QtRocket's GUI configured, copied, deleted and added in the
// Simulation options tab of "Simulation extensions" (see the head of the file), for the interop
// check's input "gui-extensions": a DISABLED_ test, which neither ctest nor CI runs. It writes
// build/<preset>/interop-saves/gui-extensions.zip-data.ork (or into the directory of
// --interop-saves=<directory>), replacing the one an earlier run wrote, and touches no other file.
TEST_F(ExtensionsInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const std::filesystem::path example = exampleOf(QtRocket::Test::kGuiExtensionsInput);
    ASSERT_FALSE(example.empty());
    InteropApplication      application(directory().path());
    std::string             problem;
    const MainWindow* const window = application.openThroughTheMenu(example, problem);
    ASSERT_NE(window, nullptr) << problem;
    const OpenRocketDocument& document = window->document();
    ASSERT_EQ(document.getSimulationCount(), 3U);

    // Each OK asks to run the simulation it changed (out of date, OpenRocket bug 136): cancelled.
    // The simulations are looked up at each use (an edit may replace them).
    const UserPrompts::RunSimulationsAnswer cancelled{.cancelled = true, .allSuccessful = false};
    application.script().answerRunSimulations(cancelled);
    EXPECT_EQ(session(*window, document.getSimulation(2), configureTheThird), "");
    application.script().answerRunSimulations(cancelled);
    EXPECT_EQ(session(*window, document.getSimulation(0), copyTheAirStart), "");
    application.script().answerRunSimulations(cancelled);
    EXPECT_EQ(session(*window, document.getSimulation(1), replaceTheRollControl), "");
    ASSERT_EQ(document.getSimulationCount(), 3U);
    EXPECT_EQ(
        runQuestions(application.script()),
        (std::vector<QStringList>{{QtStrings::fromUtf8(document.getSimulation(2)->getName())},
                                  {QtStrings::fromUtf8(document.getSimulation(0)->getName())},
                                  {QtStrings::fromUtf8(document.getSimulation(1)->getName())}}));
    EXPECT_EQ(application.script().unusedAnswers(), 0U);

    // The extensions (their values are compared by InteropCheck with OpenRocket's reference), the
    // three simulations out of date.
    EXPECT_EQ(extensionLines(*document.getSimulation(0)),
              (std::vector<std::string>{"status OUTDATED", "AirStart: Air-start (250 m, 50 m/s)"}));
    EXPECT_EQ(extensionLines(*document.getSimulation(1)),
              (std::vector<std::string>{"status OUTDATED", "StopSimulation: Stop Simulation"}));
    EXPECT_EQ(extensionLines(*document.getSimulation(2)),
              (std::vector<std::string>{"status OUTDATED", "RollControl: Roll Control",
                                        "AirStart: Air-start (250 m, 50 m/s)"}));

    EXPECT_EQ(saveForTheInteropCheck(application, *window, directory(),
                                     QtRocket::Test::kGuiExtensionsInput),
              "");
}

// ============================================================================ custom expressions

/// The builder of New expression: @p expression's name, symbol, unit and expression typed into
/// its fields, then OK; what went wrong into @p problems.
class TypeTheNewExpression
{
public:
    TypeTheNewExpression(const QtRocket::Test::GuiCustomExpression& expression,
                         std::string&                               problems) noexcept
      : m_expression(&expression), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
        if (builder == nullptr)
        {
            *m_problems += "not the builder\n";
            shown.close();
            return;
        }
        *m_problems +=
            Input::typeText(builder->nameField(), "Name", std::string(m_expression->name));
        *m_problems +=
            Input::typeText(builder->symbolField(), "Symbol", std::string(m_expression->symbol));
        *m_problems +=
            Input::typeText(builder->unitField(), "Units", std::string(m_expression->unit));
        *m_problems += Input::typeText(builder->expressionField(), "Expression",
                                       std::string(m_expression->expression));
        *m_problems += closeWithClick(*builder, builder->okButton(), "OK");
    }

private:
    const QtRocket::Test::GuiCustomExpression* m_expression;
    std::string*                               m_problems;
};

/// New expression of @p panel, @p expression typed into the builder it opens, OK; what went
/// wrong, or "".
[[nodiscard]] std::string newExpression(const CustomExpressionPanel&               panel,
                                        const QtRocket::Test::GuiCustomExpression& expression)
{
    std::string problems;
    {
        const Gui::Test::NextModalDialog build{TypeTheNewExpression(expression, problems)};
        problems += Input::click(panel.newExpressionButton(), "New expression");
        if (!build.acted())
        {
            problems += "New expression opened no builder\n";
        }
    }
    Input::settle();
    return problems;
}

/// Each expression of kGuiCustomExpressions made in @p panel with New expression (newExpression()),
/// in order; what went wrong, or "".
[[nodiscard]] std::string makeTheExpressions(const CustomExpressionPanel& panel)
{
    std::string problems;
    for (const QtRocket::Test::GuiCustomExpression& expression :
         QtRocket::Test::kGuiCustomExpressions)
    {
        if (std::string problem = newExpression(panel, expression); !problem.empty())
        {
            problems += std::format("{}: {}", expression.name, problem);
        }
    }
    return problems;
}

/// @p document's custom expressions, each as "name [symbol] unit = expression".
[[nodiscard]] std::vector<std::string> expressionLines(const OpenRocketDocument& document)
{
    std::vector<std::string> lines;
    lines.reserve(document.getCustomExpressions().size());
    for (const CustomExpression& expression : document.getCustomExpressions())
    {
        lines.push_back(std::format("{} [{}] {} = {}", expression.getName(), expression.getSymbol(),
                                    expression.getUnit(), expression.getExpressionString()));
    }
    return lines;
}

/// kGuiCustomExpressions as expressionLines() gives them.
[[nodiscard]] std::vector<std::string> tableExpressionLines()
{
    std::vector<std::string> lines;
    lines.reserve(QtRocket::Test::kGuiCustomExpressions.size());
    for (const QtRocket::Test::GuiCustomExpression& expression :
         QtRocket::Test::kGuiCustomExpressions)
    {
        lines.push_back(std::format("{} [{}] {} = {}", expression.name, expression.symbol,
                                    expression.unit, expression.expression));
    }
    return lines;
}

/// How many rows of @p branch hold a value of @p type (not NaN).
[[nodiscard]] std::size_t setRows(const FlightDataBranch& branch, const FlightDataType& type)
{
    std::size_t set = 0;
    for (std::size_t row = 0; row < branch.getLength(); ++row)
    {
        if (!std::isnan(branch.getByIndex(type, row).value_or(std::nan(""))))
        {
            ++set;
        }
    }
    return set;
}

/// What is wrong with the expressions' columns of @p simulation's flight, a run of @p document's
/// first simulation with its expressions, or "": the first expression (the altitude) is the
/// flight's altitude row by row (altitudeExpressionProblem()), and every expression has more
/// than half of each branch's rows set (a fresh flight: no value is pinned; InteropCheck compares
/// OpenRocket's reading of the saved columns with the file).
[[nodiscard]] std::string expressionColumnsProblem(const OpenRocketDocument& document,
                                                   const Simulation&         simulation)
{
    const std::shared_ptr<FlightData>& data = simulation.getSimulatedData();
    if (data == nullptr || data->getBranchCount() == 0)
    {
        return "the run left no flight";
    }
    const std::vector<CustomExpression>& expressions = document.getCustomExpressions();
    if (expressions.empty())
    {
        return "the design has no expressions";
    }
    const FlightDataType& altitude = expressions.front().getType();
    std::string           problems = Gui::Test::altitudeExpressionProblem(*data, altitude);
    for (const CustomExpression& expression : expressions)
    {
        const FlightDataType& type = expression.getType();
        for (std::size_t b = 0; b < data->getBranchCount(); ++b)
        {
            const FlightDataBranch& branch = data->getBranch(b);
            if (setRows(branch, type) * 2 <= branch.getLength())
            {
                problems +=
                    std::format("{}: {} of {} rows of branch {} set\n", expression.getName(),
                                setRows(branch, type), branch.getLength(), b);
            }
        }
    }
    return problems;
}

// The save of "A simple model rocket" with the custom expressions QtRocket's GUI made and its first
// simulation run with them (see the head of the file), for the interop check's input
// "gui-run-custom-expressions": a DISABLED_ test, which neither ctest nor CI runs. It writes
// build/<preset>/interop-saves/gui-run-custom-expressions.zip-data.ork (or into the directory of
// --interop-saves=<directory>), replacing the one an earlier run wrote, and touches no other file.
// The run goes on the application's threads, so the tsan preset's build of this test is the check
// of its threads (CLAUDE.md, Threads).
TEST_F(CustomExpressionsInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const std::filesystem::path example = exampleOf(QtRocket::Test::kGuiRunCustomExpressionsInput);
    ASSERT_FALSE(example.empty());
    InteropApplication      application(directory().path());
    std::string             problem;
    const MainWindow* const window = application.openThroughTheMenu(example, problem);
    ASSERT_NE(window, nullptr) << problem;
    const OpenRocketDocument& document = window->document();

    // Tools > Custom expressions, the four expressions made with New expression, Close.
    ASSERT_EQ(Input::triggerAction(window->menus().customExpressionsAction(),
                                   "Tools > Custom expressions"),
              "");
    Input::settle();
    const CustomExpressionDialog* const dialog =
        application.session().customExpressionRequests().dialog(*window);
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(makeTheExpressions(dialog->panel()), "");
    EXPECT_EQ(expressionLines(document), tableExpressionLines());
    EXPECT_EQ(Input::click(dialog->panel().closeButton(), "Close"), "");
    Input::settleAndDelete();
    EXPECT_EQ(application.session().customExpressionRequests().dialog(*window), nullptr);

    // The run of the first simulation: one run dialog, which ended with the run successful; the
    // simulation up to date with the flight it got, the expressions' columns in it.
    ASSERT_TRUE(QtRocket::Test::findGuiEdit(QtRocket::Test::kGuiRunCustomExpressionsInput)
                    ->runsFirstSimulation);
    const std::shared_ptr<Simulation> simulation = document.getSimulation(0);
    application.script().answerRunSimulationsWith(
        Gui::Test::InteropRunDialog(application.script()));
    ASSERT_EQ(
        Gui::Test::clickForSimulation(*window, simulation, &SimulationPanel::runButton, "Run"), "");
    EXPECT_EQ(runQuestions(application.script()),
              std::vector<QStringList>{{QtStrings::fromUtf8(simulation->getName())}});
    EXPECT_EQ(simulation->getStatus(), Simulation::Status::UPTODATE);
    EXPECT_TRUE(application.waitUntilTheExecutorIsIdle());
    EXPECT_EQ(expressionColumnsProblem(document, *simulation), "");

    EXPECT_EQ(saveForTheInteropCheck(application, *window, directory(),
                                     QtRocket::Test::kGuiRunCustomExpressionsInput),
              "");
}

// =================================================================================== optimizer

/// The modifier of @p dialog's tree of @p wanted's component (by its path in the working copy)
/// and name; a test failure and null when there is none.
[[nodiscard]] std::shared_ptr<SimulationModifier> treeModifierOf(
    const GeneralOptimizationDialog& dialog, const QtRocket::Test::GoldenOptimizerModifier& wanted)
{
    const RocketComponent* const component =
        QtRocket::Test::componentAtGoldenPath(dialog.workingCopy().getRocket(), wanted.path);
    if (component == nullptr)
    {
        ADD_FAILURE() << "no component at " << wanted.path;
        return nullptr;
    }
    for (const std::shared_ptr<SimulationModifier>& modifier : dialog.treeModel().modifiers())
    {
        if (modifier->getRelatedComponent().id == component->getId() &&
            modifier->getName() == wanted.name)
        {
            return modifier;
        }
    }
    ADD_FAILURE() << "no modifier " << wanted.name << " of " << component->getName();
    return nullptr;
}

/// @p golden's modifiers selected in @p dialog's tree and added with Add, in order, each with the
/// case's range; what went wrong, or "".
[[nodiscard]] std::string addTheModifiers(const GeneralOptimizationDialog&           dialog,
                                          const QtRocket::Test::GoldenOptimizerCase& golden)
{
    std::string problems;
    for (const QtRocket::Test::GoldenOptimizerModifier& wanted : golden.modifiers)
    {
        const std::shared_ptr<SimulationModifier> modifier = treeModifierOf(dialog, wanted);
        if (modifier == nullptr)
        {
            return problems +
                   std::format("{}: {} is not in the tree\n", wanted.component, wanted.name);
        }
        dialog.tree().selectModifiers(std::span(&modifier, 1));
        problems += Input::click(dialog.addButton(), "Add");
        if (!dialog.tableModel().contains(*modifier))
        {
            problems += std::format("{}: {} was not added\n", wanted.component, wanted.name);
        }
        else if (modifier->getMinValue() != wanted.min || modifier->getMaxValue() != wanted.max)
        {
            problems += std::format("{}: {} has the range [{}, {}]\n", wanted.component,
                                    wanted.name, modifier->getMinValue(), modifier->getMaxValue());
        }
    }
    return problems;
}

/// @p shown typed into @p spinBox, named @p field, in @p unit (chosen first in its selector
/// @p selector), unless the field shows that value in that unit already; what went wrong, or "".
[[nodiscard]] std::string typeTheShownValue(UnitSpinBox& spinBox, UnitSelector& selector,
                                            const std::string& unit, double shown,
                                            std::string_view field)
{
    const DoubleBinding& binding = *spinBox.binding();
    if (binding.getCurrentUnit().getUnit() == unit &&
        binding.getCurrentUnit().toUnit(binding.value()) == shown)
    {
        return {};
    }
    return Input::typeValue(spinBox, &selector, unit, Strings::javaDoubleToString(shown), field);
}

/// The item @p text of @p combo, named @p name, chosen as a user does, unless it is shown already;
/// what went wrong, or "".
[[nodiscard]] std::string chooseTheText(QComboBox& combo, std::string_view text,
                                        std::string_view name)
{
    const int index = combo.findText(QtStrings::fromUtf8(text));
    if (index < 0)
    {
        return std::format("{} has no item {}\n", name, text);
    }
    return combo.currentIndex() == index ? std::string()
                                         : Input::chooseComboItem(combo, index, name);
}

/// @p golden's parameter, goal, sought value and stability limits chosen in @p dialog's widgets as
/// a user does (the parameter first: its choice resets the sought value); what went wrong, or "".
[[nodiscard]] std::string chooseTheGoal(const GeneralOptimizationDialog&           dialog,
                                        const QtRocket::Test::GoldenOptimizerCase& golden)
{
    const QtRocket::Test::GoldenOptimizerDomain& domain = golden.domain;
    if (golden.goal != QtRocket::Test::GoldenOptimizerGoal::SEEK || !domain.stability ||
        domain.minAbsolute || !std::isnan(domain.maximum))
    {
        return "the case is no seek with a minimum stability in calibers alone\n";
    }
    // The combo box names a simulation with its configuration (Java's createSimulationName()).
    std::string problems;
    const int   simulation = static_cast<int>(golden.simulationIndex);
    if (dialog.simulationCombo().currentIndex() != simulation)
    {
        problems +=
            Input::chooseComboItem(dialog.simulationCombo(), simulation, "Optimize simulation");
    }
    problems +=
        chooseTheText(dialog.parameterCombo(), golden.parameterName, "Optimization parameter");
    const int seek = static_cast<int>(GeneralOptimizationDialog::Goal::SEEK);
    if (dialog.goalCombo().currentIndex() != seek)
    {
        problems += Input::chooseComboItem(dialog.goalCombo(), seek, "Optimization goal");
    }
    // The sought value in the unit the field shows (the case's SI value converted); the minimum
    // stability in calibers, the unit of a limit that is not absolute.
    const Unit& seekUnit = dialog.seekSpinBox().binding()->getCurrentUnit();
    problems +=
        typeTheShownValue(dialog.seekSpinBox(), dialog.seekUnitSelector(), seekUnit.getUnit(),
                          seekUnit.toUnit(golden.seekValue), "Optimization goal value");
    if (!dialog.minimumStabilityBox().isChecked())
    {
        problems += Input::setChecked(dialog.minimumStabilityBox(), true, "Minimum stability");
    }
    problems +=
        typeTheShownValue(dialog.minimumStabilitySpinBox(), dialog.minimumStabilityUnitSelector(),
                          std::string(kCalibers), domain.minimum, "Minimum stability");
    if (dialog.maximumStabilityBox().isChecked())
    {
        problems += Input::setChecked(dialog.maximumStabilityBox(), false, "Maximum stability");
    }
    return problems;
}

/// What the test hears of a run, as the core's goldens take one (GoldenOptimizerRun).
struct HeardRun
{
    QtRocket::Test::GoldenOptimizerRun run;
    int                                doneCount{0};
};

/// Hears @p worker into @p heard (after the dialog: its handlers have run when these run).
void hearTheRun(OptimizationWorker& worker, HeardRun& heard)
{
    QObject::connect(&worker, &OptimizationWorker::functionEvaluated, &worker,
                     [&heard](const std::vector<FunctionEvaluationData>& data) {
                         heard.run.heard.insert(heard.run.heard.end(), data.begin(), data.end());
                     });
    QObject::connect(&worker, &OptimizationWorker::optimizationStepTaken, &worker,
                     [&heard](const std::vector<OptimizationStepData>& data) {
                         heard.run.steps.insert(heard.run.steps.end(), data.begin(), data.end());
                     });
    QObject::connect(&worker, &OptimizationWorker::done, &worker,
                     [&heard, &worker](const std::optional<Error>& error) {
                         ++heard.doneCount;
                         heard.run.error = error;
                         if (const FunctionOptimizer* const optimizer = worker.optimizer();
                             optimizer != nullptr)
                         {
                             heard.run.status       = optimizer->status();
                             heard.run.evaluations  = optimizer->cache().evaluations();
                             heard.run.optimum      = optimizer->optimumPoint();
                             heard.run.optimumValue = optimizer->optimumValue();
                         }
                     });
}

/// Start of @p dialog clicked and its run heard into @p heard to its end; what went wrong, or "".
[[nodiscard]] std::string runToTheEnd(const GeneralOptimizationDialog& dialog, HeardRun& heard)
{
    std::string               problems = Input::click(dialog.startButton(), "Start");
    OptimizationWorker* const worker   = dialog.worker();
    if (worker == nullptr)
    {
        return problems + "Start made no worker\n";
    }
    hearTheRun(*worker, heard);
    if (!QTest::qWaitFor([&heard] { return heard.doneCount > 0; },
                         kOptimizationSafetyNetMilliseconds))
    {
        problems += "the run did not end within the safety net\n";
    }
    Input::settle();
    return problems;
}

/// What differs between the values of @p dialog's chosen modifiers in the design's simulation of
/// the case @p golden and in the working copy's, or "": Apply optimization put the working copy's
/// components, at the run's last point, into the design.
[[nodiscard]] std::string appliedProblem(const GeneralOptimizationDialog&           dialog,
                                         const QtRocket::Test::GoldenOptimizerCase& golden)
{
    const OpenRocketDocument& design = dialog.baseDocument();
    if (golden.simulationIndex >= design.getSimulationCount())
    {
        return "the design has not the case's simulation";
    }
    const Simulation& applied = *design.getSimulation(golden.simulationIndex);
    std::string       problems;
    for (const std::shared_ptr<SimulationModifier>& modifier : dialog.tableModel().modifiers())
    {
        const Result<double> ours   = modifier->getCurrentSIValue(applied);
        const Result<double> copied = modifier->getCurrentSIValue(dialog.selectedSimulation());
        if (!ours.has_value() || !copied.has_value() || *ours != *copied)
        {
            problems += std::format("{}: the design's value is not the working copy's\n",
                                    modifier->getName());
        }
    }
    return problems;
}

/// @p differences, one per line; "" when there are none.
[[nodiscard]] std::string joinedLines(const std::vector<std::string>& differences)
{
    std::string text;
    for (const std::string& difference : differences)
    {
        text += difference + "\n";
    }
    return text;
}

/// The Rocket optimization dialog of @p window, which Tools > Rocket optimization opened; null
/// when it has none.
[[nodiscard]] GeneralOptimizationDialog* optimizationDialogOf(const MainWindow& window)
{
    return window.findChild<GeneralOptimizationDialog*>();
}

// The save of "A simple model rocket" with the stability optimization of kGuiOptimizedCase that
// QtRocket's GUI ran and applied (see the head of the file), for the interop check's input
// "gui-optimized": a DISABLED_ test, which neither ctest nor CI runs. It writes
// build/<preset>/interop-saves/gui-optimized.zip-data.ork (or into the directory of
// --interop-saves=<directory>), replacing the one an earlier run wrote, and touches no other file.
TEST_F(OptimizedInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const std::filesystem::path example = exampleOf(QtRocket::Test::kGuiOptimizedInput);
    ASSERT_FALSE(example.empty());
    const Result<QtRocket::Test::GoldenOptimizerCase> golden =
        QtRocket::Test::loadGoldenOptimizerCase(QtRocket::Test::kGuiOptimizedCase);
    ASSERT_TRUE(golden.has_value()) << golden.error().message;
    ASSERT_EQ(golden->input,
              QtRocket::Test::findGuiEdit(QtRocket::Test::kGuiOptimizedInput)->example);
    InteropApplication      application(directory().path());
    std::string             problem;
    const MainWindow* const window = application.openThroughTheMenu(example, problem);
    ASSERT_NE(window, nullptr) << problem;

    // Tools > Rocket optimization, the case chosen in the dialog's widgets, its run to its end: the
    // path OpenRocket's own run of the case took (its hand-overs at every turn of the event loop
    // and its toggle's lock without delay, as in the dialog's tests).
    ASSERT_EQ(
        Input::triggerAction(window->menus().optimizationAction(), "Tools > Rocket optimization"),
        "");
    Input::settle();
    GeneralOptimizationDialog* const dialog = optimizationDialogOf(*window);
    ASSERT_NE(dialog, nullptr);
    dialog->setPurgeInterval(std::chrono::milliseconds{0});
    dialog->setStartLockInterval(std::chrono::milliseconds{0});
    ASSERT_EQ(addTheModifiers(*dialog, *golden), "");
    ASSERT_EQ(chooseTheGoal(*dialog, *golden), "");
    HeardRun heard;
    ASSERT_EQ(runToTheEnd(*dialog, heard), "");
    EXPECT_EQ(joinedLines(QtRocket::Test::goldenOptimizerDifferences(*golden, heard.run)), "");

    // Apply optimization: the design takes the working copy's components; Close.
    EXPECT_EQ(Input::click(dialog->applyButton(), "Apply optimization"), "");
    Input::settle();
    EXPECT_FALSE(window->document().isSaved());
    EXPECT_EQ(appliedProblem(*dialog, *golden), "");
    EXPECT_EQ(Input::click(dialog->closeButton(), "Close"), "");
    Input::settleAndDelete();
    EXPECT_EQ(optimizationDialogOf(*window), nullptr);

    EXPECT_EQ(saveForTheInteropCheck(application, *window, directory(),
                                     QtRocket::Test::kGuiOptimizedInput),
              "");
}

// =================================================================================== Monte Carlo

using ParameterModel = LandingDispersionParameterModel;

/// The Monte Carlo setup dialog of @p window, which its Monte Carlo button opened (a child of the
/// window); null when it has none.
[[nodiscard]] LandingDispersionDialog* landingDispersionDialogOf(const MainWindow& window)
{
    return window.findChild<LandingDispersionDialog*>(QString(), Qt::FindDirectChildrenOnly);
}

/// The row of @p model of @p parameter; -1 when there is none.
[[nodiscard]] int parameterRowOf(const ParameterModel& model, MonteCarloParameter parameter)
{
    const std::vector<ParameterModel::Row>& rows = model.rows();
    for (std::size_t row = 0; row < rows.size(); ++row)
    {
        if (rows[row].parameter == parameter)
        {
            return static_cast<int>(row);
        }
    }
    return -1;
}

/// A click on the cell @p cell of @p table, named @p name, where a user clicks it (its middle,
/// scrolled into view); what went wrong, or "".
[[nodiscard]] std::string clickCell(QTableView& table, const QModelIndex& cell,
                                    std::string_view name)
{
    table.scrollTo(cell);
    const QRect rect = table.visualRect(cell);
    if (!table.viewport()->rect().contains(rect.center()))
    {
        return std::format("the cell {} is not in view\n", name);
    }
    QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    Input::settle();
    return table.currentIndex() == cell
               ? std::string()
               : std::format("a click on the cell {} does not make it the current one\n", name);
}

/// @p distribution chosen for the row @p row of @p dialog's parameter table, named @p name, as a
/// user chooses it: a click on its distribution cell opens the list (the dialog's single-click
/// rule, Java's DefaultCellEditor of a JComboBox), whose item is chosen, which commits it and
/// closes the list. What went wrong, or "".
[[nodiscard]] std::string chooseDistribution(const LandingDispersionDialog& dialog, int row,
                                             MonteCarloDistribution distribution,
                                             std::string_view       name)
{
    QTableView&       table = dialog.parameterTable();
    const QModelIndex cell =
        dialog.parameterModel().index(row, ParameterModel::kDistributionColumn);
    std::string problem = clickCell(table, cell, name);
    auto* const editor  = qobject_cast<MonteCarloDistributionComboBox*>(table.indexWidget(cell));
    if (editor == nullptr)
    {
        return problem + std::format("a click on the distribution of {} opens no list\n", name);
    }
    problem += Input::chooseComboItem(*editor,
                                      MonteCarloDistributionComboBox::indexOf(distribution), name);
    Input::settleAndDelete();
    if (table.indexWidget(cell) != nullptr)
    {
        problem += std::format("the list of {} stays open after its choice\n", name);
    }
    return problem;
}

/// @p text typed as the spread of the row @p row of @p dialog's parameter table, named @p name, as
/// a user types it: a double click on its spread cell (a click, then the double click: the table's
/// DoubleClicked trigger) opens the editor, the text is typed over its own, and Enter commits it
/// and closes the editor, the dialog staying on its setup card (no analysis starts). What went
/// wrong, or "".
[[nodiscard]] std::string typeSpread(const LandingDispersionDialog& dialog, int row,
                                     std::string_view text, std::string_view name)
{
    QTableView&       table   = dialog.parameterTable();
    const QModelIndex cell    = dialog.parameterModel().index(row, ParameterModel::kSpreadColumn);
    std::string       problem = clickCell(table, cell, name);
    const QPoint      middle  = table.visualRect(cell).center();
    QTest::mouseDClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, middle);
    QTest::mouseRelease(table.viewport(), Qt::LeftButton, Qt::NoModifier, middle);
    Input::settle();
    auto* const editor = qobject_cast<QLineEdit*>(table.indexWidget(cell));
    if (editor == nullptr)
    {
        return problem + std::format("a double click on the spread of {} opens no editor\n", name);
    }
    problem += Input::typeText(*editor, name, std::string(text));
    QTest::keyClick(editor, Qt::Key_Return);
    Input::settleAndDelete();
    if (table.indexWidget(cell) != nullptr)
    {
        problem += std::format("the editor of {} stays open after Enter\n", name);
    }
    if (dialog.isRunning() || dialog.cards().currentIndex() != LandingDispersionDialog::kSetupCard)
    {
        problem += std::format("Enter in the editor of {} started an analysis\n", name);
    }
    return problem;
}

/// @p text typed over the run count of @p dialog ("Dispersed runs", its text selected, then the
/// keys, which the spinner takes as they come); what went wrong, or "".
[[nodiscard]] std::string typeRunCount(const LandingDispersionDialog& dialog, std::string_view text)
{
    QSpinBox&   spinner = dialog.runCountSpinner();
    std::string problem = Input::focusOn(spinner, "Dispersed runs");
    spinner.selectAll();
    QTest::keyClicks(&spinner, QtStrings::fromUtf8(text));
    Input::settle();
    const std::optional<int> runs = Strings::parseInt(text);
    if (!runs.has_value() || spinner.value() != *runs)
    {
        problem += std::format("the run count is {} after {} was typed\n", spinner.value(), text);
    }
    return problem;
}

/// The rows of kGuiLandingDispersionSpreads changed in @p dialog's parameter table as a user
/// changes them (each row's distribution when it is another than the one it shows, then its spread
/// when the table types one); what went wrong, or "".
[[nodiscard]] std::string changeTheSpreads(const LandingDispersionDialog& dialog)
{
    std::string problems;
    for (const QtRocket::Test::GuiLandingDispersionSpread& spread :
         QtRocket::Test::kGuiLandingDispersionSpreads)
    {
        const std::optional<MonteCarloParameter> parameter =
            QtRocket::Test::guiLandingDispersionParameter(spread);
        const std::optional<MonteCarloDistribution> distribution =
            QtRocket::Test::guiLandingDispersionDistribution(spread);
        const int row =
            parameter.has_value() ? parameterRowOf(dialog.parameterModel(), *parameter) : -1;
        if (row < 0 || !distribution.has_value())
        {
            problems += std::format("the table has no row {} or no distribution {}\n",
                                    spread.parameter, spread.distribution);
            continue;
        }
        if (dialog.parameterModel().row(row).distribution != *distribution)
        {
            problems += chooseDistribution(dialog, row, *distribution, spread.parameter);
        }
        if (!spread.spread.empty())
        {
            problems += typeSpread(dialog, row, spread.spread, spread.parameter);
        }
    }
    return problems;
}

/// @p settings as lines, as InteropCheck describes a simulation's landing-dispersion settings
/// (its landingDispersions(), without the simulation's index): "runs <count>, seed <seed>", then
/// each uncertainty in the parameters' order as "<PARAMETER> <DISTRIBUTION> <spread>" (the spread
/// as Java's Double.toString() writes it); "no settings" for none.
[[nodiscard]] std::vector<std::string> landingDispersionLines(
    const std::optional<MonteCarloSettings>& settings)
{
    if (!settings.has_value())
    {
        return {"no settings"};
    }
    std::vector<std::string> lines{
        std::format("runs {}, seed {}", settings->getRunCount(), settings->getSeed())};
    for (const auto& [parameter, uncertainty] : settings->getUncertainties())
    {
        lines.push_back(std::format("{} {} {}", monteCarloParameterName(parameter),
                                    monteCarloDistributionName(uncertainty.distribution()),
                                    Strings::javaDoubleToString(uncertainty.spread())));
    }
    return lines;
}

/// The lines (landingDispersionLines()) of the settings the dialog of @p model's rows makes of the
/// changes of kGuiLandingDispersionSpreads, with the run count kGuiLandingDispersionRuns and the
/// seed kGuiLandingDispersionSeed (Java's buildSettings(): each row's spread, typed or the row's
/// default, times its unit's multiplier; a spread of 0 leaves the parameter out), worked out from
/// the table before any change: what the simulation must hold after Close.
[[nodiscard]] std::vector<std::string> expectedLandingDispersionLines(const ParameterModel& model)
{
    std::vector<std::string> lines{std::format("runs {}, seed {}",
                                               QtRocket::Test::kGuiLandingDispersionRuns,
                                               QtRocket::Test::kGuiLandingDispersionSeed)};
    for (const ParameterModel::Row& row : model.rows())
    {
        MonteCarloDistribution distribution = MonteCarloDistribution::NORMAL;
        double                 spread       = row.defaultSpread;
        for (const QtRocket::Test::GuiLandingDispersionSpread& change :
             QtRocket::Test::kGuiLandingDispersionSpreads)
        {
            if (QtRocket::Test::guiLandingDispersionParameter(change) != row.parameter)
            {
                continue;
            }
            distribution = QtRocket::Test::guiLandingDispersionDistribution(change).value_or(
                MonteCarloDistribution::NORMAL);
            if (!change.spread.empty())
            {
                spread = Strings::javaParseDouble(change.spread).value_or(-1.0);
            }
        }
        const double internalSpread = spread * row.internalUnitsPerDisplayUnit;
        if (internalSpread != 0.0)
        {
            lines.push_back(std::format("{} {} {}", monteCarloParameterName(row.parameter),
                                        monteCarloDistributionName(distribution),
                                        Strings::javaDoubleToString(internalSpread)));
        }
    }
    return lines;
}

// The save of "A simple model rocket" with the Monte Carlo settings QtRocket's GUI set for its
// first simulation (see the head of the file), for the interop check's input
// "gui-landing-dispersion": a DISABLED_ test, which neither ctest nor CI runs. It writes
// build/<preset>/interop-saves/gui-landing-dispersion.zip-data.ork (or into the directory of
// --interop-saves=<directory>), replacing the one an earlier run wrote, and touches no other file.
TEST_F(LandingDispersionInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const std::filesystem::path example = exampleOf(QtRocket::Test::kGuiLandingDispersionInput);
    ASSERT_FALSE(example.empty());
    InteropApplication      application(directory().path());
    std::string             problem;
    const MainWindow* const window = application.openThroughTheMenu(example, problem);
    ASSERT_NE(window, nullptr) << problem;
    const OpenRocketDocument&         document   = window->document();
    const std::shared_ptr<Simulation> simulation = document.getSimulation(0);
    ASSERT_FALSE(simulation->getLandingDispersionSettings().has_value());
    const Simulation::Status status = simulation->getStatus();

    // The tab's Monte Carlo button: the setup dialog opens (modal to the application, the call
    // returning at once).
    ASSERT_EQ(Gui::Test::clickForSimulation(
                  *window, simulation, &SimulationPanel::landingDispersionButton, "Monte Carlo"),
              "");
    LandingDispersionDialog* const dialog = landingDispersionDialogOf(*window);
    ASSERT_NE(dialog, nullptr);
    ASSERT_TRUE(dialog->isVisible());
    const std::vector<std::string> expected =
        expectedLandingDispersionLines(dialog->parameterModel());

    // The settings changed as a user changes them, then Close, which keeps them (no run).
    EXPECT_EQ(typeRunCount(*dialog, QtRocket::Test::kGuiLandingDispersionRuns), "");
    EXPECT_EQ(Input::typeText(dialog->seedField(), "Master seed",
                              std::string(QtRocket::Test::kGuiLandingDispersionSeed)),
              "");
    EXPECT_EQ(changeTheSpreads(*dialog), "");
    EXPECT_EQ(closeWithClick(*dialog, dialog->closeButton(), "Close"), "");
    Input::settleAndDelete();
    EXPECT_EQ(landingDispersionDialogOf(*window), nullptr);
    EXPECT_EQ(window->findChild<LandingDispersionResultsDialog*>(), nullptr);
    EXPECT_EQ(window->landingDispersionCache().size(), 0U);
    EXPECT_FALSE(document.isSaved());

    // The simulation keeps the settings, its status as it was.
    EXPECT_EQ(landingDispersionLines(simulation->getLandingDispersionSettings()), expected);
    EXPECT_EQ(simulation->getStatus(), status);

    EXPECT_EQ(saveForTheInteropCheck(application, *window, directory(),
                                     QtRocket::Test::kGuiLandingDispersionInput),
              "");
}

}  // namespace

}  // namespace QtRocket::Gui
