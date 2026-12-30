#include "exit/PrintExitSupport.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportRunDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/PrintRequests.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "figure/RecordingPaintDevice.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "motor/TestMotorDatabase.h"
#include "print/DesignReportTestSupport.h"
#include "print/PdfReadback.h"
#include "print/PrintPageChecks.h"
#include "print/PrintReportGoldens.h"
#include "print/PrintTemplatesGoldens.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::PrintReportCase;
using QtRocket::Test::PrintReportCaseData;
using QtRocket::Test::PrintTemplatesDesign;

using Lines = std::vector<std::string>;

/// Ticks the kinds @p kinds of the tree below @p parent, as clicks on their boxes do.
void tickBelow(PrintTreeModel& model, const QModelIndex& parent,
               const std::vector<PrintableKind>& kinds)
{
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        const QModelIndex                  index = model.index(row, 0, parent);
        const std::optional<PrintableKind> kind  = model.kindOf(index);
        if (!kind.has_value())
        {
            tickBelow(model, index, kinds);
        }
        else if (std::ranges::find(kinds, *kind) != kinds.end())
        {
            EXPECT_TRUE(model.setData(index, static_cast<int>(Qt::Checked), Qt::CheckStateRole));
        }
    }
}

/// Whether @p reportCase is a design's report as the dialog prints it when nothing is changed in
/// the design view or in the settings: on an upright Letter page, the figure not turned, the
/// design loaded without component presets.
[[nodiscard]] bool isPlainCase(const PrintReportCase& reportCase)
{
    return reportCase.paper == PaperSize::LETTER &&
           reportCase.orientation == PaperOrientation::PORTRAIT && reportCase.rotation == 0.0 &&
           !reportCase.examplePresets;
}

/// The design of the file @p design among @p designs, added with the name @p name and the file
/// @p file when it is not there.
[[nodiscard]] PrintExitDesign& designOf(std::vector<PrintExitDesign>& designs,
                                        const std::string& design, const std::string& name,
                                        std::filesystem::path file)
{
    const auto found = std::ranges::find(designs, design, &PrintExitDesign::design);
    if (found != designs.end())
    {
        return *found;
    }
    designs.push_back({.name               = name,
                       .design             = design,
                       .file               = std::move(file),
                       .templatesFile      = {},
                       .updatesSimulations = !printedWithoutUpdate().contains(name)});
    return designs.back();
}

/// Whether @p kind is one of the three reports.
[[nodiscard]] bool isReport(PrintableKind kind)
{
    return kind == PrintableKind::DESIGN_REPORT || kind == PrintableKind::MONTE_CARLO_REPORT ||
           kind == PrintableKind::PARTS_DETAIL;
}

/// A page of a section: its place among the plan's pages, and what it is.
struct SectionPage
{
    std::size_t                    place{0};
    const TemplatePrintPlan::Page* page{nullptr};
};

/// The pages of the sections of @p plan that @p chosen says, in their order.
[[nodiscard]] std::vector<SectionPage> pagesOfSections(
    const TemplatePrintPlan&                                      plan,
    const std::function<bool(const TemplatePrintPlan::Section&)>& chosen)
{
    std::vector<SectionPage> pages;
    std::size_t              place = 0;
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        const bool wanted = chosen(section);
        for (const TemplatePrintPlan::Page& page : section.pages)
        {
            if (wanted)
            {
                pages.push_back({.place = place, .page = &page});
            }
            ++place;
        }
    }
    return pages;
}

/// The items of @p plan's sections, by the names of their kinds, "page-fit" for the last one's.
[[nodiscard]] Lines sectionNames(const TemplatePrintPlan& plan)
{
    Lines names;
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        names.emplace_back(section.item.has_value() ? printableKindName(*section.item)
                                                    : std::string_view("page-fit"));
    }
    return names;
}

/// The layout of the design file @p file of print-templates on an upright Letter page; an empty
/// value, with a test failure, without one.
[[nodiscard]] nlohmann::json letterLayoutOf(const std::string& file)
{
    const Result<nlohmann::json> design = QtRocket::Test::loadPrintTemplatesFile(file);
    if (!design.has_value())
    {
        ADD_FAILURE() << design.error().toString();
        return {};
    }
    for (const nlohmann::json& layout : design->value("layouts", nlohmann::json::array()))
    {
        if (layout.value("paper", "") == "LETTER" && layout.value("orientation", "") == "PORTRAIT")
        {
            return layout;
        }
    }
    ADD_FAILURE() << file << " has no layout on an upright Letter page";
    return {};
}

/// How the template pages of @p plan, painted among @p pages, differ from those of the layout of
/// the design file @p file (printedDesignDifferences()).
[[nodiscard]] Lines printedTemplatesDifferences(const TemplatePrintPlan& plan,
                                                const PaintedPages& pages, const std::string& file,
                                                const Rocket&      rocket,
                                                const Preferences& preferences)
{
    const nlohmann::json            layout = letterLayoutOf(file);
    const Result<TemplatePrintPlan> golden = QtRocket::Test::printTemplatesPlan(rocket, layout);
    if (!golden.has_value())
    {
        return {golden.error().toString()};
    }
    const PaintedPages             expected = paintPlan(*golden, rocket, preferences);
    const std::vector<SectionPage> printed =
        pagesOfSections(plan, [](const TemplatePrintPlan::Section& section) {
            return !section.item.has_value() || !isReport(*section.item);
        });
    if (std::cmp_not_equal(printed.size(), layout.value("pageCount", -1)) ||
        printed.size() != expected.size())
    {
        return {std::format("{} pages of templates, not {}", printed.size(), expected.size())};
    }
    Lines differences;
    for (std::size_t i = 0; i < printed.size(); ++i)
    {
        const std::vector<RecordedPaint>& records = pages.at(printed[i].place);
        if (const std::string difference = firstRecordDifference(records, expected[i]);
            !difference.empty())
        {
            differences.push_back(std::format("page {} of the templates: {}", i + 1, difference));
        }
        if (const std::string difference = templatePageDifference(records, plan, *printed[i].page);
            !difference.empty())
        {
            differences.push_back(
                std::format("page {} of the templates against its plan: {}", i + 1, difference));
        }
    }
    return differences;
}

/// printedReportDifferences() from the family's case of @p design on an upright Letter page.
[[nodiscard]] Lines plainReportDifferences(const PrintExitDesign&   design,
                                           const TemplatePrintPlan& plan, const PaintedPages& pages,
                                           PrintableKind kind, const std::set<int>& stages)
{
    const PrintReportCase* const expected = printReportCaseOf(
        kind == PrintableKind::PARTS_DETAIL ? QtRocket::Test::kPrintReportPartsDetail
                                            : QtRocket::Test::kPrintReportDesignReport,
        design.design, PaperSize::LETTER, 0.0, stages);
    return expected == nullptr ? Lines{} : printedReportDifferences(plan, pages, kind, *expected);
}

}  // namespace

// ----------------------------------------------------------------------------- the designs

std::vector<PrintableKind> PrintExitDesign::kinds() const
{
    std::vector<PrintableKind> ticked;
    for (const PrintableKind kind : kAllPrintableKinds)
    {
        const bool has = (kind == PrintableKind::DESIGN_REPORT && designReport) ||
                         (kind == PrintableKind::PARTS_DETAIL && partsDetail) ||
                         (!isReport(kind) && !templatesFile.empty());
        if (has)
        {
            ticked.push_back(kind);
        }
    }
    return ticked;
}

const std::set<std::string, std::less<>>& printedWithoutUpdate()
{
    static const std::set<std::string, std::less<>> kNames{
        "report-brackets", "report-many-configurations", "report-many-motors", "report-no-data",
        "report-no-motors"};
    return kNames;
}

std::vector<PrintExitDesign> printExitDesigns()
{
    std::vector<PrintExitDesign> designs;
    for (const std::string_view kind :
         {QtRocket::Test::kPrintReportDesignReport, QtRocket::Test::kPrintReportPartsDetail})
    {
        for (const PrintReportCase& reportCase : QtRocket::Test::printReportCases(kind))
        {
            // A design's first case has the design's name; the others print it another way.
            if (!isPlainCase(reportCase))
            {
                continue;
            }
            PrintExitDesign& design = designOf(designs, reportCase.design, reportCase.name,
                                               QtRocket::Test::printReportDesignPath(reportCase));
            (kind == QtRocket::Test::kPrintReportPartsDetail ? design.partsDetail
                                                             : design.designReport) = true;
        }
    }
    for (const PrintTemplatesDesign& templates : QtRocket::Test::printTemplatesDesigns())
    {
        designOf(designs, templates.source, templates.name,
                 QtRocket::Test::printTemplatesDesignPath(templates))
            .templatesFile = templates.file;
    }
    return designs;
}

std::string printExitDesignTestName(const ::testing::TestParamInfo<PrintExitDesign>& info)
{
    std::string name = info.param.name;
    std::ranges::replace(name, '-', '_');
    return name;
}

// ---------------------------------------------------------------------------- the services

std::optional<UserPrompts::SaveFileAnswer> PrintExitPrompts::askSaveFile(
    QWidget* parent, const SaveFileRequest& request)
{
    std::optional<SaveFileAnswer> answer = delegate().askSaveFile(parent, request);
    if (m_duringTheFile)
    {
        std::exchange(m_duringTheFile, {})();
    }
    return answer;
}

UserPrompts::MonteCarloRunsChoice PrintExitPrompts::askMonteCarloRuns(
    QWidget* parent, const MonteCarloRunsRequest& request)
{
    const MonteCarloRunsChoice choice = delegate().askMonteCarloRuns(parent, request);
    if (m_duringTheRuns)
    {
        std::exchange(m_duringTheRuns, {})();
    }
    return choice;
}

PrintServices::PrintServices()
  : m_environment(QtRocket::Test::DesignFileEnvironment::Presets::NONE,
                  QtRocket::Test::bundledMotorDatabase()),
    m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
               m_environment.presets(), m_environment.context(), m_prompts)
{
    addBuiltinMaterials(m_materials);
    preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
    preferences().setMotorNameColumn(true);
    m_services.setSimulationExecutor(&m_executor);
    m_services.setTemporaryFiles(&m_temporaryFiles);
    m_services.setExternalLauncher(&m_launcher);
    m_services.setSimulationDialogs(&m_simulationDialogs);
}

InMemoryPreferences& PrintServices::preferences() noexcept
{
    return m_environment.preferences();
}

// ------------------------------------------------------------------------------- the pages

PaintedPages paintPlan(const TemplatePrintPlan& plan, const Rocket& rocket,
                       const Preferences& preferences)
{
    const PdfFonts* const fonts = printedFonts();
    if (fonts == nullptr)
    {
        return {};
    }
    const PrintPagePainter painter(*fonts, PrintPagePainter::picturesOf(plan, rocket, preferences));
    return paintedPages(plan, painter);
}

std::vector<std::string> pagesDifferences(const PaintedPages& pages, const PaintedPages& expected)
{
    if (pages.size() != expected.size())
    {
        return {std::format("{} pages, not {}", pages.size(), expected.size())};
    }
    Lines differences;
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        if (const std::string difference = firstRecordDifference(pages[i], expected[i]);
            !difference.empty())
        {
            differences.push_back(std::format("page {}: {}", i + 1, difference));
        }
    }
    return differences;
}

const PrintReportCase* printReportCaseOf(std::string_view kind, std::string_view design,
                                         PaperSize paper, double rotation,
                                         const std::set<int>& stages)
{
    // The golden's angle is pi/2 as Java prints it: the double itself.
    constexpr double                          kAngleTolerance = 1e-12;
    static const std::vector<PrintReportCase> kCases          = [] {
        std::vector<PrintReportCase> cases =
            QtRocket::Test::printReportCases(QtRocket::Test::kPrintReportDesignReport);
        std::ranges::move(QtRocket::Test::printReportCases(QtRocket::Test::kPrintReportPartsDetail),
                          std::back_inserter(cases));
        return cases;
    }();
    const auto found = std::ranges::find_if(kCases, [&](const PrintReportCase& reportCase) {
        return reportCase.kind == kind && reportCase.design == design &&
               reportCase.paper == paper && reportCase.orientation == PaperOrientation::PORTRAIT &&
               std::abs(reportCase.rotation - rotation) <= kAngleTolerance &&
               !reportCase.examplePresets && std::ranges::equal(reportCase.stages, stages);
    });
    if (found == kCases.end())
    {
        ADD_FAILURE() << "print-report has no " << kind << " of " << design << " with "
                      << stages.size() << " stages";
        return nullptr;
    }
    return &*found;
}

std::vector<std::string> printedReportDifferences(const TemplatePrintPlan& plan,
                                                  const PaintedPages& pages, PrintableKind kind,
                                                  const PrintReportCase& expected)
{
    const Result<PrintReportCaseData>& golden = QtRocket::Test::loadPrintReportCase(expected);
    if (!golden.has_value())
    {
        return {golden.error().toString()};
    }
    const std::vector<SectionPage> printed = pagesOfSections(
        plan, [kind](const TemplatePrintPlan::Section& section) { return section.item == kind; });
    if (printed.size() != golden->pages.size())
    {
        return {std::format("{}: {} pages, not {}", expected.file, printed.size(),
                            golden->pages.size())};
    }
    Lines differences;
    for (std::size_t i = 0; i < printed.size(); ++i)
    {
        const std::string difference =
            reportPageDifference(pages.at(printed[i].place), golden->pages[i],
                                 golden->figure.has_value() ? &*golden->figure : nullptr);
        if (!difference.empty())
        {
            differences.push_back(std::format("{}, page {}: {}", expected.file, i + 1, difference));
        }
    }
    return differences;
}

std::vector<std::string> printedDesignDifferences(
    const PrintExitDesign& design, const TemplatePrintPlan& plan, const PaintedPages& pages,
    const std::set<int>& partsStages, const Rocket& rocket, const Preferences& preferences)
{
    Lines expectedSections;
    for (const PrintableKind kind : design.kinds())
    {
        expectedSections.emplace_back(printableKindName(kind));
    }
    expectedSections.emplace_back("page-fit");
    if (sectionNames(plan) != expectedSections)
    {
        return {"other sections: " + ::testing::PrintToString(sectionNames(plan))};
    }
    if (pages.size() != plan.getPageCount())
    {
        return {std::format("{} painted pages of {}", pages.size(), plan.getPageCount())};
    }
    Lines differences;
    if (design.designReport)
    {
        std::ranges::move(
            plainReportDifferences(design, plan, pages, PrintableKind::DESIGN_REPORT, {}),
            std::back_inserter(differences));
    }
    if (design.partsDetail)
    {
        std::ranges::move(
            plainReportDifferences(design, plan, pages, PrintableKind::PARTS_DETAIL, partsStages),
            std::back_inserter(differences));
    }
    if (!design.templatesFile.empty())
    {
        std::ranges::move(
            printedTemplatesDifferences(plan, pages, design.templatesFile, rocket, preferences),
            std::back_inserter(differences));
    }
    return differences;
}

std::string pdfDifference(const std::filesystem::path& file, const TemplatePrintPlan& plan,
                          const QString& title)
{
    const Result<std::vector<std::byte>> bytes = readFile(file);
    if (!bytes.has_value())
    {
        return bytes.error().toString();
    }
    const Result<PdfReadback> pdf = PdfReadback::read(*bytes);
    if (!pdf.has_value())
    {
        return pdf.error().toString();
    }
    if (pdf->title() != title)
    {
        return "the title " + QtStrings::toUtf8(pdf->title());
    }
    // A plan without a page gives a blank one.
    const std::size_t pages = std::max<std::size_t>(plan.getPageCount(), 1);
    if (std::cmp_not_equal(pdf->pageCount(), pages))
    {
        return std::format("{} pages, not {}", pdf->pageCount(), pages);
    }
    const PageSize&        size = plan.getPageSize();
    const PdfReadback::Box expected{0.0, 0.0, static_cast<double>(size.width),
                                    static_cast<double>(size.height)};
    for (int page = 0; page < pdf->pageCount(); ++page)
    {
        if (pdf->mediaBox(page) != expected)
        {
            return std::format("page {} has another size", page + 1);
        }
    }
    return {};
}

std::vector<std::string> reportTextsOn(const TemplatePrintPlan& plan)
{
    Lines texts;
    for (const TemplatePrintPlan::Page* const page : plan.getPages())
    {
        std::ranges::move(
            QtRocket::Test::designReportTextsOf(std::span<const PrintItem>{page->items}),
            std::back_inserter(texts));
    }
    return texts;
}

// ----------------------------------------------------------------------------- the fixture

void PrintExitTest::SetUp()
{
    GuiTest::SetUp();
    m_services = std::make_unique<PrintServices>();
    m_windows  = std::make_unique<OpenDesignWindows>(m_services->services());
    // As ApplicationSession makes it: before any window opens.
    m_requests = std::make_unique<PrintRequests>(
        m_windows->windows(),
        [] { return PrintSettingsPreferences::PaperEnvironment{.papersize = "letter"}; },
        [this](const Plan& plan) { m_plans.push_back(plan); });
}

void PrintExitTest::TearDown()
{
    // The requests go before the windows they answer, the windows (with their documents and
    // dialogs) before the services.
    m_requests = nullptr;
    m_windows  = nullptr;
    m_services = nullptr;
    GuiTest::TearDown();
}

MainWindow* PrintExitTest::open(const std::filesystem::path& file)
{
    MainWindow* const window = m_windows->openThroughFileOpen(file, script());
    // What follows is the test's own.
    m_askedBefore = script().prompts().size();
    return window;
}

MainWindow* PrintExitTest::openExample(std::string_view file)
{
    const QtRocket::Test::GoldenExample* const example = QtRocket::Test::findGoldenExample(file);
    if (example == nullptr)
    {
        ADD_FAILURE() << file << ": no such example";
        return nullptr;
    }
    return open(example->original);
}

void PrintExitTest::close(MainWindow& window)
{
    window.document().setSaved(true);
    EXPECT_TRUE(m_windows->windows().close(window));
}

PrintExitTest::DialogAfter PrintExitTest::print(const MainWindow& window, const DialogSteps& user)
{
    auto                  after = DialogAfter::GONE;
    const NextModalDialog acting([&user, &after](QWidget& shown) {
        auto* const dialog = printExitDialogOf<PrintDialog>(shown);
        if (dialog == nullptr)
        {
            return;
        }
        const QPointer<PrintDialog> alive(dialog);
        user(*dialog);
        if (alive.isNull())
        {
            return;
        }
        after = dialog->isVisible() ? DialogAfter::OPEN : DialogAfter::CLOSED;
        dialog->cancelButton().click();
    });
    // The dialog opens a turn of the event loop after the item was chosen: in the events
    // triggerAction() delivers, which so returns when it has closed.
    EXPECT_EQ(
        ScenarioInput::triggerAction(window.menus().printAction(), "File > Print design info..."),
        "");
    EXPECT_TRUE(acting.acted());
    return after;
}

PrintExitTest::DialogAfter PrintExitTest::printOnly(const MainWindow&                 window,
                                                    const std::vector<PrintableKind>& kinds,
                                                    const DialogSteps&                save)
{
    return print(window, [&kinds, &save](PrintDialog& dialog) {
        tickOnly(dialog, kinds);
        save(dialog);
    });
}

void PrintExitTest::tickOnly(const PrintDialog& dialog, const std::vector<PrintableKind>& kinds)
{
    PrintTreeModel& model = dialog.shownModel();
    EXPECT_TRUE(
        model.setData(model.index(0, 0), static_cast<int>(Qt::Unchecked), Qt::CheckStateRole));
    tickBelow(model, QModelIndex(), kinds);
    EXPECT_TRUE(tickedKinds(dialog) == kinds);
}

std::vector<PrintableKind> PrintExitTest::tickedKinds(const PrintDialog& dialog)
{
    std::vector<PrintableKind> kinds;
    for (const PrintSelection::Entry& entry : dialog.shownModel().selection().entries())
    {
        kinds.push_back(entry.kind);
    }
    return kinds;
}

void PrintExitTest::clickSaveAsPdf(const PrintDialog& dialog)
{
    EXPECT_EQ(ScenarioInput::click(dialog.saveAsPdfButton(), "Save as PDF"), "");
}

void PrintExitTest::clickPreview(const PrintDialog& dialog)
{
    EXPECT_EQ(ScenarioInput::click(dialog.previewButton(), "Preview & Print"), "");
}

PrintExitTest::DialogSteps PrintExitTest::clickSaveAndChoose(ChoiceSteps choose)
{
    return [choose = std::move(choose)](const PrintDialog& dialog) {
        const NextModalDialog question([&choose](QWidget& shown) {
            if (auto* const options = printExitDialogOf<MonteCarloReportOptionsDialog>(shown);
                options != nullptr)
            {
                choose(*options);
            }
        });
        clickSaveAsPdf(dialog);
    };
}

void PrintExitTest::takeWhatIsTicked(const MonteCarloReportOptionsDialog& options)
{
    EXPECT_EQ(ScenarioInput::click(options.okButton(), "OK"), "");
}

void PrintExitTest::configure(const MainWindow&                    window,
                              const MonteCarloReportOptionsDialog& options, int row,
                              const SetupSteps& steps)
{
    options.table().selectRow(row);
    EXPECT_EQ(ScenarioInput::click(options.configureButton(), "Configure..."), "");
    // A child of the window, and one turn of the event loop later.
    const auto* const setup = printExitDialogOver<LandingDispersionDialog>(window);
    ASSERT_NE(setup, nullptr);
    steps(*setup);
    ScenarioInput::settleAndDelete();
    EXPECT_EQ(window.findChild<LandingDispersionDialog*>(QString(), Qt::FindDirectChildrenOnly),
              nullptr);
}

void PrintExitTest::configureRuns(const MainWindow&                    window,
                                  const MonteCarloReportOptionsDialog& options, int row, int runs)
{
    configure(window, options, row, [runs](const LandingDispersionDialog& setup) {
        setup.runCountSpinner().setValue(runs);
        EXPECT_EQ(ScenarioInput::click(setup.closeButton(), "Close"), "");
    });
    EXPECT_TRUE(options.model()
                    .index(row, MonteCarloReportTableModel::kIncludeColumn)
                    .data(Qt::CheckStateRole)
                    .value<Qt::CheckState>() == Qt::Checked);
}

void PrintExitTest::runTheAnalyses(RunSteps steps)
{
    executor().setMode(ManualSimulationExecutor::Mode::STEPPED);
    script().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::RUN);
    // The run dialog is the next one after the answer.
    m_services->prompts().actDuringTheRunsQuestion([this, steps = std::move(steps)] {
        m_runDialog = std::make_unique<const NextModalDialog>([steps](QWidget& shown) {
            if (const auto* const run = printExitDialogOf<MonteCarloReportRunDialog>(shown);
                run != nullptr)
            {
                steps(*run);
            }
        });
    });
}

std::size_t PrintExitTest::flyThemAll() const
{
    // An analysis starts in a turn of the event loop of its own.
    QCoreApplication::processEvents();
    std::size_t flown = 0;
    while (const std::size_t ended = executor().runAll())
    {
        flown += ended;
        QCoreApplication::processEvents();
    }
    return flown;
}

std::filesystem::path PrintExitTest::chooseFile(const std::filesystem::path& name)
{
    std::filesystem::path file = m_directory.path() / name;
    script().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = file, .directory = m_directory.path(), .saveSimulationData = std::nullopt});
    return file;
}

void PrintExitTest::expectAWayOut(const MainWindow& window, const std::vector<PrintableKind>& kinds,
                                  const DialogSteps& leave, const DialogSteps& save,
                                  std::size_t pdfs)
{
    std::filesystem::path file;
    const DialogAfter     after = printOnly(window, kinds, [&](PrintDialog& dialog) {
        leaveAsItIs(window, dialog, leave, m_plans.size() + pdfs);
        file = chooseFile("afterwards.pdf");
        save(dialog);
    });
    EXPECT_EQ(after, DialogAfter::CLOSED);
    EXPECT_TRUE(isWritten(file, window));
}

void PrintExitTest::leaveAsItIs(const MainWindow& window, PrintDialog& dialog,
                                const DialogSteps& leave, std::size_t plans) const
{
    const PrintSelection ticked = dialog.shownModel().selection();
    const Contents       files  = contentsOf(m_directory.path());
    leave(dialog);
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(dialog.shownModel().selection() == ticked);
    EXPECT_TRUE(leftAsItWas(window, files, plans));
}

::testing::AssertionResult PrintExitTest::leftAsItWas(const MainWindow& window,
                                                      const Contents&   files,
                                                      std::size_t       plans) const
{
    if (contentsOf(m_directory.path()) != files)
    {
        return ::testing::AssertionFailure() << "a file was written or changed";
    }
    if (m_plans.size() != plans)
    {
        return ::testing::AssertionFailure() << m_plans.size() << " plans, not " << plans;
    }
    if (window.backgroundRunPauses() != 0)
    {
        return ::testing::AssertionFailure() << "the window's estimate pauses";
    }
    return nothingRuns();
}

::testing::AssertionResult PrintExitTest::nothingRuns() const
{
    if (!executor().waitingJobs().empty() ||
        executor().runningJob() != ManualSimulationExecutor::kNoJob)
    {
        return ::testing::AssertionFailure() << "a simulation runs";
    }
    return ::testing::AssertionSuccess();
}

::testing::AssertionResult PrintExitTest::isWritten(const std::filesystem::path& file,
                                                    const MainWindow&            window) const
{
    if (m_plans.empty())
    {
        return ::testing::AssertionFailure() << "nothing was printed";
    }
    const QString title = QtStrings::fromUtf8(window.document().getRocket().getName());
    if (const std::string difference = pdfDifference(file, *m_plans.back(), title);
        !difference.empty())
    {
        return ::testing::AssertionFailure() << difference;
    }
    return nothingRuns();
}

PrintExitTest::Contents PrintExitTest::contentsOf(const std::filesystem::path& directory)
{
    Contents        contents;
    std::error_code ignored;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory, ignored))
    {
        contents.emplace(entry.path().filename().string(),
                         readTextFile(entry.path()).value_or("(not a file)"));
    }
    return contents;
}

std::vector<ScriptedUserPrompts::Prompt> PrintExitTest::askedPrompts() const
{
    const std::vector<ScriptedUserPrompts::Prompt>& all = script().prompts();
    return {std::next(all.begin(), static_cast<std::ptrdiff_t>(m_askedBefore)), all.end()};
}

PrintExitTest::Kinds PrintExitTest::asked() const
{
    Kinds kinds;
    for (const ScriptedUserPrompts::Prompt& prompt : askedPrompts())
    {
        kinds.emplace_back(ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

QStringList PrintExitTest::messageAt(std::size_t index) const
{
    const std::vector<ScriptedUserPrompts::Prompt> prompts = askedPrompts();
    if (index >= prompts.size() || prompts[index].kind != ScriptedUserPrompts::Kind::MESSAGE)
    {
        ADD_FAILURE() << "no message was shown there";
        return {};
    }
    return QStringList{prompts[index].title} + prompts[index].texts;
}

PaintedPages PrintExitTest::pagesOf(const TemplatePrintPlan& plan, const MainWindow& window) const
{
    return paintPlan(plan, window.document().getRocket(), m_services->preferences());
}

PrintExitTest::Plan PrintExitTest::thePlan() const
{
    if (m_plans.size() != 1)
    {
        ADD_FAILURE() << m_plans.size() << " plans";
        return nullptr;
    }
    return m_plans.front();
}

}  // namespace QtRocket::Gui::Test
