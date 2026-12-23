// The driver of the scenario of the analysis tools (AnalysisToolsScenario) on short scenarios of
// its own: its steps recorded as OpenRocket's tool records them (the custom expressions dialog as
// the record's window and its rows, the Expression Builder's question, the custom expressions, a
// simulation's extensions and its configurator's question); a step the GUI does not allow or the
// tool refuses (tools/openrocket-gui-reference, AnalysisTools.java, MonteCarloSetup.java,
// ComponentAnalysisConditions.java, RocketOptimization.java: a step of a Tools dialog while none is
// open, another step while one is, a row the dialog does not have, a hidden Up, a builder whose OK
// is disabled, a field that shows the text already, an edit of the extensions that changes nothing
// or is followed by the settings dialog's Cancel, an undo after one (OpenRocket bug 137), the Monte
// Carlo button off its tab or with other than one simulation selected, a random seed left, a
// log-normal distribution of an additive parameter, Worst left on or the wind direction not typed
// at the component analysis' Close, Start without a modifier, a range after a run (bug 164)) ends
// the run with a failure that names the step, also where the reader of the scenario refuses it
// already (the steps made by hand here). AnalysisToolsExitGolden runs the scenario of
// tests/data/goldens/gui/analysis-tools/.

#include "exit/AnalysisToolsScenario.h"

#include <cstddef>
#include <format>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "TestTempDir.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::AnalysisToolsScenario;
using QtRocket::Test::GuiAnalysisToolsState;
using QtRocket::Test::GuiComponentAnalysisAnswer;
using QtRocket::Test::GuiComponentPath;
using QtRocket::Test::GuiConditionEdit;
using QtRocket::Test::GuiConfiguratorAnswer;
using QtRocket::Test::GuiDispersionSettingsState;
using QtRocket::Test::GuiExpressionBuilderAnswer;
using QtRocket::Test::GuiExpressionEdit;
using QtRocket::Test::GuiExpressionEditKind;
using QtRocket::Test::GuiLandingDispersionAnswer;
using QtRocket::Test::GuiMonteCarloEdit;
using QtRocket::Test::GuiOptimizationEdit;
using QtRocket::Test::GuiOptimizationEditKind;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiRowClick;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiSettingsAnswer;
using QtRocket::Test::GuiSettingsEdit;
using QtRocket::Test::GuiSettingsEditKind;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;

/// A scenario of version 6 that opens the design-view-3d reference's design and does @p steps
/// (JSON text of the array's elements).
[[nodiscard]] Result<GuiScenario> analysisToolsTestScenario(std::string_view steps)
{
    return QtRocket::Test::parseGuiScenario(
        std::string(R"({"schema": "gui-scenario", "schemaVersion": 6, "title": "t", "steps": [)") +
        R"({"step": "open", "file": "tests/data/goldens/gui/design-view-3d/rocket.ork"})" +
        (steps.empty() ? std::string() : ", " + std::string(steps)) + "]}");
}

/// A step of the kind @p kind made by hand, numbered @p index (the reader refuses some of them).
[[nodiscard]] GuiScenarioStep analysisHandStep(std::size_t index, GuiStepKind kind)
{
    GuiScenarioStep step;
    step.index = index;
    step.kind  = kind;
    return step;
}

/// New expression of @p name, @p symbol and @p unit (nullopt: left empty), its expression
/// @p typed, closed with @p button, made by hand.
[[nodiscard]] GuiScenarioStep newExpressionStep(std::size_t index, std::optional<std::string> name,
                                                std::string symbol, std::optional<std::string> unit,
                                                std::string typed, std::string button = "ok")
{
    GuiScenarioStep step = analysisHandStep(index, GuiStepKind::NEW_EXPRESSION);
    step.builder         = GuiExpressionBuilderAnswer{
        .name       = std::move(name),
        .symbol     = std::move(symbol),
        .unit       = std::move(unit),
        .expression = {GuiExpressionEdit{.kind = GuiExpressionEditKind::TYPE,
                                         .text = std::move(typed)}},
        .button     = std::move(button)};
    return step;
}

/// Edit simulation with @p edits, closed with @p button (OK: its run dialog cancelled).
[[nodiscard]] GuiScenarioStep editSimulationStep(std::size_t                  index,
                                                 std::vector<GuiSettingsEdit> edits,
                                                 std::string                  button = "ok")
{
    GuiScenarioStep step = analysisHandStep(index, GuiStepKind::EDIT_SIMULATION);
    const bool      ok   = button == "ok";
    step.settings =
        GuiSettingsAnswer{.edits   = std::move(edits),
                          .button  = std::move(button),
                          .run     = ok ? std::optional<std::string>("cancel") : std::nullopt,
                          .discard = std::nullopt};
    return step;
}

/// An edit of the extensions of @p kind: the item of @p path, or the row @p row, its configurator
/// closed without edits (none for Delete).
[[nodiscard]] GuiSettingsEdit extensionEditOf(GuiSettingsEditKind      kind,
                                              std::vector<std::string> path, int row = 0)
{
    GuiSettingsEdit edit;
    edit.kind          = kind;
    edit.extensionPath = std::move(path);
    edit.extensionRow  = row;
    if (kind != GuiSettingsEditKind::DELETE_EXTENSION)
    {
        edit.configurator = GuiConfiguratorAnswer{.edits = {}, .button = "close"};
    }
    return edit;
}

/// The Monte Carlo button with the seed @p seed (none for nullopt) and @p edits, then Close.
[[nodiscard]] GuiScenarioStep landingDispersionStep(std::size_t                    index,
                                                    std::optional<std::string>     seed,
                                                    std::vector<GuiMonteCarloEdit> edits = {})
{
    GuiScenarioStep step   = analysisHandStep(index, GuiStepKind::LANDING_DISPERSION);
    step.landingDispersion = GuiLandingDispersionAnswer{.runs   = std::nullopt,
                                                        .seed   = std::move(seed),
                                                        .edits  = std::move(edits),
                                                        .button = "close"};
    return step;
}

/// A typed condition of the General tab.
[[nodiscard]] GuiConditionEdit conditionTyped(std::string field, std::string text, std::string unit)
{
    return {.worst = std::nullopt,
            .field = std::move(field),
            .text  = std::move(text),
            .unit  = std::move(unit)};
}

/// Tools > Component analysis with @p edits, then Close.
[[nodiscard]] GuiScenarioStep componentAnalysisStep(std::size_t                   index,
                                                    std::vector<GuiConditionEdit> edits)
{
    GuiScenarioStep step = analysisHandStep(index, GuiStepKind::COMPONENT_ANALYSIS);
    step.componentAnalysis =
        GuiComponentAnalysisAnswer{.edits = std::move(edits), .button = "close"};
    return step;
}

/// The component path of @p names, each the first child of its name.
[[nodiscard]] GuiComponentPath analysisComponentPath(std::initializer_list<std::string_view> names)
{
    GuiComponentPath path;
    for (const std::string_view name : names)
    {
        path.push_back({.name = std::string(name), .occurrence = 1});
    }
    return path;
}

/// An edit of the Rocket optimization dialog of @p kind: @p value is the modifier's name of
/// addModifier (of the component @p component), the item of a box, or the text typed (the
/// sought value in calibers; a range's Maximum of the first row).
[[nodiscard]] GuiOptimizationEdit optimizationEditOf(GuiOptimizationEditKind kind,
                                                     std::string             value,
                                                     GuiComponentPath        component = {})
{
    GuiOptimizationEdit edit;
    edit.kind      = kind;
    edit.component = std::move(component);
    switch (kind)
    {
        case GuiOptimizationEditKind::ADD_MODIFIER:
            edit.modifier = std::move(value);
            break;
        case GuiOptimizationEditKind::SEEK:
            edit.text = std::move(value);
            edit.unit = "cal";
            break;
        case GuiOptimizationEditKind::RANGE:
            edit.row    = 0;
            edit.column = "max";
            edit.text   = std::move(value);
            break;
        default:
            edit.item = std::move(value);
            break;
    }
    return edit;
}

/// The Monte Carlo settings of @p tools' simulations, in their order: "<runs> runs, seed <seed>",
/// or "-" for a simulation without settings.
[[nodiscard]] std::vector<std::string> dispersionSummaryOf(const GuiAnalysisToolsState& tools)
{
    std::vector<std::string> summary;
    summary.reserve(tools.landingDispersionSettings.size());
    for (const std::optional<GuiDispersionSettingsState>& settings :
         tools.landingDispersionSettings)
    {
        summary.push_back(settings.has_value()
                              ? std::format("{} runs, seed {}", settings->runs, settings->seed)
                              : std::string("-"));
    }
    return summary;
}

/// @p degrees in radians as the records write a condition of the CP (Java's Double.toString of
/// QtRocket's conversion); "?" without QtRocket's degree unit.
[[nodiscard]] std::string degreesAsRecordText(double degrees)
{
    const Unit* const unit = unitGroup(UnitGroupId::ANGLE).getUnit("\u00b0");
    return unit == nullptr ? std::string("?")
                           : Strings::javaDoubleToString(unit->fromUnit(degrees));
}

/// The analysis tools of @p record, or none.
[[nodiscard]] GuiAnalysisToolsState toolsOf(const GuiStepRecord& record)
{
    return record.analysisTools.value_or(GuiAnalysisToolsState{});
}

/// The fixture: the configuration dialog's state forgotten before and after, the application's
/// clipboard left empty; a scenario's application in a directory of the test's own.
class AnalysisToolsScenarioTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
    }

    void TearDown() override
    {
        m_application = nullptr;
        OpenRocketClipboard::instance().clear();
        ComponentConfigDialog::forgetPreviousDialogs();
        GuiTest::TearDown();
    }

    /// The application (started once).
    [[nodiscard]] AnalysisToolsScenario& application()
    {
        if (m_application == nullptr)
        {
            m_application = std::make_unique<AnalysisToolsScenario>(m_directory.path());
        }
        return *m_application;
    }

    /// The run of the scenario of @p steps (analysisToolsTestScenario()) in the application, the
    /// records of its steps in m_records: the failure, or "".
    [[nodiscard]] std::string runSteps(std::string_view steps)
    {
        const Result<GuiScenario> scenario = analysisToolsTestScenario(steps);
        if (!scenario)
        {
            return "the scenario does not parse: " + scenario.error().toString();
        }
        return runScenario(*scenario);
    }

    /// The run of the step @p step alone in the application (whose window is open): the failure,
    /// or "".
    [[nodiscard]] std::string runStep(const GuiScenarioStep& step)
    {
        GuiScenario scenario;
        scenario.schemaVersion = 6;
        scenario.steps.push_back(step);
        return runScenario(scenario);
    }

    std::vector<GuiStepRecord> m_records;

private:
    [[nodiscard]] std::string runScenario(const GuiScenario& scenario)
    {
        return application().run(scenario,
                                 [this](const GuiScenarioStep&, const GuiStepRecord& record) {
                                     m_records.push_back(record);
                                 });
    }

    QtRocket::Test::TempDir                m_directory;
    std::unique_ptr<AnalysisToolsScenario> m_application;
};

TEST_F(AnalysisToolsScenarioTest, TheCustomExpressionsDialogTakesItsOwnStepsAlone)
{
    ASSERT_EQ(runSteps(""), "");
    // No dialog of the Tools menu is open: its steps are refused.
    EXPECT_EQ(runStep(analysisHandStep(1, GuiStepKind::CLOSE)),
              "step 1 (close): the step needs an open dialog of the Tools menu");
    ASSERT_EQ(runStep(analysisHandStep(2, GuiStepKind::CUSTOM_EXPRESSIONS)), "");
    // While it is open, another step is refused, and so is a row it does not have.
    GuiScenarioStep tab = analysisHandStep(3, GuiStepKind::TAB);
    tab.tab             = "simulations";
    EXPECT_EQ(runStep(tab),
              "step 3 (tab simulations): the step is no step of the open custom expressions "
              "dialog");
    EXPECT_EQ(runStep(analysisHandStep(4, GuiStepKind::ROCKET_OPTIMIZATION)),
              "step 4 (rocketOptimization): the step is no step of the open custom expressions "
              "dialog");
    GuiScenarioStep edit = analysisHandStep(5, GuiStepKind::EDIT_EXPRESSION);
    edit.row             = 0;
    edit.builder         = GuiExpressionBuilderAnswer{.name       = "x",
                                                      .symbol     = std::nullopt,
                                                      .unit       = std::nullopt,
                                                      .expression = {},
                                                      .button     = "cancel"};
    EXPECT_EQ(runStep(edit),
              "step 5 (editExpression): the custom expressions dialog has no row 0 "
              "(0 rows)");
    // The Expression Builder: OK while a LED is red (no name), then a new expression.
    EXPECT_EQ(runStep(newExpressionStep(6, std::nullopt, "qtrDriverH", "m", "h")),
              "step 6 (newExpression): the button OK is disabled: a LED is red");
    ASSERT_EQ(runStep(newExpressionStep(7, "Driver height", "qtrDriverH", "m", "h")), "");
    // A hidden Up (the first row's), a field that shows its text already.
    GuiScenarioStep up = analysisHandStep(8, GuiStepKind::MOVE_EXPRESSION);
    up.direction       = "up";
    EXPECT_EQ(runStep(up), "step 8 (moveExpression): the button Up is not shown");
    edit.index         = 9;
    edit.builder->name = "Driver height";
    EXPECT_EQ(runStep(edit),
              "step 9 (editExpression): the name field shows 'Driver height' already");
    ASSERT_EQ(runStep(analysisHandStep(10, GuiStepKind::CLOSE)), "");

    // The records: the dialog as the window while it is open, the builder's question as it opened
    // and as the answer left it, the expression kept and the design modified (OpenRocket bug 151's
    // fix, QtRocket's behaviour).
    ASSERT_EQ(m_records.size(), 4U);
    const GuiStepRecord& opened = m_records[1];
    EXPECT_EQ(opened.window, std::optional<std::string>("CustomExpressionDialog"));
    ASSERT_TRUE(toolsOf(opened).customExpressionsDialog.has_value());
    const QtRocket::Test::GuiCustomExpressionsDialogState dialog =
        toolsOf(opened).customExpressionsDialog.value_or(
            QtRocket::Test::GuiCustomExpressionsDialogState{});
    EXPECT_EQ(dialog.title, "Custom Expressions");
    EXPECT_TRUE(dialog.rows.empty());
    const GuiStepRecord& added = m_records[2];
    ASSERT_EQ(added.questions.size(), 1U);
    EXPECT_EQ(added.questions.front().kind, GuiQuestionKind::EXPRESSION_BUILDER);
    EXPECT_EQ(added.questions.front().builderShown.nameLed, "Bad");
    EXPECT_FALSE(added.questions.front().builderShown.ok);
    EXPECT_EQ(added.questions.front().builderAnswered.expression, "h");
    EXPECT_TRUE(added.questions.front().builderAnswered.ok);
    ASSERT_EQ(toolsOf(added).customExpressions.size(), 1U);
    EXPECT_EQ(toolsOf(added).customExpressions.front().symbol, "qtrDriverH");
    EXPECT_FALSE(added.saved);
    EXPECT_FALSE(m_records.back().window.has_value());
    EXPECT_FALSE(toolsOf(m_records.back()).customExpressionsDialog.has_value());
}

TEST_F(AnalysisToolsScenarioTest, AnEditOfTheExtensionsMustChangeThemAndStays)
{
    ASSERT_EQ(runSteps(R"({"step": "tab", "tab": "simulations"})"), "");
    // QtRocket's Cancel would undo the edit, OpenRocket's keeps it.
    EXPECT_EQ(
        runStep(editSimulationStep(2,
                                   {extensionEditOf(GuiSettingsEditKind::EXTENSION_MENU,
                                                    {"Launch conditions", "Air-start"})},
                                   "cancel")),
        "step 2 (editSimulation): the settings dialog's Cancel after an edit of the simulation "
        "extensions (QtRocket's Cancel undoes it, OpenRocket's keeps it)");
    ASSERT_EQ(runStep(editSimulationStep(3, {extensionEditOf(GuiSettingsEditKind::EXTENSION_MENU,
                                                             {"Launch conditions", "Air-start"})})),
              "");
    // A configurator closed as it opened changes nothing; a row the list does not have.
    EXPECT_EQ(
        runStep(editSimulationStep(
            4, {extensionEditOf(GuiSettingsEditKind::CONFIGURE_EXTENSION, {}, 0)})),
        "step 4 (editSimulation): edit 0 of the settings dialog: the edit left the simulation's "
        "extensions as they were");
    EXPECT_EQ(runStep(editSimulationStep(
                  5, {extensionEditOf(GuiSettingsEditKind::DELETE_EXTENSION, {}, 3)})),
              "step 5 (editSimulation): edit 0 of the settings dialog: the simulation has no "
              "extension row 3 (1 rows)");
    // OpenRocket bug 137: no undo after an edit of the extensions.
    EXPECT_EQ(runStep(analysisHandStep(6, GuiStepKind::UNDO)),
              "step 6 (undo): bug 137: an undo or a redo after an edit of the simulation "
              "extensions");

    // The edit that was done: the Air-start, its configurator's question as it opened, the
    // settings dialog's extensions as the answer left them.
    ASSERT_GE(m_records.size(), 3U);
    const GuiStepRecord& added = m_records[2];
    ASSERT_EQ(added.questions.size(), 3U);
    EXPECT_EQ(added.questions[0].kind, GuiQuestionKind::SIMULATION);
    ASSERT_TRUE(added.questions[0].settingsShown.extensions.has_value());
    ASSERT_TRUE(added.questions[0].settingsAnswered.extensions.has_value());
    const QtRocket::Test::GuiExtensionsPanelState shown =
        added.questions[0].settingsShown.extensions.value_or(
            QtRocket::Test::GuiExtensionsPanelState{});
    const QtRocket::Test::GuiExtensionsPanelState answered =
        added.questions[0].settingsAnswered.extensions.value_or(
            QtRocket::Test::GuiExtensionsPanelState{});
    EXPECT_EQ(shown.empty, std::optional<std::string>("No simulation extensions defined"));
    ASSERT_EQ(answered.rows.size(), 1U);
    EXPECT_EQ(answered.rows.front().buttons,
              (std::vector<std::string>{"configure", "help", "delete"}));
    EXPECT_EQ(added.questions[1].kind, GuiQuestionKind::CONFIGURATOR);
    EXPECT_EQ(added.questions[1].configuratorShown, added.questions[1].configuratorAnswered);
    EXPECT_EQ(added.questions[2].kind, GuiQuestionKind::RUN);
    ASSERT_FALSE(toolsOf(added).simulationExtensions.empty());
    ASSERT_EQ(toolsOf(added).simulationExtensions.front().size(), 1U);
    EXPECT_EQ(toolsOf(added).simulationExtensions.front().front().id,
              "info.openrocket.core.simulation.extension.example.AirStart");
}

TEST_F(AnalysisToolsScenarioTest, TheMonteCarloAndTheComponentAnalysisRefuseWhatTheToolRefuses)
{
    ASSERT_EQ(runSteps(""), "");
    // The Monte Carlo button: off its tab, with two simulations selected, a random seed left, a
    // log-normal distribution of an additive parameter (the wind speed).
    EXPECT_EQ(runStep(landingDispersionStep(1, "7")),
              "step 1 (landingDispersion): the Flight simulations tab is not shown");
    GuiScenarioStep tab = analysisHandStep(2, GuiStepKind::TAB);
    tab.tab             = "simulations";
    ASSERT_EQ(runStep(tab), "");
    GuiScenarioStep two = analysisHandStep(3, GuiStepKind::SELECT_SIMULATIONS);
    two.rows = {GuiRowClick{.row = 0, .with = ""}, GuiRowClick{.row = 1, .with = "ctrl"}};
    ASSERT_EQ(runStep(two), "");
    EXPECT_EQ(runStep(landingDispersionStep(4, "7")),
              "step 4 (landingDispersion): 2 simulations are selected, not one");
    GuiScenarioStep one = analysisHandStep(5, GuiStepKind::SELECT_SIMULATIONS);
    one.rows            = {GuiRowClick{.row = 0, .with = ""}};
    ASSERT_EQ(runStep(one), "");
    EXPECT_EQ(runStep(landingDispersionStep(6, std::nullopt)),
              "step 6 (landingDispersion): the Monte Carlo dialog shows a random seed: the answer "
              "types one");
    EXPECT_EQ(runStep(landingDispersionStep(7, "7",
                                            {GuiMonteCarloEdit{.parameter    = "windspeed",
                                                               .distribution = "lognormal",
                                                               .spread       = std::nullopt}})),
              "step 7 (landingDispersion): edit 0 of the Monte Carlo dialog: the row's "
              "Distribution refused lognormal");

    // The component analysis: Worst left on, the wind direction not typed.
    EXPECT_EQ(runStep(componentAnalysisStep(8, {conditionTyped("AOA", "5", "\u00b0")})),
              "step 8 (componentAnalysis): Worst is on at Close: the design view would keep the "
              "worst wind direction");
    EXPECT_EQ(runStep(componentAnalysisStep(
                  9, {GuiConditionEdit{.worst = false, .field = {}, .text = {}, .unit = {}},
                      conditionTyped("AOA", "3", "\u00b0")})),
              "step 9 (componentAnalysis): the wind direction was not typed: the design view "
              "would keep the worst one");
    // A refused step has no record (the observer hears the steps that succeed): the last record is
    // step 5's.
    ASSERT_EQ(m_records.size(), 4U);
    EXPECT_EQ(m_records.back().index, 5U);
    // What the refused steps left, read from the window: step 7's Monte Carlo dialog, closed after
    // the refusal as a user closes it, kept what it had been given (its close stores the settings
    // of the simulation, as Java's closeDialog() does: the default run count, the seed typed), and
    // steps 8 and 9 handed the angle of attack typed to the design view at once, as Java's General
    // tab does (the last one typed: 3 degrees).
    const MainWindow* const window = application().window();
    ASSERT_NE(window, nullptr);
    const GuiAnalysisToolsState left =
        AnalysisToolsScenario::analysisToolsState(*window, nullptr, nullptr);
    EXPECT_EQ(dispersionSummaryOf(left),
              (std::vector<std::string>{"500 runs, seed 7", "-", "-", "-", "-"}));
    EXPECT_EQ(left.cpConditions.aoa, degreesAsRecordText(3.0));
}

TEST_F(AnalysisToolsScenarioTest, TheOptimizationRefusesWhatTheToolRefuses)
{
    ASSERT_EQ(runSteps(""), "");
    ASSERT_EQ(runStep(analysisHandStep(1, GuiStepKind::ROCKET_OPTIMIZATION)), "");
    EXPECT_EQ(runStep(analysisHandStep(2, GuiStepKind::START_OPTIMIZATION)),
              "step 2 (startOptimization): no parameter is chosen: Start would show its message");
    GuiScenarioStep setup   = analysisHandStep(3, GuiStepKind::OPTIMIZATION_SETUP);
    setup.optimizationEdits = {
        optimizationEditOf(GuiOptimizationEditKind::ADD_MODIFIER, "Length",
                           analysisComponentPath({"Sustainer", "Nose Cone"})),
        optimizationEditOf(GuiOptimizationEditKind::PARAMETER, "Stability (cal)"),
        optimizationEditOf(GuiOptimizationEditKind::GOAL, "seek"),
        optimizationEditOf(GuiOptimizationEditKind::SEEK, "2.5")};
    ASSERT_EQ(runStep(setup), "");
    ASSERT_EQ(runStep(analysisHandStep(4, GuiStepKind::START_OPTIMIZATION)), "");
    // OpenRocket bug 164: no range after a run.
    GuiScenarioStep range   = analysisHandStep(5, GuiStepKind::OPTIMIZATION_SETUP);
    range.optimizationEdits = {optimizationEditOf(GuiOptimizationEditKind::RANGE, "19")};
    EXPECT_EQ(runStep(range),
              "step 5 (optimizationSetup): edit 0 of the Rocket optimization dialog: bug 164: a "
              "range or a stability limit changed after a run");
    ASSERT_EQ(runStep(analysisHandStep(6, GuiStepKind::CLOSE)), "");

    // The dialog was the window while it was open; the run's results it showed.
    ASSERT_GE(m_records.size(), 4U);
    EXPECT_EQ(m_records[1].window, std::optional<std::string>("GeneralOptimizationDialog"));
    const std::optional<QtRocket::Test::GuiOptimizationDialogState>& ran =
        toolsOf(m_records[3]).optimizationDialog;
    ASSERT_TRUE(ran.has_value());
    EXPECT_EQ(ran.value_or(QtRocket::Test::GuiOptimizationDialogState{}).goal, "seek");
    EXPECT_TRUE(ran.value_or(QtRocket::Test::GuiOptimizationDialogState{}).plotPath);
    EXPECT_FALSE(m_records.back().window.has_value());
    EXPECT_FALSE(toolsOf(m_records.back()).optimizationDialog.has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
