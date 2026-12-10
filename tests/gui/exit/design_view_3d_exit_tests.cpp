// The exit suite of Milestone 6's design view in 3D (plan section 13.6 E7, DesignView3DExitGolden;
// the user's decision U-M6-9): the scenario of version 5 (kGuiDesignView3DScenario of
// GoldenGuiReference.h: tests/data/goldens/gui/design-view-3d/), the design-tab-edits reference's
// design opened in the running application (ApplicationSession, started as main() starts it, with
// the preferences at their defaults and the bundled motors; its executor of simulations a
// ManualSimulationExecutor that runs nothing), in a window whose 3D view is on the tests' headless
// 3D backend (DesignView3DScenario: OpenDesignWindows over the application's services with a
// HeadlessView3DBackend; no OpenGL), its figure holder sized as a user sizes the window to the 3D
// view's size of OpenRocket's run (1022 x 600), worked on only through QtRocket's GUI (the view
// combo box, clicks on the 3D view with Shift or Ctrl and a double click, the zoom selector, Zoom
// to fit and the key F, the pan toggle and Escape, View settings with its 3D rows, "3D Rendering"
// box and Advanced tab and Save as Default, Edit > Preferences on its Graphics page, File > New),
// saved with Save as, and compared with what OpenRocket's GUI did with the same steps
// (tools/openrocket-gui-reference ran OpenRocket's own RocketPanel with its live 3D view on a
// virtual display, its DisplaySettingsDialog, GraphicsPreferencesPanel and configuration dialog:
// state.json and rocket.ork there):
//
// - after every step the GUI shows what OpenRocket's showed (the step's record of state.json,
//   guiRecordDifferences() of GoldenGuiReference.h): DesignTabExitGolden's members (the texts and
//   states of Undo and Redo, whether the design is saved, the selected components in the order of
//   their selection, the open window, the component tree, the window's tab, the Motors &
//   Configuration and Flight simulations tabs, the simulations, the Design tab's state), the
//   questions the step asked (View settings' with its 3D controls as it opened and as the answer
//   left it, the colour choosers of the 3D colours, Save as Default's question and message, the
//   Graphics page as it opened and as its edits left it), and the design view: the view combo
//   box's item and items, the ribbon (the pan toggle, the rotation control, the calipers' toggle,
//   the zoom selector's text), the 3D view's size, the camera after a 3D view chosen, a zoom level,
//   Zoom to fit and F (the viewport and whether it fits exactly, its angles, distance, field of
//   view, look-at and zoom scale within the figure3d-scene family's kSceneValueTolerance), the
//   configuration dialog the double click opened, the view combo box of the window File > New made,
//   and the design's and the application's 3D preferences. No difference is expected: the records
//   of QtRocket's GUI are OpenRocket's. Where the two GUIs differ in form, the records hold them
//   alike, and this suite checks the form: the view combo box's separator is Qt's separator item,
//   which cannot be chosen (RocketPanel's documented deviation; the record names it
//   kGuiViewSeparator, as OpenRocket's separator entry: expectQtSeparatorItem()); the colours
//   View settings shows for 3D colours of no one's (the theme's: ThemeColors' light BACKGROUND and
//   TEXT, white and black) are FlatLaf's light ones; the Graphics page's drag sensitivity is
//   recorded in Java's Double.toString of the spinner's value ("1.0", "2.5"), as OpenRocket's tool
//   records it. The fixes the tool made in OpenRocket's run (OpenRocket bug 122 at View settings'
//   Cancel: kGuiDesignView3DToolFixes) are in the records as they are, QtRocket's behaviour, and
//   checked to be exactly those; the bugs the scenario avoids (91, 92, 119, 123 and 124) show
//   nowhere, bug 120 is met at step 5 but in no record (OpenRocket's 3D outline shows the clicked
//   nose cone alone; no record holds the outline, and the next click is a Ctrl+click, which
//   OpenRocket's reduced scene selection does not change), and those of what the 3D view draws
//   (104 to 118, 121 and 125) are in no record. Every failure names its step;
// - (a) the save, closed (File > Close design) and opened again (File > Open), is the design that
//   was saved (kGuiDesignView3DReloadChanges: none), with its document preferences, the eleven 3D
//   ones among them (the level of detail too: QtRocket's loader keeps an integer document
//   preference, OpenRocket bug 126), and its simulations;
// - (b) the save loads, in the environment of the reference's load (GuiReferenceEnvironment with
//   the bundled databases), into the state OpenRocket's save loads into with the tool's fix of bug
//   126 (designFileState() with the document preferences, and the eleven 3D ones by value), with
//   the same masses, centres of mass and length; its archive holds OpenRocket's entries (the
//   document, the decal images and the thrust curves, each with OpenRocket's bytes; with QtRocket's
//   preview right after the document, which OpenRocket's reference saves without), and its
//   document is OpenRocket's text (rocket.ork), line for line, after the normalisations of the
//   re-save goldens (GoldenResaves.h) and with the document preferences in one order on both sides
//   (guiWithSortedDocumentPreferences());
// - (c) the save for the interop check (DesignView3DInteropSave, disabled): the input
//   gui-design-view-3d of tools/openrocket-goldens' InteropCheck, which has OpenRocket load it
//   against its own save of the scenario.
//
// Each test runs the scenario in an application of its own.

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QObject>
#include <QSize>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "InteropSaves.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/DesignView3DScenario.h"
#include "file/openrocket/ComponentHandlerTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenResaves.h"
#include "goldens/GuiReferenceEnvironment.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::DesignView3DScenario;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiRecordedToolFix;
using QtRocket::Test::GuiReference;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiDesignView3DScenario;

/// A step whose record lists the tool's fix of an OpenRocket bug: the step and the bug.
using ToolFixStep = std::pair<std::size_t, int>;

/// The contents of @p file; a test failure and "" when it cannot be read.
[[nodiscard]] std::string fileText(const std::filesystem::path& file)
{
    const Result<std::string> text = readTextFile(file);
    if (!text)
    {
        ADD_FAILURE() << text.error().toString();
        return {};
    }
    return *text;
}

[[nodiscard]] Result<GuiScenario> loadDesignView3DScenario()
{
    return QtRocket::Test::parseGuiScenario(
        fileText(QtRocket::Test::guiScenarioDir(kGuiDesignView3DScenario) / "scenario.json"));
}

[[nodiscard]] Result<GuiReference> loadDesignView3DReference()
{
    return QtRocket::Test::parseGuiReference(
        fileText(QtRocket::Test::guiScenarioDir(kGuiDesignView3DScenario) / "state.json"));
}

/// The 3D view's size of OpenRocket's run (the first record's: every record holds the same); an
/// invalid size, with a test failure, when the reference has none.
[[nodiscard]] QSize canvasOf(const GuiReference& reference)
{
    if (reference.steps.empty() || !reference.steps.front().designView.has_value())
    {
        ADD_FAILURE() << "the reference's first record has no design view";
        return {};
    }
    const std::array<int, 2>& canvas = reference.steps.front().designView->canvas;
    return {canvas[0], canvas[1]};
}

/// The text of the design file the scenario's open step names (the input, whose ids both GUIs
/// keep); a test failure and "" when there is none.
[[nodiscard]] std::string designView3DInputText(const GuiScenario& scenario)
{
    const Result<std::filesystem::path> file = QtRocket::Test::guiRepositoryFile(
        scenario.steps.empty() ? std::string_view()
                               : std::string_view(scenario.steps.front().file));
    if (!file)
    {
        ADD_FAILURE() << file.error().toString();
        return {};
    }
    return fileText(*file);
}

/// The kinds of @p prompts by name.
[[nodiscard]] std::vector<std::string_view> designView3DScriptedKinds(
    const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& prompts)
{
    std::vector<std::string_view> kinds;
    kinds.reserve(prompts.size());
    for (const Gui::Test::ScriptedUserPrompts::Prompt& prompt : prompts)
    {
        kinds.push_back(Gui::Test::ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// The questions of the script a run of the scenario of @p reference asks: the file of its open
/// step, then a colour chooser for each one of the records (QtRocket's own dialogs answer View
/// settings, Save as Default's question and message, and the Graphics page; Save as's file chooser
/// is the scenario's).
[[nodiscard]] std::vector<std::string_view> designView3DScriptedQuestionsOf(
    const GuiReference& reference)
{
    std::vector<std::string_view> kinds{"OPEN_FILES"};
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const GuiQuestion& question : record.questions)
        {
            if (question.kind == GuiQuestionKind::COLOR)
            {
                kinds.emplace_back("COLOR");
            }
        }
    }
    return kinds;
}

/// The steps whose records list the tool's fixes, by kGuiDesignView3DToolFixes (the records',
/// not the load's), in the order of the steps and then the bugs.
[[nodiscard]] std::vector<ToolFixStep> listedToolFixSteps()
{
    std::vector<ToolFixStep> steps;
    for (const QtRocket::Test::GuiDesignView3DToolFix& fix :
         QtRocket::Test::kGuiDesignView3DToolFixes)
    {
        if (!fix.loaded)
        {
            steps.emplace_back(fix.step, fix.bug);
        }
    }
    std::ranges::sort(steps);
    return steps;
}

/// The bugs whose fixes the load of the save lists, by kGuiDesignView3DToolFixes, in their order.
[[nodiscard]] std::vector<int> listedLoadToolFixes()
{
    std::vector<int> bugs;
    for (const QtRocket::Test::GuiDesignView3DToolFix& fix :
         QtRocket::Test::kGuiDesignView3DToolFixes)
    {
        if (fix.loaded)
        {
            bugs.push_back(fix.bug);
        }
    }
    return bugs;
}

/// @p lines as one text, each line ended.
[[nodiscard]] std::string designView3DJoinedLines(std::span<const std::string> lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += line + "\n";
    }
    return text;
}

/// The comparison of every step's record with OpenRocket's, the scenario's observer: QtRocket's
/// record against guiExpectedRecord() of OpenRocket's (a test failure for each difference),
/// noting the steps it saw and the tool's fixes the records list.
class RecordComparison
{
public:
    explicit RecordComparison(const GuiReference& reference) noexcept : m_reference(&reference) { }

    void operator()(const GuiScenarioStep& step, const GuiStepRecord& record)
    {
        m_observed.push_back(step.index);
        const GuiStepRecord& openRocket = m_reference->steps.at(step.index);
        for (const GuiRecordedToolFix& fix : openRocket.toolFixes)
        {
            m_toolFixes.emplace_back(step.index, fix.bug);
        }
        EXPECT_TRUE(record.designView.has_value()) << DesignView3DScenario::stepText(step);
        EXPECT_EQ(
            QtRocket::Test::guiRecordDifferences(
                QtRocket::Test::guiExpectedRecord(kGuiDesignView3DScenario, openRocket, m_problems),
                record),
            std::vector<std::string>{})
            << DesignView3DScenario::stepText(step);
    }

    /// The steps compared, in order.
    [[nodiscard]] const std::vector<std::size_t>& observed() const noexcept { return m_observed; }
    /// The steps whose records list a fix of the tool, with its bug, sorted.
    [[nodiscard]] std::vector<ToolFixStep> toolFixSteps() const
    {
        std::vector<ToolFixStep> steps = m_toolFixes;
        std::ranges::sort(steps);
        return steps;
    }
    /// What did not hold of the expected differences.
    [[nodiscard]] const std::string& problems() const noexcept { return m_problems; }

private:
    const GuiReference*      m_reference;
    std::vector<std::size_t> m_observed;
    std::vector<ToolFixStep> m_toolFixes;
    std::string              m_problems;
};

/// Expects the item of @p panel's view combo box that the records name kGuiViewSeparator (the
/// separator between the 2D and the 3D views) to be Qt's separator item, which cannot be chosen,
/// and every other item a view that can (RocketPanel's deviation: Java's SEPARATOR entry, drawn by
/// its SeparatorComboBoxRenderer).
void expectQtSeparatorItem(const RocketPanel& panel)
{
    const QComboBox& combo = panel.viewSelector();
    const auto*      model = qobject_cast<const QStandardItemModel*>(combo.model());
    ASSERT_NE(model, nullptr);
    const std::vector<std::string> items = DesignView3DScenario::viewItems(combo);
    std::vector<bool>              choosable;
    for (int index = 0; index < combo.count(); ++index)
    {
        const QStandardItem* const item = model->item(index);
        choosable.push_back(item != nullptr && item->isEnabled() && item->isSelectable());
    }
    EXPECT_EQ(items, (std::vector<std::string>{"Top view", "Side view", "Back view",
                                               std::string(QtRocket::Test::kGuiViewSeparator),
                                               "3D Figure", "3D Unfinished", "3D Finished"}));
    EXPECT_EQ(choosable, (std::vector<bool>{true, true, true, false, true, true, true}));
}

/// The fixture: the application of a DesignView3DScenario with its preferences and its saves in a
/// directory of the test's own, its design view's figure holder of the reference's 3D view's size;
/// the configuration dialog's state forgotten before and after (ConfigDialogTest's rule), the
/// application's clipboard left empty.
class DesignView3DExitGolden : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
    }

    void TearDown() override
    {
        m_scenario = nullptr;
        OpenRocketClipboard::instance().clear();
        ComponentConfigDialog::forgetPreviousDialogs();
        GuiTest::TearDown();
    }

    /// Starts the application (once) for the 3D view's size of @p reference.
    DesignView3DScenario& start(const GuiReference& reference)
    {
        if (m_scenario == nullptr)
        {
            m_scenario =
                std::make_unique<DesignView3DScenario>(m_directory.path(), canvasOf(reference));
        }
        return *m_scenario;
    }

    /// Starts the application and runs the scenario in it, calling @p observer after every step;
    /// the failure of a step, or "".
    [[nodiscard]] std::string runScenario(const GuiReference&                   reference,
                                          const DesignView3DScenario::Observer& observer = {})
    {
        const Result<GuiScenario> scenario = loadDesignView3DScenario();
        if (!scenario)
        {
            return scenario.error().toString();
        }
        return start(reference).run(*scenario, observer);
    }

    [[nodiscard]] DesignView3DScenario& scenario() const { return *m_scenario; }
    /// The directory of the application's preferences and of the saves.
    [[nodiscard]] const std::filesystem::path& directory() const noexcept
    {
        return m_directory.path();
    }

    /// The scenario's save, or a test failure and an empty path.
    [[nodiscard]] std::filesystem::path savedFile() const
    {
        const std::optional<std::filesystem::path>& file = m_scenario->savedFile();
        if (!file.has_value())
        {
            ADD_FAILURE() << "the scenario saved nothing";
            return {};
        }
        return *file;
    }

private:
    QtRocket::Test::TempDir               m_directory;
    std::unique_ptr<DesignView3DScenario> m_scenario;
};

// ================================================================================== the steps

TEST_F(DesignView3DExitGolden, EveryStepLeavesWhatOpenRocketsGuiShowed)
{
    const Result<GuiScenario>  steps     = loadDesignView3DScenario();
    const Result<GuiReference> reference = loadDesignView3DReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(reference->steps.size(), steps->steps.size());

    RecordComparison  comparison(*reference);
    const std::string failure = runScenario(*reference, std::ref(comparison));
    EXPECT_EQ(failure, "");
    EXPECT_EQ(comparison.problems(), "");
    // The records the GUI matched hold the tool's fixes of kGuiDesignView3DToolFixes, no others:
    // QtRocket's GUI showed OpenRocket's state with QtRocket's fix of bug 122.
    EXPECT_EQ(comparison.toolFixSteps(), listedToolFixSteps());
    // Every step was done, in order, and recorded once.
    std::vector<std::size_t> all;
    for (const GuiScenarioStep& step : steps->steps)
    {
        all.push_back(step.index);
    }
    EXPECT_EQ(comparison.observed(), all);
    // The script was asked nothing beyond the file to open and the colour choosers.
    EXPECT_EQ(designView3DScriptedKinds(scenario().prompts().prompts()),
              designView3DScriptedQuestionsOf(*reference));
    // The design's window made its 3D view's surface once, on the tests' backend; Save as named
    // the window after the file.
    EXPECT_EQ(scenario().backend().surfacesMade(), 1);
    const MainWindow* const window = scenario().window();
    ASSERT_NE(window, nullptr);
    const RocketPanel* const panel = window->componentRocketPanel();
    ASSERT_NE(panel, nullptr);
    expectQtSeparatorItem(*panel);
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(window->windowTitle(),
              QStringLiteral("[*]%1 (rocket.ork)")
                  .arg(QtStrings::fromUtf8(window->document().getRocket().getName())));
}

// ====================================================================== (a) closed and opened

TEST_F(DesignView3DExitGolden, TheSaveOpensAgainAsTheDesignThatWasSaved)
{
    const Result<GuiReference> reference = loadDesignView3DReference();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(*reference), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const MainWindow* const saved = scenario().window();
    ASSERT_NE(saved, nullptr);
    const std::vector<QtRocket::Test::GuiSimulationState> simulations =
        QtRocket::Test::guiSimulationStates(saved->document());
    ASSERT_EQ(scenario().closeWindow(), "");
    std::string             problem;
    const MainWindow* const window = scenario().openSavedFile(problem);
    ASSERT_NE(window, nullptr) << problem;

    OpenRocketDocument& document = window->document();
    EXPECT_TRUE(document.isSaved());
    const std::filesystem::path reopened = document.getFile().value_or(std::filesystem::path());
    std::error_code             error;
    EXPECT_TRUE(!reopened.empty() && std::filesystem::equivalent(reopened, file, error));
    // The reopened design keeps every id of the saved one and is the saved design (no reload
    // changes), with its document preferences (the eleven 3D ones among them, the level of detail
    // too: OpenRocket bug 126's fix) and its simulations.
    ASSERT_FALSE(scenario().savedIds().empty());
    std::string                    changes;
    const std::vector<std::string> reloaded = QtRocket::Test::guiReloadedTree(
        scenario().savedTree(), QtRocket::Test::guiReloadChanges(kGuiDesignView3DScenario),
        changes);
    EXPECT_EQ(changes, "");
    EXPECT_EQ(QtRocket::Test::describeRocket(
                  document.getRocket(), scenario().session().context().services().preferences(),
                  scenario().savedIds()),
              reloaded);
    EXPECT_EQ(QtRocket::Test::documentPreferenceLines(document),
              scenario().savedDocumentPreferences());
    EXPECT_EQ(QtRocket::Test::guiDesignViewDocumentPreferences(document.getDocumentPreferences()),
              reference->loadedDocumentPreferences);
    EXPECT_EQ(QtRocket::Test::guiSimulationStates(document), simulations);
    // The file was asked for, and the load gave no warning.
    std::vector<std::string_view> kinds = designView3DScriptedQuestionsOf(*reference);
    kinds.emplace_back("OPEN_FILES");
    EXPECT_EQ(designView3DScriptedKinds(scenario().prompts().prompts()), kinds);
}

// ================================================================= (b) OpenRocket's reference

TEST_F(DesignView3DExitGolden, TheSaveIsOpenRocketsSave)
{
    const Result<GuiScenario>  steps     = loadDesignView3DScenario();
    const Result<GuiReference> reference = loadDesignView3DReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(*reference), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const std::string input = designView3DInputText(*steps);
    ASSERT_FALSE(input.empty());

    // The state of the load with OpenRocket's databases and fresh preferences (the appearances,
    // decals, materials and document preferences among it), the drawn ids numbered on both sides:
    // OpenRocket's load with the tool's fix of bug 126 (the level of detail kept).
    QtRocket::Test::GuiReferenceEnvironment environment(
        QtRocket::Test::GuiReferenceEnvironment::Databases::BUNDLED);
    const std::vector<std::string> state = QtRocket::Test::designFileState(
        environment.get(), file, QtRocket::Test::StateDetail::WITH_DOCUMENT_PREFERENCES);
    const std::vector<std::string> found = QtRocket::Test::linesOf(
        QtRocket::Test::withDrawnIdsNumbered(designView3DJoinedLines(state), input));
    const std::vector<std::string> expected =
        QtRocket::Test::linesOf(QtRocket::Test::withDrawnIdsNumbered(
            designView3DJoinedLines(reference->loadedLines), input));
    const std::vector<std::string_view> expectedViews(expected.begin(), expected.end());
    EXPECT_EQ(QtRocket::Test::firstDifference(expectedViews, found), "");
    std::vector<int> loadFixes;
    for (const GuiRecordedToolFix& fix : reference->loadedToolFixes)
    {
        loadFixes.push_back(fix.bug);
    }
    EXPECT_EQ(loadFixes, listedLoadToolFixes());

    // The eleven 3D document preferences by value, the masses, the centres of mass and the length
    // of a second load.
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(environment.get().context()).load(file);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::guiDesignViewDocumentPreferences(
                  loaded->document->getDocumentPreferences()),
              reference->loadedDocumentPreferences);
    const std::vector<std::string_view> numbers(reference->loadedNumbers.begin(),
                                                reference->loadedNumbers.end());
    EXPECT_EQ(QtRocket::Test::wrongNumbers(
                  numbers, QtRocket::Test::massAndLength(loaded->document->getRocket())),
              "");

    // The archive holds OpenRocket's entries in OpenRocket's order: the document, the decal images
    // and the thrust curves of its motors, each with OpenRocket's bytes; and the preview of the
    // design view right after the document (a 2D view: the scenario ends in the side view).
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(file);
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();
    const std::vector<std::string> entries = Gui::Test::archiveEntryNames(*archive);
    EXPECT_EQ(entries, Gui::Test::withSavedPreviewEntry(reference->archiveEntries));
    EXPECT_EQ(Gui::Test::savedPreviewDifference(*archive), "");
    std::map<std::string, std::string, std::less<>> files;
    std::map<std::string, std::string, std::less<>> expectedFiles;
    for (const std::string& entry : entries)
    {
        if (const std::vector<std::byte>* const bytes = archive->find(entry);
            bytes != nullptr && entry != "rocket.ork" &&
            entry != DocumentFileOperations::kPreviewEntryName)
        {
            files.emplace(entry, sha256Hex(*bytes));
        }
    }
    for (const auto& [entry, sha256] : reference->archiveSha256)
    {
        if (entry != "rocket.ork")
        {
            expectedFiles.emplace(entry, sha256);
        }
    }
    EXPECT_EQ(files, expectedFiles);
    const std::vector<std::byte>* const document = archive->find("rocket.ork");
    ASSERT_NE(document, nullptr);

    // The document against OpenRocket's (rocket.ork), after the normalisations of the re-save
    // goldens and with the document preferences in one order on both sides: every other byte is
    // compared, line for line (the eleven 3D document preferences among them).
    const QtRocket::Test::OrkTextComparison comparison = QtRocket::Test::compareOrkTexts(
        QtRocket::Test::guiWithSortedDocumentPreferences(
            QtRocket::Test::withDrawnIdsNumbered(bytesToString(*document), input)),
        QtRocket::Test::guiWithSortedDocumentPreferences(QtRocket::Test::withDrawnIdsNumbered(
            fileText(QtRocket::Test::guiScenarioDir(kGuiDesignView3DScenario) / "rocket.ork"),
            input)));
    EXPECT_EQ(comparison.differing, 0U) << comparison.differences;
    EXPECT_GT(comparison.lines, 200U);
}

// ============================================================================ (c) the interop

// The fixture of the interop check's save, a suite of its own (no "Golden" in its name: ctest
// lists it disabled, as the core's OrkInteropSaves).
using DesignView3DInteropSave = DesignView3DExitGolden;

// The scenario's save for the interop check of the milestone's exit (plan section 13.6 E7: the
// design QtRocket's design view in 3D and its dialogs left opens in OpenRocket): a DISABLED_ test,
// which neither ctest nor CI runs. It writes
// build/<preset>/interop-saves/gui-design-view-3d.<form>.ork (an .ork archive, with the simulation
// data as the design's default storage options have it: none, no simulation of the scenario ran),
// or into the directory of --interop-saves=<directory>, replacing the one an earlier run wrote, and
// touches no other file. The core's writer (OrkInteropSaves of
// tests/core/goldens/ork_interop_saves_tests.cpp) removes it with its own saves of an earlier run,
// so it runs first. By hand, from the source tree, one command per line:
//
// clang-format off
//   build/<preset>/bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//   build/<preset>/bin/QtRocket_gui_tests --gtest_also_run_disabled_tests --gtest_filter='*InteropSave*'
//   tools/openrocket-goldens/interop.sh build/<preset>/interop-saves
// clang-format on
//
// The input name of InteropCheck (tools/openrocket-goldens) for this save is "gui-design-view-3d",
// against OpenRocket's save of the same scenario (tests/data/goldens/gui/design-view-3d/rocket.ork,
// its decal images beside it). Both files hold the eleven 3D document preferences; OpenRocket's
// load of either drops one of them, the level of detail (OpenRocket bug 126: InteropCheck's
// BUG_126_DROPPED_DOCPREFS), so the check compares the files' <pref> lines as well.
TEST_F(DesignView3DInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const Result<GuiReference> reference = loadDesignView3DReference();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(*reference), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const MainWindow* const window = scenario().window();
    ASSERT_NE(window, nullptr);
    const bool withData = window->document().getDefaultStorageOptions().getSaveSimulationData();
    // InteropSaves.h: into the directory of the interop check's saves.
    const Result<std::filesystem::path> written = Gui::Test::writeInteropSave(
        file,
        Gui::Test::interopArchiveName(std::format("gui-{}", kGuiDesignView3DScenario), withData));
    ASSERT_TRUE(written.has_value()) << written.error().message;
    std::println("{}", pathToUtf8(written.value_or(std::filesystem::path())));
}

}  // namespace

}  // namespace QtRocket::Gui
