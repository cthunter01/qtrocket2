#pragma once

// The design windows of the rocket optimizer's window-level tests (the exit OptimizerExitGolden,
// tests/gui/exit/optimizer_exit_tests.cpp; optimizer_flight_goal_tests.cpp and
// optimizer_save_path_tests.cpp): an example design opened through File > Open of a New design's
// window (exit/OpenDesignWindows.h) as a user opens it, in windows whose Tools > Rocket
// optimization main/OptimizationRequests answers (made over the windows before any opens, as
// app/ApplicationSession makes it), and the Rocket optimization dialog (GeneralOptimizationDialog)
// opened over the window through that item; then what a test reads back after a run: the
// modifiers' values of a golden case and of the design, and Save path's file.
//
// The windows' environment is OpenDesignsExitGolden's (DesignFileEnvironment: the six component
// presets of the examples over the design's motors, OpenRocket's test preferences, whose default
// Mach number 0.3 the optimizer goldens' manifest names too; OpenRocket's built-in materials; the
// scripted questions). Their executor is the tests' one that never runs a job (a stability goal
// flies nothing) unless a test gives another, and the design view's estimate is off (O-M4-12)
// unless a test turns it on. The dialog hands over at every turn of the event loop and its
// toggle's lock lasts no time (GeneralOptimizationDialog::setPurgeInterval() and
// setStartLockInterval(), 0 as in run 3's tests: the path and the values are the same, only
// sooner).

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <QPointer>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/material/MaterialStorage.h"
#include "ScriptedUserPrompts.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenOptimizer.h"

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
class ThrustCurveMotorSetDatabase;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class GeneralOptimizationDialog;
class MainWindow;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The example of the exits' designs (exit/OpenDesigns.h) whose file in data/examples is @p file
/// ("A simple model rocket.ork"); null, and a test failure, when there is none.
[[nodiscard]] const OpenDesign* optimizationExampleDesign(std::string_view file);

/// How the windows of OptimizationWindowServices run their simulations and what they offer.
struct OptimizationWindowOptions
{
    /// The executor of the windows' simulations; null for the tests' one that never runs a job
    /// (ManualSimulationExecutor::Mode::NEVER).
    std::unique_ptr<SimulationExecutor> executor;
    /// Whether the design view's estimate flies (GuiPreferenceKeys::kBackgroundFlight).
    bool estimate{false};
    /// Whether the Flight simulations tab's Edit simulation opens the application's settings
    /// dialog (SimulationConfigDialog::edit() over the services, as app/ApplicationContext's
    /// dialogs do; a plot or a Monte Carlo analysis then fails the test); else the services have
    /// no simulation dialogs.
    bool settingsDialog{false};
};

/// The services of the windows (see the top of the file) over @p motors (the design's,
/// openDesignMotors()), as @p options say.
class OptimizationWindowServices
{
public:
    OptimizationWindowServices(const ThrustCurveMotorSetDatabase& motors,
                               OptimizationWindowOptions          options);

    [[nodiscard]] const GuiServices&   services() const noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] const Preferences&   preferences() const noexcept;
    [[nodiscard]] SimulationExecutor&  executor() const noexcept { return *m_executor; }

private:
    QtRocket::Test::DesignFileEnvironment m_environment;
    MaterialStorage                       m_materials;
    ScriptedUserPrompts                   m_prompts;
    std::unique_ptr<SimulationExecutor>   m_executor;
    GuiServices                           m_services;
    std::unique_ptr<SimulationDialogs>    m_dialogs;
};

/// The fixture of the optimizer's window-level tests: the windows of the application over
/// OptimizationWindowServices with Tools > Rocket optimization answered (OptimizationRequests), a
/// design opened through File > Open of a New design's window (openDesign(), openExample()) and
/// its Rocket optimization dialog opened through the window's Tools menu (openTheDialog()). Its
/// TearDown() lets the requests go first, then the windows (with the documents and the dialogs),
/// then the services (their executor last).
class OptimizationWindowTest : public GuiTest
{
protected:
    void TearDown() override;

    /// Opens @p design through File > Open of a New design's window (the file chooser answered
    /// with its file), in windows over services of its motors made as @p options say; the window
    /// it opened in, or null (with a test failure) when none did.
    [[nodiscard]] MainWindow* openDesign(const OpenDesign&         design,
                                         OptimizationWindowOptions options = {});

    /// openDesign() of the example @p file (optimizationExampleDesign()); null, with a test
    /// failure, when there is no such example or it did not open.
    [[nodiscard]] MainWindow* openExample(std::string_view          file,
                                          OptimizationWindowOptions options = {});

    /// Chooses Tools > Rocket optimization in the window openDesign() opened, as a user does, and
    /// returns the dialog it opened over the window (its hand-overs at every turn, its toggle's
    /// lock of no time); null (with a test failure) when it opened none, or more than one.
    [[nodiscard]] GeneralOptimizationDialog* openTheDialog();

    /// The window openDesign() opened (which must be open).
    [[nodiscard]] MainWindow& window() const;
    /// The dialog openTheDialog() opened (which must be open).
    [[nodiscard]] GeneralOptimizationDialog& dialog() const;
    /// The dialog openTheDialog() opened, null once it has gone.
    [[nodiscard]] const QPointer<GeneralOptimizationDialog>& dialogPointer() const noexcept
    {
        return m_dialog;
    }

    /// The windows' services (openDesign() made them).
    [[nodiscard]] ScriptedUserPrompts& prompts() const;
    [[nodiscard]] const Preferences&   preferences() const;
    [[nodiscard]] SimulationExecutor&  executor() const;
    /// The windows' executor as the tests' ManualSimulationExecutor (the default, or one a test
    /// gave; a BugError when it is another).
    [[nodiscard]] ManualSimulationExecutor& manual() const;

private:
    [[nodiscard]] OptimizationWindowServices& windowServices() const;

    std::unique_ptr<OptimizationWindowServices> m_services;
    std::unique_ptr<OpenDesignWindows>          m_windows;
    std::unique_ptr<OptimizationRequests>       m_requests;
    QPointer<MainWindow>                        m_window;
    QPointer<GeneralOptimizationDialog>         m_dialog;
};

/// The SI values the modifiers of @p golden have at its optimum (what its function's listener
/// heard at the optimum's point); none, and a test failure, when no evaluation is the optimum's.
[[nodiscard]] std::vector<double> goldenOptimumValues(
    const QtRocket::Test::GoldenOptimizerCase& golden);

/// The SI values @p golden's modifiers have before the run (the design's).
[[nodiscard]] std::vector<double> goldenCurrentValues(
    const QtRocket::Test::GoldenOptimizerCase& golden);

/// The SI values of @p dialog's chosen modifiers (its table's, in order) in the simulation
/// @p index of @p design (the design's own rocket, not the dialog's working copy).
[[nodiscard]] std::vector<double> chosenModifierValuesIn(const GeneralOptimizationDialog& dialog,
                                                         const OpenRocketDocument&        design,
                                                         std::size_t                      index);

/// The text of the file @p file that Save path wrote (a test failure and an empty text when it
/// cannot be read).
[[nodiscard]] std::string savedOptimizationPathText(const std::filesystem::path& file);

}  // namespace QtRocket::Gui::Test
