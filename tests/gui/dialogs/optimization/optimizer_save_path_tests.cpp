// "Save path" of the Rocket optimization dialog against the files OpenRocket's own dialog writes
// (Milestone 7, plan section 14.6 "GUI exits", OptimizerExitGolden's Save path; run 4's part Q3).
// The probe tools/openrocket-probes/optimization-save-path (OptimizationSavePathPins.h) put the
// evaluations of cases of the optimizer goldens (GoldenOptimizer.h: OpenRocket's own runs) into
// the history of OpenRocket's GeneralOptimizationDialog and clicked Save path once per save, its
// file chooser's CSV panel answered with each save's options; here each case's design is opened
// through File > Open of a New design's window (exit/OpenDesignWindows.h) as a user opens it, the
// Rocket optimization dialog through the window's Tools > Rocket optimization (main/
// OptimizationRequests, made over the windows as app/ApplicationSession makes it), the case set up
// as a user sets it up (OptimizationDialogInput.h) and run to its end, which gives OpenRocket's
// history, and Save path clicked once per save of the probe, the file question answered with the
// save's options and a file name without its extension (Save path adds ".csv"):
// - each question starts with the options the probe's panel showed (the defaults first, then
//   what the previous save stored, a TAB or SPACE separator and the decimal places among them),
//   and each file is OpenRocket's, byte for byte (its lines ended by '\n'): the header line or
//   none, the field separator and the comment character chosen, the decimal places and the
//   exponential notation ignored (every number TextUtil.doubleToString()'s, as OpenRocket's),
//   the stability column only with a stability limit ticked, "N/A" for an evaluation outside the
//   domain;
// - OptimizerSavePathGolden covers the probe's four cases: seek-2-cal-fin-height (the golden
//   section search) with three saves, the same case with neither stability limit ticked (no
//   stability column; OpenRocket bug 164's fix clears the history when a limit is unticked after
//   a run, so the limit is unticked before Start, and the run, whose evaluations all lie inside
//   the golden's domain, gives the same values), seek-2-cal-fin-height-nose-length (the
//   multidirectional search, two modifiers, three saves: the first, the header line with ',' and
//   '#', is also the exit's OptimizerExitGoldenResults') and minimize-cm-two-stage (both limits
//   absolute: the stability in cm, and evaluations outside the domain); and that the pins are the
//   probe's four cases, none of whose stabilities or values would change its text within the
//   goldens' tolerance (FRAGILE).
// The dialog's run reproduces the golden's history (the values within a relative 1e-9, the
// goldens' tolerance, takesTheGoldensPath()): the probe's FRAGILE says that no stability or value
// is that close to a rounding edge of its text, and the modifiers' values are + - * / alone, which
// QtRocket computes bit for bit as OpenRocket does. The windows' environment is the optimizer
// exit's (DesignFileEnvironment: the six component presets of the examples over the bundled
// motors, OpenRocket's test preferences, whose Mach number 0.3 is the goldens'; OpenRocket's
// built-in materials; the scripted questions; the executor that never runs a job, as a stability
// goal flies nothing; the design view's estimate off). Each run hands over at every turn of the
// event loop and the toggle's lock lasts no time (GeneralOptimizationDialog::setPurgeInterval()
// and setStartLockInterval(), 0 as in the other tests: the path and the values are the same).
//
// Cost: each test opens one design window and runs one case (14 to 30 stability evaluations,
// milliseconds each); the file questions are scripted.

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QList>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/optimization/OptimizationDialogInput.h"
#include "dialogs/optimization/OptimizationSavePathPins.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenOptimizer.h"

namespace QtRocket::Gui
{

namespace
{

namespace ScenarioInput = Gui::Test::ScenarioInput;
using Gui::Test::OptimizationRunRecord;
using Gui::Test::SavePathCasePin;
using Gui::Test::SavePathPin;
using Gui::Test::ScriptedUserPrompts;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenOptimizerCase;

/// The probe's cases, in its order (OptimizerSavePathGolden.
/// ThePinsAreTheProbesFourCasesNoneOfThemFragile holds the pins to them).
constexpr std::array<std::string_view, 4> kSavePathCases{
    "fin-height",
    "fin-height-rows-alone",
    "fin-height-nose-length",
    "two-stage",
};

/// The services of the windows (see the top of the file).
class SavePathServices
{
public:
    explicit SavePathServices(const ThrustCurveMotorSetDatabase& motors)
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES, motors),
        m_services(m_environment.preferences(), m_materials, motors, m_environment.presets(),
                   m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
    }

    [[nodiscard]] const GuiServices&   services() const noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const noexcept
    {
        return m_executor;
    }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    ScriptedUserPrompts                 m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    GuiServices m_services;
};

/// The example of the exits' designs whose file in data/examples is @p file; null, and a test
/// failure, when there is none.
[[nodiscard]] const Gui::Test::OpenDesign* savePathExample(std::string_view file)
{
    for (const Gui::Test::OpenDesign& design : Gui::Test::openDesigns())
    {
        if (design.source == Gui::Test::OpenDesignSource::EXAMPLE &&
            pathToUtf8(design.file.filename()) == file)
        {
            return &design;
        }
    }
    ADD_FAILURE() << "no example " << file;
    return nullptr;
}

/// Whether the stability limits of @p pin are those of @p golden's domain.
[[nodiscard]] bool hasTheGoldensLimits(const SavePathCasePin&     pin,
                                       const GoldenOptimizerCase& golden)
{
    const bool minimum = golden.domain.stability && !std::isnan(golden.domain.minimum);
    const bool maximum = golden.domain.stability && !std::isnan(golden.domain.maximum);
    return pin.minimum == minimum && pin.maximum == maximum;
}

/// The text of the file @p file (a test failure and an empty text when it cannot be read).
[[nodiscard]] std::string textOfTheSavedPath(const std::filesystem::path& file)
{
    const Result<std::string> text = readTextFile(file);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return *text;
}

/// Whether @p prompts asked nothing but the file of File > Open and then @p saves files of Save
/// path: neither the dialog, its run nor a save asked or showed anything else.
[[nodiscard]] testing::AssertionResult askedForTheFilesAlone(const ScriptedUserPrompts& prompts,
                                                             std::size_t                saves)
{
    const std::vector<ScriptedUserPrompts::Prompt>& asked = prompts.prompts();
    std::vector<ScriptedUserPrompts::Kind>          kinds{ScriptedUserPrompts::Kind::OPEN_FILES};
    kinds.resize(saves + 1, ScriptedUserPrompts::Kind::SAVE_FILE);
    std::vector<ScriptedUserPrompts::Kind> askedKinds;
    askedKinds.reserve(asked.size());
    for (const ScriptedUserPrompts::Prompt& prompt : asked)
    {
        askedKinds.push_back(prompt.kind);
    }
    if (askedKinds == kinds)
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    failure << asked.size() << " questions and messages";
    for (const ScriptedUserPrompts::Prompt& prompt : asked)
    {
        failure << "\n  " << QtStrings::toUtf8(prompt.title) << ": "
                << QtStrings::toUtf8(prompt.texts.join(QStringLiteral(" | ")));
    }
    return failure;
}

/// The names of @p cases, in their order.
[[nodiscard]] std::vector<std::string> savePathCaseNamesOf(
    const std::vector<SavePathCasePin>& cases)
{
    std::vector<std::string> names;
    names.reserve(cases.size());
    for (const SavePathCasePin& pin : cases)
    {
        names.push_back(pin.name);
    }
    return names;
}

/// Whether no stability and no parameter value of @p cases is FRAGILE, and their modifiers' counts
/// were read.
[[nodiscard]] testing::AssertionResult noStabilityOrValueIsFragile(
    const std::vector<SavePathCasePin>& cases)
{
    for (const SavePathCasePin& pin : cases)
    {
        if (pin.fragileStabilities != 0 || pin.fragileValues != 0 || pin.fragileModifiers < 0)
        {
            return testing::AssertionFailure()
                   << pin.name << ": FRAGILE modifiers=" << pin.fragileModifiers
                   << " stabilities=" << pin.fragileStabilities << " values=" << pin.fragileValues;
        }
    }
    return testing::AssertionSuccess();
}

/// The case of the optimizer goldens whose evaluations @p pin's history holds (a stability case of
/// the example the probe opened); a test failure and an empty case when there is none.
[[nodiscard]] GoldenOptimizerCase savePathGoldenOf(const SavePathCasePin& pin)
{
    std::optional<GoldenOptimizerCase> golden = Gui::Test::goldenOptimizerCaseNamed(pin.golden);
    if (!golden.has_value())
    {
        return {};
    }
    if (golden->flies() || golden->example != pin.example)
    {
        ADD_FAILURE() << pin.golden << " flies or is not of " << pin.example;
        return {};
    }
    return std::move(*golden);
}

// ============================================================================ the fixture

/// The fixture: the windows of the application over SavePathServices with Tools > Rocket
/// optimization answered (OptimizationRequests); a case's design opened through File > Open of a
/// New design's window, its Rocket optimization dialog through the window's Tools menu, the case
/// run there as a user runs it (runsTheCase()) and its saves made (savesOpenRocketsFiles()).
class OptimizerSavePathFixture : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The requests, then the windows (with the documents and the dialogs), then the services.
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Runs @p pin's case through the dialog as a user does (runTheCase()), its golden's case read
    /// (savePathGoldenOf()): with the golden's stability limits the run takes OpenRocket's path;
    /// with others its evaluations are the golden's, without a stability, which the files show. The
    /// history then holds the golden's evaluations. Whether all went well.
    [[nodiscard]] testing::AssertionResult runsTheCase(const SavePathCasePin& pin)
    {
        const GoldenOptimizerCase golden = savePathGoldenOf(pin);
        if (golden.name.empty())
        {
            return testing::AssertionFailure() << "no golden case of " << pin.name;
        }
        OptimizationRunRecord record;
        if (const testing::AssertionResult ran = runTheCase(pin, golden, record); !ran)
        {
            return ran;
        }
        if (hasTheGoldensLimits(pin, golden))
        {
            if (const testing::AssertionResult path =
                    Gui::Test::takesTheGoldensPath(golden, record);
                !path)
            {
                return path;
            }
        }
        if (dialog().evaluationHistory().size() != golden.evaluations.size())
        {
            return testing::AssertionFailure()
                   << dialog().evaluationHistory().size() << " evaluations in the history, not "
                   << golden.evaluations.size();
        }
        return testing::AssertionSuccess();
    }

    /// Makes each save of @p pin in its order (savedFileProblem()) in a temporary directory: each
    /// question starts with the options the probe's panel showed, and each file is OpenRocket's.
    /// Whether all were; else every save's problem.
    [[nodiscard]] testing::AssertionResult savesOpenRocketsFiles(const SavePathCasePin& pin)
    {
        const QtRocket::Test::TempDir directory;
        testing::AssertionResult      failure = testing::AssertionFailure();
        bool                          failed  = false;
        for (std::size_t index = 0; index < pin.saves.size(); ++index)
        {
            const SavePathPin& save = pin.saves.at(index);
            if (const std::string problem = savedFileProblem(save, index, directory);
                !problem.empty())
            {
                failure << "\n" << save.name << ": " << problem;
                failed = true;
            }
        }
        return failed ? failure : testing::AssertionSuccess();
    }

    /// Whether the run and the saves left the design as it was opened and flew nothing (a
    /// stability goal needs no flight).
    [[nodiscard]] testing::AssertionResult leftTheDesignAlone() const
    {
        if (!executor().submittedJobs().empty())
        {
            return testing::AssertionFailure() << "a stability goal flew";
        }
        if (!window().document().isSaved() || window().document().isUndoAvailable())
        {
            return testing::AssertionFailure() << "the design changed";
        }
        return testing::AssertionSuccess();
    }

    [[nodiscard]] ScriptedUserPrompts& prompts() const { return m_services->prompts(); }

private:
    /// Opens the example @p file through File > Open of a New design's window (the file chooser
    /// answered with its file) and the Rocket optimization dialog over it through the window's
    /// Tools > Rocket optimization, as a user does; the dialog (its hand-overs at every turn, its
    /// toggle's lock of no time), or null (with a test failure) when it opened none, or more.
    [[nodiscard]] GeneralOptimizationDialog* openTheDialogOver(std::string_view file)
    {
        const Gui::Test::OpenDesign* const design = savePathExample(file);
        if (design == nullptr)
        {
            return nullptr;
        }
        m_services = std::make_unique<SavePathServices>(Gui::Test::openDesignMotors(*design));
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        // Tools > Rocket optimization as the application answers it (ApplicationSession makes the
        // request file over its windows before any opens).
        m_requests = std::make_unique<OptimizationRequests>(m_windows->windows());
        m_window   = m_windows->openThroughFileOpen(design->file, prompts());
        const MainWindow* const window = m_window.data();
        if (window == nullptr)
        {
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

    /// Opens @p golden's example and the dialog (openTheDialogOver()), sets @p golden up there as a
    /// user does, ticks or unticks the stability limits as @p pin has them (a limit the golden
    /// ticks unticked: before Start, as a change of the limits clears the history, OpenRocket bug
    /// 164), and runs it to its end, heard into @p record; whether all went well.
    [[nodiscard]] testing::AssertionResult runTheCase(const SavePathCasePin&     pin,
                                                      const GoldenOptimizerCase& golden,
                                                      OptimizationRunRecord&     record)
    {
        if (openTheDialogOver(golden.example) == nullptr)
        {
            return testing::AssertionFailure() << golden.example << " did not open";
        }
        const GeneralOptimizationDialog& shown = dialog();
        if (const testing::AssertionResult setUp =
                Gui::Test::setUpTheGoldenCaseAsAUser(shown, golden);
            !setUp)
        {
            return setUp;
        }
        if (const std::string problem =
                tickAsThePin(shown.minimumStabilityBox(), pin.minimum, "Minimum stability:");
            !problem.empty())
        {
            return testing::AssertionFailure() << problem;
        }
        if (const std::string problem =
                tickAsThePin(shown.maximumStabilityBox(), pin.maximum, "Maximum stability:");
            !problem.empty())
        {
            return testing::AssertionFailure() << problem;
        }
        if (const testing::AssertionResult started = Gui::Test::startTheRunAsAUser(shown, record);
            !started)
        {
            return started;
        }
        if (!Gui::Test::turnUntilTheOptimizationEnds(record))
        {
            return testing::AssertionFailure() << "the run does not end";
        }
        return testing::AssertionSuccess();
    }

    /// Ticks or unticks @p box as @p ticked says, as a user does, when it shows otherwise; what
    /// went wrong, or "".
    [[nodiscard]] static std::string tickAsThePin(QCheckBox& box, bool ticked,
                                                  std::string_view name)
    {
        return box.isChecked() == ticked ? std::string()
                                         : ScenarioInput::setChecked(box, ticked, name);
    }

    /// Clicks Save path, the @p index-th save of the test, as a user does, the file question
    /// answered with @p save's options and its name (without ".csv") in @p directory; what went
    /// wrong ("" for nothing): the click, a question that did not start with the options the
    /// probe's panel showed, or a file that is not OpenRocket's.
    [[nodiscard]] std::string savedFileProblem(const SavePathPin& save, std::size_t index,
                                               const QtRocket::Test::TempDir& directory) const
    {
        prompts().answerSaveFile(
            UserPrompts::SaveFileAnswer{.file      = directory.resolve(pathFromUtf8(save.name)),
                                        .directory = directory.path(),
                                        .saveSimulationData = std::nullopt,
                                        .csvOptions         = save.chosen});
        if (std::string problem = ScenarioInput::click(dialog().saveButton(), "Save path");
            !problem.empty())
        {
            return problem;
        }
        ScenarioInput::settle();
        const std::vector<UserPrompts::SaveFileRequest>& requests = prompts().saveFileRequests();
        if (requests.size() != index + 1)
        {
            return std::format("{} file questions, not {}", requests.size(), index + 1);
        }
        if (requests.back().csvOptions != std::optional<CsvOptionValues>(save.shown))
        {
            return "the question did not start with OpenRocket's options";
        }
        const std::string text =
            textOfTheSavedPath(directory.resolve(pathFromUtf8(save.name + ".csv")));
        return text == save.text
                   ? std::string()
                   : std::format("the file is\n{}\nnot OpenRocket's\n{}", text, save.text);
    }

    /// The window openTheDialogOver() opened (which must be open).
    [[nodiscard]] MainWindow& window() const
    {
        MainWindow* const window = m_window.data();
        QTROCKET_ASSERT(window != nullptr);
        return *window;
    }

    /// The dialog openTheDialogOver() opened (which must be open).
    [[nodiscard]] GeneralOptimizationDialog& dialog() const
    {
        GeneralOptimizationDialog* const dialog = m_dialog.data();
        QTROCKET_ASSERT(dialog != nullptr);
        return *dialog;
    }

    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const
    {
        return m_services->executor();
    }

    std::unique_ptr<SavePathServices>             m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<OptimizationRequests>         m_requests;
    QPointer<MainWindow>                          m_window;
    QPointer<GeneralOptimizationDialog>           m_dialog;
};

using OptimizerSavePathGolden = OptimizerSavePathFixture;

}  // namespace

TEST_F(OptimizerSavePathGolden, ThePinsAreTheProbesFourCasesNoneOfThemFragile)
{
    const std::vector<SavePathCasePin> cases = Gui::Test::optimizationSavePathCases();
    EXPECT_EQ(savePathCaseNamesOf(cases),
              std::vector<std::string>(kSavePathCases.begin(), kSavePathCases.end()));
    EXPECT_TRUE(noStabilityOrValueIsFragile(cases));
}

TEST_F(OptimizerSavePathGolden, AGoldenSectionRunsFilesAreOpenRocketsWithEachOption)
{
    const SavePathCasePin pin = Gui::Test::optimizationSavePathCase(kSavePathCases.at(0));
    ASSERT_TRUE(runsTheCase(pin));
    EXPECT_TRUE(savesOpenRocketsFiles(pin));
    EXPECT_TRUE(askedForTheFilesAlone(prompts(), pin.saves.size()));
    EXPECT_TRUE(leftTheDesignAlone());
}

TEST_F(OptimizerSavePathGolden, WithoutAStabilityLimitTheFileHasNoStabilityColumn)
{
    const SavePathCasePin pin = Gui::Test::optimizationSavePathCase(kSavePathCases.at(1));
    ASSERT_TRUE(runsTheCase(pin));
    EXPECT_TRUE(savesOpenRocketsFiles(pin));
    EXPECT_TRUE(askedForTheFilesAlone(prompts(), pin.saves.size()));
    EXPECT_TRUE(leftTheDesignAlone());
}

TEST_F(OptimizerSavePathGolden, AMultidirectionalRunsFilesAreOpenRocketsWithEachOption)
{
    const SavePathCasePin pin = Gui::Test::optimizationSavePathCase(kSavePathCases.at(2));
    ASSERT_TRUE(runsTheCase(pin));
    EXPECT_TRUE(savesOpenRocketsFiles(pin));
    EXPECT_TRUE(askedForTheFilesAlone(prompts(), pin.saves.size()));
    EXPECT_TRUE(leftTheDesignAlone());
}

TEST_F(OptimizerSavePathGolden, AnAbsoluteStabilityRunsFileShowsTheOutsideEvaluationsAsNA)
{
    const SavePathCasePin pin = Gui::Test::optimizationSavePathCase(kSavePathCases.at(3));
    ASSERT_TRUE(runsTheCase(pin));
    EXPECT_TRUE(savesOpenRocketsFiles(pin));
    EXPECT_TRUE(askedForTheFilesAlone(prompts(), pin.saves.size()));
    EXPECT_TRUE(leftTheDesignAlone());
}

}  // namespace QtRocket::Gui
