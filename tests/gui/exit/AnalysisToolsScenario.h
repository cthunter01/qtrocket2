#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <QPointer>

#include "exit/DesignTabScenario.h"
#include "goldens/GoldenGuiReference.h"

class QWidget;

namespace QtRocket::Gui
{
class ComponentAnalysisGeneralPanel;
class CustomExpressionDialog;
class ExpressionBuilderDialog;
class ExpressionSelectorDialog;
class GeneralOptimizationDialog;
class LandingDispersionDialog;
class MainWindow;
class RocketPanel;
class SimulationConfigDialog;
class SimulationExtensionConfiguratorDialog;
class SimulationOptionsPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The scenario of the analysis tools of Milestone 7's exit (plan section 14.6 "Interop", the
/// user's U-M7-7, the exit suite AnalysisToolsExitGolden) done in QtRocket's GUI as a user does it:
/// the steps of tests/data/goldens/gui/analysis-tools/scenario.json (schema version 6,
/// kGuiAnalysisToolsScenario, parseGuiScenario() of tests/core/goldens/GoldenGuiReference.h), in
/// the running application, through what a user reaches: the Tools menu's items, the Flight
/// simulations tab's Monte Carlo button, the simulation settings dialog's Simulation options tab,
/// and the widgets of the dialogs they open. No step calls a setter of the core or an operation
/// behind the widgets itself.
///
/// The window is the application's own (DesignTabScenario's, opened by File > Open of the window
/// the application started with): app/ApplicationSession's request files serve its Tools items
/// (main/CustomExpressionRequests, ComponentAnalysisRequests, OptimizationRequests: each enables
/// its item in the windows it answers), and app/ApplicationContext's simulation dialogs open the
/// real Monte Carlo setup dialog. Version 6 makes no 3D view (its records hold none): the design
/// view stays on its 2D figure.
///
/// How each step of the analysis tools is done (OpenRocket's tool, tools/openrocket-gui-reference,
/// does the same with OpenRocket's own dialogs; its README describes the steps, "Version 6"):
/// - customExpressions: Tools > Custom expressions, whose dialog (modeless, one per window) stays
///   open for the steps done in it; while it is open, only those are taken:
///   - newExpression: "New expression" clicked, the Expression Builder answered (see below);
///   - editExpression: the row's Edit clicked, the Expression Builder answered;
///   - deleteExpression: the row's Delete clicked;
///   - moveExpression: the row's Up or Down clicked (hidden on the first and the last row: a
///     hidden button is refused);
///   - close: its Close clicked, which closes it;
/// - the Expression Builder (modal) is answered inside its event loop: the name, symbol and unit
///   typed over their fields' texts (a text a field shows already is refused); the expression's
///   edits in order: a text typed over the whole field ("text"), a text typed at its caret
///   ("type"), "Insert Operator" or "Insert Variable" clicked and the selector answered (the row
///   whose inserted text is the edit's clicked, then Insert); then OK (which must be enabled) or
///   Cancel. Each dialog's question is recorded as it opened and as its answer left it;
/// - the settings dialog's edits of the simulation extensions (in an editSimulation step's
///   answer; extensionEdit()), each on the Simulation options tab, brought into view first (its
///   tab clicked): "Add extension" clicked and the item of the edit's path chosen
///   (chooseExtensionMenuItem() of exit/AnalysisExitSupport.h: the menu shown, the item
///   triggered), a row's Configure or Delete clicked; a configurator that opens is answered
///   inside its event loop: each number field's unit chosen and its text typed with Enter, a
///   count's text typed with Enter, the Roll Control's fin set name typed and its field left
///   (Tab: its commit at the focus loss), then Close. An edit must change the simulation's
///   extensions (an extension added or removed, or its configuration changed) and tell the
///   simulation's listeners of it as QtRocket's fix of OpenRocket bug 136 does (the tool's records
///   list the fix at every edit: an addition before its configurator opens, a configurator's edits
///   after it closed), and a configurator question is recorded for each configurator that opens.
///   Refused as the tool refuses them: an edit of the extensions in a settings dialog of several
///   simulations, the settings dialog's Cancel after an edit of the extensions (QtRocket's Cancel
///   undoes it, OpenRocket's keeps it: bug 136), and an undo or a redo after one (OpenRocket bug
///   137: its undo shares the extension objects with the history);
/// - landingDispersion: the Flight simulations tab's Monte Carlo button (the tab shown, exactly one
///   simulation selected), the setup dialog (modal to the application, not blocking) answered: the
///   run count typed with Enter (its first Enter takes the count and runs nothing), the seed typed
///   over the Master seed (required while the simulation holds no settings: the dialog then shows
///   a random seed, which no record holds), each edit of the table (a Distribution cell clicked,
///   its list chosen from; a Spread cell clicked and double-clicked, the text typed with Enter),
///   then Close, which keeps the settings in the simulation;
/// - componentAnalysis: Tools > Component analysis, its General tab answered (the Worst toggle
///   clicked into the edit's state, each condition's unit chosen and its text typed with Enter),
///   then Close; at Close Worst must be off, the wind direction must have been typed and the design
///   view must hold the tab's four conditions exactly, its figure turned to the wind direction;
/// - rocketOptimization: Tools > Rocket optimization, whose dialog (modeless, a child of the
///   window) stays open for the steps done in it, its hand-overs at every turn of the event loop
///   and its start lock of no time (GeneralOptimizationDialog::setPurgeInterval() and
///   setStartLockInterval(), 0: the path and the values are the same, only sooner):
///   - optimizationSetup: the edits in order: a modifier's row in the tree revealed and clicked,
///     then Add (addGoldenModifierAsAUser() of dialogs/optimization/OptimizationDialogInput.h; a
///     modifier whose current value is negative is refused, OpenRocket bug 167); a Minimum or
///     Maximum cell clicked and double-clicked, its text typed with Enter; the simulation,
///     parameter and goal boxes' items chosen; the sought value and a stability limit typed after
///     their units chosen; a stability box clicked. A range or a limit after a run is
///     refused (bug 164);
///   - startOptimization: "Start optimization" clicked (refused without a chosen modifier), then
///     the event loop turned until the run has ended (a stability goal flies nothing: its
///     evaluations run on the GUI thread);
///   - applyOptimization: "Apply optimization" clicked;
///   - close: its Close clicked;
/// - the steps of versions 1 to 4 (open, the tabs, the simulations tab's steps, Save as and its
///   steps) as DesignTabScenario does them.
/// A step the GUI does not allow (a disabled or hidden button, a row the dialog does not have, a
/// value a field shows already), a step of the Tools menu's dialogs while none is open, and
/// another step while one is open end the run with a failure that names the step.
///
/// After every step the observer gets what the GUI shows then, in the form of OpenRocket's record
/// of version 6 (GuiStepRecord): DesignTabScenario's members (a step of the analysis tools records
/// its own questions; the settings dialog's question holds its extensions, settingsDialogState()),
/// the open dialog of the Tools menu as the record's window (kGuiCustomExpressionsWindow,
/// kGuiOptimizationWindow), and what the analysis tools leave (analysisToolsState()).
///
/// The application is DesignTabScenario's: its executor of simulations runs nothing (OK's run
/// dialog of the settings dialog is cancelled; neither the Monte Carlo analysis nor a flight of
/// the optimizer runs).
class AnalysisToolsScenario final : public DesignTabScenario
{
public:
    /// The application (see the class comment), started, with its preferences and the saves in
    /// @p directory, which must exist and outlive the object.
    explicit AnalysisToolsScenario(const std::filesystem::path& directory);
    ~AnalysisToolsScenario() override;
    AnalysisToolsScenario(const AnalysisToolsScenario&)            = delete;
    AnalysisToolsScenario& operator=(const AnalysisToolsScenario&) = delete;
    AnalysisToolsScenario(AnalysisToolsScenario&&)                 = delete;
    AnalysisToolsScenario& operator=(AnalysisToolsScenario&&)      = delete;

    /// DesignTabScenario's record of @p step with the members of version 6 (see the class
    /// comment).
    [[nodiscard]] QtRocket::Test::GuiStepRecord record(
        const QtRocket::Test::GuiScenarioStep& step) const override;

    /// The open custom expressions dialog of the scenario's window; null while none is open.
    [[nodiscard]] CustomExpressionDialog* customExpressionsDialog() const noexcept;
    /// The open Rocket optimization dialog of the scenario's window; null while none is open.
    [[nodiscard]] GeneralOptimizationDialog* optimizationDialog() const noexcept;

    /// What the analysis tools leave in @p window, as the records of version 6 hold it
    /// (GuiAnalysisToolsState): the design's custom expressions, every simulation's extensions and
    /// Monte Carlo settings (guiCustomExpressions(), guiSimulationExtensions(),
    /// guiLandingDispersionSettings()), the design view's conditions of the CP (its DesignPhysics')
    /// and its figure's rotation, each in Java's Double.toString, and the open dialogs of the
    /// Tools menu @p expressions and @p optimization (null: closed).
    [[nodiscard]] static QtRocket::Test::GuiAnalysisToolsState analysisToolsState(
        const MainWindow& window, const CustomExpressionDialog* expressions,
        const GeneralOptimizationDialog* optimization);

    /// What the custom expressions dialog @p dialog shows: its title and its rows (the name's and
    /// the symbol's labels as shown, the unit selector's text, whether Up and Down are shown).
    [[nodiscard]] static QtRocket::Test::GuiCustomExpressionsDialogState customExpressionsState(
        const CustomExpressionDialog& dialog);

    /// What the Expression Builder @p builder shows: its four fields' texts, its LEDs ("OK" green,
    /// "Bad" red) and whether OK is enabled.
    [[nodiscard]] static QtRocket::Test::GuiExpressionBuilderState builderState(
        const ExpressionBuilderDialog& builder);

    /// What the Operator or Variable Selector @p selector shows: its table's rows, the selected
    /// row's inserted text, whether Insert is enabled.
    [[nodiscard]] static QtRocket::Test::GuiSelectorState selectorState(
        const ExpressionSelectorDialog& selector);

    /// What the configurator @p dialog shows, its fields in the grid's order: a number row's
    /// property, its binding's value (Java's Double.toString, SI) and unit; a count row's property
    /// and integer; the fin set name's text.
    [[nodiscard]] static std::vector<QtRocket::Test::GuiConfiguratorFieldState> configuratorState(
        const SimulationExtensionConfiguratorDialog& dialog);

    /// What the Simulation options tab @p panel shows of the extensions: each row's name and
    /// buttons ("configure", "help", "delete"), the line shown without extensions, and the "Copy
    /// extension" submenu (per simulation its items' texts; nullopt without it).
    [[nodiscard]] static QtRocket::Test::GuiExtensionsPanelState extensionsPanelState(
        const SimulationOptionsPanel& panel);

    /// What the Monte Carlo setup dialog @p dialog shows: the run count, the seed field's text
    /// (nullopt without @p withSeed: a random seed) and the table's rows (the parameter and the
    /// distribution by the saver's names, the spread in the row's unit in Java's Double.toString,
    /// the unit).
    [[nodiscard]] static QtRocket::Test::GuiLandingDispersionState landingDispersionState(
        const LandingDispersionDialog& dialog, bool withSeed);

    /// What the component analysis dialog's General tab @p panel shows of the conditions: the
    /// Worst toggle and, in its order, each condition's binding value (Java's Double.toString, SI)
    /// and unit, the wind direction left out while Worst is on.
    [[nodiscard]] static QtRocket::Test::GuiComponentAnalysisState componentAnalysisState(
        const ComponentAnalysisGeneralPanel& panel);

    /// What the Rocket optimization dialog @p dialog shows (GuiOptimizationDialogState; not its
    /// count of evaluations).
    [[nodiscard]] static QtRocket::Test::GuiOptimizationDialogState optimizationState(
        const GeneralOptimizationDialog& dialog);

protected:
    /// The steps of the analysis tools (see the class comment), after SimulationsScenario::
    /// beginStep(); the others DesignTabScenario's (none while a dialog of the Tools menu is
    /// open).
    [[nodiscard]] std::string perform(const QtRocket::Test::GuiScenarioStep& step) override;

    /// SimulationsScenario's state with the Simulation options tab's extensions
    /// (extensionsPanelState()).
    [[nodiscard]] QtRocket::Test::GuiSettingsDialogState settingsDialogState(
        const SimulationConfigDialog& dialog) const override;

    /// An edit of the simulation extensions (see the class comment).
    [[nodiscard]] std::string extensionEdit(SimulationConfigDialog&                dialog,
                                            const QtRocket::Test::GuiSettingsEdit& edit) override;

private:
    /// Why the step @p step is refused before it is done (an undo or a redo after an edit of the
    /// extensions, OpenRocket bug 137; the settings dialog's Cancel after one), or "".
    [[nodiscard]] std::string refusedSettingsStep(
        const QtRocket::Test::GuiScenarioStep& step) const;

    [[nodiscard]] std::string openCustomExpressions();
    [[nodiscard]] std::string newExpression(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string editExpression(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string rowButton(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string close();
    [[nodiscard]] std::string landingDispersion(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string componentAnalysis(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string openOptimization();
    [[nodiscard]] std::string optimizationSetup(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string startOptimization();
    [[nodiscard]] std::string applyOptimization();

    /// The Expression Builder that @p button opens answered with @p answer (see the class
    /// comment); what went wrong, or "".
    [[nodiscard]] std::string withBuilder(QWidget&                                          button,
                                          const QtRocket::Test::GuiExpressionBuilderAnswer& answer);
    /// The Expression Builder @p shown answered with @p answer; what goes wrong is noted.
    void answerBuilder(QWidget& shown, const QtRocket::Test::GuiExpressionBuilderAnswer& answer);
    /// One edit of the builder's expression field; what went wrong, or "".
    [[nodiscard]] std::string expressionEdit(ExpressionBuilderDialog&                 builder,
                                             const QtRocket::Test::GuiExpressionEdit& edit);
    /// The selector @p shown answered with its row of @p text, of the question @p kind.
    void answerSelector(QWidget& shown, QtRocket::Test::GuiQuestionKind kind,
                        const std::string& text);
    /// The configurator @p shown answered with @p answer; what goes wrong is noted. Whether the
    /// answer was given (its edits done, then Close).
    bool answerConfigurator(QWidget& shown, const QtRocket::Test::GuiConfiguratorAnswer& answer);
    /// One edit of the configurator @p dialog; what went wrong, or "".
    [[nodiscard]] static std::string configuratorEdit(
        const SimulationExtensionConfiguratorDialog& dialog,
        const QtRocket::Test::GuiConfiguratorEdit&   edit);
    /// The Monte Carlo setup dialog @p dialog answered with @p answer, the seed in its question
    /// when @p withSeed; what went wrong, or "".
    [[nodiscard]] std::string answerLandingDispersion(
        LandingDispersionDialog& dialog, const QtRocket::Test::GuiLandingDispersionAnswer& answer,
        bool withSeed);
    /// The General tab @p panel answered with @p answer before Close; what went wrong, or "".
    [[nodiscard]] std::string answerConditions(
        ComponentAnalysisGeneralPanel&                    panel,
        const QtRocket::Test::GuiComponentAnalysisAnswer& answer);
    /// One edit of the open Rocket optimization dialog @p dialog; what went wrong, or "".
    [[nodiscard]] static std::string optimizationEdit(
        GeneralOptimizationDialog& dialog, const QtRocket::Test::GuiOptimizationEdit& edit);

    /// The open custom expressions dialog, the open Rocket optimization dialog (each must be open:
    /// a BugError otherwise).
    [[nodiscard]] CustomExpressionDialog&    openExpressionsDialog() const;
    [[nodiscard]] GeneralOptimizationDialog& openOptimizationDialog() const;

    /// Notes @p problem, the first one counts.
    void fail(const std::string& problem);

    /// The dialogs of the Tools menu that stay open across steps.
    QPointer<CustomExpressionDialog>    m_customExpressions;
    QPointer<GeneralOptimizationDialog> m_optimization;
    /// What went wrong inside a dialog of the step (the first problem).
    std::string m_problem;
    /// Whether a step edited a simulation's extensions (no undo or redo after one: bug 137).
    bool m_extensionsEdited{false};
};

}  // namespace QtRocket::Gui::Test
