#include "dialogs/optimization/OptimizationDialogWindows.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QList>
#include <QPointer>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/optimization/OptimizationDialogInput.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenOptimizer.h"

class QWidget;

namespace QtRocket::Gui::Test
{

namespace
{

/// The simulation dialogs of OptimizationWindowOptions::settingsDialog: the application's settings
/// dialog (SimulationConfigDialog::edit() over the windows' services, as app/ApplicationContext's);
/// a plot of a simulation or a Monte Carlo analysis fails the test (no test of the optimizer opens
/// one).
class OptimizationSettingsDialogs final : public SimulationDialogs
{
public:
    /// The dialogs asking their questions through @p services, which outlive them.
    explicit OptimizationSettingsDialogs(const GuiServices& services) : m_services(&services) { }

    void editSimulations(QWidget* parent, OpenRocketDocument& document,
                         const EditRequest& request) override
    {
        SimulationConfigDialog::edit(parent, *m_services, document, request);
    }

    void plotSimulation(QWidget* /*parent*/, std::shared_ptr<Simulation> /*simulation*/,
                        const SimulationPlotConfiguration& /*configuration*/) override
    {
        ADD_FAILURE() << "no test of the optimizer plots a simulation";
    }

    void showLandingDispersion(QWidget* /*parent*/,
                               const LandingDispersionRequest& /*request*/) override
    {
        ADD_FAILURE() << "no test of the optimizer opens a Monte Carlo analysis";
    }

private:
    const GuiServices* m_services;
};

/// @p executor, or the tests' executor that never runs a job when it is null.
[[nodiscard]] std::unique_ptr<SimulationExecutor> executorOrTheTestsIdleOne(
    std::unique_ptr<SimulationExecutor> executor)
{
    if (executor != nullptr)
    {
        return executor;
    }
    return std::make_unique<ManualSimulationExecutor>(ManualSimulationExecutor::Mode::NEVER);
}

}  // namespace

const OpenDesign* optimizationExampleDesign(std::string_view file)
{
    for (const OpenDesign& design : openDesigns())
    {
        if (design.source == OpenDesignSource::EXAMPLE &&
            pathToUtf8(design.file.filename()) == file)
        {
            return &design;
        }
    }
    ADD_FAILURE() << "no example " << file;
    return nullptr;
}

// ============================================================================ the services

OptimizationWindowServices::OptimizationWindowServices(const ThrustCurveMotorSetDatabase& motors,
                                                       OptimizationWindowOptions          options)
  : m_environment(QtRocket::Test::DesignFileEnvironment::Presets::EXAMPLES, motors),
    m_executor(executorOrTheTestsIdleOne(std::move(options.executor))),
    m_services(m_environment.preferences(), m_materials, motors, m_environment.presets(),
               m_environment.context(), m_prompts)
{
    addBuiltinMaterials(m_materials);
    m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, options.estimate);
    m_services.setSimulationExecutor(m_executor.get());
    if (options.settingsDialog)
    {
        m_dialogs = std::make_unique<OptimizationSettingsDialogs>(m_services);
        m_services.setSimulationDialogs(m_dialogs.get());
    }
}

const Preferences& OptimizationWindowServices::preferences() const noexcept
{
    return m_environment.preferences();
}

// ============================================================================= the fixture

void OptimizationWindowTest::TearDown()
{
    // The requests, then the windows (with the documents and the dialogs), then the services
    // (their executor last).
    m_requests = nullptr;
    m_windows  = nullptr;
    m_services = nullptr;
    GuiTest::TearDown();
}

MainWindow* OptimizationWindowTest::openDesign(const OpenDesign&         design,
                                               OptimizationWindowOptions options)
{
    m_services =
        std::make_unique<OptimizationWindowServices>(openDesignMotors(design), std::move(options));
    m_windows = std::make_unique<OpenDesignWindows>(m_services->services());
    // Tools > Rocket optimization as the application answers it (ApplicationSession makes the
    // request file over its windows before any opens).
    m_requests               = std::make_unique<OptimizationRequests>(m_windows->windows());
    MainWindow* const window = m_windows->openThroughFileOpen(design.file, prompts());
    m_window                 = window;
    return window;
}

MainWindow* OptimizationWindowTest::openExample(std::string_view          file,
                                                OptimizationWindowOptions options)
{
    const OpenDesign* const design = optimizationExampleDesign(file);
    return design == nullptr ? nullptr : openDesign(*design, std::move(options));
}

GeneralOptimizationDialog* OptimizationWindowTest::openTheDialog()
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

MainWindow& OptimizationWindowTest::window() const
{
    MainWindow* const window = m_window.data();
    QTROCKET_ASSERT(window != nullptr);
    return *window;
}

GeneralOptimizationDialog& OptimizationWindowTest::dialog() const
{
    GeneralOptimizationDialog* const dialog = m_dialog.data();
    QTROCKET_ASSERT(dialog != nullptr);
    return *dialog;
}

ScriptedUserPrompts& OptimizationWindowTest::prompts() const
{
    return windowServices().prompts();
}

const Preferences& OptimizationWindowTest::preferences() const
{
    return windowServices().preferences();
}

SimulationExecutor& OptimizationWindowTest::executor() const
{
    return windowServices().executor();
}

ManualSimulationExecutor& OptimizationWindowTest::manual() const
{
    auto* const manual = dynamic_cast<ManualSimulationExecutor*>(&executor());
    QTROCKET_ASSERT(manual != nullptr);
    return *manual;
}

OptimizationWindowServices& OptimizationWindowTest::windowServices() const
{
    OptimizationWindowServices* const services = m_services.get();
    QTROCKET_ASSERT(services != nullptr);
    return *services;
}

// ============================================================================== the results

std::vector<double> goldenOptimumValues(const QtRocket::Test::GoldenOptimizerCase& golden)
{
    for (const QtRocket::Test::GoldenOptimizerEvaluation& evaluation : golden.evaluations)
    {
        if (evaluation.point == golden.optimum)
        {
            return evaluation.state;
        }
    }
    ADD_FAILURE() << "no evaluation is the optimum's";
    return {};
}

std::vector<double> goldenCurrentValues(const QtRocket::Test::GoldenOptimizerCase& golden)
{
    std::vector<double> values;
    values.reserve(golden.modifiers.size());
    for (const QtRocket::Test::GoldenOptimizerModifier& modifier : golden.modifiers)
    {
        values.push_back(modifier.current);
    }
    return values;
}

std::vector<double> chosenModifierValuesIn(const GeneralOptimizationDialog& dialog,
                                           const OpenRocketDocument& design, std::size_t index)
{
    const std::shared_ptr<Simulation> simulation = design.getSimulation(index);
    std::vector<double>               values;
    values.reserve(dialog.tableModel().modifiers().size());
    for (const std::shared_ptr<SimulationModifier>& modifier : dialog.tableModel().modifiers())
    {
        values.push_back(modifierSIValueIn(*modifier, *simulation));
    }
    return values;
}

std::string savedOptimizationPathText(const std::filesystem::path& file)
{
    const Result<std::string> text = readTextFile(file);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return *text;
}

}  // namespace QtRocket::Gui::Test
