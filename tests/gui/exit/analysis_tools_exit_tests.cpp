// The exit suite of Milestone 7's analysis tools in the GUI reference (plan section 14.6 "Interop",
// AnalysisToolsExitGolden; the user's decision U-M7-7): the scenario of version 6
// (kGuiAnalysisToolsScenario of GoldenGuiReference.h: tests/data/goldens/gui/analysis-tools/), the
// design-view-3d reference's design opened in the running application (ApplicationSession, started
// as main() starts it, with the preferences at their defaults and the bundled motors; its executor
// of simulations a ManualSimulationExecutor that runs nothing; its request files serving the Tools
// items, its simulation dialogs the real Monte Carlo setup dialog), worked on only through
// QtRocket's GUI (AnalysisToolsScenario: Tools > Custom expressions with the Expression Builder and
// its Operator and Variable Selectors, the simulation settings dialog's "Add extension" menu, the
// configurators, Copy extension, Configure and Delete, the Flight simulations tab's Monte Carlo
// button and its setup dialog, Tools > Component analysis' General tab, Tools > Rocket optimization
// with its tree, table, boxes, Start and Apply optimization), saved with Save as, and compared with
// what OpenRocket's GUI did with the same steps (tools/openrocket-gui-reference ran OpenRocket's
// own CustomExpressionDialog, ExpressionBuilderDialog, OperatorSelector, VariableSelector,
// SimulationConfigDialog with its extensions' menu and configurators, LandingDispersionDialog,
// ComponentAnalysisDialog and GeneralOptimizationDialog: state.json and rocket.ork there):
//
// - after every step the GUI shows what OpenRocket's showed (the step's record of state.json,
//   guiRecordDifferences() of GoldenGuiReference.h): DesignTabExitGolden's members (the texts and
//   states of Undo and Redo, whether the design is saved, the selected components, the open
//   window, the component tree, the window's tab, the Motors & Configuration and Flight simulations
//   tabs, the simulations, the Design tab's state), the questions the step asked (the Expression
//   Builder's fields, LEDs and OK, the selectors' rows, selection and Insert, the configurators'
//   fields, the settings dialog with its extensions' rows and "Copy extension" menu, the Monte
//   Carlo setup dialog's run count, seed and rows, the component analysis' Worst and conditions,
//   each as it opened and as the answer left it), and what the analysis tools leave: the custom
//   expressions, every simulation's extensions (their configurations as the saver writes them) and
//   Monte Carlo settings, the design view's conditions of the CP and its figure's rotation, and the
//   open custom expressions or Rocket optimization dialog (its rows; its modifiers, boxes, limits,
//   best value, step count and step size: the run's points and steps exact, the count of
//   evaluations no record holds). No difference is expected: the records of QtRocket's GUI are
//   OpenRocket's. The fixes the tool made in OpenRocket's run (OpenRocket bugs 126 at File > Open,
//   151 at the first change of the custom expressions, 136 at each edit of the extensions, and
//   Milestone 3's bug 6 at Apply optimization: kGuiAnalysisToolsToolFixes) are in the records as
//   they are, QtRocket's behaviour, and checked to be exactly those, each as many times as its list
//   says; the bugs the scenario avoids show nowhere. Every failure names its step;
// - the optimization is QtRocket's own run of the stability case the tool checks for near ties
//   (tools/openrocket-gui-reference/near-ties/): 9 steps and 27 evaluations (lazily: OpenRocket's
//   own count depends on its threads and is no record's), its path of 10 points, the applied
//   design the optimum's;
// - (a) the save, closed (File > Close design) and opened again (File > Open), is the design that
//   was saved (kGuiAnalysisToolsReloadChanges: none), with its document preferences, its
//   simulations and the analysis tools of the last record (the custom expressions, the extensions,
//   the Monte Carlo settings);
// - (b) the save loads, in the environment of the reference's load (GuiReferenceEnvironment with
//   the bundled databases), into the state OpenRocket's save loads into with the tool's fix of bug
//   126 (designFileState() with the document preferences, and the eleven 3D ones by value), with
//   the same masses, centres of mass and length; its archive holds OpenRocket's entries (the
//   document, the decal images and the thrust curves, each with OpenRocket's bytes; with QtRocket's
//   preview right after the document, which OpenRocket's reference saves without), and its document
//   is OpenRocket's text (rocket.ork), line for line, after the normalisations of the re-save
//   goldens (GoldenResaves.h) and with the document preferences in one order on both sides
//   (guiWithSortedDocumentPreferences());
// - (c) the save for the interop check (AnalysisToolsInteropSave, disabled): the input
//   gui-analysis-tools of tools/openrocket-goldens' InteropCheck, which has OpenRocket load it
//   against its own save of the scenario.
//
// Each test runs the scenario in an application of its own.

#include <algorithm>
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
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/AnalysisToolsScenario.h"
#include "file/openrocket/ComponentHandlerTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenResaves.h"
#include "goldens/GuiReferenceEnvironment.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::AnalysisToolsScenario;
using QtRocket::Test::GuiRecordedToolFix;
using QtRocket::Test::GuiReference;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiAnalysisToolsScenario;

/// A step whose record lists the tool's fix of an OpenRocket bug: the step and the bug.
using ToolFixStep = std::pair<std::size_t, int>;

/// QtRocket's own run of the scenario's optimization (a stability seek, a multidirectional search):
/// OpenRocket's optimizer replayed decision by decision on the case takes 9 steps and 27 lazy
/// evaluations (tools/openrocket-gui-reference/near-ties/check.sh, whose output
/// near-ties/analysis-tools.txt holds them), which QtRocket's lazy evaluation gives, O-M7-10's
/// exact counts.
constexpr int kOptimizationSteps       = 9;
constexpr int kOptimizationEvaluations = 27;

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

[[nodiscard]] Result<GuiScenario> loadAnalysisToolsScenario()
{
    return QtRocket::Test::parseGuiScenario(
        fileText(QtRocket::Test::guiScenarioDir(kGuiAnalysisToolsScenario) / "scenario.json"));
}

[[nodiscard]] Result<GuiReference> loadAnalysisToolsReference()
{
    return QtRocket::Test::parseGuiReference(
        fileText(QtRocket::Test::guiScenarioDir(kGuiAnalysisToolsScenario) / "state.json"));
}

/// The text of the design file the scenario's open step names (the input, whose ids both GUIs
/// keep); a test failure and "" when there is none.
[[nodiscard]] std::string analysisToolsInputText(const GuiScenario& scenario)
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
[[nodiscard]] std::vector<std::string_view> analysisToolsScriptedKinds(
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

/// The steps whose records list the tool's fixes, by kGuiAnalysisToolsToolFixes (the records',
/// not the load's), each as many times as its list says, in the order of the steps and then the
/// bugs.
[[nodiscard]] std::vector<ToolFixStep> listedToolFixSteps()
{
    std::vector<ToolFixStep> steps;
    for (const QtRocket::Test::GuiAnalysisToolsToolFix& fix :
         QtRocket::Test::kGuiAnalysisToolsToolFixes)
    {
        if (!fix.loaded)
        {
            steps.insert(steps.end(), fix.times, ToolFixStep{fix.step, fix.bug});
        }
    }
    std::ranges::sort(steps);
    return steps;
}

/// The bugs whose fixes the load of the save lists, by kGuiAnalysisToolsToolFixes, in their order.
[[nodiscard]] std::vector<int> listedLoadToolFixes()
{
    std::vector<int> bugs;
    for (const QtRocket::Test::GuiAnalysisToolsToolFix& fix :
         QtRocket::Test::kGuiAnalysisToolsToolFixes)
    {
        if (fix.loaded)
        {
            bugs.push_back(fix.bug);
        }
    }
    return bugs;
}

/// @p lines as one text, each line ended.
[[nodiscard]] std::string analysisToolsJoinedLines(std::span<const std::string> lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += line + "\n";
    }
    return text;
}

/// What the Rocket optimization dialog showed at the end of its run (the step startOptimization).
struct OptimizationRun
{
    bool                observed{false};
    int                 steps{0};
    int                 evaluations{0};
    std::size_t         pathPoints{0};
    std::size_t         historyEntries{0};
    std::vector<double> optimum;
};

/// The comparison of every step's record with OpenRocket's, the scenario's observer: QtRocket's
/// record against guiExpectedRecord() of OpenRocket's (a test failure for each difference),
/// noting the steps it saw, the tool's fixes the records list and the optimization's run.
class RecordComparison
{
public:
    RecordComparison(const GuiReference& reference, const AnalysisToolsScenario& scenario) noexcept
      : m_reference(&reference), m_scenario(&scenario)
    {
    }

    void operator()(const GuiScenarioStep& step, const GuiStepRecord& record)
    {
        m_observed.push_back(step.index);
        const GuiStepRecord& openRocket = m_reference->steps.at(step.index);
        for (const GuiRecordedToolFix& fix : openRocket.toolFixes)
        {
            m_toolFixes.emplace_back(step.index, fix.bug);
        }
        EXPECT_TRUE(record.analysisTools.has_value()) << AnalysisToolsScenario::stepText(step);
        EXPECT_EQ(QtRocket::Test::guiRecordDifferences(
                      QtRocket::Test::guiExpectedRecord(kGuiAnalysisToolsScenario, openRocket,
                                                        m_problems),
                      record),
                  std::vector<std::string>{})
            << AnalysisToolsScenario::stepText(step);
        if (step.kind == GuiStepKind::START_OPTIMIZATION)
        {
            noteTheRun();
        }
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
    /// The optimization's run as the dialog showed it.
    [[nodiscard]] const OptimizationRun& run() const noexcept { return m_run; }

private:
    void noteTheRun()
    {
        const GeneralOptimizationDialog* const dialog = m_scenario->optimizationDialog();
        if (dialog == nullptr)
        {
            ADD_FAILURE() << "no Rocket optimization dialog after the run";
            return;
        }
        m_run.observed       = true;
        m_run.steps          = dialog->stepCount();
        m_run.evaluations    = dialog->evaluationCount();
        m_run.pathPoints     = dialog->optimizationPath().size();
        m_run.historyEntries = dialog->evaluationHistory().size();
        if (!dialog->optimizationPath().empty())
        {
            const OptimizationPoint& optimum = dialog->optimizationPath().back();
            for (std::size_t at = 0; at < optimum.dim(); ++at)
            {
                m_run.optimum.push_back(optimum.get(at));
            }
        }
    }

    const GuiReference*          m_reference;
    const AnalysisToolsScenario* m_scenario;
    std::vector<std::size_t>     m_observed;
    std::vector<ToolFixStep>     m_toolFixes;
    std::string                  m_problems;
    OptimizationRun              m_run;
};

/// The fixture: the application of an AnalysisToolsScenario with its preferences and its saves in
/// a directory of the test's own; the configuration dialog's state forgotten before and after
/// (ConfigDialogTest's rule), the application's clipboard left empty.
class AnalysisToolsExitGolden : public Gui::Test::GuiTest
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
    AnalysisToolsScenario& start()
    {
        if (m_scenario == nullptr)
        {
            m_scenario = std::make_unique<AnalysisToolsScenario>(m_directory.path());
        }
        return *m_scenario;
    }

    /// Starts the application and runs the scenario in it, calling @p observer after every step;
    /// the failure of a step, or "".
    [[nodiscard]] std::string runScenario(const AnalysisToolsScenario::Observer& observer = {})
    {
        const Result<GuiScenario> scenario = loadAnalysisToolsScenario();
        if (!scenario)
        {
            return scenario.error().toString();
        }
        return start().run(*scenario, observer);
    }

    [[nodiscard]] AnalysisToolsScenario& scenario() const { return *m_scenario; }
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
    QtRocket::Test::TempDir                m_directory;
    std::unique_ptr<AnalysisToolsScenario> m_scenario;
};

// ================================================================================== the steps

TEST_F(AnalysisToolsExitGolden, EveryStepLeavesWhatOpenRocketsGuiShowed)
{
    const Result<GuiScenario>  steps     = loadAnalysisToolsScenario();
    const Result<GuiReference> reference = loadAnalysisToolsReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(reference->steps.size(), steps->steps.size());

    RecordComparison  comparison(*reference, start());
    const std::string failure = runScenario(std::ref(comparison));
    EXPECT_EQ(failure, "");
    EXPECT_EQ(comparison.problems(), "");
    // The records the GUI matched hold the tool's fixes of kGuiAnalysisToolsToolFixes, no others:
    // QtRocket's GUI showed OpenRocket's state with QtRocket's fixes of bugs 126, 151, 136 and 6
    // (of bug 136, whose records show only the settings dialog's title and its undo text once the
    // first edit of a dialog told them, the driver checks each edit's change events itself:
    // AnalysisToolsScenario's extensionEdit()).
    EXPECT_EQ(comparison.toolFixSteps(), listedToolFixSteps());
    // Every step was done, in order, and recorded once.
    std::vector<std::size_t> all;
    for (const GuiScenarioStep& step : steps->steps)
    {
        all.push_back(step.index);
    }
    EXPECT_EQ(comparison.observed(), all);
    // The script was asked the file to open alone (QtRocket's own dialogs answered the rest; Save
    // as's file chooser is the scenario's).
    EXPECT_EQ(analysisToolsScriptedKinds(scenario().prompts().prompts()),
              std::vector<std::string_view>{"OPEN_FILES"});
    // QtRocket's run of the optimization: its steps and its lazy evaluations, its path (the
    // initial point and one per step) and its history; the applied design is the optimum's (the
    // records' current values of step 24 and the tree of step 25).
    const OptimizationRun& run = comparison.run();
    EXPECT_TRUE(run.observed);
    EXPECT_EQ(run.steps, kOptimizationSteps);
    EXPECT_EQ(run.evaluations, kOptimizationEvaluations);
    EXPECT_EQ(run.pathPoints, static_cast<std::size_t>(kOptimizationSteps + 1));
    EXPECT_EQ(run.historyEntries, static_cast<std::size_t>(kOptimizationEvaluations));
    EXPECT_EQ(run.optimum.size(), 2U);
    // Save as named the window after the file; no dialog of the Tools menu is left open.
    const MainWindow* const window = scenario().window();
    ASSERT_NE(window, nullptr);
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(scenario().customExpressionsDialog(), nullptr);
    EXPECT_EQ(scenario().optimizationDialog(), nullptr);
    EXPECT_EQ(window->windowTitle(),
              QStringLiteral("[*]%1 (rocket.ork)")
                  .arg(QtStrings::fromUtf8(window->document().getRocket().getName())));
}

// ====================================================================== (a) closed and opened

TEST_F(AnalysisToolsExitGolden, TheSaveOpensAgainAsTheDesignThatWasSaved)
{
    const Result<GuiReference> reference = loadAnalysisToolsReference();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_FALSE(reference->steps.empty());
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
    // The reopened design keeps every id of the saved one and is the saved design (no reload
    // changes), with its document preferences (the level of detail too: OpenRocket bug 126's fix)
    // and its simulations.
    ASSERT_FALSE(scenario().savedIds().empty());
    std::string                    changes;
    const std::vector<std::string> reloaded = QtRocket::Test::guiReloadedTree(
        scenario().savedTree(), QtRocket::Test::guiReloadChanges(kGuiAnalysisToolsScenario),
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
    // The analysis tools of the design as OpenRocket's last record holds them: the custom
    // expressions, the extensions and the Monte Carlo settings.
    const std::optional<QtRocket::Test::GuiAnalysisToolsState>& last =
        reference->steps.back().analysisTools;
    ASSERT_TRUE(last.has_value());
    const QtRocket::Test::GuiAnalysisToolsState lastTools =
        last.value_or(QtRocket::Test::GuiAnalysisToolsState{});
    EXPECT_EQ(QtRocket::Test::guiCustomExpressions(document), lastTools.customExpressions);
    EXPECT_EQ(QtRocket::Test::guiSimulationExtensions(document), lastTools.simulationExtensions);
    EXPECT_EQ(QtRocket::Test::guiLandingDispersionSettings(document),
              lastTools.landingDispersionSettings);
    // The file was asked for, and the load gave no warning.
    EXPECT_EQ(analysisToolsScriptedKinds(scenario().prompts().prompts()),
              (std::vector<std::string_view>{"OPEN_FILES", "OPEN_FILES"}));
}

// ================================================================= (b) OpenRocket's reference

TEST_F(AnalysisToolsExitGolden, TheSaveIsOpenRocketsSave)
{
    const Result<GuiScenario>  steps     = loadAnalysisToolsScenario();
    const Result<GuiReference> reference = loadAnalysisToolsReference();
    ASSERT_TRUE(steps.has_value()) << steps.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    ASSERT_EQ(runScenario(), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const std::string input = analysisToolsInputText(*steps);
    ASSERT_FALSE(input.empty());

    // The state of the load with OpenRocket's databases and fresh preferences, the drawn ids
    // numbered on both sides: OpenRocket's load with the tool's fix of bug 126 (the level of
    // detail kept).
    QtRocket::Test::GuiReferenceEnvironment environment(
        QtRocket::Test::GuiReferenceEnvironment::Databases::BUNDLED);
    const std::vector<std::string> state = QtRocket::Test::designFileState(
        environment.get(), file, QtRocket::Test::StateDetail::WITH_DOCUMENT_PREFERENCES);
    const std::vector<std::string> found = QtRocket::Test::linesOf(
        QtRocket::Test::withDrawnIdsNumbered(analysisToolsJoinedLines(state), input));
    const std::vector<std::string> expected =
        QtRocket::Test::linesOf(QtRocket::Test::withDrawnIdsNumbered(
            analysisToolsJoinedLines(reference->loadedLines), input));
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
    // design view right after the document.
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
    // compared, line for line (the custom expressions, the extensions with their configurations,
    // the Monte Carlo settings and the optimized lengths among them).
    const QtRocket::Test::OrkTextComparison comparison = QtRocket::Test::compareOrkTexts(
        QtRocket::Test::guiWithSortedDocumentPreferences(
            QtRocket::Test::withDrawnIdsNumbered(bytesToString(*document), input)),
        QtRocket::Test::guiWithSortedDocumentPreferences(QtRocket::Test::withDrawnIdsNumbered(
            fileText(QtRocket::Test::guiScenarioDir(kGuiAnalysisToolsScenario) / "rocket.ork"),
            input)));
    EXPECT_EQ(comparison.differing, 0U) << comparison.differences;
    EXPECT_GT(comparison.lines, 200U);
}

// ============================================================================ (c) the interop

// The fixture of the interop check's save, a suite of its own (no "Golden" in its name: ctest
// lists it disabled, as the core's OrkInteropSaves).
using AnalysisToolsInteropSave = AnalysisToolsExitGolden;

// The scenario's save for the interop check of the milestone's exit (plan section 14.6 "Interop":
// the design QtRocket's analysis tools left opens in OpenRocket): a DISABLED_ test, which neither
// ctest nor CI runs. It writes build/<preset>/interop-saves/gui-analysis-tools.<form>.ork (an .ork
// archive, with the simulation data as the design's default storage options have it: none, no
// simulation of the scenario ran), or into the directory of --interop-saves=<directory>, replacing
// the one an earlier run wrote, and touches no other file. The core's writer (OrkInteropSaves of
// tests/core/goldens/ork_interop_saves_tests.cpp) removes it with its own saves of an earlier run,
// so it runs first. By hand, from the source tree, one command per line:
//
// clang-format off
//   build/<preset>/bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//   build/<preset>/bin/QtRocket_gui_tests --gtest_also_run_disabled_tests --gtest_filter='*InteropSave*'
//   tools/openrocket-goldens/interop.sh build/<preset>/interop-saves
// clang-format on
//
// The input name of InteropCheck (tools/openrocket-goldens) for this save is "gui-analysis-tools",
// against OpenRocket's save of the same scenario (tests/data/goldens/gui/analysis-tools/rocket.ork,
// its decal images beside it): OpenRocket loads it into the reference's custom expressions,
// simulation extensions, Monte Carlo settings and optimized design. Both files hold the eleven 3D
// document preferences of the design-view-3d scenario's save; OpenRocket's load of either drops
// one of them, the level of detail (OpenRocket bug 126: InteropCheck's BUG_126_DROPPED_DOCPREFS),
// so the check compares the files' <pref> lines as well.
TEST_F(AnalysisToolsInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    ASSERT_EQ(runScenario(), "");
    const std::filesystem::path file = savedFile();
    ASSERT_FALSE(file.empty());
    const MainWindow* const window = scenario().window();
    ASSERT_NE(window, nullptr);
    const bool withData = window->document().getDefaultStorageOptions().getSaveSimulationData();
    // InteropSaves.h: into the directory of the interop check's saves.
    const Result<std::filesystem::path> written = Gui::Test::writeInteropSave(
        file,
        Gui::Test::interopArchiveName(std::format("gui-{}", kGuiAnalysisToolsScenario), withData));
    ASSERT_TRUE(written.has_value()) << written.error().message;
    std::println("{}", pathToUtf8(written.value_or(std::filesystem::path())));
}

}  // namespace

}  // namespace QtRocket::Gui
