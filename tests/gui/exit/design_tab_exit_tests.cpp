// The exit suite of Milestone 5's Design tab (plan section 12.6 E3, DesignTabExitGolden): the
// scenario of version 4 (kGuiDesignTabScenario of GoldenGuiReference.h:
// tests/data/goldens/gui/design-tab-edits/), the simulations reference's design opened in the
// running application (ApplicationSession, started as main() starts it, with the preferences at
// their defaults and the bundled motors; its executor of simulations a ManualSimulationExecutor
// that runs nothing), worked on only through QtRocket's GUI (DesignTabScenario: the configuration
// dialog's Appearance tab and its material combo's "Add custom material", the fin editor's Scale
// Fin, Edit > Select > Components of same color, Edit > Scale, the Preferences dialog's Materials
// tab, the design view's View settings, File > Save decal images..., and the widgets of the scale,
// custom material, display settings and decal selection dialogs and of their questions), saved
// with Save as, and compared with what OpenRocket's GUI did with the same steps
// (tools/openrocket-gui-reference ran OpenRocket's own configuration dialog, Appearance tab,
// ScaleDialog, CustomMaterialDialog, MaterialEditPanel, DisplaySettingsDialog,
// ExportDecalSelectionDialog and their questions: state.json and rocket.ork there):
//
// - after every step the GUI shows what OpenRocket's showed (the step's record of state.json,
//   guiRecordDifferences() of GoldenGuiReference.h): SimulationsExitGolden's members (the texts
//   and states of Undo and Redo, whether the design is saved, the selected components, the open
//   window, the component tree with every component's 2D colour and line style, appearances,
//   decals and materials, the window's tab, the Motors & Configuration and Flight simulations
//   tabs, the simulations), the questions the step asked (each as its dialog opened, and as the
//   answer left it: the colour choosers' colours, the file choosers, the scale dialog's scopes,
//   multiplier, sizes and boxes, the custom material dialog's heading and fields, the Materials
//   page's rows, selection and buttons, the display settings' colours and resets, the decal
//   selection's rows and ticks, the save choosers, and the texts and buttons of the questions and
//   messages), and the Design tab's state after the step: the document's and the user-defined
//   materials, the stored default styles, the 2D display settings of the document and of the
//   application, the state of File > Save decal images... and the files of the export directory
//   with their SHA-256s. The expected differences, each listed here and checked to be there and
//   nowhere else: the titles of the file choosers (kTitleDifferences: QtRocket's have none of their
//   own). The fixes the tool made in OpenRocket's run (bugs 64, 68 and 6:
//   kGuiDesignTabToolFixes) are in the records as they are, QtRocket's behaviour, and checked to be
//   exactly those; the bugs the scenario avoids (56, 57, 59, 60, 66, 67, 69, 70, 72-75, 78-82, 84,
//   85, 91, 92 and 99) show nowhere. Every failure names its step;
// - (a) the save, closed (File > Close design) and opened again (File > Open), is the design that
//   was saved (with the reload's changes of kGuiDesignTabReloadChanges), its document preferences
//   and simulations;
// - (b) the save loads, in the environment of the reference's load (GuiReferenceEnvironment with
//   the bundled databases), into the state OpenRocket's save loads into (designFileState() with
//   the document preferences), with the same masses, centres of mass and length; its archive holds
//   OpenRocket's entries (the document, the decal images and the thrust curves, each with
//   OpenRocket's bytes; with QtRocket's preview right after the document, plan 12.6 E6, which
//   OpenRocket's reference saves without), and its document is OpenRocket's text (rocket.ork), line
//   for line, after the normalisations of the re-save goldens (GoldenResaves.h);
// - (c) a DISABLED_ test writes the save for the interop check (the input gui-design-tab-edits of
//   InteropCheck).
//
// Each test runs the scenario in an application of its own.

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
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

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "InteropSaves.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/motor/ThrustCurveMotorSet.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/DesignTabScenario.h"
#include "file/openrocket/ComponentHandlerTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenResaves.h"
#include "goldens/GuiReferenceEnvironment.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::DesignTabScenario;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiRecordedToolFix;
using QtRocket::Test::GuiReference;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiDesignTabScenario;

/// A question's title in OpenRocket's records that QtRocket's GUI shows otherwise: the step, the
/// question's place among the step's questions, its title in OpenRocket's record and in
/// QtRocket's.
struct TitleDifference
{
    std::size_t      step{0};
    std::size_t      question{0};
    std::string_view openRocket;
    std::string_view qtRocket;
};

/// The file choosers of the textures' Select file (steps 11 and 29) and of Save decal images
/// (steps 51 and 52: one image, saved as a file; step 53: several, into a directory). OpenRocket's
/// JFileChooser titles them with Swing's texts, "Open" and "Save"; QtRocket's file choosers have no
/// title of their own there (the empty title of DecalFileActions::selectFile()'s and DecalExport's
/// requests: WidgetUserPrompts' file dialog then shows the platform's own title, Qt's "Open",
/// "Save As" and "Find Directory"), which the record of QtRocket's question holds as "".
constexpr std::array kTitleDifferences{
    TitleDifference{.step = 11, .question = 0, .openRocket = "Open", .qtRocket = ""},
    TitleDifference{.step = 29, .question = 0, .openRocket = "Open", .qtRocket = ""},
    TitleDifference{.step = 51, .question = 1, .openRocket = "Save", .qtRocket = ""},
    TitleDifference{.step = 52, .question = 1, .openRocket = "Save", .qtRocket = ""},
    TitleDifference{.step = 53, .question = 1, .openRocket = "Open", .qtRocket = ""},
};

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

[[nodiscard]] Result<GuiScenario> loadDesignTabScenario()
{
    return QtRocket::Test::parseGuiScenario(
        fileText(QtRocket::Test::guiScenarioDir(kGuiDesignTabScenario) / "scenario.json"));
}

[[nodiscard]] Result<GuiReference> loadDesignTabReference()
{
    return QtRocket::Test::parseGuiReference(
        fileText(QtRocket::Test::guiScenarioDir(kGuiDesignTabScenario) / "state.json"));
}

/// The text of the design file the scenario's open step names (the input, whose ids both GUIs
/// keep); a test failure and "" when there is none.
[[nodiscard]] std::string designTabInputText(const GuiScenario& scenario)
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
[[nodiscard]] std::vector<std::string_view> designTabScriptedKinds(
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

/// The question of the script that @p question of a record is in QtRocket's run, or "" for a
/// question QtRocket's own dialogs ask (DesignTabPrompts): the colour choosers, the textures' file
/// choosers, and Save decal images' save chooser (a file) or directory chooser.
[[nodiscard]] std::string_view scriptedKindOf(const GuiQuestion& question)
{
    switch (question.kind)
    {
        case GuiQuestionKind::COLOR:
            return "COLOR";
        case GuiQuestionKind::OPEN_FILE:
            return "OPEN_FILES";
        case GuiQuestionKind::SAVE_FILE:
            return question.saveMode == "file" ? "SAVE_FILE" : "OPEN_FILES";
        case GuiQuestionKind::MESSAGE:
            return "MESSAGE";
        default:
            return {};
    }
}

/// The questions of the script a run of the scenario of @p reference asks: the file of its open
/// step, then those of the records' questions (scriptedKindOf()).
[[nodiscard]] std::vector<std::string_view> designTabScriptedQuestionsOf(
    const GuiReference& reference)
{
    std::vector<std::string_view> kinds{"OPEN_FILES"};
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const GuiQuestion& question : record.questions)
        {
            if (const std::string_view kind = scriptedKindOf(question); !kind.empty())
            {
                kinds.push_back(kind);
            }
        }
    }
    return kinds;
}

/// The steps whose records list the tool's fixes, by kGuiDesignTabToolFixes, in the order of the
/// steps and then the bugs.
[[nodiscard]] std::vector<ToolFixStep> listedToolFixSteps()
{
    std::vector<ToolFixStep> steps;
    for (const QtRocket::Test::GuiDesignToolFix& fix : QtRocket::Test::kGuiDesignTabToolFixes)
    {
        for (std::size_t step = fix.first; step <= fix.last; ++step)
        {
            steps.emplace_back(step, fix.bug);
        }
    }
    std::ranges::sort(steps);
    return steps;
}

/// The steps of @p differences.
template <std::size_t N>
[[nodiscard]] std::vector<std::size_t> titleDifferenceSteps(
    const std::array<TitleDifference, N>& differences)
{
    std::vector<std::size_t> steps;
    steps.reserve(N);
    for (const TitleDifference& difference : differences)
    {
        steps.push_back(difference.step);
    }
    return steps;
}

/// @p lines as one text, each line ended.
[[nodiscard]] std::string designTabJoinedLines(std::span<const std::string> lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += line + "\n";
    }
    return text;
}

/// @p text, the text of an .ork document, with the <pref> lines of its <docprefs> sorted.
/// OpenRocket writes the document preferences in the order of their HashMap (DocumentPreferences.
/// getPreferencesMap(): unspecified), QtRocket by key (DocumentPreferences::preferences(), its
/// documented difference): with two of them (the simulations table's hidden columns, the design
/// view's background colour) the two orders differ, and this normalisation compares the lines
/// whatever their order.
[[nodiscard]] std::string withSortedDocumentPreferences(std::string_view text)
{
    std::vector<std::string> lines        = QtRocket::Test::linesOf(text);
    const auto               isPreference = [](const std::string& line) {
        const std::size_t start = line.find_first_not_of(' ');
        return start != std::string::npos &&
               std::string_view(line).substr(start).starts_with("<pref ");
    };
    const auto docprefs = std::ranges::find_if(
        lines, [](const std::string& line) { return line.contains("<docprefs>"); });
    if (docprefs != lines.end())
    {
        const auto first = std::next(docprefs);
        std::sort(first, std::find_if_not(first, lines.end(), isPreference));
    }
    std::string sorted;
    for (const std::string& line : lines)
    {
        sorted += line + "\n";
    }
    return sorted;
}

/// The number of motors of @p database (in all its sets).
[[nodiscard]] std::size_t designTabMotorCount(const ThrustCurveMotorSetDatabase& database)
{
    std::size_t count = 0;
    for (const ThrustCurveMotorSet& set : database.getMotorSets())
    {
        count += set.getMotorCount();
    }
    return count;
}

/// The comparison of every step's record with OpenRocket's, the scenario's observer: QtRocket's
/// record against guiExpectedRecord() of OpenRocket's with the titles of kTitleDifferences made
/// QtRocket's (a test failure for each difference), noting the steps it saw, those whose expected
/// title differs from OpenRocket's, and the tool's fixes the records list.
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
        EXPECT_TRUE(record.designTab.has_value()) << DesignTabScenario::stepText(step);
        EXPECT_EQ(QtRocket::Test::guiRecordDifferences(expectedRecord(openRocket), record),
                  std::vector<std::string>{})
            << DesignTabScenario::stepText(step);
    }

    /// The steps compared, in order.
    [[nodiscard]] const std::vector<std::size_t>& observed() const noexcept { return m_observed; }
    /// The steps whose expected title of a question is not OpenRocket's.
    [[nodiscard]] const std::vector<std::size_t>& titleDifferences() const noexcept
    {
        return m_titles;
    }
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
    /// What QtRocket's GUI is to show where OpenRocket's recorded @p openRocket.
    [[nodiscard]] GuiStepRecord expectedRecord(const GuiStepRecord& openRocket)
    {
        GuiStepRecord expected =
            QtRocket::Test::guiExpectedRecord(kGuiDesignTabScenario, openRocket, m_problems);
        for (const TitleDifference& difference : kTitleDifferences)
        {
            if (difference.step != openRocket.index)
            {
                continue;
            }
            if (difference.question >= expected.questions.size() ||
                expected.questions[difference.question].title != difference.openRocket)
            {
                m_problems +=
                    std::format("step {}: OpenRocket's question {} is not titled '{}'\n",
                                difference.step, difference.question, difference.openRocket);
                continue;
            }
            expected.questions[difference.question].title = std::string(difference.qtRocket);
            m_titles.push_back(openRocket.index);
        }
        return expected;
    }

    const GuiReference*      m_reference;
    std::vector<std::size_t> m_observed;
    std::vector<std::size_t> m_titles;
    std::vector<ToolFixStep> m_toolFixes;
    std::string              m_problems;
};

/// The fixture: the application of a DesignTabScenario with its preferences, its saves and its
/// export directory in a directory of the test's own; the configuration dialog's state forgotten
/// before and after (ConfigDialogTest's rule), the application's clipboard left empty.
class DesignTabExitGolden : public Gui::Test::GuiTest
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

    /// Starts the application (once).
    DesignTabScenario& start()
    {
        if (m_scenario == nullptr)
        {
            m_scenario = std::make_unique<DesignTabScenario>(m_directory.path());
        }
        return *m_scenario;
    }

    /// Starts the application and runs the scenario in it, calling @p observer after every step;
    /// the failure of a step, or "".
    [[nodiscard]] std::string runScenario(const DesignTabScenario::Observer& observer = {})
    {
        const Result<GuiScenario> scenario = loadDesignTabScenario();
        if (!scenario)
        {
            return scenario.error().toString();
        }
        return start().run(*scenario, observer);
    }

    [[nodiscard]] DesignTabScenario& scenario() const { return *m_scenario; }
    /// The directory of the application's preferences, of the saves and of the exports.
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
    QtRocket::Test::TempDir            m_directory;
    std::unique_ptr<DesignTabScenario> m_scenario;
};

// ================================================================================ the start-up

TEST_F(DesignTabExitGolden, TheApplicationStartsWithTheMotorsOfOpenRocketsStartUp)
{
    // OpenRocket's start-up of the reference loaded the bundled motors (state.json's "startup");
    // so does the application's (ApplicationContext: data/motors of the build tree). The export
    // directory is there, empty.
    const Result<GuiReference> reference = loadDesignTabReference();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    const ThrustCurveMotorSetDatabase& motors = start().session().context().services().motors();
    EXPECT_EQ(motors.getMotorSets().size(), static_cast<std::size_t>(reference->startup.motorSets));
    EXPECT_EQ(designTabMotorCount(motors), static_cast<std::size_t>(reference->startup.motors));
    EXPECT_EQ(designTabScriptedKinds(scenario().prompts().prompts()),
              std::vector<std::string_view>{});
    std::error_code error;
    EXPECT_TRUE(std::filesystem::is_empty(scenario().exportDirectory(), error));
    EXPECT_TRUE(std::filesystem::equivalent(scenario().exportDirectory().parent_path(), directory(),
                                            error));
}

// ================================================================================== the steps

TEST_F(DesignTabExitGolden, EveryStepLeavesWhatOpenRocketsGuiShowed)
{
    const Result<GuiScenario>  steps     = loadDesignTabScenario();
    const Result<GuiReference> reference = loadDesignTabReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(reference->steps.size(), steps->steps.size());

    RecordComparison  comparison(*reference);
    const std::string failure = runScenario(std::ref(comparison));
    EXPECT_EQ(failure, "");
    EXPECT_EQ(comparison.problems(), "");
    // The expected differences are those listed, no more and no fewer.
    EXPECT_EQ(comparison.titleDifferences(), titleDifferenceSteps(kTitleDifferences));
    // The records the GUI matched hold the tool's fixes of kGuiDesignTabToolFixes, no others:
    // QtRocket's GUI showed OpenRocket's state with QtRocket's fixes of bugs 64, 68 and 6.
    EXPECT_EQ(comparison.toolFixSteps(), listedToolFixSteps());
    // Every step was done, in order, and recorded once.
    std::vector<std::size_t> all;
    for (const GuiScenarioStep& step : steps->steps)
    {
        all.push_back(step.index);
    }
    EXPECT_EQ(comparison.observed(), all);
    // The script was asked nothing beyond the file to open and the colour and file choosers.
    EXPECT_EQ(designTabScriptedKinds(scenario().prompts().prompts()),
              designTabScriptedQuestionsOf(*reference));
}

TEST_F(DesignTabExitGolden, SaveAsNamesTheWindowAfterTheFile)
{
    ASSERT_EQ(runScenario(), "");
    const MainWindow* const window = scenario().window();
    ASSERT_NE(window, nullptr);
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    EXPECT_EQ(file.filename(), std::filesystem::path("rocket.ork"));
    std::error_code error;
    EXPECT_TRUE(std::filesystem::equivalent(file.parent_path(), directory(), error));
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(window->windowTitle(),
              QStringLiteral("[*]%1 (rocket.ork)")
                  .arg(QtStrings::fromUtf8(window->document().getRocket().getName())));
    EXPECT_FALSE(window->isWindowModified());
}

// ====================================================================== (a) closed and opened

TEST_F(DesignTabExitGolden, TheSaveOpensAgainAsTheDesignThatWasSaved)
{
    const Result<GuiReference> reference = loadDesignTabReference();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(), "");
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
    // The reopened design keeps every id of the saved one and is the saved design with the
    // reload's changes (kGuiDesignTabReloadChanges: the freeform fin set's root chord and tab),
    // its appearances, decals and materials included, with its document preferences (the 2D
    // display colours among them) and its simulations.
    ASSERT_FALSE(scenario().savedIds().empty());
    std::string                    changes;
    const std::vector<std::string> reloaded = QtRocket::Test::guiReloadedTree(
        scenario().savedTree(), QtRocket::Test::guiReloadChanges(kGuiDesignTabScenario), changes);
    EXPECT_EQ(changes, "");
    EXPECT_EQ(QtRocket::Test::describeRocket(
                  document.getRocket(), scenario().session().context().services().preferences(),
                  scenario().savedIds()),
              reloaded);
    EXPECT_EQ(QtRocket::Test::documentPreferenceLines(document),
              scenario().savedDocumentPreferences());
    EXPECT_EQ(QtRocket::Test::guiSimulationStates(document), simulations);
    // The file was asked for, and the load gave no warning.
    std::vector<std::string_view> kinds = designTabScriptedQuestionsOf(*reference);
    kinds.emplace_back("OPEN_FILES");
    EXPECT_EQ(designTabScriptedKinds(scenario().prompts().prompts()), kinds);
}

// ================================================================= (b) OpenRocket's reference

TEST_F(DesignTabExitGolden, TheSaveLoadsIntoTheStateOfOpenRocketsSave)
{
    const Result<GuiScenario>  steps     = loadDesignTabScenario();
    const Result<GuiReference> reference = loadDesignTabReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const std::string input = designTabInputText(*steps);
    ASSERT_FALSE(input.empty());

    // The state of the load with OpenRocket's databases and fresh preferences (the appearances,
    // decals, materials and document preferences among it), the drawn ids numbered on both sides.
    QtRocket::Test::GuiReferenceEnvironment environment(
        QtRocket::Test::GuiReferenceEnvironment::Databases::BUNDLED);
    const std::vector<std::string> state = QtRocket::Test::designFileState(
        environment.get(), file, QtRocket::Test::StateDetail::WITH_DOCUMENT_PREFERENCES);
    const std::vector<std::string> found = QtRocket::Test::linesOf(
        QtRocket::Test::withDrawnIdsNumbered(designTabJoinedLines(state), input));
    const std::vector<std::string> expected = QtRocket::Test::linesOf(
        QtRocket::Test::withDrawnIdsNumbered(designTabJoinedLines(reference->loadedLines), input));
    const std::vector<std::string_view> expectedViews(expected.begin(), expected.end());
    EXPECT_EQ(QtRocket::Test::firstDifference(expectedViews, found), "");

    // The masses, the centres of mass and the length of a second load.
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(environment.get().context()).load(file);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const std::vector<std::string_view> numbers(reference->loadedNumbers.begin(),
                                                reference->loadedNumbers.end());
    EXPECT_EQ(QtRocket::Test::wrongNumbers(
                  numbers, QtRocket::Test::massAndLength(loaded->document->getRocket())),
              "");
}

TEST_F(DesignTabExitGolden, TheSaveIsTheTextOfOpenRocketsSave)
{
    const Result<GuiScenario>  steps     = loadDesignTabScenario();
    const Result<GuiReference> reference = loadDesignTabReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const std::string input = designTabInputText(*steps);
    ASSERT_FALSE(input.empty());
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(file);
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();

    // The archive holds OpenRocket's entries in OpenRocket's order: the document, the decal images
    // (decals/pattern.gif, decals/small.png) and the thrust curves of its motors, each with
    // OpenRocket's bytes; and the preview of the design view right after the document, a PNG of
    // 1000 x 600..800 (plan 12.6 E6), which OpenRocket's reference saves without.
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
    EXPECT_TRUE(files.contains("decals/small.png"));
    EXPECT_TRUE(files.contains("decals/pattern.gif"));
    const std::vector<std::byte>* const document = archive->find("rocket.ork");
    ASSERT_NE(document, nullptr);

    // The document against OpenRocket's (rocket.ork), after the normalisations of the re-save
    // goldens: the ids the input does not spell out numbered on both sides
    // (withDrawnIdsNumbered()), the creator set aside and the numbers that read as the same
    // double counted apart (compareOrkTexts()); and the document preferences in one order on
    // both sides (withSortedDocumentPreferences()). Every other byte is compared, line for line.
    const QtRocket::Test::OrkTextComparison comparison = QtRocket::Test::compareOrkTexts(
        withSortedDocumentPreferences(
            QtRocket::Test::withDrawnIdsNumbered(bytesToString(*document), input)),
        withSortedDocumentPreferences(QtRocket::Test::withDrawnIdsNumbered(
            fileText(QtRocket::Test::guiScenarioDir(kGuiDesignTabScenario) / "rocket.ork"),
            input)));
    EXPECT_EQ(comparison.differing, 0U) << comparison.differences;
    EXPECT_GT(comparison.lines, 200U);
}

// ============================================================================ (c) the interop

// The fixture of the interop check's save, a suite of its own (no "Golden" in its name: ctest
// lists it disabled, as the core's OrkInteropSaves).
using DesignTabInteropSave = DesignTabExitGolden;

// The scenario's save for the interop check of the milestone's exit (plan section 12.6 E8: the
// design QtRocket's Design tab made opens in OpenRocket): a DISABLED_ test, which neither ctest
// nor CI runs. It writes build/<preset>/interop-saves/gui-design-tab-edits.zip-nodata.ork (an .ork
// archive without simulation data: no simulation of the scenario ran), or into the directory of
// --interop-saves=<directory>, replacing the one an earlier run wrote, and touches no other file.
// The core's writer (OrkInteropSaves of tests/core/goldens/ork_interop_saves_tests.cpp) removes it
// with its own saves of an earlier run, so it runs first. By hand, from the source tree, one
// command per line:
//
// clang-format off
//   build/<preset>/bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//   build/<preset>/bin/QtRocket_gui_tests --gtest_also_run_disabled_tests --gtest_filter='*InteropSave*'
//   tools/openrocket-goldens/interop.sh build/<preset>/interop-saves
// clang-format on
//
// The input name of InteropCheck (tools/openrocket-goldens) for this save is
// "gui-design-tab-edits", against OpenRocket's save of the same scenario
// (tests/data/goldens/gui/design-tab-edits/rocket.ork, its decal images beside it).
TEST_F(DesignTabInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    ASSERT_EQ(runScenario(), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    // InteropSaves.h: into the directory of the interop check's saves.
    const Result<std::filesystem::path> written = Gui::Test::writeInteropSave(
        file, std::format("gui-{}.zip-nodata.ork", kGuiDesignTabScenario));
    ASSERT_TRUE(written.has_value()) << written.error().message;
    std::println("{}", pathToUtf8(written.value_or(std::filesystem::path())));
}

}  // namespace

}  // namespace QtRocket::Gui
