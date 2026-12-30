#pragma once

// What the exits and the interop writers of Milestone 7's analysis tools share
// (tests/gui/exit/component_analysis_exit_tests.cpp, custom_expressions_exit_tests.cpp,
// simulation_extensions_exit_tests.cpp and analysis_interop_tests.cpp; Milestone 7, run 4, group
// T), and the Monte Carlo exit with the exit of Milestone 8's Print design info
// (monte_carlo_exit_tests.cpp, print_exit_tests.cpp), so that each is written once:
// - AnalysisExitServices: the services of an exit's windows (exit/OpenDesignWindows.h), those of
//   OpenDesignsExitGolden (a DesignFileEnvironment with the six component presets of the example
//   designs, OpenRocket's built-in materials, the scripted questions, the design view's estimate
//   off) with the tests' executor (ManualSimulationExecutor), the program's simulation extensions
//   reporting into a CapturingExtensionOutput (with the CSV directory the test gives, or none:
//   nothing goes to the standard output or the current directory) and the simulation dialogs of
//   SettingsOnlySimulationDialogs;
// - SettingsOnlySimulationDialogs: the Flight simulations tab's Edit opens the application's
//   settings dialog; a plot or a Monte Carlo analysis fails the test;
// - MonteCarloSimulationDialogs: the application's Monte Carlo setup dialog; an edit or a plot of a
//   simulation fails the test;
// - RunDialogWithSafetyNet: the application's run dialog, for
//   ScriptedUserPrompts::answerRunSimulationsWith(), with a safety net only a defect reaches;
// - closeWithClick() and clickForSimulation(): a modal dialog closed with a click on one of its
//   buttons, a button of the Flight simulations tab clicked for a simulation, as a user does;
// - settingsSession(): Edit of a simulation, steps in its settings dialog's Simulation options tab,
//   then OK or Cancel;
// - chooseExtensionMenuItem() and TypeTheStopTime: an item of the tab's "Add extension" menu
//   chosen as a click on it chooses it, the dialog it opens answered; Stop Simulation's
//   configurator with its Stop Time typed.

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "ScriptedUserPrompts.h"
#include "file/DesignFileEnvironment.h"
#include "simulation/extension/CapturingExtensionOutput.h"

class QAbstractButton;
class QDialog;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
class Simulation;
class SimulationPlotConfiguration;
class ThrustCurveMotorSetDatabase;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class IconButton;
class MainWindow;
class SimulationOptionsPanel;
class SimulationPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The simulation dialogs of an exit's windows: the application's settings dialog
/// (SimulationConfigDialog::edit(), as app/ApplicationContext's) over the windows' services; no
/// exit of the analysis tools plots or runs a Monte Carlo analysis through them (the plot dialog
/// and the Monte Carlo setup dialog fail the test).
class SettingsOnlySimulationDialogs final : public SimulationDialogs
{
public:
    /// The dialogs asking their questions through @p services, which outlive them.
    explicit SettingsOnlySimulationDialogs(const GuiServices& services) noexcept
      : m_services(&services)
    {
    }

    void editSimulations(QWidget* parent, OpenRocketDocument& document,
                         const EditRequest& request) override;
    void plotSimulation(QWidget* parent, std::shared_ptr<Simulation> simulation,
                        const SimulationPlotConfiguration& configuration) override;
    void showLandingDispersion(QWidget* parent, const LandingDispersionRequest& request) override;

private:
    const GuiServices* m_services;
};

/// The simulation dialogs of the windows of the Monte Carlo and print exits: the application's
/// Monte Carlo setup dialog (LandingDispersionDialog::showDialog() over the windows' services: a
/// child of the window, shown, the call returning at once, as app/ApplicationContext's
/// ApplicationSimulationDialogs opens it); no test of the suites edits or plots a simulation (a
/// test failure).
class MonteCarloSimulationDialogs final : public SimulationDialogs
{
public:
    /// The dialogs over @p services, which outlive them.
    explicit MonteCarloSimulationDialogs(const GuiServices& services) noexcept
      : m_services(&services)
    {
    }

    void editSimulations(QWidget* parent, OpenRocketDocument& document,
                         const EditRequest& request) override;
    void plotSimulation(QWidget* parent, std::shared_ptr<Simulation> simulation,
                        const SimulationPlotConfiguration& configuration) override;
    void showLandingDispersion(QWidget* parent, const LandingDispersionRequest& request) override;

private:
    const GuiServices* m_services;
};

/// What an exit's windows are made with (AnalysisExitServices).
struct AnalysisExitOptions
{
    /// The motors of the windows, which outlive the services; null: the bundled motors
    /// (bundledMotorDatabase()).
    const ThrustCurveMotorSetDatabase* motors{nullptr};
    /// When the executor runs a submitted job (IMMEDIATE: the run dialog's job runs in its event
    /// loop; NEVER: no window runs a simulation).
    ManualSimulationExecutor::Mode executorMode{ManualSimulationExecutor::Mode::IMMEDIATE};
    /// The directory in which CSVSave creates its files (the test's own); none: CSVSave writes no
    /// file (a flight warning, OpenRocket bug 141).
    std::optional<std::filesystem::path> csvDirectory{std::nullopt};
};

/// The services of an exit's windows (see the top of the file).
class AnalysisExitServices
{
public:
    explicit AnalysisExitServices(const AnalysisExitOptions& options = {});
    ~AnalysisExitServices();

    AnalysisExitServices(const AnalysisExitServices&)            = delete;
    AnalysisExitServices& operator=(const AnalysisExitServices&) = delete;
    AnalysisExitServices(AnalysisExitServices&&)                 = delete;
    AnalysisExitServices& operator=(AnalysisExitServices&&)      = delete;

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts&            prompts() noexcept { return m_prompts; }
    [[nodiscard]] const ManualSimulationExecutor& executor() const noexcept { return m_executor; }
    /// The lines the windows' simulation extensions reported (Stop Simulation's, Print
    /// Simulation's).
    [[nodiscard]] const QtRocket::Test::CapturingExtensionOutput& extensionOutput() const noexcept
    {
        return m_output;
    }

private:
    QtRocket::Test::CapturingExtensionOutput m_output;
    SimulationExtensionRegistry              m_extensions;
    QtRocket::Test::DesignFileEnvironment    m_environment;
    DocumentLoadingContext                   m_context;
    MaterialStorage                          m_materials;
    ScriptedUserPrompts                      m_prompts;
    ManualSimulationExecutor                 m_executor;
    GuiServices                              m_services;
    SettingsOnlySimulationDialogs            m_simulationDialogs{m_services};
};

/// The run dialog of a window for ScriptedUserPrompts::answerRunSimulationsWith(): the
/// application's own (SimulationRunDialog::run(), on the window's executor; its failure messages go
/// through @p prompts, the test's script), with a safety net only a defect reaches: after
/// kRunSafetyNetMilliseconds the open run dialogs are cancelled (a test failure), and the run's
/// answer is then a cancel.
class RunDialogWithSafetyNet
{
public:
    /// How long a run may take before the safety net cancels it (a run of the short flights the
    /// GUI tests may fly takes well under a second, under the sanitizers a few).
    static constexpr int kRunSafetyNetMilliseconds = 300000;

    explicit RunDialogWithSafetyNet(UserPrompts& prompts) noexcept : m_prompts(&prompts) { }

    UserPrompts::RunSimulationsAnswer operator()(
        QWidget* parent, const UserPrompts::RunSimulationsRequest& request) const;

private:
    UserPrompts* m_prompts;
};

/// A click on @p button, named @p name, of @p dialog, a modal dialog a NextModalDialog's action
/// answers, which the click must close; what went wrong, or "". A dialog the click leaves open (it
/// could not be made: a field the test typed into left OK disabled) is closed with reject(), so
/// that its event loop ends and the test goes on to fail.
[[nodiscard]] std::string closeWithClick(QDialog& dialog, QAbstractButton& button,
                                         std::string_view name);

/// The Flight simulations tab of @p window shown with a click on its tab, the row of
/// @p simulation selected with a click in its name column, then a click on @p button of the tab
/// (Edit, Run, Plot / Export, Monte Carlo), named @p name; what went wrong, or "". A click that
/// opens a modal dialog returns when the dialog has closed.
[[nodiscard]] std::string clickForSimulation(const MainWindow&                  window,
                                             const std::shared_ptr<Simulation>& simulation,
                                             IconButton* (SimulationPanel::*button)() const,
                                             std::string_view name);

/// What a session does in the settings dialog's Simulation options tab @p panel; what went wrong,
/// or "".
using SettingsSessionSteps = std::function<std::string(SimulationOptionsPanel& panel)>;

/// How a session of the settings dialog ends.
enum class SettingsSessionEnd
{
    OK,
    CANCEL,
};

/// A session: Edit of @p simulation in @p window's Flight simulations tab (clickForSimulation();
/// the windows' simulation dialogs open the application's settings dialog, as
/// SettingsOnlySimulationDialogs does), the dialog's Simulation options tab shown, @p steps made
/// there, then OK or Cancel (@p end); what went wrong, or "".
[[nodiscard]] std::string settingsSession(const MainWindow&                  window,
                                          const std::shared_ptr<Simulation>& simulation,
                                          SettingsSessionSteps steps, SettingsSessionEnd end);

/// "Add extension" of @p panel clicked, its menu's item at @p path ("Launch conditions >
/// Air-start") chosen as a click on it chooses it (the menu closed, the item triggered); the
/// configurator it opens answered by @p answer. An empty @p answer: the item opens no dialog (an
/// extension without a configurator, CSV Save); a dialog it opens all the same is closed, a
/// problem. What went wrong, or "".
[[nodiscard]] std::string chooseExtensionMenuItem(const SimulationOptionsPanel&  panel,
                                                  std::string_view               path,
                                                  const NextModalDialog::Action& answer);

/// The configurator of a Stop Simulation: its Stop Time typed as @p seconds, then Close; what went
/// wrong into @p problems.
class TypeTheStopTime
{
public:
    TypeTheStopTime(std::string seconds, std::string& problems)
      : m_seconds(std::move(seconds)), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const;

private:
    std::string  m_seconds;
    std::string* m_problems;
};

}  // namespace QtRocket::Gui::Test
