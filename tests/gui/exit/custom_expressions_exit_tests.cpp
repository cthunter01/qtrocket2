// The exit suite of Milestone 7's custom expressions (plan section 14.6's GUI exits,
// CustomExpressionsExitGolden; the tests-exit scout's E3 and T7c; Milestone 7 run 4, part T2):
// designs with custom expressions that OpenRocket made and saved itself (the gui-pins family
// custom-expressions, simulation/customexpression/CustomExpressionsDialogPins.h: the plain .ork
// files beside its table), each opened through File > Open of a New design's window (exit/
// OpenDesignWindows.h), as a user opens it, its expressions shown through Tools > Custom
// expressions (main/CustomExpressionRequests, made over the windows as app/ApplicationSession makes
// it: the windows of OpenDesignWindows serve no Tools item of their own) and worked on as a user
// works (ScenarioInput.h: the buttons clicked, the fields typed into), against OpenRocket's own
// widgets over the same designs (CustomExpressionsDialogPinChecks.h):
// - the dialog over each of the three designs ("builder-probe", "simple-model-rocket",
//   "unparsable"): its title, modality, buttons and rows, and the Expression Builder of each row
//   opened with the row's Edit (its texts, LEDs and buttons) and left with Cancel, which keeps
//   nothing;
// - the edits of "simple-model-rocket": New expression (the builder, its fields typed, an operator
//   and a variable inserted through the Operator Selector and the Variable Selector, OK: OpenRocket
//   bug 148, the insertions kept), Edit (the expression typed over), Up, Down, Delete and Import of
//   "builder-probe": after each the design's expressions are what OpenRocket's entry points leave
//   (New appends, Edit replaces the row, Up and Down swap, Delete removes, Import appends the other
//   design's), the rows show them, and the design is modified (OpenRocket bug 151);
// - a run of "simple-model-rocket" #1 (the example "A simple model rocket" #1, a fresh flight the
//   GUI tests may fly) with its five expressions through the Flight simulations tab's Run button on
//   the window's executor (ManualSimulationExecutor: the run dialog's job runs in its event loop):
//   each expression's column holds, row by row, what QtRocket's own evaluation of the expression
//   gives over the run's flight data (a replay through CustomExpressionSimulationListener, as the
//   core's replay goldens replay a stored flight: no value of the fresh flight is pinned); Plot /
//   Export opens the simulation dialog, whose plot tab's type boxes and export tab's rows list the
//   types OpenRocket's list after its run (the expressions' types among them); Save as with the
//   flight, and the save opened again through File > Open in windows of their own: the same
//   expressions, rows and columns, value for value.
// Nothing else is asked, no Qt warning, no error report (GuiTest). Every symbol is the table's
// (qtrProbe..., qtrExit...) or this file's (qtrExitNewV).
//
// The environment of the windows: a DesignFileEnvironment with the six component presets of the
// example designs over the bundled motors, OpenRocket's built-in materials, the scripted questions,
// the design view's estimate off, the tests' executor running a job in the next turn of the event
// loop (only the run's), and the application's simulation settings dialog.

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QDialog>
#include <QLabel>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QString>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationRunDialog.h"
#include "QtRocket/gui/main/CustomExpressionRequests.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/simulation/SimulationColumns.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableModel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionSimulationListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"
#include "exit/CustomExpressionsDialogPinChecks.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "motor/TestMotorDatabase.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/customexpression/CustomExpressionsDialogPins.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::CEDialogDifferences;
using QtRocket::Test::CEDialogBuilderPin;
using QtRocket::Test::CEDialogDesignPin;
using QtRocket::Test::CEDialogExpressionPin;
using QtRocket::Test::CEDialogRunPin;
using QtRocket::Test::CustomExpressionsDialogPins;
using QtRocket::Test::DesignFileEnvironment;
namespace Input = Gui::Test::ScenarioInput;

/// The designs of the table.
constexpr std::string_view kBuilderProbe      = "builder-probe";
constexpr std::string_view kSimpleModelRocket = "simple-model-rocket";
constexpr std::string_view kUnparsable        = "unparsable";

/// The table, or an empty one after a test failure.
[[nodiscard]] const CustomExpressionsDialogPins& pins()
{
    static const CustomExpressionsDialogPins   kEmpty;
    const Result<CustomExpressionsDialogPins>& loaded =
        QtRocket::Test::customExpressionsDialogPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return kEmpty;
    }
    return *loaded;
}

/// The design @p name of the table, or null after a test failure.
[[nodiscard]] const CEDialogDesignPin* pinnedDesign(std::string_view name)
{
    const CEDialogDesignPin* const design = pins().design(name);
    if (design == nullptr)
    {
        ADD_FAILURE() << "the table has no design " << name;
    }
    return design;
}

/// The expressions of @p design as OpenRocket loaded them.
[[nodiscard]] std::vector<CustomExpression> pinnedExpressions(const CEDialogDesignPin& design)
{
    std::vector<CustomExpression> expressions;
    expressions.reserve(design.expressions.size());
    for (const CEDialogExpressionPin& e : design.expressions)
    {
        expressions.emplace_back(e.name, e.symbol, e.unit, e.expression);
    }
    return expressions;
}

/// @p differences, one per line; "" when there are none.
[[nodiscard]] std::string joined(const CEDialogDifferences& differences)
{
    std::string text;
    for (const std::string& difference : differences)
    {
        text += difference + "\n";
    }
    return text;
}

/// Appends @p more to @p differences.
void append(CEDialogDifferences& differences, const CEDialogDifferences& more)
{
    differences.insert(differences.end(), more.begin(), more.end());
}

/// Appends @p problem to @p differences unless it is "".
void appendProblem(CEDialogDifferences& differences, std::string problem)
{
    if (!problem.empty())
    {
        differences.push_back(std::move(problem));
    }
}

/// The simulation dialogs of the windows: the application's settings dialog
/// (SimulationConfigDialog::edit(), as app/ApplicationContext's), over the windows' services; no
/// test of the suite plots or runs a Monte Carlo analysis (the plot dialog and the Monte Carlo
/// setup dialog fail it).
class ExpressionSimulationDialogs final : public SimulationDialogs
{
public:
    /// The dialogs asking their questions through @p services, which outlive them.
    explicit ExpressionSimulationDialogs(const GuiServices& services) : m_services(&services) { }

    void editSimulations(QWidget* parent, OpenRocketDocument& document,
                         const EditRequest& request) override
    {
        SimulationConfigDialog::edit(parent, *m_services, document, request);
    }

    void plotSimulation(QWidget* /*parent*/, std::shared_ptr<Simulation> /*simulation*/,
                        const SimulationPlotConfiguration& /*configuration*/) override
    {
        ADD_FAILURE() << "no test of the suite plots";
    }

    void showLandingDispersion(QWidget* /*parent*/,
                               const LandingDispersionRequest& /*request*/) override
    {
        ADD_FAILURE() << "no test of the suite runs a Monte Carlo analysis";
    }

private:
    const GuiServices* m_services;
};

/// The services of the windows (see the top of the file).
class ExpressionServices
{
public:
    ExpressionServices()
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES,
                      QtRocket::Test::bundledMotorDatabase()),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        // No window runs a simulation on its own: the only run is the test's.
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
        m_services.setSimulationDialogs(&m_simulationDialogs);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const noexcept
    {
        return m_executor;
    }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    Gui::Test::ScriptedUserPrompts      m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::IMMEDIATE};
    GuiServices                 m_services;
    ExpressionSimulationDialogs m_simulationDialogs{m_services};
};

/// The run dialog of the window, the application's (SimulationRunDialog::run()) over the test's
/// questions, which answer its messages.
class RunThroughTheRunDialog
{
public:
    explicit RunThroughTheRunDialog(UserPrompts& prompts) noexcept : m_prompts(&prompts) { }

    UserPrompts::RunSimulationsAnswer operator()(
        QWidget* parent, const UserPrompts::RunSimulationsRequest& request) const
    {
        return SimulationRunDialog::run(parent, *m_prompts, request);
    }

private:
    UserPrompts* m_prompts;
};

/// A click on @p button, named @p name, of @p dialog, a modal dialog a NextModalDialog's action
/// answers, which the click must close; what went wrong, or "". A dialog the click leaves open (it
/// could not be made: a field the test typed into left OK disabled) is closed with reject(), so
/// that its event loop ends and the test goes on to fail.
[[nodiscard]] std::string clickToClose(QDialog& dialog, QAbstractButton& button,
                                       std::string_view name)
{
    const QPointer<QDialog> alive(&dialog);
    std::string             problem = Input::click(button, name);
    // Through a raw pointer: GCC's -Wnull-dereference flags QPointer's operator->.
    if (QDialog* const stillOpen = alive.data(); stillOpen != nullptr && stillOpen->isVisible())
    {
        stillOpen->reject();
        problem += std::format("{} left its dialog open\n", name);
    }
    return problem;
}

/// The builder a row's Edit opens: compared with @p pin, its differences into @p differences,
/// then Cancel.
class CompareAndCancel
{
public:
    CompareAndCancel(const CEDialogBuilderPin& pin, CEDialogDifferences& differences) noexcept
      : m_pin(&pin), m_differences(&differences)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
        if (builder == nullptr)
        {
            m_differences->push_back(std::format("row {}: not the builder", m_pin->row));
            shown.close();
            return;
        }
        for (const std::string& difference : Gui::Test::ceBuilderDifferences(*builder, *m_pin))
        {
            m_differences->push_back(std::format("row {}'s builder: {}", m_pin->row, difference));
        }
        appendProblem(*m_differences, clickToClose(*builder, builder->cancelButton(), "Cancel"));
    }

private:
    const CEDialogBuilderPin* m_pin;
    CEDialogDifferences*      m_differences;
};

/// The selector the builder's Insert Operator or Insert Variable opens: the row of @p text chosen
/// with a click on it (selectSelectorRow()), then Insert. What went wrong goes into @p problems.
class InsertTheRow
{
public:
    InsertTheRow(QString text, std::string& problems)
      : m_text(std::move(text)), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const selector = qobject_cast<ExpressionSelectorDialog*>(&shown);
        if (selector == nullptr || !Gui::Test::selectSelectorRow(*selector, m_text))
        {
            *m_problems += std::format("no selector with the row {}\n", QtStrings::toUtf8(m_text));
            shown.close();
            return;
        }
        *m_problems += clickToClose(*selector, selector->insertButton(), "Insert");
    }

private:
    QString      m_text;
    std::string* m_problems;
};

/// A click on @p button of the builder, which opens a selector that inserts the row @p text; what
/// went wrong, or "".
[[nodiscard]] std::string insertThrough(QPushButton& button, const QString& text)
{
    std::string                      problems;
    const Gui::Test::NextModalDialog selector{InsertTheRow(text, problems)};
    problems += Input::click(button, QtStrings::toUtf8(button.text()));
    if (!selector.acted())
    {
        problems += "no selector opened\n";
    }
    return problems;
}

/// The new expression of the edits: its name, symbol and unit typed into the builder, its
/// expression made with Insert Operator ("abs()") and Insert Variable ("Vt") alone.
[[nodiscard]] CustomExpression newSpeedExpression()
{
    return {"Exit new speed", "qtrExitNewV", "m/s", " abs( Vt ) "};
}

/// The builder of New expression: newSpeedExpression() typed and inserted, then OK; what went
/// wrong into @p problems.
class BuildTheNewSpeed
{
public:
    explicit BuildTheNewSpeed(std::string& problems) noexcept : m_problems(&problems) { }

    void operator()(QWidget& shown) const
    {
        auto* const builder = qobject_cast<ExpressionBuilderDialog*>(&shown);
        if (builder == nullptr)
        {
            *m_problems += "not the builder\n";
            shown.close();
            return;
        }
        const CustomExpression wanted = newSpeedExpression();
        *m_problems += Input::typeText(builder->nameField(), "Name", wanted.getName());
        *m_problems += Input::typeText(builder->symbolField(), "Symbol", wanted.getSymbol());
        *m_problems += Input::typeText(builder->unitField(), "Units", wanted.getUnit());
        *m_problems += insertThrough(builder->insertOperatorButton(), QStringLiteral("abs()"));
        *m_problems += insertThrough(builder->insertVariableButton(), QStringLiteral("Vt"));
        *m_problems += clickToClose(*builder, builder->okButton(), "OK");
    }

private:
    std::string* m_problems;
};

/// The builder of a row's Edit: @p expression typed over its expression, then OK; what went wrong
/// into @p problems.
class TypeTheExpression
{
public:
    TypeTheExpression(std::string expression, std::string& problems)
      : m_expression(std::move(expression)), m_problems(&problems)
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
        *m_problems += Input::typeText(builder->expressionField(), "Expression", m_expression);
        *m_problems += clickToClose(*builder, builder->okButton(), "OK");
    }

private:
    std::string  m_expression;
    std::string* m_problems;
};

/// The simulation dialog that Plot / Export opens: its plot tab (the tab it opens on) and its
/// export tab against the run @p pin, then Close; the differences into @p differences.
class CompareTheTabs
{
public:
    CompareTheTabs(const CEDialogRunPin& pin, CEDialogDifferences& differences) noexcept
      : m_pin(&pin), m_differences(&differences)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationConfigDialog*>(&shown);
        if (dialog == nullptr)
        {
            m_differences->emplace_back("Plot / Export opened no simulation dialog");
            shown.close();
            return;
        }
        if (dialog->tabs().currentIndex() != SimulationConfigDialog::kPlotTab ||
            dialog->plotPanel() == nullptr)
        {
            m_differences->emplace_back("the dialog does not show the plot tab");
        }
        else
        {
            append(*m_differences, Gui::Test::cePlotTypesDifferences(*dialog->plotPanel(), *m_pin));
        }
        appendProblem(*m_differences,
                      Input::showTab(dialog->tabs(), SimulationConfigDialog::kExportTab));
        if (dialog->exportPanel() == nullptr)
        {
            m_differences->emplace_back("the dialog has no export tab");
        }
        else
        {
            append(*m_differences,
                   Gui::Test::ceExportRowsDifferences(*dialog->exportPanel(), *m_pin));
        }
        appendProblem(*m_differences, clickToClose(*dialog, dialog->cancelButton(), "Close"));
    }

private:
    const CEDialogRunPin* m_pin;
    CEDialogDifferences*  m_differences;
};

/// The names the rows of @p panel show (their labels' texts, trimmed), in order.
[[nodiscard]] std::vector<std::string> shownNames(const CustomExpressionPanel& panel)
{
    std::vector<std::string> names;
    names.reserve(panel.rowCount());
    for (std::size_t i = 0; i < panel.rowCount(); ++i)
    {
        names.push_back(QtStrings::toUtf8(panel.row(i).name->text().trimmed()));
    }
    return names;
}

/// What is wrong after an edit, or "": @p window's design holds @p expected, the rows of its
/// dialog's @p panel show them, and it is modified (an edit of the expressions is a change of the
/// design: OpenRocket bug 151).
[[nodiscard]] std::string afterAnEditProblem(const MainWindow&                    window,
                                             const CustomExpressionPanel&         panel,
                                             const std::vector<CustomExpression>& expected)
{
    const std::vector<CustomExpression>& held = window.document().getCustomExpressions();
    if (held != expected)
    {
        std::string text;
        for (const CustomExpression& expression : held)
        {
            text += std::format(" [{} {} {} {}]", expression.getName(), expression.getSymbol(),
                                expression.getUnit(), expression.getExpressionString());
        }
        return "the design holds" + text;
    }
    std::vector<std::string> names;
    names.reserve(expected.size());
    for (const CustomExpression& expression : expected)
    {
        names.push_back(expression.getName());
    }
    if (shownNames(panel) != names)
    {
        return "the rows do not show the design's expressions";
    }
    if (window.document().isSaved() || !window.isWindowModified())
    {
        return "the design is not modified";
    }
    return {};
}

/// Whether two doubles are the same bits, NaN any NaN.
[[nodiscard]] bool sameValue(double a, double b)
{
    if (std::isnan(a) || std::isnan(b))
    {
        return std::isnan(a) && std::isnan(b);
    }
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

/// What is wrong with the column of the expression @p index in the run's branch @p ran against its
/// replay @p replay (whose rows are the run's), or "": every value the run set (the listener sets
/// each step's row; the rows of the events stay NaN) is the replay's of its row, and more than half
/// of the rows are set.
[[nodiscard]] std::string columnProblem(const FlightDataBranch& ran, const FlightDataType& type,
                                        const std::vector<double>& replay)
{
    std::size_t set = 0;
    for (std::size_t row = 0; row < ran.getLength(); ++row)
    {
        const double value = ran.getByIndex(type, row).value_or(std::nan(""));
        if (std::isnan(value))
        {
            continue;
        }
        ++set;
        if (!sameValue(value, replay.at(row)))
        {
            return std::format("{}: row {} holds {}, its evaluation {}\n", type.getName(), row,
                               value, replay.at(row));
        }
    }
    if (set * 2 <= ran.getLength())
    {
        return std::format("{}: {} of {} rows set\n", type.getName(), set, ran.getLength());
    }
    return {};
}

/// What is wrong with the expressions' columns of @p simulation's flight, a run of @p document's
/// simulation, or "": QtRocket's own evaluation of the expressions over the run's flight data
/// (CustomExpressionSimulationListener's postStep() after each row of the run is put into a new
/// branch, every column but the expressions' own; a listener of its own, as a run's) gives what
/// the run's columns hold (columnProblem()).
[[nodiscard]] std::string expressionColumnsProblem(OpenRocketDocument& document,
                                                   Simulation&         simulation)
{
    const std::shared_ptr<FlightData>& data = simulation.getSimulatedData();
    if (data == nullptr || data->getBranchCount() != 1)
    {
        return "the run has no flight of one branch";
    }
    const FlightDataBranch&                  ran = data->getBranch(0);
    const CustomExpressionSimulationListener listener(document.getCustomExpressions(),
                                                      document.getFlightDataTypes());
    std::vector<const FlightDataType*>       stored;
    for (const FlightDataType* const type : ran.getTypes())
    {
        bool expression = false;
        for (std::size_t i = 0; i < listener.size(); ++i)
        {
            expression = expression || (listener.storedType(i) != nullptr &&
                                        listener.storedType(i)->equals(*type));
        }
        if (!expression)
        {
            stored.push_back(type);
        }
    }
    const auto conditions = std::make_shared<SimulationConditions>();
    conditions->setSimulation(&simulation);
    SimulationStatus status(QtRocket::Test::statusConfiguration(
                                document.getRocket(), simulation.getFlightConfigurationId()),
                            conditions);
    const std::shared_ptr<FlightDataBranch> replay = QtRocket::Test::newBranch("replay");
    status.setFlightDataBranch(replay);
    const std::shared_ptr<SimulationListener> clone = listener.clone();
    std::vector<std::vector<double>>          values(listener.size());
    for (std::size_t row = 0; row < ran.getLength(); ++row)
    {
        replay->addPoint();
        for (const FlightDataType* const type : stored)
        {
            replay->setValue(*type, ran.getByIndex(*type, row).value_or(std::nan("")));
        }
        clone->postStep(status);
        for (std::size_t i = 0; i < listener.size(); ++i)
        {
            const FlightDataType* const type = listener.storedType(i);
            values[i].push_back(type == nullptr ? std::nan("") : replay->getLast(*type));
        }
    }
    std::string problems;
    for (std::size_t i = 0; i < listener.size(); ++i)
    {
        const FlightDataType* const type = listener.storedType(i);
        problems += type == nullptr ? std::format("the expression {} has no column\n", i)
                                    : columnProblem(ran, *type, values[i]);
    }
    return problems;
}

/// @p value as the save holds it: written as OpenRocket stores flight data
/// (TextUtil.doubleToString() with STORAGE_DECIMAL_PLACES, SimulationSaver) and read back.
[[nodiscard]] double storedValue(double value)
{
    if (std::isnan(value))
    {
        return value;
    }
    return Strings::javaParseDouble(Strings::doubleToString(value, Strings::kStorageDecimalPlaces))
        .value_or(std::nan(""));
}

/// What differs between the expressions' columns of the run @p before and of its save opened
/// again, @p after, or "": the same rows, and in each the value of every type of @p document's
/// expressions as the save holds it (storedValue()).
[[nodiscard]] std::string savedColumnsProblem(const OpenRocketDocument& document,
                                              const Simulation& before, const Simulation& after)
{
    const std::shared_ptr<FlightData>& one   = before.getSimulatedData();
    const std::shared_ptr<FlightData>& other = after.getSimulatedData();
    if (one == nullptr || other == nullptr || one->getBranchCount() != other->getBranchCount() ||
        one->getBranchCount() == 0 ||
        one->getBranch(0).getLength() != other->getBranch(0).getLength())
    {
        return "the save has not the run's branches and rows\n";
    }
    const FlightDataBranch& a = one->getBranch(0);
    const FlightDataBranch& b = other->getBranch(0);
    std::string             problems;
    for (const CustomExpression& expression : document.getCustomExpressions())
    {
        const FlightDataType& type = expression.getType();
        for (std::size_t row = 0; row < a.getLength(); ++row)
        {
            const double x = storedValue(a.getByIndex(type, row).value_or(std::nan("")));
            const double y = b.getByIndex(type, row).value_or(std::nan(""));
            if (!sameValue(x, y))
            {
                problems +=
                    std::format("{} row {}: {} saved, {} read back\n", type.getName(), row, x, y);
                break;
            }
        }
    }
    return problems;
}

/// The Flight simulations tab of @p window shown with a click on its tab, the row of
/// @p simulation selected with a click in its name column, then a click on @p button of the tab
/// (the Run button, Plot / Export); what went wrong, or "".
[[nodiscard]] std::string clickForTheSimulation(const MainWindow&                  window,
                                                const std::shared_ptr<Simulation>& simulation,
                                                IconButton* (SimulationPanel::*button)() const,
                                                std::string_view name)
{
    QTabBar* const tabs = window.tabs()->tabBar();
    if (!Input::activateWindowOf(*tabs))
    {
        return "the window does not become active";
    }
    QTest::mouseClick(tabs, Qt::LeftButton, Qt::NoModifier,
                      tabs->tabRect(MainWindow::kSimulationTab).center());
    Input::settle();
    const SimulationPanel* const panel = window.componentSimulationPanel();
    if (panel == nullptr || window.selectedTab() != MainWindow::kSimulationTab)
    {
        return "the Flight simulations tab is not shown";
    }
    SimulationTableView&        table = panel->table();
    const SimulationTableModel& model = panel->tableModel();
    const int                   row   = model.rowOf(*simulation);
    const QModelIndex           cell =
        model.index(row, SimulationColumns::indexOf(SimulationColumns::Column::NAME));
    table.scrollTo(cell);
    const QRect rect = table.visualRect(cell);
    if (row < 0 || !table.viewport()->rect().contains(rect.center()))
    {
        return std::format("the row {} is not in view", row);
    }
    QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    Input::settle();
    if (table.selectedSimulations() != std::vector<std::shared_ptr<Simulation>>{simulation})
    {
        return "the click did not select the simulation alone";
    }
    IconButton* const clicked = (panel->*button)();
    if (clicked == nullptr)
    {
        return std::format("the tab has no {} button", name);
    }
    std::string problem = Input::click(*clicked, name);
    Input::settleAndDelete();
    return problem;
}

/// The edits of a design's expressions in its dialog's @p panel, as a user makes them, each
/// followed by afterAnEditProblem() with the expressions OpenRocket's entry points leave: what went
/// wrong is gathered in problems().
class EditSequence
{
public:
    EditSequence(const MainWindow& window, const CustomExpressionPanel& panel,
                 Gui::Test::ScriptedUserPrompts& prompts, std::vector<CustomExpression> expected)
      : m_window(&window), m_panel(&panel), m_prompts(&prompts), m_expected(std::move(expected))
    {
    }

    /// New expression: the builder's fields typed, its expression inserted through the selectors
    /// alone, OK (OpenRocket bug 148: the insertions are kept); the expression appended.
    void newExpression()
    {
        std::string problems;
        {
            const Gui::Test::NextModalDialog build{BuildTheNewSpeed(problems)};
            problems += Input::click(m_panel->newExpressionButton(), "New expression");
            if (!build.acted())
            {
                problems += "no builder\n";
            }
        }
        m_expected.push_back(newSpeedExpression());
        check("New expression", std::move(problems));
    }

    /// Edit of the row @p row: @p expression typed over its expression, OK; the row replaced.
    void edit(std::size_t row, const std::string& expression)
    {
        if (!hasRow(row, "Edit"))
        {
            return;
        }
        std::string problems;
        {
            const Gui::Test::NextModalDialog edit{TypeTheExpression(expression, problems)};
            problems += Input::click(*m_panel->row(row).editButton, "Edit");
            if (!edit.acted())
            {
                problems += "no builder\n";
            }
        }
        const CustomExpression& old = m_expected.at(row);
        m_expected.at(row) =
            CustomExpression(old.getName(), old.getSymbol(), old.getUnit(), expression);
        check(std::format("Edit of row {}", row), std::move(problems));
    }

    /// Up (@p move -1) or Down (+1) of the row @p row: swapped with its neighbour.
    void move(std::size_t row, int move)
    {
        if (!hasRow(row, "Up or Down") || (move < 0 && row == 0) ||
            (move > 0 && !hasRow(row + 1, "Down")))
        {
            return;
        }
        const CustomExpressionPanel::Row& widgets = m_panel->row(row);
        std::string       problems = move < 0 ? Input::click(*widgets.upButton, "Up")
                                              : Input::click(*widgets.downButton, "Down");
        const std::size_t other    = move < 0 ? row - 1 : row + 1;
        std::swap(m_expected.at(row), m_expected.at(other));
        check(std::format("{} of row {}", move < 0 ? "Up" : "Down", row), std::move(problems));
    }

    /// Delete of the row @p row: removed, without a question.
    void remove(std::size_t row)
    {
        if (!hasRow(row, "Delete"))
        {
            return;
        }
        std::string problems = Input::click(*m_panel->row(row).deleteButton, "Delete");
        m_expected.erase(m_expected.begin() + static_cast<std::ptrdiff_t>(row));
        check(std::format("Delete of row {}", row), std::move(problems));
    }

    /// Import of the design @p other, chosen in the file chooser: its expressions appended.
    void import(const CEDialogDesignPin& other)
    {
        m_prompts->answerOpenFiles(UserPrompts::OpenFileAnswer{
            .files = {other.path()}, .directory = other.path().parent_path()});
        std::string problems = Input::click(m_panel->importButton(), "Import");
        for (CustomExpression& imported : pinnedExpressions(other))
        {
            m_expected.push_back(std::move(imported));
        }
        check("Import", std::move(problems));
    }

    void fail(const std::string& problem) { m_problems += problem + "\n"; }

    [[nodiscard]] const std::string& problems() const noexcept { return m_problems; }

private:
    /// Whether the panel and the expected expressions have the row @p row, which the step @p step
    /// works on; else the step fails (an earlier step went wrong) and is not made.
    [[nodiscard]] bool hasRow(std::size_t row, std::string_view step)
    {
        if (row < m_panel->rowCount() && row < m_expected.size())
        {
            return true;
        }
        m_problems += std::format("{}: no row {} of {}\n", step, row, m_panel->rowCount());
        return false;
    }

    /// After the step @p step, whose input went wrong as @p input says: the design and the rows.
    void check(std::string_view step, std::string input)
    {
        Input::settleAndDelete();
        const std::string after = afterAnEditProblem(*m_window, *m_panel, m_expected);
        if (!input.empty() || !after.empty())
        {
            m_problems += std::format("{}: {}{}\n", step, input, after);
        }
    }

    const MainWindow*               m_window;
    const CustomExpressionPanel*    m_panel;
    Gui::Test::ScriptedUserPrompts* m_prompts;
    std::vector<CustomExpression>   m_expected;
    std::string                     m_problems;
};

/// The fixture: the windows of the application over ExpressionServices with the item Tools >
/// Custom expressions served (CustomExpressionRequests), a design of the table opened through
/// File > Open of a New design's window (open()).
class CustomExpressionsExitGolden : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The requests (closing their dialogs) go before the windows, the windows (with the
        // documents) before the services.
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens @p design's file through File > Open of a New design's window and returns the window
    /// it opened in; null (with a test failure) when none opened.
    MainWindow* open(const CEDialogDesignPin& design)
    {
        m_services = std::make_unique<ExpressionServices>();
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        m_requests = std::make_unique<CustomExpressionRequests>(m_windows->windows());
        return m_windows->openThroughFileOpen(design.path(), m_services->prompts());
    }

    /// Tools > Custom expressions of @p window: its dialog, shown; null after a test failure.
    [[nodiscard]] static CustomExpressionDialog* openTheDialog(
        const MainWindow& window, const CustomExpressionRequests& requests)
    {
        if (const std::string problem = Input::triggerAction(
                window.menus().customExpressionsAction(), "Tools > Custom expressions");
            !problem.empty())
        {
            ADD_FAILURE() << problem;
            return nullptr;
        }
        Input::settle();
        CustomExpressionDialog* const dialog = requests.dialog(window);
        if (dialog == nullptr || !dialog->isVisible())
        {
            ADD_FAILURE() << "Tools > Custom expressions shows no dialog";
            return nullptr;
        }
        return dialog;
    }

    /// The dialog of the window @p window of the fixture's windows.
    [[nodiscard]] CustomExpressionDialog* openTheDialog(const MainWindow& window) const
    {
        return openTheDialog(window, *m_requests);
    }

    /// What differs in the dialog over the design @p name from OpenRocket's (see the top of the
    /// file), or "".
    [[nodiscard]] std::string dialogProblems(std::string_view name)
    {
        const CEDialogDesignPin* const design = pinnedDesign(name);
        if (design == nullptr)
        {
            return "no design";
        }
        const MainWindow* const window = open(*design);
        if (window == nullptr)
        {
            return "the design did not open";
        }
        const CustomExpressionDialog* const dialog = openTheDialog(*window);
        if (dialog == nullptr)
        {
            return "no dialog";
        }
        CEDialogDifferences differences =
            Gui::Test::ceDialogFactsDifferences(*dialog, pins().dialog);
        append(differences, Gui::Test::ceRowsDifferences(dialog->panel(), *design));
        for (const CEDialogBuilderPin& builder : design->builders)
        {
            if (builder.row >= dialog->panel().rowCount())
            {
                differences.push_back(std::format("no row {}", builder.row));
                continue;
            }
            const Gui::Test::NextModalDialog edit{CompareAndCancel(builder, differences)};
            appendProblem(differences,
                          Input::click(*dialog->panel().row(builder.row).editButton, "Edit"));
            if (!edit.acted())
            {
                differences.push_back(std::format("row {}'s Edit opened no builder", builder.row));
            }
            Input::settle();
        }
        // Cancel kept nothing.
        if (window->document().getCustomExpressions() != pinnedExpressions(*design) ||
            !window->document().isSaved() || window->isWindowModified())
        {
            differences.emplace_back("the builders' Cancel changed the design");
        }
        // Close closes the dialog.
        appendProblem(differences, Input::click(dialog->panel().closeButton(), "Close"));
        Input::settleAndDelete();
        if (m_requests->dialog(*window) != nullptr)
        {
            differences.emplace_back("Close left the dialog");
        }
        return joined(differences);
    }

    /// The edits of "simple-model-rocket" (see the top of the file); what went wrong, or "".
    [[nodiscard]] std::string editProblems()
    {
        const CEDialogDesignPin* const design = pinnedDesign(kSimpleModelRocket);
        const CEDialogDesignPin* const other  = pinnedDesign(kBuilderProbe);
        if (design == nullptr || other == nullptr)
        {
            return "no design";
        }
        const MainWindow* const window = open(*design);
        if (window == nullptr)
        {
            return "the design did not open";
        }
        const CustomExpressionDialog* const dialog = openTheDialog(*window);
        if (dialog == nullptr)
        {
            return "no dialog";
        }
        EditSequence edits(*window, dialog->panel(), prompts(), pinnedExpressions(*design));
        edits.newExpression();
        edits.edit(2, "max(h[0:t])");
        edits.move(3, -1);
        edits.move(0, 1);
        edits.remove(5);
        edits.import(*other);
        // File > Open's file and Import's.
        if (prompts().openFileRequests().size() != 2)
        {
            edits.fail(std::format("{} files asked for", prompts().openFileRequests().size()));
        }
        return edits.problems();
    }

    /// The run of "simple-model-rocket" #1, its tabs and its save (see the top of the file); what
    /// went wrong, or "".
    [[nodiscard]] std::string runProblems()
    {
        const CEDialogDesignPin* const design = pinnedDesign(kSimpleModelRocket);
        if (design == nullptr || !design->run.has_value())
        {
            return "no design with a run";
        }
        const MainWindow* const window = open(*design);
        if (window == nullptr)
        {
            return "the design did not open";
        }
        const std::shared_ptr<Simulation> simulation = window->document().getSimulation(0);
        if (simulation == nullptr || simulation->getName() != design->run->simulation)
        {
            return "not the run's simulation";
        }
        std::string problems = runThroughTheTab(*window, simulation);
        if (!problems.empty())
        {
            return problems;
        }
        problems += expressionColumnsProblem(window->document(), *simulation);
        problems += tabsProblems(*window, simulation, *design->run);
        problems += saveAndReopenProblems(*window, *simulation, *design);
        return problems;
    }

    /// The Run button for @p simulation of @p window: the run dialog runs it on the window's
    /// executor, which runs the dialog's job in its event loop; what went wrong, or "".
    [[nodiscard]] std::string runThroughTheTab(const MainWindow&                  window,
                                               const std::shared_ptr<Simulation>& simulation) const
    {
        prompts().answerRunSimulationsWith(RunThroughTheRunDialog(prompts()));
        std::string problems =
            clickForTheSimulation(window, simulation, &SimulationPanel::runButton, "Run");
        if (executor().submittedJobs().size() != 1 || !executor().waitingJobs().empty())
        {
            problems +=
                std::format("{} jobs submitted, {} waiting\n", executor().submittedJobs().size(),
                            executor().waitingJobs().size());
        }
        if (simulation->getStatus() != Simulation::Status::UPTODATE ||
            !simulation->hasSimulationData())
        {
            problems += "the run left the simulation without its flight\n";
        }
        return problems;
    }

    /// Plot / Export for @p simulation of @p window: the simulation dialog on its plot tab, then
    /// its export tab, against @p run; what differs, or "".
    [[nodiscard]] static std::string tabsProblems(const MainWindow&                  window,
                                                  const std::shared_ptr<Simulation>& simulation,
                                                  const CEDialogRunPin&              run)
    {
        CEDialogDifferences              differences;
        const Gui::Test::NextModalDialog tabs{CompareTheTabs(run, differences)};
        appendProblem(differences,
                      clickForTheSimulation(window, simulation, &SimulationPanel::plotButton,
                                            "Plot / Export"));
        if (!tabs.acted())
        {
            differences.emplace_back("Plot / Export opened no dialog");
        }
        return joined(differences);
    }

    /// Save as of @p window with the flight of @p simulation (the storage option the chooser
    /// offers), then the save opened again through File > Open in windows of their own, and its
    /// dialog; what differs from @p window's design, or "".
    [[nodiscard]] std::string saveAndReopenProblems(const MainWindow&        window,
                                                    const Simulation&        simulation,
                                                    const CEDialogDesignPin& design) const
    {
        const std::filesystem::path saved = directory().resolve("saved.ork");
        prompts().answerDesignInformation();
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = saved, .directory = saved.parent_path(), .saveSimulationData = true});
        std::string problems =
            Input::triggerAction(window.menus().saveAsAction(), "File > Save as");
        Input::settleAndDelete();
        if (!window.document().isSaved())
        {
            problems += "Save as left the design modified\n";
        }
        Gui::Test::OpenDesignWindows   reopened(services());
        const CustomExpressionRequests requests(reopened.windows());
        const MainWindow* const        again = reopened.openThroughFileOpen(saved, prompts());
        if (again == nullptr)
        {
            return problems + "the save did not open\n";
        }
        if (again->document().getCustomExpressions() != window.document().getCustomExpressions())
        {
            problems += "the save holds other expressions\n";
        }
        const std::shared_ptr<Simulation> reloaded = again->document().getSimulation(0);
        problems += reloaded == nullptr
                        ? std::string("the save has no simulation\n")
                        : savedColumnsProblem(window.document(), simulation, *reloaded);
        const CustomExpressionDialog* const dialog = openTheDialog(*again, requests);
        if (dialog != nullptr)
        {
            problems += joined(Gui::Test::ceRowsDifferences(dialog->panel(), design));
        }
        return problems;
    }

    [[nodiscard]] const GuiServices& services() const { return m_services->services(); }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() const { return m_services->prompts(); }
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const
    {
        return m_services->executor();
    }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    QtRocket::Test::TempDir                       m_directory;
    std::unique_ptr<ExpressionServices>           m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<CustomExpressionRequests>     m_requests;
};

// ---------------------------------------------------------------------------------- the dialog

TEST_F(CustomExpressionsExitGolden, TheDialogOverTheBuilderProbesDesignIsOpenRockets)
{
    EXPECT_EQ(dialogProblems(kBuilderProbe), "");
}

TEST_F(CustomExpressionsExitGolden, TheDialogOverASimpleModelRocketIsOpenRockets)
{
    // Its second row's symbol holds a digit: the builder's symbol LED is red, and OK disabled.
    EXPECT_EQ(dialogProblems(kSimpleModelRocket), "");
}

TEST_F(CustomExpressionsExitGolden, TheDialogOverAnUnparsableExpressionIsOpenRockets)
{
    EXPECT_EQ(dialogProblems(kUnparsable), "");
}

// ----------------------------------------------------------------------------------- the edits

TEST_F(CustomExpressionsExitGolden, EachEditLeavesTheExpressionsAsOpenRocketsEntryPoints)
{
    EXPECT_EQ(editProblems(), "");
}

// ------------------------------------------------------------------------------------- the run

TEST_F(CustomExpressionsExitGolden, ARunHasTheExpressionsColumnsInItsTabsAndItsSave)
{
    EXPECT_EQ(runProblems(), "");
}

}  // namespace

}  // namespace QtRocket::Gui
