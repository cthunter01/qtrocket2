// The SVG parts export's entries as the application answers them (SvgExportRequests over a
// WindowManager): File > Export as > SVG (.svg) enabled in every window, those open before it and
// those opened after, and without it disabled; the File menu's item and "Export as SVG (.svg)" of
// the components' popup (RocketActions' action, which the configuration dialog's kebab menu shows
// too: ConfigDialogRequestsTests) each reaching the flow (SvgExport::exportParts(), whose ways out
// are SvgExportTests') one turn of the event loop later with its own name source and components;
// a window closed before that turn asking nothing.

#include "QtRocket/gui/main/SvgExportRequests.h"

#include <filesystem>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/SvgExport.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "tree/ProbeDesign.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ProbeDesign;
using Gui::Test::ScriptedUserPrompts;
using Kinds = std::vector<std::string_view>;
using Names = std::initializer_list<std::string_view>;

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

/// The ids of the components of @p window's design named @p names, in their order.
[[nodiscard]] std::vector<Uuid> ids(const MainWindow& window, Names names)
{
    std::vector<Uuid> found;
    for (const std::string_view name : names)
    {
        found.push_back(ProbeDesign::find(window.document().getRocket(), name).getId());
    }
    return found;
}

/// Selects the components of @p window's design named @p names in its tree, in their order.
void select(const MainWindow& window, Names names)
{
    std::vector<RocketComponent*> components;
    for (const std::string_view name : names)
    {
        components.push_back(&ProbeDesign::find(window.document().getRocket(), name));
    }
    window.componentDesignPanel()->selection().setSelectedComponents(components);
}

/// "Export as SVG (.svg)" of @p window's popup and kebab menu.
[[nodiscard]] QAction& popupItem(const MainWindow& window)
{
    return *window.componentDesignPanel()->rocketActions().exportSvgAction();
}

/// The windows of a window manager on the probes' design with an empty second stage
/// (ProbeDesign), with or without the requests, over test services whose prompts the test
/// scripts.
class SvgExportRequestsTest : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_requests = nullptr;
        m_manager  = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] WindowManager& manager() const noexcept { return *m_manager; }
    void makeRequests() { m_requests = std::make_unique<SvgExportRequests>(*m_manager); }

    /// Opens a window on the probes' design, its rocket named "Probe".
    [[nodiscard]] MainWindow& open()
    {
        MainWindow& window =
            m_manager->addDocument(ProbeDesign::makeDocument(ProbeDesign::Booster::EMPTY));
        window.document().getRocket().setName("Probe");
        return window;
    }

    /// Closes @p window as its close button does (its design saved, so that nothing is asked):
    /// hidden and to be deleted.
    void close(MainWindow& window)
    {
        window.document().setSaved(true);
        EXPECT_TRUE(m_manager->close(window));
    }

    /// Scripts the options dialog's OK with the components @p names of @p window's design and the
    /// options it shows, then the file dialog's Cancel: the flow up to the proposed file name.
    void scriptUpToTheFileQuestion(const MainWindow& window, Names names)
    {
        prompts().answerSvgExportOptions(UserPrompts::SvgExportChoice{
            .options      = SvgExport::storedOptions(m_services.preferences()),
            .componentIds = ids(window, names)});
        prompts().answerSaveFile(std::nullopt);
    }

    /// The one options question asked so far; a test failure and an empty one otherwise.
    [[nodiscard]] ScriptedUserPrompts::SvgExportOptionsQuestion theQuestion()
    {
        const std::vector<ScriptedUserPrompts::SvgExportOptionsQuestion>& questions =
            prompts().svgExportOptionsQuestions();
        if (questions.size() != 1)
        {
            ADD_FAILURE() << questions.size() << " options questions";
            return {.offered          = {},
                    .initialSelection = {},
                    .options          = SvgExport::storedOptions(m_services.preferences()),
                    .document         = nullptr,
                    .preferences      = nullptr};
        }
        return questions.front();
    }

    /// The name the one file question so far proposed; a test failure and an empty text
    /// otherwise.
    [[nodiscard]] QString theProposedFile()
    {
        if (prompts().saveFileRequests().size() != 1)
        {
            ADD_FAILURE() << prompts().saveFileRequests().size() << " file questions";
            return {};
        }
        return prompts().saveFileRequests().front().fileName;
    }

    [[nodiscard]] ScriptedUserPrompts&        prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }

private:
    Gui::Test::TestGuiServices         m_services;
    std::unique_ptr<WindowManager>     m_manager{std::make_unique<WindowManager>(
        m_services.services(), WindowManager::LastWindowBehaviour::EXIT)};
    std::unique_ptr<SvgExportRequests> m_requests;
};

// --------------------------------------------------------------------------------- the menu item

TEST_F(SvgExportRequestsTest, WithoutItTheItemIsDisabledAndNoRequestIsAnswered)
{
    // MainMenus makes the item disabled; the popup's request goes unanswered.
    MainWindow& window = open();
    EXPECT_FALSE(window.menus().exportSvgAction()->isEnabled());
    select(window, {"BT1"});
    Q_EMIT window.svgExportRequested();
    popupItem(window).trigger();
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(SvgExportRequestsTest, EnablesTheItemInEveryWindow)
{
    const MainWindow& before = manager().newDesign();
    makeRequests();
    const MainWindow& after = manager().newDesign();
    EXPECT_TRUE(before.menus().exportSvgAction()->isEnabled());
    EXPECT_TRUE(after.menus().exportSvgAction()->isEnabled());
}

TEST_F(SvgExportRequestsTest, TheFileMenusItemExportsTheDesignOneTurnLater)
{
    // BasicFrame.exportSvgProfilesAction(), Java's components == null: the tree's selection
    // selected in the dialog, the rocket's name proposed.
    const MainWindow& window = open();
    makeRequests();
    select(window, {"BT1", "Fins"});
    scriptUpToTheFileQuestion(window, {"NC"});
    window.menus().exportSvgAction()->trigger();
    // Nothing yet: the questions are modal, and the menu that held the item is still closing.
    EXPECT_TRUE(prompts().prompts().empty());
    QCoreApplication::processEvents();
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    const ScriptedUserPrompts::SvgExportOptionsQuestion question = theQuestion();
    EXPECT_EQ(question.document, &window.document());
    EXPECT_EQ(question.initialSelection, ids(window, {"BT1", "Fins"}));
    EXPECT_EQ(theProposedFile(), QStringLiteral("Probe-profile.svg"));
    // Once: another turn asks nothing more.
    QCoreApplication::processEvents();
    EXPECT_EQ(prompts().prompts().size(), 2U);
}

TEST_F(SvgExportRequestsTest, TheFileMenusItemTakesTheSelectionOfTheMomentItWasChosen)
{
    // getSelectedComponents() is read as the action starts.
    const MainWindow& window = open();
    makeRequests();
    select(window, {"BT1"});
    scriptUpToTheFileQuestion(window, {"NC"});
    window.menus().exportSvgAction()->trigger();
    select(window, {"NC", "BT2"});
    QCoreApplication::processEvents();
    EXPECT_EQ(theQuestion().initialSelection, ids(window, {"BT1"}));
}

TEST_F(SvgExportRequestsTest, TheFileMenusItemWithNothingSelectedSelectsNothing)
{
    // The dialog opens all the same, with no component selected.
    const MainWindow& window = open();
    makeRequests();
    window.componentDesignPanel()->selection().clearComponentSelection();
    scriptUpToTheFileQuestion(window, {"BT1"});
    window.menus().exportSvgAction()->trigger();
    QCoreApplication::processEvents();
    EXPECT_TRUE(theQuestion().initialSelection.empty());
    EXPECT_EQ(theQuestion().offered.size(), 10U);
    EXPECT_EQ(theProposedFile(), QStringLiteral("Probe-profile.svg"));
}

// ----------------------------------------------------------------- the popup's and the kebab's

TEST_F(SvgExportRequestsTest, ThePopupsItemExportsTheSelectedComponentOneTurnLater)
{
    // RocketActions' ExportSVGAction and BasicFrame.exportSVGAction():
    // exportSvgProfilesAction(selectedComponents), whose one component names the file.
    const MainWindow& window = open();
    makeRequests();
    select(window, {"Fins"});
    scriptUpToTheFileQuestion(window, {"NC", "BT1", "BT2"});
    popupItem(window).trigger();
    EXPECT_TRUE(prompts().prompts().empty());
    QCoreApplication::processEvents();
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    const ScriptedUserPrompts::SvgExportOptionsQuestion question = theQuestion();
    EXPECT_EQ(question.document, &window.document());
    EXPECT_EQ(question.initialSelection, ids(window, {"Fins"}));
    // The entry's component, not the three chosen in the dialog.
    EXPECT_EQ(theProposedFile(), QStringLiteral("Fins-profile.svg"));
    QCoreApplication::processEvents();
    EXPECT_EQ(prompts().prompts().size(), 2U);
}

TEST_F(SvgExportRequestsTest, ThePopupsItemWithSeveralComponentsProposesComponents)
{
    const MainWindow& window = open();
    makeRequests();
    select(window, {"BT2", "NC"});
    scriptUpToTheFileQuestion(window, {"NC"});
    popupItem(window).trigger();
    QCoreApplication::processEvents();
    // In the order of their selection.
    EXPECT_EQ(theQuestion().initialSelection, ids(window, {"BT2", "NC"}));
    EXPECT_EQ(theProposedFile(), QStringLiteral("components-profile.svg"));
}

TEST_F(SvgExportRequestsTest, ThePopupsRequestIsOfItsIdsWhateverIsSelectedLater)
{
    // The request's components, kept as ids over the turn.
    const MainWindow& window = open();
    makeRequests();
    select(window, {"BT1"});
    scriptUpToTheFileQuestion(window, {"BT1"});
    popupItem(window).trigger();
    select(window, {"NC", "BT2"});
    QCoreApplication::processEvents();
    EXPECT_EQ(theQuestion().initialSelection, ids(window, {"BT1"}));
    EXPECT_EQ(theProposedFile(), QStringLiteral("BT1-profile.svg"));
}

TEST_F(SvgExportRequestsTest, ThePopupsItemWritesTheSheet)
{
    // The whole flow through the entry: the window's services, the file written.
    const QtRocket::Test::TempDir directory;
    const MainWindow&             window = open();
    makeRequests();
    select(window, {"BT1"});
    const std::filesystem::path file    = directory.resolve("tube.svg");
    const SvgExportOptions      options = SvgExport::storedOptions(services().preferences());
    prompts().answerSvgExportOptions(
        UserPrompts::SvgExportChoice{.options = options, .componentIds = ids(window, {"BT1"})});
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = file, .directory = directory.path(), .saveSimulationData = std::nullopt});
    popupItem(window).trigger();
    QCoreApplication::processEvents();
    const Result<std::string> written = readTextFile(file);
    const Result<std::string> sheet   = SvgRocketPartsExporter::exportText(
        window.document().getRocket(), ids(window, {"BT1"}), options);
    ASSERT_TRUE(written.has_value());
    ASSERT_TRUE(sheet.has_value());
    EXPECT_EQ(*written, *sheet);
    EXPECT_EQ(services().preferences().getDefaultDirectory(), directory.path());
}

// --------------------------------------------------------------------------------- the windows

TEST_F(SvgExportRequestsTest, EachWindowExportsItsOwnDesign)
{
    const MainWindow& first = open();
    makeRequests();
    const MainWindow& second = open();
    select(first, {"BT1"});
    select(second, {"Fins"});
    scriptUpToTheFileQuestion(second, {"NC"});
    popupItem(second).trigger();
    QCoreApplication::processEvents();
    EXPECT_EQ(theQuestion().document, &second.document());
    EXPECT_EQ(theQuestion().initialSelection, ids(second, {"Fins"}));

    scriptUpToTheFileQuestion(first, {"NC"});
    first.menus().exportSvgAction()->trigger();
    QCoreApplication::processEvents();
    ASSERT_EQ(prompts().svgExportOptionsQuestions().size(), 2U);
    EXPECT_EQ(prompts().svgExportOptionsQuestions().back().document, &first.document());
    EXPECT_EQ(prompts().svgExportOptionsQuestions().back().initialSelection, ids(first, {"BT1"}));
}

TEST_F(SvgExportRequestsTest, AWindowClosedBeforeThatTurnAsksNothing)
{
    // Closed by the window manager, hidden and still to be deleted (MainWindow::isClosed()).
    MainWindow& window = open();
    makeRequests();
    select(window, {"BT1"});
    window.menus().exportSvgAction()->trigger();
    popupItem(window).trigger();
    close(window);
    EXPECT_TRUE(window.isClosed());
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(SvgExportRequestsTest, AWindowThatWentBeforeThatTurnAsksNothing)
{
    MainWindow& window = open();
    makeRequests();
    select(window, {"BT1"});
    window.menus().exportSvgAction()->trigger();
    popupItem(window).trigger();
    close(window);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

}  // namespace

}  // namespace QtRocket::Gui
