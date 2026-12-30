#include "exit/AnalysisExitSupport.h"

#include <chrono>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationRunDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/simulation/SimulationColumns.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableModel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationExtensionMenuTestSupport.h"
#include "exit/ScenarioInput.h"
#include "motor/TestMotorDatabase.h"
#include "simulation/extension/CapturingExtensionOutput.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

namespace Input = ScenarioInput;

/// The run dialogs that are open.
[[nodiscard]] std::vector<SimulationRunDialog*> openRunDialogs()
{
    std::vector<SimulationRunDialog*> dialogs;
    for (QWidget* const widget : QApplication::topLevelWidgets())
    {
        if (auto* const dialog = qobject_cast<SimulationRunDialog*>(widget);
            dialog != nullptr && dialog->isVisible())
        {
            dialogs.push_back(dialog);
        }
    }
    return dialogs;
}

/// The safety net of a run: when it fires, it notes that it did and cancels the open run dialogs
/// (Cancel: the batch is cancelled, the dialog closes and run() returns).
struct CancelTheRunDialogs
{
    bool* fired;

    void operator()() const
    {
        *fired = true;
        for (SimulationRunDialog* const dialog : openRunDialogs())
        {
            dialog->reject();
        }
    }
};

/// The settings dialog that Edit opens: its Simulation options tab shown, the session's steps made
/// there, then OK or Cancel; what went wrong into @p problems.
class InTheSettingsDialog
{
public:
    InTheSettingsDialog(SettingsSessionSteps steps, SettingsSessionEnd end, std::string& problems)
      : m_steps(std::move(steps)), m_end(end), m_problems(&problems)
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
        *m_problems += m_end == SettingsSessionEnd::OK
                           ? closeWithClick(*dialog, dialog->okButton(), "OK")
                           : closeWithClick(*dialog, dialog->cancelButton(), "Cancel");
    }

private:
    SettingsSessionSteps m_steps;
    SettingsSessionEnd   m_end;
    std::string*         m_problems;
};

/// While it lives, closes any modal dialog shown over the one that was active when it was made
/// (polling from whatever event loop runs, that of the new dialog's exec() too) and notes that
/// one was shown: the guard of a step that must open no dialog, so that a defect that opens one
/// fails the test instead of hanging it.
class NoNewModalDialog
{
public:
    NoNewModalDialog() : m_before(QApplication::activeModalWidget())
    {
        m_timer.setInterval(std::chrono::milliseconds(1));
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [this] { poll(); });
        m_timer.start();
    }

    ~NoNewModalDialog() { m_timer.stop(); }

    NoNewModalDialog(const NoNewModalDialog&)            = delete;
    NoNewModalDialog& operator=(const NoNewModalDialog&) = delete;
    NoNewModalDialog(NoNewModalDialog&&)                 = delete;
    NoNewModalDialog& operator=(NoNewModalDialog&&)      = delete;

    /// Whether a new modal dialog was shown (and closed).
    [[nodiscard]] bool shown() const noexcept { return m_shown; }

private:
    void poll()
    {
        QWidget* const dialog = QApplication::activeModalWidget();
        if (dialog != nullptr && dialog != m_before.data() && dialog->isVisible())
        {
            m_shown = true;
            dialog->close();
        }
    }

    QPointer<QWidget> m_before;
    QTimer            m_timer;
    bool              m_shown{false};
};

/// The motors of @p options' windows: its own, or the bundled motors.
[[nodiscard]] const ThrustCurveMotorSetDatabase& motorsOf(const AnalysisExitOptions& options)
{
    return options.motors != nullptr ? *options.motors : QtRocket::Test::bundledMotorDatabase();
}

}  // namespace

void SettingsOnlySimulationDialogs::editSimulations(QWidget* parent, OpenRocketDocument& document,
                                                    const EditRequest& request)
{
    SimulationConfigDialog::edit(parent, *m_services, document, request);
}

void SettingsOnlySimulationDialogs::plotSimulation(
    QWidget* /*parent*/, std::shared_ptr<Simulation> /*simulation*/,
    const SimulationPlotConfiguration& /*configuration*/)
{
    ADD_FAILURE() << "no exit of the analysis tools plots through the simulation dialogs";
}

void SettingsOnlySimulationDialogs::showLandingDispersion(
    QWidget* /*parent*/, const LandingDispersionRequest& /*request*/)
{
    ADD_FAILURE() << "no exit of the analysis tools runs a Monte Carlo analysis";
}

void MonteCarloSimulationDialogs::editSimulations(QWidget* /*parent*/,
                                                  OpenRocketDocument& /*document*/,
                                                  const EditRequest& /*request*/)
{
    ADD_FAILURE() << "no test of the suite edits a simulation";
}

void MonteCarloSimulationDialogs::plotSimulation(
    QWidget* /*parent*/, std::shared_ptr<Simulation> /*simulation*/,
    const SimulationPlotConfiguration& /*configuration*/)
{
    ADD_FAILURE() << "no test of the suite plots a simulation";
}

void MonteCarloSimulationDialogs::showLandingDispersion(QWidget*                        parent,
                                                        const LandingDispersionRequest& request)
{
    if (parent == nullptr || request.cache == nullptr)
    {
        bug("MonteCarloSimulationDialogs: no window or no cache");
    }
    static_cast<void>(
        LandingDispersionDialog::showDialog(*m_services, request.simulation, *request.cache,
                                            request.pauseBackgroundRuns, *parent->window()));
}

AnalysisExitServices::AnalysisExitServices(const AnalysisExitOptions& options)
  : m_output(options.csvDirectory.has_value()
                 ? QtRocket::Test::CapturingExtensionOutput(*options.csvDirectory)
                 : QtRocket::Test::CapturingExtensionOutput()),
    m_extensions(SimulationExtensionRegistry::bundled(m_output.output())),
    m_environment(QtRocket::Test::DesignFileEnvironment::Presets::EXAMPLES, motorsOf(options)),
    m_context(m_environment.context()),
    m_executor(options.executorMode),
    m_services(m_environment.preferences(), m_materials, motorsOf(options), m_environment.presets(),
               m_context, m_prompts)
{
    // The windows' extensions report to the test's output, never to the standard output or the
    // current directory.
    m_context.setSimulationExtensionRegistry(&m_extensions);
    addBuiltinMaterials(m_materials);
    // No window runs a simulation on its own: the only runs are the test's.
    m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
    m_services.setSimulationExecutor(&m_executor);
    m_services.setSimulationDialogs(&m_simulationDialogs);
}

AnalysisExitServices::~AnalysisExitServices() = default;

UserPrompts::RunSimulationsAnswer RunDialogWithSafetyNet::operator()(
    QWidget* parent, const UserPrompts::RunSimulationsRequest& request) const
{
    QTimer     safetyNet;
    bool       fired  = false;
    const auto cancel = CancelTheRunDialogs{.fired = &fired};
    QObject::connect(&safetyNet, &QTimer::timeout, &safetyNet, cancel);
    safetyNet.setSingleShot(true);
    safetyNet.start(kRunSafetyNetMilliseconds);
    const UserPrompts::RunSimulationsAnswer answer =
        SimulationRunDialog::run(parent, *m_prompts, request);
    safetyNet.stop();
    if (fired)
    {
        ADD_FAILURE() << "the run did not end within the safety net: the test cancelled it";
    }
    return answer;
}

std::string closeWithClick(QDialog& dialog, QAbstractButton& button, std::string_view name)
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

std::string clickForSimulation(const MainWindow&                  window,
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
    const int                   row   = simulation == nullptr ? -1 : model.rowOf(*simulation);
    if (row < 0 || !table.isColumnVisible(SimulationColumns::Column::NAME))
    {
        return "the table shows no name of the simulation";
    }
    const QModelIndex cell =
        model.index(row, SimulationColumns::indexOf(SimulationColumns::Column::NAME));
    table.scrollTo(cell);
    const QRect rect = table.visualRect(cell);
    if (!table.viewport()->rect().contains(rect.center()))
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

std::string settingsSession(const MainWindow& window, const std::shared_ptr<Simulation>& simulation,
                            SettingsSessionSteps steps, SettingsSessionEnd end)
{
    std::string problems;
    {
        const NextModalDialog dialog{InTheSettingsDialog(std::move(steps), end, problems)};
        problems += clickForSimulation(window, simulation, &SimulationPanel::editButton, "Edit");
        if (!dialog.acted())
        {
            problems += "Edit opened no dialog\n";
        }
    }
    Input::settleAndDelete();
    return problems;
}

std::string chooseExtensionMenuItem(const SimulationOptionsPanel& panel, std::string_view path,
                                    const NextModalDialog::Action& answer)
{
    std::string problems;
    {
        const OffscreenPopupWarnings popup;
        problems += Input::click(panel.addExtensionButton(), "Add extension");
    }
    SimulationExtensionMenu& menu = panel.extensionMenu();
    if (!menu.isVisible())
    {
        problems += "Add extension shows no menu\n";
    }
    QAction* const item = menuItem(menu, path);
    menu.hide();
    if (item == nullptr)
    {
        return problems + std::format("the menu has no {}\n", path);
    }
    if (answer)
    {
        const NextModalDialog dialog{answer};
        item->trigger();
        if (!dialog.acted())
        {
            problems += std::format("{} opened no configurator\n", path);
        }
    }
    else
    {
        const NoNewModalDialog guard;
        item->trigger();
        Input::settle();
        if (guard.shown())
        {
            problems += std::format("{} opened a dialog\n", path);
        }
    }
    Input::settle();
    return problems;
}

void TypeTheStopTime::operator()(QWidget& shown) const
{
    auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
    if (dialog == nullptr)
    {
        *m_problems += "not a configurator\n";
        shown.close();
        return;
    }
    const SimulationExtensionConfiguratorDialog::CountWidgets stopTime =
        countRowOf(*dialog, QStringLiteral("StopTime"));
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

}  // namespace QtRocket::Gui::Test
