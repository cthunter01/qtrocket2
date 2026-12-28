// File > Export as > RockSim (.rkt) as the application answers it (RockSimExportRequests over a
// WindowManager): enabled in every window, those open before it and those opened after, and
// without it disabled; reaching the flow (RockSimExport::exportDesign(), whose ways out are
// RockSimExportTests') one turn of the event loop later, for the design of its own window; a
// window closed before that turn asking nothing; and the file it writes of an example, opened
// again through File > Import > RockSim.

#include "QtRocket/gui/main/RockSimExportRequests.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "tree/ProbeDesign.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ProbeDesign;
using Gui::Test::ScriptedUserPrompts;
using Kinds = std::vector<std::string_view>;

/// The kinds of @p prompts' questions and messages, in order, by name.
[[nodiscard]] Kinds promptKinds(const ScriptedUserPrompts& prompts)
{
    Kinds kinds;
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        kinds.push_back(ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// "<kind> <name>" of every component of @p rocket, in tree order.
[[nodiscard]] std::vector<std::string> componentsOf(const Rocket& rocket)
{
    std::vector<std::string> components;
    for (const RocketComponent& component : rocket.subtree())
    {
        components.push_back(component.getComponentName() + " " + component.getName());
    }
    return components;
}

/// The windows of a window manager, with or without the requests, over test services whose prompts
/// the test scripts, and a directory for the files, the default one.
class RockSimExportRequestsTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_services.preferences().setDefaultDirectory(m_directory.path());
    }

    void TearDown() override
    {
        m_requests = nullptr;
        m_manager  = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] WindowManager& manager() const noexcept { return *m_manager; }
    void makeRequests() { m_requests = std::make_unique<RockSimExportRequests>(*m_manager); }

    /// Opens a window on the probes' design (ProbeDesign), its rocket named @p rocketName.
    [[nodiscard]] MainWindow& open(std::string_view rocketName = "Probe")
    {
        MainWindow& window =
            m_manager->addDocument(ProbeDesign::makeDocument(ProbeDesign::Booster::NONE));
        window.document().getRocket().setName(rocketName);
        return window;
    }

    /// Chooses File > Export as > RockSim of @p window.
    static void chooseTheItem(const MainWindow& window)
    {
        window.menus().exportRockSimAction()->trigger();
    }

    /// Closes @p window as its close button does (its design saved, so that nothing is asked):
    /// hidden and to be deleted.
    void close(MainWindow& window)
    {
        window.document().setSaved(true);
        EXPECT_TRUE(m_manager->close(window));
    }

    /// Scripts an export to @p name in the directory of the test: the file, then OK; the file.
    std::filesystem::path scriptAnExportTo(std::string_view name)
    {
        const std::filesystem::path file = m_directory.resolve(pathFromUtf8(name));
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = m_directory.path(), .saveSimulationData = std::nullopt});
        prompts().answerRockSimExport(true);
        return file;
    }

    /// The RockSim text of @p window's design as the core saves it; an empty text, with a test
    /// failure, when it cannot be saved.
    [[nodiscard]] std::string rockSimTextOf(MainWindow& window)
    {
        const std::filesystem::path file = m_directory.resolve("expected.rkt");
        StorageOptions              options;
        options.setFileType(StorageOptions::FileType::ROCKSIM);
        GeneralRocketSaver saver(m_services.preferences());
        EXPECT_TRUE(saver.save(file, window.document(), options).has_value());
        return readTextFile(file).value_or("");
    }

    [[nodiscard]] ScriptedUserPrompts&        prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }

private:
    Gui::Test::TestGuiServices             m_services;
    OpenRocketClipboard                    m_clipboard;
    QtRocket::Test::TempDir                m_directory;
    std::unique_ptr<WindowManager>         m_manager{std::make_unique<WindowManager>(
        m_services.services(), m_clipboard, WindowManager::LastWindowBehaviour::EXIT)};
    std::unique_ptr<RockSimExportRequests> m_requests;
};

TEST_F(RockSimExportRequestsTest, WithoutItTheItemIsDisabledAndNoRequestIsAnswered)
{
    // MainMenus makes the item disabled.
    MainWindow& window = open();
    EXPECT_FALSE(window.menus().exportRockSimAction()->isEnabled());
    Q_EMIT window.rockSimExportRequested();
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(RockSimExportRequestsTest, EnablesTheItemInEveryWindow)
{
    const MainWindow& before = manager().newDesign();
    makeRequests();
    const MainWindow& after = manager().newDesign();
    EXPECT_TRUE(before.menus().exportRockSimAction()->isEnabled());
    EXPECT_TRUE(after.menus().exportRockSimAction()->isEnabled());
}

TEST_F(RockSimExportRequestsTest, TheItemExportsTheDesignOneTurnLater)
{
    MainWindow& window = open();
    makeRequests();
    const std::filesystem::path file = scriptAnExportTo("rocket.rkt");
    chooseTheItem(window);
    // Nothing yet: the questions are modal, and the menu that held the item is still closing.
    EXPECT_TRUE(prompts().prompts().empty());
    QCoreApplication::processEvents();
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT"}));
    EXPECT_EQ(readTextFile(file).value_or(""), rockSimTextOf(window));
    // Once: another turn asks nothing more.
    QCoreApplication::processEvents();
    EXPECT_EQ(prompts().prompts().size(), 2U);
}

TEST_F(RockSimExportRequestsTest, EachWindowExportsItsOwnDesign)
{
    MainWindow& first = open("Mars");
    makeRequests();
    MainWindow&                 second = open("Venus");
    const std::filesystem::path venus  = scriptAnExportTo("venus.rkt");
    chooseTheItem(second);
    QCoreApplication::processEvents();
    const std::filesystem::path mars = scriptAnExportTo("mars.rkt");
    chooseTheItem(first);
    QCoreApplication::processEvents();
    EXPECT_EQ(readTextFile(venus).value_or(""), rockSimTextOf(second));
    EXPECT_EQ(readTextFile(mars).value_or(""), rockSimTextOf(first));
    EXPECT_NE(readTextFile(mars).value_or(""), readTextFile(venus).value_or(""));
}

TEST_F(RockSimExportRequestsTest, AWindowClosedBeforeThatTurnAsksNothing)
{
    // Closed by the window manager, hidden and still to be deleted (MainWindow::isClosed()).
    MainWindow& window = open();
    makeRequests();
    chooseTheItem(window);
    close(window);
    EXPECT_TRUE(window.isClosed());
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(RockSimExportRequestsTest, AWindowThatWentBeforeThatTurnAsksNothing)
{
    MainWindow& window = open();
    makeRequests();
    chooseTheItem(window);
    close(window);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(RockSimExportRequestsTest, AnExportedExampleOpensThroughTheImport)
{
    // A user's round trip: the example exported through the item, which offers no storage option
    // although the design holds simulated data (DesignFileSaveAsFileChooser gives the type
    // ROCKSIM no accessory), and its file opened through File > Import > RockSim without a
    // warning, with the design's components but for the stage's name, which RockSim's format has
    // no place for (OpenRocket's own import of its own export of this example gives the same:
    // goldens/interchange/rocksim-export/example-a-simple-model-rocket).
    std::unique_ptr<OpenRocketDocument> example =
        Gui::Test::loadOptimizationDesign("A simple model rocket.ork");
    ASSERT_NE(example, nullptr);
    ASSERT_TRUE(example->getSimulation(0)->hasSimulationData());
    std::vector<std::string> components = componentsOf(example->getRocket());
    ASSERT_GT(components.size(), 1U);
    EXPECT_EQ(components[1], "Stage Sustainer");
    components[1] = "Stage Stage";
    const DocumentFileOperations operations(manager(), services().services());
    makeRequests();
    const MainWindow& window = manager().addDocument(std::move(example));

    const std::filesystem::path file = scriptAnExportTo("exported.rkt");
    chooseTheItem(window);
    QCoreApplication::processEvents();
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_FALSE(prompts().saveFileRequests().front().saveSimulationData.has_value());
    ASSERT_TRUE(std::filesystem::exists(file));

    const std::size_t asked = prompts().prompts().size();
    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});
    window.menus().importRockSimAction()->trigger();
    ASSERT_EQ(manager().windowCount(), 2U);
    // The file question alone.
    EXPECT_EQ(prompts().prompts().size(), asked + 1U);
    EXPECT_EQ(prompts().prompts().back().kind, ScriptedUserPrompts::Kind::OPEN_FILES);
    const OpenRocketDocument& imported = manager().windows().back()->document();
    EXPECT_EQ(imported.getDefaultStorageOptions().getFileType(), StorageOptions::FileType::ROCKSIM);
    EXPECT_EQ(componentsOf(imported.getRocket()), components);
}

}  // namespace

}  // namespace QtRocket::Gui
