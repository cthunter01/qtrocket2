#include "InteropApplication.h"

#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QWidget>
#include <Qt>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/dialogs/simulation/SimulationRunDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/simulation/SimulationColumns.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableModel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/FileIo.h"
#include "exit/ScenarioInput.h"

namespace QtRocket::Gui::Test
{

namespace
{

namespace Input = ScenarioInput;

/// How long the test waits for the application's executor to have nothing left to poll: a safety
/// net only a defect reaches.
constexpr int kIdleSafetyNetMilliseconds = 30000;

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

}  // namespace

UserPrompts::RunSimulationsAnswer InteropRunDialog::operator()(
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

InteropApplication::InteropApplication(const std::filesystem::path& directory)
{
    auto prompts     = std::make_unique<InteropPrompts>(m_script);
    m_prompts        = prompts.get();
    auto preferences = std::make_unique<SettingsPreferences>(
        QtStrings::fromPath(directory / pathFromUtf8("QtRocket.ini")));
    // No window runs a simulation on its own: a save holds only the flights the test runs.
    preferences->putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
    auto context = std::make_unique<ApplicationContext>(
        std::move(preferences), DataPaths::forApplication(), std::move(prompts),
        SimulationExtensionOutput::quiet());
    ApplicationSession::Options options;
    options.lastWindowBehaviour    = WindowManager::LastWindowBehaviour::KEEP_RUNNING;
    Application* const application = Application::current();
    QTROCKET_ASSERT(application != nullptr);
    m_session = std::make_unique<ApplicationSession>(*application, std::move(context), options);
    Input::settle();
}

InteropApplication::~InteropApplication()
{
    // The windows, the documents and the services go first, then what they gave to
    // deleteLater().
    m_session = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

MainWindow* InteropApplication::openThroughTheMenu(const std::filesystem::path& file,
                                                   std::string&                 problem)
{
    const WindowManager& windows = m_session->windows();
    if (windows.windowCount() != 1)
    {
        problem = std::format("{} windows at the start, not one", windows.windowCount());
        return nullptr;
    }
    MainWindow* const first = windows.windows().front();
    QTROCKET_ASSERT(first != nullptr);
    const QPointer<MainWindow> start = first;
    m_script.answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});
    if (problem = Input::triggerAction(first->menus().openAction(), "File > Open");
        !problem.empty())
    {
        return nullptr;
    }
    Input::settleAndDelete();
    if (windows.windowCount() != 1 || !start.isNull())
    {
        problem = std::format("{} windows after File > Open, the start's closed: {}",
                              windows.windowCount(), start.isNull());
        return nullptr;
    }
    return windows.windows().front();
}

std::string InteropApplication::saveAs(const MainWindow& window, const std::filesystem::path& file)
{
    m_prompts->setSaveAs(file);
    m_script.answerDesignInformation();
    if (std::string problem = Input::triggerAction(window.menus().saveAsAction(), "File > Save as");
        !problem.empty())
    {
        return problem;
    }
    Input::settleAndDelete();
    return {};
}

bool InteropApplication::waitUntilTheExecutorIsIdle() const
{
    const auto* const executor =
        dynamic_cast<const PollingSimulationExecutor*>(&m_session->context().simulationExecutor());
    QTROCKET_ASSERT(executor != nullptr);
    return QTest::qWaitFor([executor] { return !executor->isPolling(); },
                           kIdleSafetyNetMilliseconds);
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
    const int                   row   = model.rowOf(*simulation);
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

}  // namespace QtRocket::Gui::Test
