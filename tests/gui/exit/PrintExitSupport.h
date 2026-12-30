#pragma once

// What the exit suite of Print design info (print_exit_tests.cpp) prints, prints with and compares
// with:
// - printExitDesigns(): the designs of the golden families print-report and print-templates, each
//   with what the families have of it, which is what is ticked for it;
// - PrintServices: the services of the windows, with PrintExitPrompts, the scripted questions that
//   let a test do something while one of them is open;
// - printedDesignDifferences() and printedReportDifferences(): a plan's painted pages against the
//   goldens', section by section, and pdfDifference(): the PDF against its plan;
// - PrintExitTest: the fixture, the windows with what a user does in them.

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/PrintRequests.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "RecordingExternalLauncher.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/AnalysisExitSupport.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "figure/RecordingPaintDevice.h"
#include "file/DesignFileEnvironment.h"
#include "print/PrintReportGoldens.h"

namespace QtRocket
{
class Preferences;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class LandingDispersionDialog;
class MonteCarloReportOptionsDialog;
class MonteCarloReportRunDialog;
class PrintDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

// ----------------------------------------------------------------------------- the designs

/// A design of the print goldens as the suite prints it.
struct PrintExitDesign
{
    /// Its name in its family: "example-a-simple-model-rocket", "report-no-data", "edge-rings".
    std::string name;
    /// Its file, relative to the repository, as the families name it.
    std::string design;
    /// The same file in the source tree.
    std::filesystem::path file;
    /// Whether the family print-report has its design report and its parts detail on an upright
    /// Letter page.
    bool designReport{false};
    bool partsDetail{false};
    /// Its file of the family print-templates; empty for a design without one.
    std::string templatesFile;
    /// Whether "Update simulation data" stays ticked. Not for the designs whose simulations have
    /// no data or old data (printedWithoutUpdate()): the goldens show them as they are.
    bool updatesSimulations{true};

    /// What is ticked for it, in the kinds' order: what the families have of it.
    [[nodiscard]] std::vector<PrintableKind> kinds() const;
};

/// What GoogleTest prints for the design of a test that failed: its name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const PrintExitDesign& design, std::ostream* out)
{
    *out << design.name;
}

/// The designs that are printed with "Update simulation data" unticked, by name.
[[nodiscard]] const std::set<std::string, std::less<>>& printedWithoutUpdate();

/// Every design of the manifests of the families print-report and print-templates, once: those of
/// print-report in its order, then the others. A family whose manifest cannot be read adds none.
[[nodiscard]] std::vector<PrintExitDesign> printExitDesigns();

/// The name of a design's test: its name with '_' for '-'.
[[nodiscard]] std::string printExitDesignTestName(
    const ::testing::TestParamInfo<PrintExitDesign>& info);

// ---------------------------------------------------------------------------- the services

/// The scripted questions (@p delegate), and something of the test's done while one of them is
/// open, as another window's event may be.
class PrintExitPrompts final : public ForwardingUserPrompts
{
public:
    explicit PrintExitPrompts(UserPrompts& delegate) : ForwardingUserPrompts(delegate) { }

    /// Does @p act once, while the next question for a file is open.
    void actDuringTheFileQuestion(std::function<void()> act) { m_duringTheFile = std::move(act); }

    /// Does @p act once, while the next question about missing Monte Carlo results is open: the
    /// moment to wait for the run dialog, which is the next one after the answer.
    void actDuringTheRunsQuestion(std::function<void()> act) { m_duringTheRuns = std::move(act); }

    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(
        QWidget* parent, const SaveFileRequest& request) override;
    [[nodiscard]] MonteCarloRunsChoice askMonteCarloRuns(
        QWidget* parent, const MonteCarloRunsRequest& request) override;

private:
    std::function<void()> m_duringTheFile;
    std::function<void()> m_duringTheRuns;
};

/// The services of the windows: a DesignFileEnvironment without component presets over the bundled
/// motor database (read once per test process), as the goldens' designs were loaded; OpenRocket's
/// built-in materials; the scripted questions (PrintExitPrompts); an executor that runs no job
/// unless a test gives it another mode; temporary files of the test's own and a launcher that
/// starts nothing; and the application's Monte Carlo setup dialog (MonteCarloSimulationDialogs).
/// The design view's background estimate is off (GuiPreferenceKeys::kBackgroundFlight, O-M4-12).
/// The motor table names the motors as the goldens do (Preferences::setMotorNameColumn(), which
/// the environment turns off); the other preferences are OpenRocket's test preferences, and no
/// print settings are stored.
class PrintServices
{
public:
    PrintServices();
    ~PrintServices() = default;

    PrintServices(const PrintServices&)            = delete;
    PrintServices& operator=(const PrintServices&) = delete;
    PrintServices(PrintServices&&)                 = delete;
    PrintServices& operator=(PrintServices&&)      = delete;

    [[nodiscard]] const GuiServices&         services() const noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts&       script() noexcept { return m_script; }
    [[nodiscard]] PrintExitPrompts&          prompts() noexcept { return m_prompts; }
    [[nodiscard]] InMemoryPreferences&       preferences() noexcept;
    [[nodiscard]] ManualSimulationExecutor&  executor() noexcept { return m_executor; }
    [[nodiscard]] TemporaryFiles&            temporaryFiles() noexcept { return m_temporaryFiles; }
    [[nodiscard]] RecordingExternalLauncher& launcher() noexcept { return m_launcher; }

private:
    QtRocket::Test::DesignFileEnvironment m_environment;
    MaterialStorage                       m_materials;
    ScriptedUserPrompts                   m_script;
    PrintExitPrompts                      m_prompts{m_script};
    ManualSimulationExecutor              m_executor{ManualSimulationExecutor::Mode::NEVER};
    TemporaryFiles                        m_temporaryFiles;
    RecordingExternalLauncher             m_launcher;
    GuiServices                           m_services;
    MonteCarloSimulationDialogs           m_simulationDialogs{m_services};
};

// ------------------------------------------------------------------------------- the pages

/// The drawing calls of each page of a plan.
using PaintedPages = std::vector<std::vector<RecordedPaint>>;

/// The pages of @p plan as the flow paints them into the PDF, with the pictures of @p rocket and
/// @p preferences; none, with a test failure, when a font is missing.
[[nodiscard]] PaintedPages paintPlan(const TemplatePrintPlan& plan, const Rocket& rocket,
                                     const Preferences& preferences);

/// How the painted pages @p pages differ from @p expected, exactly: their number, and the first
/// difference of each page (firstRecordDifference()). For two paintings of one thing.
[[nodiscard]] std::vector<std::string> pagesDifferences(const PaintedPages& pages,
                                                        const PaintedPages& expected);

/// The case of the family print-report of the kind @p kind (kPrintReportDesignReport or
/// kPrintReportPartsDetail) of @p design (PrintExitDesign::design) on an upright page of @p paper,
/// its figure turned by @p rotation and with the parts of @p stages, and without component
/// presets; null, with a test failure, when the family has none.
[[nodiscard]] const QtRocket::Test::PrintReportCase* printReportCaseOf(std::string_view kind,
                                                                       std::string_view design,
                                                                       PaperSize        paper,
                                                                       double           rotation,
                                                                       const std::set<int>& stages);

/// How the pages of the section @p kind of @p plan, a report's, painted among @p pages, differ from
/// OpenRocket's of @p expected (reportPageDifference(), the figure's drawing with it).
[[nodiscard]] std::vector<std::string> printedReportDifferences(
    const TemplatePrintPlan& plan, const PaintedPages& pages, PrintableKind kind,
    const QtRocket::Test::PrintReportCase& expected);

/// How @p plan, printed of @p rocket, the design @p design, on the default settings (upright
/// Letter pages) and painted as @p pages, differs from the goldens:
/// - its sections are those of the kinds ticked, in the order OpenRocket prints them, and the
///   pages of the parts that fit a page;
/// - a report's pages are OpenRocket's of the design's case (printedReportDifferences()), the
///   parts detail's of the stages @p partsStages;
/// - the templates' pages are, drawing call for drawing call, those of the plan the family
///   print-templates' tests make of the design's layout on an upright Letter page
///   (printTemplatesPlan(), which PrintTemplatesPagesGolden and the core compare with
///   OpenRocket's), as many as the layout has, each part under its own clip
///   (templatePageDifference()).
[[nodiscard]] std::vector<std::string> printedDesignDifferences(
    const PrintExitDesign& design, const TemplatePrintPlan& plan, const PaintedPages& pages,
    const std::set<int>& partsStages, const Rocket& rocket, const Preferences& preferences);

/// How the file @p file differs from a whole PDF of @p plan: as many pages, each of the plan's
/// size, and the title @p title; "" for none.
[[nodiscard]] std::string pdfDifference(const std::filesystem::path& file,
                                        const TemplatePrintPlan& plan, const QString& title);

/// The texts on the pages of @p plan's reports, in the order they are drawn.
[[nodiscard]] std::vector<std::string> reportTextsOn(const TemplatePrintPlan& plan);

// ----------------------------------------------------------------------------- the fixture

/// The windows of the application over PrintServices with the application's PrintRequests, whose
/// default paper is Letter and whose plans are kept (plans()); a design opened in them through File
/// > Open (open()); and what a user prints of it from File > Print design info on (print()), into a
/// directory of the test's. The base of the suites of print_exit_tests.cpp.
class PrintExitTest : public GuiTest
{
protected:
    /// The kinds of some questions and messages, in order, by name.
    using Kinds = std::vector<std::string>;
    /// The plan of a PDF.
    using Plan = std::shared_ptr<const TemplatePrintPlan>;
    /// The files of a directory with what they hold.
    using Contents = std::map<std::string, std::string>;
    /// What a user does in the print dialog, in the question which simulations the Monte Carlo
    /// report holds, in the setup dialog opened from there, and in the run dialog of the analyses.
    using DialogSteps = std::function<void(PrintDialog& dialog)>;
    using ChoiceSteps = std::function<void(MonteCarloReportOptionsDialog& options)>;
    using SetupSteps  = std::function<void(const LandingDispersionDialog& setup)>;
    using RunSteps    = std::function<void(const MonteCarloReportRunDialog& run)>;

    /// What became of the print dialog after what a user did in it.
    enum class DialogAfter
    {
        OPEN,    ///< it waits for the next click (print() then presses Cancel)
        CLOSED,  ///< it closed: the output was made, or it was cancelled
        GONE,    ///< it was destroyed, with its window
    };

    /// The example the ways out of the flow are taken over: the only design whose simulations a GUI
    /// test may fly (#1).
    static constexpr std::string_view kSimpleRocket = "A simple model rocket.ork";

    void SetUp() override;
    void TearDown() override;

    /// Opens @p file through File > Open of a New design's window and returns its window; null,
    /// with a test failure, when it does not open.
    [[nodiscard]] MainWindow* open(const std::filesystem::path& file);
    /// open() of the example @p file of data/examples.
    [[nodiscard]] MainWindow* openExample(std::string_view file = kSimpleRocket);
    /// Closes @p window as its close button does; its design counts as saved, so that nothing is
    /// asked.
    void close(MainWindow& window);

    // What a user does. A dialog that is not the one a step waits for fails the test and is closed.

    /// Chooses File > Print design info of @p window and does @p user in the dialog it opens; what
    /// became of the dialog. One that is still open is then left with Cancel.
    [[nodiscard]] static DialogAfter print(const MainWindow& window, const DialogSteps& user);
    /// print() of a user who ticks @p kinds alone (tickOnly()) and then does @p save.
    [[nodiscard]] static DialogAfter printOnly(const MainWindow&                 window,
                                               const std::vector<PrintableKind>& kinds,
                                               const DialogSteps&                save);

    /// Ticks the kinds @p kinds, given in their order, in the tree @p dialog shows, of every stage
    /// where they have one, and nothing else: the rocket's own box unticked, then a click on each.
    static void tickOnly(const PrintDialog& dialog, const std::vector<PrintableKind>& kinds);
    /// The kinds that are ticked in @p dialog, in their order.
    [[nodiscard]] static std::vector<PrintableKind> tickedKinds(const PrintDialog& dialog);
    /// "Save as PDF".
    static void clickSaveAsPdf(const PrintDialog& dialog);
    /// "Preview & Print".
    static void clickPreview(const PrintDialog& dialog);
    /// "Save as PDF" with the Monte Carlo report ticked, and @p choose in the question which
    /// simulations it holds, which comes at once.
    [[nodiscard]] static DialogSteps clickSaveAndChoose(ChoiceSteps choose);
    /// OK with the simulations that are ticked.
    static void takeWhatIsTicked(const MonteCarloReportOptionsDialog& options);
    /// "Configure..." of the simulation @p row in @p options, its row selected before: @p steps in
    /// the Monte Carlo setup dialog that opens over @p window, which they must end.
    static void configure(const MainWindow& window, const MonteCarloReportOptionsDialog& options,
                          int row, const SetupSteps& steps);
    /// configure() with @p runs runs, kept with Close, which ticks the simulation.
    static void configureRuns(const MainWindow&                    window,
                              const MonteCarloReportOptionsDialog& options, int row, int runs);
    /// Has the user run the missing analyses at the next question about them, and does @p steps in
    /// their run dialog; the trajectories fly when @p steps says (executor(), flyThemAll()).
    void runTheAnalyses(RunSteps steps);
    /// Flies the trajectories of the run dialog's analyses to their end; how many flew.
    [[nodiscard]] std::size_t flyThemAll() const;

    /// Scripts the answer of the next file question, the file @p name of the test's directory, and
    /// returns the file.
    std::filesystem::path chooseFile(const std::filesystem::path& name);

    // What is there afterwards.

    /// A way out of the flow: over @p window with @p kinds ticked, @p leave done in the dialog,
    /// whose questions the test has scripted. Expects the dialog to be open then with the ticks it
    /// had, no file of the test's directory written or changed, nothing to run (leftAsItWas()) and
    /// no plan made but those of the @p pdfs PDFs that could not be written or opened, and that
    /// "Save as PDF", as @p save clicks it, then writes a PDF.
    void expectAWayOut(const MainWindow& window, const std::vector<PrintableKind>& kinds,
                       const DialogSteps& leave, const DialogSteps& save, std::size_t pdfs = 0);
    /// Success when the files of the test's directory are @p files, as before, @p plans plans have
    /// been made in all, no job waits or runs and @p window's estimate of the flight does not
    /// pause.
    [[nodiscard]] ::testing::AssertionResult leftAsItWas(const MainWindow& window,
                                                         const Contents&   files,
                                                         std::size_t       plans) const;
    /// Success when no job waits or runs.
    [[nodiscard]] ::testing::AssertionResult nothingRuns() const;
    /// Success when @p file is the whole PDF of the last plan, of @p window's design, and nothing
    /// runs.
    [[nodiscard]] ::testing::AssertionResult isWritten(const std::filesystem::path& file,
                                                       const MainWindow&            window) const;

    /// The files of @p directory with what they hold; none for a directory that is not there.
    [[nodiscard]] static Contents contentsOf(const std::filesystem::path& directory);

    /// The questions and messages since the design was opened.
    [[nodiscard]] std::vector<ScriptedUserPrompts::Prompt> askedPrompts() const;
    /// Their kinds, in order, by name.
    [[nodiscard]] Kinds asked() const;
    /// What the one of the place @p index showed, a message: its title, its severity and its lines;
    /// nothing, with a test failure, when there is none.
    [[nodiscard]] QStringList messageAt(std::size_t index) const;

    /// The painted pages of @p plan, printed of @p window's design (paintPlan()).
    [[nodiscard]] PaintedPages pagesOf(const TemplatePrintPlan& plan,
                                       const MainWindow&        window) const;
    /// The plans of the PDFs so far.
    [[nodiscard]] const std::vector<Plan>& plans() const noexcept { return m_plans; }
    /// The plan of the only PDF so far; null, with a test failure, for another number of them.
    [[nodiscard]] Plan thePlan() const;

    [[nodiscard]] PrintServices&            services() const noexcept { return *m_services; }
    [[nodiscard]] ScriptedUserPrompts&      script() const noexcept { return m_services->script(); }
    [[nodiscard]] ManualSimulationExecutor& executor() const noexcept
    {
        return m_services->executor();
    }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    /// Does @p leave in @p dialog and expects the dialog and the rest to be as they were, with
    /// @p plans plans made in all (expectAWayOut()).
    void leaveAsItIs(const MainWindow& window, PrintDialog& dialog, const DialogSteps& leave,
                     std::size_t plans) const;

    QtRocket::Test::TempDir                m_directory;
    std::unique_ptr<PrintServices>         m_services;
    std::vector<Plan>                      m_plans;
    std::size_t                            m_askedBefore{0};
    std::unique_ptr<const NextModalDialog> m_runDialog;
    std::unique_ptr<OpenDesignWindows>     m_windows;
    std::unique_ptr<PrintRequests>         m_requests;
};

/// @p shown, the modal dialog a step waited for, as the @p T it must be; null, with a test failure,
/// for another one, which is closed, so that its event loop ends and the test goes on.
template <class T>
[[nodiscard]] T* printExitDialogOf(QWidget& shown)
{
    auto* const dialog = qobject_cast<T*>(&shown);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "a " << shown.metaObject()->className() << " in place of a "
                      << T::staticMetaObject.className();
        shown.close();
    }
    return dialog;
}

/// The dialog of @p T that is a child of @p window after the events are delivered; null, with a
/// test failure, when none is.
template <class T>
[[nodiscard]] const T* printExitDialogOver(const MainWindow& window)
{
    ScenarioInput::settleAndDelete();
    const T* const dialog = window.findChild<const T*>(QString(), Qt::FindDirectChildrenOnly);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << T::staticMetaObject.className() << " is not shown";
    }
    return dialog;
}

}  // namespace QtRocket::Gui::Test
