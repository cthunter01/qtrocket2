#include "InteropApplication.h"

#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <QtCore/qtestsupport_core.h>

#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "exit/ScenarioInput.h"

namespace QtRocket::Gui::Test
{

namespace
{

namespace Input = ScenarioInput;

/// How long the test waits for the application's executor to have nothing left to poll: a safety
/// net only a defect reaches.
constexpr int kIdleSafetyNetMilliseconds = 30000;

/// An item of the File menu that opens a design: its action, and its name for the messages.
struct OpeningItem
{
    QAction* (*action)(const MainMenus& menus);
    std::string_view name;
};

/// The item @p item of the window @p session started with triggered, its file chooser answered with
/// @p file by @p script: the window of the design (the start's New design replaced), or null with
/// what went wrong in @p problem.
[[nodiscard]] MainWindow* openWithTheItem(const ApplicationSession& session,
                                          ScriptedUserPrompts& script, const OpeningItem& item,
                                          const std::filesystem::path& file, std::string& problem)
{
    const WindowManager& windows = session.windows();
    if (windows.windowCount() != 1)
    {
        problem = std::format("{} windows at the start, not one", windows.windowCount());
        return nullptr;
    }
    const MainWindow* const first = windows.windows().front();
    QTROCKET_ASSERT(first != nullptr);
    const QPointer<const MainWindow> start = first;
    script.answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});
    if (problem = Input::triggerAction(item.action(first->menus()), item.name); !problem.empty())
    {
        return nullptr;
    }
    Input::settleAndDelete();
    if (windows.windowCount() != 1 || !start.isNull())
    {
        problem = std::format("{} windows after {}, the start's closed: {}", windows.windowCount(),
                              item.name, start.isNull());
        return nullptr;
    }
    return windows.windows().front();
}

}  // namespace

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
    return openWithTheItem(
        *m_session, m_script,
        OpeningItem{.action = [](const MainMenus& menus) { return menus.openAction(); },
                    .name   = "File > Open"},
        file, problem);
}

MainWindow* InteropApplication::importThroughTheMenu(const std::filesystem::path& file,
                                                     std::string&                 problem)
{
    return openWithTheItem(
        *m_session, m_script,
        OpeningItem{.action = [](const MainMenus& menus) { return menus.importRockSimAction(); },
                    .name   = "File > Import > RockSim"},
        file, problem);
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

std::string InteropApplication::exportRockSim(const MainWindow&            window,
                                              const std::filesystem::path& file)
{
    m_prompts->setSaveAs(file);
    m_script.answerRockSimExport(true);
    if (std::string problem = Input::triggerAction(window.menus().exportRockSimAction(),
                                                   "File > Export as > RockSim");
        !problem.empty())
    {
        return problem;
    }
    // The export begins a turn of the event loop after the item was chosen.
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

}  // namespace QtRocket::Gui::Test
