// The exit suite of Print design info (Milestone 8): "a design is printed as OpenRocket prints it".
// Every design is opened through File > Open of a New design's window, as a user opens it
// (exit/OpenDesignWindows.h), in windows whose File > Print design info the application's
// main/PrintRequests answers (made over them before the first window opens, as ApplicationSession
// makes it), and every print starts at that item: the dialog it opens, "Print or export", is worked
// as a user works it, and so are the dialogs it opens in turn.
//
// WHAT IS COMPARED. Of a PDF a test can read back the structure alone (print/PdfReadback.h: the
// pages, their sizes, the title); what is on the pages is looked at in the plan each PDF is made
// of, the very one, which PrintRequests hands to the suite's PrintDesignInfo::PlanObserver: painted
// as the PDF's pages are (print/PrintPageChecks.h) and compared with the goldens OpenRocket's own
// Print design info wrote with QtRocket's fixes (tests/data/goldens/print/,
// tools/openrocket-print). One plan is handed out for each PDF, and none where nothing is written.
//
// - PrintExitGoldenDesigns, for every design of the families print-report and print-templates (the
//   16 examples of data/examples and the families' synthetic designs; the list is made from the two
//   manifests, PrintExitGoldenList): "Save as PDF" and then, from the dialog opened again, "Preview
//   & Print", which opens a file with the same pages. Ticked is what the goldens have of the
//   design: for an example the dialog as it opens (everything but the Monte Carlo report), for the
//   others their design report, their parts detail or their templates. The reports' pages are
//   OpenRocket's of the design's case, the figure's drawing calls among them; the templates' are,
//   drawing call for drawing call, those of the plan the tests of the family make of the design's
//   layout. The design stays as it was: its stored statuses, active stages, modification ids and
//   saved state, the window's title, no change event; and nothing is asked but the file.
// - PrintExitGolden: the figure turned in the design view, and a paper chosen in the "Settings"
//   dialog, against the goldens' cases of the two; and the ways out of the flow, after each of
//   which the dialog is as it was, nothing was written and nothing runs, and "Save as PDF" works.
// - PrintExitGoldenMonteCarloFlow: a Monte Carlo report whose analysis is run on the way (its
//   structure only: a fresh flight's values are chaotic), and the ways out of its questions.
// - PrintExitGoldenMonteCarlo, for each case of the monte-carlo goldens: OpenRocket's own result of
//   the case (GoldenMonteCarloCase::result(); QtRocket's analyses draw their own samples, decision
//   U-M7-2) put into the window's cache, found by a user through "Configure..." and "Plot cached
//   analysis", and its report against the family monte-carlo-report, chart for chart.
//
// THE DESIGNS ARE PRINTED AS THEY OPEN, NOT SETTLED. The goldens describe the settled designs, and
// the golden suites of the core and of the area print settle theirs as the generators do. A user
// settles nothing: when File > Open is done, the window has read the design for its tree, its
// figure and its overlay, which leaves the automatic dimensions as settling leaves them (as in the
// exits of the exports, svg_export_exit_tests.cpp and rocksim_export_exit_tests.cpp).
//
// What is not compared: how the PDF's bytes describe the pages (that they are the plan's painted
// with PrintPagePainter is PrintPagePainterTests'), nor what a printer makes of them. No viewer is
// started: the launcher records what it is asked to open.
//
// The windows' services are PrintServices (exit/PrintExitSupport.h).

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QCoreApplication>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportRunDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/print/PrintSettingsDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ViewRotationControl.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/PrintDesignInfo.h"
#include "QtRocket/gui/main/PrintRequests.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/OpenDesignWindows.h"
#include "exit/PrintExitSupport.h"
#include "exit/ScenarioInput.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenMonteCarlo.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/MonteCarloReportTestSupport.h"
#include "print/PrintPageChecks.h"
#include "print/PrintReportGoldens.h"
#include "print/PrintTemplatesGoldens.h"
#include "print/PrintedDesignState.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::NextModalDialog;
using Gui::Test::PaintedPages;
using Gui::Test::PrintExitDesign;
using Gui::Test::ScenarioInput::click;
using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::PrintReportCase;

/// Whether @p texts has one that holds @p part.
[[nodiscard]] bool holdsText(const std::vector<std::string>& texts, std::string_view part)
{
    return std::ranges::any_of(texts,
                               [part](const std::string& text) { return text.contains(part); });
}

/// The heading of the simulations the Monte Carlo report lists as left out.
constexpr std::string_view kOmitted = "Omitted simulations";

// ------------------------------------------------------------------------- the goldens' designs

/// A design of the print goldens, the suite's parameter.
class PrintExitGoldenDesigns : public Gui::Test::PrintExitTest,
                               public ::testing::WithParamInterface<PrintExitDesign>
{
protected:
    /// Does in @p dialog what the design is printed with: its kinds ticked, which for an example
    /// are those of the dialog as it opens, and "Update simulation data" as the design needs it;
    /// and notes the stages of the parts detail.
    void prepare(const PrintDialog& dialog)
    {
        const PrintExitDesign& design = GetParam();
        if (design.name.starts_with("example-"))
        {
            EXPECT_TRUE(tickedKinds(dialog) == design.kinds());
        }
        else
        {
            tickOnly(dialog, design.kinds());
        }
        if (!design.updatesSimulations)
        {
            EXPECT_EQ(Gui::Test::ScenarioInput::setChecked(dialog.updateSimulationsCheckBox(),
                                                           false, "Update simulation data"),
                      "");
        }
        m_partsStages = dialog.shownModel()
                            .selection()
                            .stagesOf(PrintableKind::PARTS_DETAIL)
                            .value_or(std::set<int>{});
    }

    /// The stages whose parts the last dialog was asked for.
    [[nodiscard]] const std::set<int>& partsStages() const noexcept { return m_partsStages; }

    /// The file the launcher was asked to open; an empty path, with a test failure, for another
    /// number of them than one.
    [[nodiscard]] std::filesystem::path thePreview() const
    {
        const std::vector<QUrl> opened = services().launcher().openedUrls();
        if (opened.size() != 1 || !opened.front().isLocalFile())
        {
            ADD_FAILURE() << opened.size() << " files opened";
            return {};
        }
        return QtStrings::toPath(opened.front().toLocalFile());
    }

private:
    std::set<int> m_partsStages;
};

TEST_P(PrintExitGoldenDesigns, IsSavedAndPreviewedAsOpenRocketPrintsIt)
{
    const PrintExitDesign&  design = GetParam();
    const MainWindow* const window = open(design.file);
    ASSERT_NE(window, nullptr);
    const QString                            title = window->windowTitle();
    const QtRocket::Test::PrintedDesignState before =
        QtRocket::Test::printedDesignStateOf(window->document());
    const QtRocket::Test::DesignChangeCounter changes(window->document());

    const std::filesystem::path file = chooseFile("design.pdf");
    EXPECT_EQ(print(*window,
                    [this](const PrintDialog& dialog) {
                        prepare(dialog);
                        clickSaveAsPdf(dialog);
                    }),
              DialogAfter::CLOSED);
    ASSERT_EQ(plans().size(), 1U);
    EXPECT_TRUE(isWritten(file, *window));
    const PaintedPages saved = pagesOf(*plans().front(), *window);
    EXPECT_EQ(Gui::Test::printedDesignDifferences(design, *plans().front(), saved, partsStages(),
                                                  window->document().getRocket(),
                                                  services().preferences()),
              std::vector<std::string>{});

    EXPECT_EQ(print(*window,
                    [this](const PrintDialog& dialog) {
                        prepare(dialog);
                        clickPreview(dialog);
                    }),
              DialogAfter::CLOSED);
    ASSERT_EQ(plans().size(), 2U);
    EXPECT_TRUE(isWritten(thePreview(), *window));
    EXPECT_EQ(Gui::Test::pagesDifferences(pagesOf(*plans().back(), *window), saved),
              std::vector<std::string>{});

    // Nothing was asked but the file, and the design is as it was.
    EXPECT_EQ(asked(), Kinds{"SAVE_FILE"});
    EXPECT_EQ(changes.count(), 0);
    EXPECT_TRUE(QtRocket::Test::printedDesignStateOf(window->document()) == before);
    EXPECT_EQ(window->windowTitle(), title);
}

INSTANTIATE_TEST_SUITE_P(Designs, PrintExitGoldenDesigns,
                         ::testing::ValuesIn(Gui::Test::printExitDesigns()),
                         Gui::Test::printExitDesignTestName);

/// The values of @p names that are there more than once.
[[nodiscard]] std::vector<std::string> repeated(std::vector<std::string> names)
{
    std::ranges::sort(names);
    std::vector<std::string> twice;
    for (std::size_t i = 1; i < names.size(); ++i)
    {
        if (names[i] == names[i - 1])
        {
            twice.push_back(names[i]);
        }
    }
    return twice;
}

// The suite's designs are read from the two manifests: a manifest that cannot be read, or that
// lost an example, would take its designs' tests with it.
TEST(PrintExitGoldenList, HoldsTheSixteenExamplesAndNoDesignTwice)
{
    const std::vector<PrintExitDesign> designs = Gui::Test::printExitDesigns();
    std::vector<std::string>           names;
    std::vector<std::string>           files;
    std::vector<std::string>           examples;
    for (const PrintExitDesign& design : designs)
    {
        names.push_back(design.name);
        files.push_back(design.design);
        // An example has everything: it is printed from the dialog as it opens.
        if (design.designReport && design.partsDetail && !design.templatesFile.empty())
        {
            examples.push_back(design.name);
        }
    }
    EXPECT_EQ(repeated(names), std::vector<std::string>{});
    EXPECT_EQ(repeated(files), std::vector<std::string>{});
    std::vector<std::string> expected;
    for (const QtRocket::Test::GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        expected.push_back(example.name);
    }
    EXPECT_EQ(expected.size(), 16U);
    std::ranges::sort(examples);
    std::ranges::sort(expected);
    EXPECT_EQ(examples, expected);
}

/// The design files of the family print-report's cases of the kind @p kind.
[[nodiscard]] std::set<std::string, std::less<>> reportDesigns(std::string_view kind)
{
    std::set<std::string, std::less<>> files;
    for (const PrintReportCase& reportCase : QtRocket::Test::printReportCases(kind))
    {
        files.insert(reportCase.design);
    }
    return files;
}

/// The files of the suite's designs that have @p part of the goldens.
template <class Part>
[[nodiscard]] std::set<std::string, std::less<>> designsWith(const Part& part)
{
    std::set<std::string, std::less<>> files;
    for (const PrintExitDesign& design : Gui::Test::printExitDesigns())
    {
        if (part(design))
        {
            files.insert(design.design);
        }
    }
    return files;
}

// A design whose cases are all on another paper, turned, of some stages or with presets would be
// left out of the suite, which prints every design one way: it needs a plain case.
TEST(PrintExitGoldenList, HoldsEveryDesignOfTheFamilies)
{
    EXPECT_EQ(designsWith([](const PrintExitDesign& design) { return design.designReport; }),
              reportDesigns(QtRocket::Test::kPrintReportDesignReport));
    EXPECT_EQ(designsWith([](const PrintExitDesign& design) { return design.partsDetail; }),
              reportDesigns(QtRocket::Test::kPrintReportPartsDetail));
    std::set<std::string, std::less<>> templates;
    for (const QtRocket::Test::PrintTemplatesDesign& design :
         QtRocket::Test::printTemplatesDesigns())
    {
        templates.insert(design.source);
    }
    EXPECT_EQ(
        designsWith([](const PrintExitDesign& design) { return !design.templatesFile.empty(); }),
        templates);
}

TEST(PrintExitGoldenList, HoldsTheDesignsPrintedWithoutAnUpdate)
{
    std::set<std::string, std::less<>> without;
    for (const PrintExitDesign& design : Gui::Test::printExitDesigns())
    {
        if (!design.updatesSimulations)
        {
            without.insert(design.name);
        }
    }
    EXPECT_EQ(without, Gui::Test::printedWithoutUpdate());
}

// ------------------------------------------------------------------ the figure and the paper

/// The tests of one print each, over "A simple model rocket" unless a test says otherwise.
class PrintExitGolden : public Gui::Test::PrintExitTest
{
protected:
    /// The file of "A simple model rocket" as the goldens name it.
    static constexpr std::string_view kDesign = "data/examples/A simple model rocket.ork";

    /// How the design report of the only print so far differs from the goldens' case of the
    /// example on an upright page of @p paper with its figure turned by @p rotation.
    [[nodiscard]] std::vector<std::string> reportDifferences(const MainWindow& window,
                                                             PaperSize paper, double rotation) const
    {
        const Plan                   plan     = thePlan();
        const PrintReportCase* const expected = Gui::Test::printReportCaseOf(
            QtRocket::Test::kPrintReportDesignReport, kDesign, paper, rotation, {});
        if (plan == nullptr || expected == nullptr)
        {
            return {"nothing to compare"};
        }
        return Gui::Test::printedReportDifferences(*plan, pagesOf(*plan, window),
                                                   PrintableKind::DESIGN_REPORT, *expected);
    }
};

TEST_F(PrintExitGolden, TheReportsFigureIsTurnedAsTheDesignViewIs)
{
    constexpr double  kQuarterTurn = std::numbers::pi / 2.0;
    const MainWindow* window       = openExample();
    ASSERT_NE(window, nullptr);
    ASSERT_EQ(Gui::Test::ScenarioInput::typeNumber(
                  *window->componentRocketPanel()->rotationControl().spinner(), "Rotation", "90"),
              "");
    const std::filesystem::path file = chooseFile("turned.pdf");
    EXPECT_EQ(printOnly(*window, {PrintableKind::DESIGN_REPORT}, clickSaveAsPdf),
              DialogAfter::CLOSED);
    const Plan plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(isWritten(file, *window));
    EXPECT_DOUBLE_EQ(
        plan->designReportFigure().transform(&DesignReportFigure::rotation).value_or(0.0),
        kQuarterTurn);
    EXPECT_EQ(reportDifferences(*window, PaperSize::LETTER, kQuarterTurn),
              std::vector<std::string>{});

    // The goldens hold no drawing of a turned figure: the one painted is not the one that is not
    // turned.
    PrintSelection selection;
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    const Result<TemplatePrintPlan> plain =
        PrintDesignInfo::planOf(window->document(), 0.0, services().preferences(), selection,
                                PrintSettings(PaperSize::LETTER));
    ASSERT_TRUE(plain.has_value()) << plain.error().toString();
    EXPECT_NE(Gui::Test::pagesDifferences(pagesOf(*plan, *window), pagesOf(*plain, *window)),
              std::vector<std::string>{});
}

/// "Settings" of @p dialog: chooses the paper size @p size in the dialog it opens and closes that.
void choosePaper(const PrintDialog& dialog, PaperSize size)
{
    const NextModalDialog choosing([size](QWidget& shown) {
        const auto* const settings = Gui::Test::printExitDialogOf<PrintSettingsDialog>(shown);
        if (settings == nullptr)
        {
            return;
        }
        // The box lists the sizes in their order.
        const auto place = std::ranges::find(kAllPaperSizes, size) - kAllPaperSizes.begin();
        EXPECT_EQ(Gui::Test::ScenarioInput::chooseComboItem(settings->sizeCombo(),
                                                            static_cast<int>(place), "Paper size"),
                  "");
        EXPECT_EQ(click(settings->closeButton(), "Close"), "");
    });
    EXPECT_EQ(click(dialog.settingsButton(), "Settings"), "");
}

TEST_F(PrintExitGolden, ThePaperIsTheOneOfTheSettingsDialog)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    const std::filesystem::path file = chooseFile("a4.pdf");
    EXPECT_EQ(printOnly(*window, {PrintableKind::DESIGN_REPORT},
                        [](const PrintDialog& dialog) {
                            choosePaper(dialog, PaperSize::A4);
                            clickSaveAsPdf(dialog);
                        }),
              DialogAfter::CLOSED);
    EXPECT_TRUE(isWritten(file, *window));
    EXPECT_EQ(reportDifferences(*window, PaperSize::A4, 0.0), std::vector<std::string>{});
    // Stored: the next dialog, in another window too, prints on it.
    EXPECT_EQ(
        PrintSettingsPreferences::load(services().preferences(), PaperSize::LETTER).getPaperSize(),
        PaperSize::A4);
}

// ---------------------------------------------------------------------- the Monte Carlo report

/// The cases of the family monte-carlo-report that print a case of the monte-carlo goldens.
[[nodiscard]] std::vector<MonteCarloReportCase> monteCarloCases()
{
    std::vector<MonteCarloReportCase> cases = QtRocket::Test::monteCarloReportCases();
    std::erase_if(cases, [](const MonteCarloReportCase& reportCase) {
        return reportCase.kind != QtRocket::Test::kMonteCarloReportMonteCarlo;
    });
    return cases;
}

class PrintExitGoldenMonteCarlo : public Gui::Test::PrintExitTest,
                                  public ::testing::WithParamInterface<MonteCarloReportCase>
{
protected:
    /// Opens the example of @p golden and puts OpenRocket's result of the case into its window's
    /// cache for the case's simulation, which it returns; null, with a test failure, without one.
    [[nodiscard]] std::shared_ptr<Simulation> openWithItsResult(
        const QtRocket::Test::GoldenMonteCarloCase& golden)
    {
        m_window = openExample(golden.example);
        if (m_window == nullptr)
        {
            return nullptr;
        }
        std::shared_ptr<Simulation> simulation =
            m_window->document().getSimulation(golden.simulationIndex);
        EXPECT_EQ(simulation->getName(), golden.simulationName);
        EXPECT_FALSE(simulation->getLandingDispersionSettings().has_value());
        m_result = std::make_shared<const MonteCarloResult>(golden.result());
        m_window->landingDispersionCache().put(simulation, m_result);
        return simulation;
    }

    /// In the question which simulations the report holds, @p options: "Configure..." of the
    /// simulation @p row, its cached analysis shown and its results closed, which chooses the
    /// result's own settings (one typed again could miss the cache), then OK.
    void chooseTheCachedResult(const MonteCarloReportOptionsDialog& options, int row) const
    {
        configure(*m_window, options, row,
                  [this](const LandingDispersionDialog& setup) { lookAtTheCachedResult(setup); });
        const std::shared_ptr<Simulation>& simulation = options.model().simulationAt(row);
        EXPECT_EQ(options.model().selectedSimulations(), std::vector{simulation});
        EXPECT_TRUE(simulation->getLandingDispersionSettings() == m_result->getSettings());
        takeWhatIsTicked(options);
    }

    /// How the pages of the only print so far differ from the case's
    /// (monteCarloReportPageDifference() with the plan's own charts).
    [[nodiscard]] std::vector<std::string> differencesFrom(
        const QtRocket::Test::MonteCarloReportCaseData& expected) const
    {
        const Plan plan = thePlan();
        if (plan == nullptr)
        {
            return {"no plan"};
        }
        const PaintedPages pages = pagesOf(*plan, *m_window);
        if (pages.size() != expected.pages.size())
        {
            return {std::to_string(pages.size()) + " pages"};
        }
        std::vector<std::string> differences;
        for (std::size_t i = 0; i < pages.size(); ++i)
        {
            if (const std::string difference = Gui::Test::monteCarloReportPageDifference(
                    pages[i], expected.pages[i], plan->monteCarloCharts(), expected.chartRecords);
                !difference.empty())
            {
                differences.push_back("page " + std::to_string(i + 1) + ": " + difference);
            }
        }
        return differences;
    }

    [[nodiscard]] const MainWindow& window() const noexcept { return *m_window; }

private:
    /// "Plot cached analysis" of @p setup, which shows the result in the cache, and Close there.
    void lookAtTheCachedResult(const LandingDispersionDialog& setup) const
    {
        EXPECT_EQ(click(setup.plotCachedButton(), "Plot cached analysis"), "");
        const auto* const results =
            Gui::Test::printExitDialogOver<LandingDispersionResultsDialog>(*m_window);
        ASSERT_NE(results, nullptr);
        EXPECT_EQ(&results->monteCarloResult(), m_result.get());
        EXPECT_EQ(click(results->closeButton(), "Close"), "");
    }

    MainWindow*                             m_window{nullptr};
    std::shared_ptr<const MonteCarloResult> m_result;
};

TEST_P(PrintExitGoldenMonteCarlo, PrintsOpenRocketsOwnResultAsItsReport)
{
    const Result<QtRocket::Test::GoldenMonteCarloCase> golden =
        QtRocket::Test::loadGoldenMonteCarloCase(GetParam().name);
    ASSERT_TRUE(golden.has_value()) << golden.error().toString();
    const Result<QtRocket::Test::MonteCarloReportCaseData>& expected =
        QtRocket::Test::loadMonteCarloReportCase(GetParam());
    ASSERT_TRUE(expected.has_value()) << expected.error().toString();
    ASSERT_NE(openWithItsResult(*golden), nullptr);

    const std::filesystem::path file = chooseFile("report.pdf");
    EXPECT_EQ(
        printOnly(window(), {PrintableKind::MONTE_CARLO_REPORT},
                  clickSaveAndChoose([this, &golden](const MonteCarloReportOptionsDialog& options) {
                      chooseTheCachedResult(options, static_cast<int>(golden->simulationIndex));
                  })),
        DialogAfter::CLOSED);
    // No run was asked for: the result was there.
    EXPECT_EQ(asked(), Kinds{"SAVE_FILE"});
    EXPECT_TRUE(isWritten(file, window()));
    EXPECT_EQ(differencesFrom(*expected), std::vector<std::string>{});
    EXPECT_TRUE(executor().submittedJobs().empty());
    EXPECT_EQ(window().backgroundRunPauses(), 0);
}

INSTANTIATE_TEST_SUITE_P(Cases, PrintExitGoldenMonteCarlo, ::testing::ValuesIn(monteCarloCases()),
                         QtRocket::Test::monteCarloReportCaseTestName);

TEST(PrintExitGoldenList, HoldsTheCasesOfTheMonteCarloGoldens)
{
    const auto& manifest = QtRocket::Test::goldenMonteCarloManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    std::set<std::string> expected;
    for (const QtRocket::Test::GoldenMonteCarloCaseEntry& entry : manifest->cases)
    {
        expected.insert(entry.name);
    }
    std::set<std::string> cases;
    for (const MonteCarloReportCase& reportCase : monteCarloCases())
    {
        cases.insert(reportCase.name);
    }
    EXPECT_EQ(cases, expected);
}

/// What the ways out of the Monte Carlo report's questions share: the report alone is ticked, over
/// the simulation #1 of "A simple model rocket".
class PrintExitGoldenMonteCarloFlow : public Gui::Test::PrintExitTest
{
protected:
    /// The runs the setup dialog is given.
    static constexpr int kRuns = 5;

    [[nodiscard]] static std::vector<PrintableKind> report()
    {
        return {PrintableKind::MONTE_CARLO_REPORT};
    }

    /// The choice of #1 of @p window's design with @p runs runs, set in the setup dialog and kept
    /// with Close.
    [[nodiscard]] static ChoiceSteps chooseTheFirst(const MainWindow& window, int runs = kRuns)
    {
        return [&window, runs](const MonteCarloReportOptionsDialog& options) {
            configureRuns(window, options, 0, runs);
            takeWhatIsTicked(options);
        };
    }

    /// The question about the missing result of #1 of @p window's design, of @p runs runs.
    [[nodiscard]] static UserPrompts::MonteCarloRunsRequest missingFirst(const MainWindow& window,
                                                                         int runs = kRuns)
    {
        return {.simulations = {firstName(window)}, .dispersedRuns = runs};
    }

    /// The name of #1 of @p window's design.
    [[nodiscard]] static QString firstName(const MainWindow& window)
    {
        return QtStrings::fromUtf8(window.document().getSimulation(0)->getName());
    }

    /// The run dialog's steps: every trajectory flown, their number put into @p flown.
    [[nodiscard]] RunSteps flyThemInto(std::size_t& flown) const
    {
        return [this, &flown](const MonteCarloReportRunDialog& /*run*/) { flown = flyThemAll(); };
    }

    /// Two trajectories of the run dialog's analysis flown: it is in its middle.
    void flyTwo() const
    {
        // An analysis starts in a turn of the event loop of its own.
        QCoreApplication::processEvents();
        EXPECT_TRUE(executor().runNext());
        EXPECT_TRUE(executor().runNext());
    }

    /// The run dialog's steps: its analysis cancelled in its middle. The trajectories that are out
    /// come back, and the dialog closes.
    [[nodiscard]] RunSteps cancelInTheMiddle() const
    {
        return [this](const MonteCarloReportRunDialog& run) {
            flyTwo();
            EXPECT_EQ(click(run.cancelButton(), "Cancel"), "");
            executor().runAll();
        };
    }

    /// The run dialog's steps: @p window closed in the middle of its analysis.
    [[nodiscard]] RunSteps closeInTheMiddle(MainWindow& window)
    {
        return [this, &window](const MonteCarloReportRunDialog& /*run*/) {
            flyTwo();
            close(window);
            executor().runAll();
        };
    }

    /// Expects the only print so far to hold each of @p there and none of @p absent among its
    /// reports' texts, and charts as @p charts says.
    void expectTheReport(const std::vector<std::string>& there,
                         const std::vector<std::string>& absent, bool charts) const
    {
        const Plan plan = thePlan();
        if (plan == nullptr)
        {
            return;
        }
        EXPECT_EQ(!plan->monteCarloCharts().empty(), charts);
        const std::vector<std::string> texts = Gui::Test::reportTextsOn(*plan);
        for (const std::string& part : there)
        {
            EXPECT_TRUE(holdsText(texts, part)) << part;
        }
        for (const std::string& part : absent)
        {
            EXPECT_FALSE(holdsText(texts, part)) << part;
        }
    }
};

TEST_F(PrintExitGoldenMonteCarloFlow, AMissingAnalysisIsRunAndPrinted)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    std::size_t flown = 0;
    runTheAnalyses(flyThemInto(flown));
    const std::filesystem::path file = chooseFile("report.pdf");
    EXPECT_EQ(printOnly(*window, report(), clickSaveAndChoose(chooseTheFirst(*window))),
              DialogAfter::CLOSED);
    EXPECT_EQ(asked(), (Kinds{"MONTE_CARLO_RUNS", "SAVE_FILE"}));
    EXPECT_EQ(script().monteCarloRunsRequests(), std::vector{missingFirst(*window)});
    // The nominal trajectory and the runs.
    EXPECT_EQ(flown, std::size_t{kRuns} + 1U);
    EXPECT_TRUE(isWritten(file, *window));
    EXPECT_EQ(window->backgroundRunPauses(), 0);
    // The structure alone: what the runs gave is another thing on each machine.
    expectTheReport({QtStrings::toUtf8(firstName(*window))}, {std::string(kOmitted)}, true);
    EXPECT_GT(plans().front()->getPageCount(), 1U);
}

TEST_F(PrintExitGoldenMonteCarloFlow, TheChoiceOfTheSimulationsCancelled)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    script().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    expectAWayOut(*window, report(),
                  clickSaveAndChoose([](const MonteCarloReportOptionsDialog& options) {
                      EXPECT_EQ(click(options.cancelButton(), "Cancel"), "");
                  }),
                  clickSaveAndChoose(chooseTheFirst(*window)));
    EXPECT_EQ(asked(), (Kinds{"MONTE_CARLO_RUNS", "SAVE_FILE"}));
}

TEST_F(PrintExitGoldenMonteCarloFlow, NoSimulationChosen)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    script().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    // None has settings, so none is ticked when the question opens.
    expectAWayOut(*window, report(), clickSaveAndChoose(takeWhatIsTicked),
                  clickSaveAndChoose(chooseTheFirst(*window)));
    EXPECT_EQ(asked(), (Kinds{"MESSAGE", "MONTE_CARLO_RUNS", "SAVE_FILE"}));
    EXPECT_EQ(messageAt(0),
              (QStringList{
                  QStringLiteral("No simulations selected"), QStringLiteral("WARNING"),
                  QStringLiteral(
                      "Select at least one configured simulation for the Monte Carlo report.")}));
}

TEST_F(PrintExitGoldenMonteCarloFlow, TheMissingResultsCancelledThenSkipped)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    script().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::CANCEL);
    script().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    expectAWayOut(*window, report(), clickSaveAndChoose(chooseTheFirst(*window)),
                  clickSaveAndChoose(takeWhatIsTicked));
    EXPECT_EQ(asked(), (Kinds{"MONTE_CARLO_RUNS", "MONTE_CARLO_RUNS", "SAVE_FILE"}));
    EXPECT_EQ(script().monteCarloRunsRequests(),
              (std::vector{missingFirst(*window), missingFirst(*window)}));
    // Skipped: a page that lists the simulation.
    expectTheReport({std::string(kOmitted), QtStrings::toUtf8(firstName(*window))}, {}, false);
    EXPECT_EQ(plans().front()->getPageCount(), 1U);
    EXPECT_TRUE(executor().submittedJobs().empty());
}

TEST_F(PrintExitGoldenMonteCarloFlow, TheRunCancelledInItsMiddle)
{
    MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    runTheAnalyses(cancelInTheMiddle());
    script().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    expectAWayOut(*window, report(), clickSaveAndChoose(chooseTheFirst(*window)),
                  clickSaveAndChoose(takeWhatIsTicked));
    EXPECT_EQ(asked(), (Kinds{"MONTE_CARLO_RUNS", "MONTE_CARLO_RUNS", "SAVE_FILE"}));
    // Nothing of an analysis that was cancelled is kept.
    const Simulation& simulation = *window->document().getSimulation(0);
    EXPECT_EQ(
        window->landingDispersionCache().get(simulation, simulation.getLandingDispersionSettings()),
        nullptr);
}

TEST_F(PrintExitGoldenMonteCarloFlow, TheWindowClosedUnderTheRunDialog)
{
    MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    runTheAnalyses(closeInTheMiddle(*window));
    EXPECT_NE(printOnly(*window, report(), clickSaveAndChoose(chooseTheFirst(*window))),
              DialogAfter::CLOSED);
    EXPECT_EQ(asked(), Kinds{"MONTE_CARLO_RUNS"});
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(contentsOf(directory().path()).empty());
    EXPECT_TRUE(nothingRuns());
}

/// The lines of the message about the simulations @p names, each of which flies with Roll Control.
[[nodiscard]] QStringList rollControlRefused(const std::vector<std::string>& names)
{
    QStringList lines{QStringLiteral("Monte Carlo analysis failed"), QStringLiteral("ERROR")};
    for (const std::string& name : names)
    {
        lines.append(QtStrings::fromUtf8(name) +
                     QStringLiteral(": Landing-dispersion analysis cannot run extensions with "
                                    "possible external side effects: Roll Control. Disable them "
                                    "before starting the analysis."));
    }
    return lines;
}

TEST_F(PrintExitGoldenMonteCarloFlow, TheRollControlSimulationsAreToldAndLeftOut)
{
    // OpenRocket bug 244. "Simulation extensions" #2 and #3 fly with Roll Control, which an
    // analysis refuses; nothing of that design is flown: #1 has a result made by hand.
    MainWindow* const window = openExample("Simulation extensions.ork");
    ASSERT_NE(window, nullptr);
    const OpenRocketDocument&                     document = window->document();
    const std::shared_ptr<const MonteCarloResult> result =
        QtRocket::Test::handMadeResult(QtRocket::Test::handMadeLandingAt(10.0, 20.0),
                                       {QtRocket::Test::handMadeLandingAt(12.0, 18.0),
                                        QtRocket::Test::handMadeLandingAt(7.0, 25.0)},
                                       MonteCarloSettings::builder(2));
    document.getSimulation(0)->setLandingDispersionSettings(result->getSettings());
    window->landingDispersionCache().put(document.getSimulation(0), result);
    const std::filesystem::path file = chooseFile("report.pdf");
    EXPECT_EQ(printOnly(*window, report(),
                        clickSaveAndChoose([window](const MonteCarloReportOptionsDialog& options) {
                            configureRuns(*window, options, 1, kRuns);
                            configureRuns(*window, options, 2, kRuns);
                            takeWhatIsTicked(options);
                        })),
              DialogAfter::CLOSED);
    // Told before any run is asked for, and there is none to ask for.
    EXPECT_EQ(asked(), (Kinds{"MESSAGE", "SAVE_FILE"}));
    const std::string second = document.getSimulation(1)->getName();
    const std::string third  = document.getSimulation(2)->getName();
    EXPECT_EQ(messageAt(0), rollControlRefused({second, third}));
    EXPECT_TRUE(isWritten(file, *window));
    expectTheReport({document.getSimulation(0)->getName(), std::string(kOmitted), second, third},
                    {}, true);
    EXPECT_TRUE(executor().submittedJobs().empty());
}

// ------------------------------------------------------------------------ every other way out

TEST_F(PrintExitGolden, TheDialogCancelled)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(printOnly(*window, {PrintableKind::DESIGN_REPORT},
                        [](const PrintDialog& dialog) {
                            EXPECT_EQ(click(dialog.cancelButton(), "Cancel"), "");
                        }),
              DialogAfter::CLOSED);
    EXPECT_EQ(asked(), Kinds{});
    EXPECT_TRUE(leftAsItWas(*window, {}, 0));

    const std::filesystem::path file = chooseFile("afterwards.pdf");
    EXPECT_EQ(printOnly(*window, {PrintableKind::DESIGN_REPORT}, clickSaveAsPdf),
              DialogAfter::CLOSED);
    EXPECT_TRUE(isWritten(file, *window));
}

TEST_F(PrintExitGolden, TheFileQuestionCancelled)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    script().answerSaveFile(std::nullopt);
    expectAWayOut(*window, {PrintableKind::FIN_TEMPLATE}, clickSaveAsPdf, clickSaveAsPdf);
    EXPECT_EQ(asked(), (Kinds{"SAVE_FILE", "SAVE_FILE"}));
}

TEST_F(PrintExitGolden, AnExistingFileKept)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    ASSERT_EQ(directory().write("design.pdf", "kept"), directory().path() / "design.pdf");
    chooseFile("design.pdf");
    script().answerOverwrite(false);
    expectAWayOut(*window, {PrintableKind::FIN_TEMPLATE}, clickSaveAsPdf, clickSaveAsPdf);
    EXPECT_EQ(asked(), (Kinds{"SAVE_FILE", "OVERWRITE", "SAVE_FILE"}));
    EXPECT_EQ(contentsOf(directory().path())["design.pdf"], "kept");
}

TEST_F(PrintExitGolden, TheRunOfTheOutdatedSimulationsCancelled)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    QtRocket::Test::editAPart(window->document());
    chooseFile("design.pdf");
    script().answerRunSimulations({.cancelled = true, .allSuccessful = false});
    expectAWayOut(
        *window, {PrintableKind::DESIGN_REPORT}, clickSaveAsPdf, [](const PrintDialog& dialog) {
            // The report of the data there is.
            EXPECT_EQ(Gui::Test::ScenarioInput::setChecked(dialog.updateSimulationsCheckBox(),
                                                           false, "Update simulation data"),
                      "");
            clickSaveAsPdf(dialog);
        });
    EXPECT_EQ(asked(), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS", "SAVE_FILE"}));
}

TEST_F(PrintExitGolden, ADirectoryThatIsNotThere)
{
    // OpenRocket bug 250: told, where OpenRocket closes the dialog as if the file were written.
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    chooseFile(std::filesystem::path("missing") / "design.pdf");
    expectAWayOut(*window, {PrintableKind::FIN_TEMPLATE}, clickSaveAsPdf, clickSaveAsPdf, 1);
    ASSERT_EQ(asked(), (Kinds{"SAVE_FILE", "MESSAGE", "SAVE_FILE"}));
    const QStringList message = messageAt(1);
    ASSERT_EQ(message.size(), 4);
    EXPECT_EQ(message.first(3),
              (QStringList{QStringLiteral("Error writing file"), QStringLiteral("ERROR"),
                           QStringLiteral("An error occurred while writing to the file:")}));
    EXPECT_FALSE(message.back().isEmpty());
}

/// "Unable to open preview" with @p reasons and the advice to use "Save as PDF".
[[nodiscard]] QStringList previewFailed(const QStringList& reasons)
{
    return QStringList{QStringLiteral("Unable to open preview"), QStringLiteral("ERROR"),
                       QStringLiteral("Unable to open PDF preview.")} +
           reasons + QStringList{QStringLiteral("Please use the \"Save as PDF\" option instead.")};
}

TEST_F(PrintExitGolden, AViewerThatDoesNotStart)
{
    // OpenRocket bug 252: the file of the failed preview goes.
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    services().launcher().setSucceeds(false);
    expectAWayOut(*window, {PrintableKind::FIN_TEMPLATE}, clickPreview, clickSaveAsPdf, 1);
    EXPECT_EQ(asked(), (Kinds{"MESSAGE", "SAVE_FILE"}));
    EXPECT_EQ(messageAt(0), previewFailed({}));
    EXPECT_EQ(services().launcher().openedUrls().size(), 1U);
    const std::filesystem::path temporary =
        services().temporaryFiles().directory().value_or(std::filesystem::path());
    EXPECT_TRUE(std::filesystem::is_directory(temporary));
    EXPECT_TRUE(contentsOf(temporary).empty());
}

TEST_F(PrintExitGolden, NoTemporaryFile)
{
    const MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    // A file is where the directory of QtRocket's temporary files was.
    ASSERT_TRUE(services().temporaryFiles().createFile(QStringLiteral("x"), {}).has_value());
    const std::filesystem::path place =
        services().temporaryFiles().directory().value_or(std::filesystem::path());
    std::filesystem::remove_all(place);
    ASSERT_TRUE(writeTextFile(place, "").has_value());
    expectAWayOut(*window, {PrintableKind::FIN_TEMPLATE}, clickPreview, clickSaveAsPdf, 1);
    EXPECT_EQ(asked(), (Kinds{"MESSAGE", "SAVE_FILE"}));
    EXPECT_EQ(messageAt(0),
              previewFailed({QStringLiteral("Cannot create temporary file QtRocket-.pdf")}));
    EXPECT_TRUE(services().launcher().launches().empty());
    EXPECT_TRUE(std::filesystem::remove(place));
}

TEST_F(PrintExitGolden, TheWindowClosedUnderTheFileQuestion)
{
    MainWindow* const window = openExample();
    ASSERT_NE(window, nullptr);
    chooseFile("design.pdf");
    services().prompts().actDuringTheFileQuestion([this, window] { close(*window); });
    EXPECT_NE(printOnly(*window, {PrintableKind::DESIGN_REPORT}, clickSaveAsPdf),
              DialogAfter::CLOSED);
    EXPECT_EQ(asked(), Kinds{"SAVE_FILE"});
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(contentsOf(directory().path()).empty());
    EXPECT_TRUE(nothingRuns());
}

}  // namespace

}  // namespace QtRocket::Gui
