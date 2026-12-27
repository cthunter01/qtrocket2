#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenMonteCarlo.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PrintReportGoldens.h"
#include "print/ReportLayoutProbeTranscript.h"

// The golden family monte-carlo-report (tools/openrocket-print/README.md) as it is committed, and
// the Monte Carlo report's model against it. The family holds OpenRocket's Monte Carlo report
// read back from iText's PDF, with QtRocket's fixes of three OpenRocket bugs applied by the
// generator (tool fixes: a copy of MonteCarloReport with each fix behind a switch). Here: the
// cases are the ones the plan names and every file is one of theirs; the tool fixes are the three
// switches, each with its marker and the cases it changes (the locale's changes none: the
// generator runs in en_US, where OpenRocket's numbers have a point too); a case names a fix
// exactly when it holds OpenRocket's own pages, which then differ from QtRocket's; every text is
// as wide as the reports' font makes it (ReportTextMeasurer); the charts' boxes are the sizes the
// model computes; what is kept as OpenRocket has it is there to be seen; and for every case
// MonteCarloReportModel lays the file's results out as the file's pages, with the file's charts.

namespace
{

using QtRocket::Color;
using QtRocket::MonteCarloReportChart;
using QtRocket::MonteCarloReportData;
using QtRocket::MonteCarloReportModel;
using QtRocket::MonteCarloResult;
using QtRocket::PaperOrientation;
using QtRocket::PaperSize;
using QtRocket::PrintItem;
using QtRocket::ReportTextStyle;
using QtRocket::Result;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::GoldenMonteCarloCaseEntry;
using QtRocket::Test::goldenMonteCarloManifest;
using QtRocket::Test::kMonteCarloReportHandMade;
using QtRocket::Test::kMonteCarloReportJUnit;
using QtRocket::Test::kMonteCarloReportMonteCarlo;
using QtRocket::Test::kPrintReportPositionTolerance;
using QtRocket::Test::kPrintReportWidthTolerance;
using QtRocket::Test::loadGoldenMonteCarloCase;
using QtRocket::Test::loadMonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCaseData;
using QtRocket::Test::monteCarloReportCases;
using QtRocket::Test::monteCarloReportCaseTestName;
using QtRocket::Test::monteCarloReportChartDifferences;
using QtRocket::Test::monteCarloReportGoldenDir;
using QtRocket::Test::MonteCarloReportManifest;
using QtRocket::Test::monteCarloReportManifest;
using QtRocket::Test::MonteCarloReportToolFix;
using QtRocket::Test::PrintReportBox;
using QtRocket::Test::printReportItemsOf;
using QtRocket::Test::PrintReportPage;
using QtRocket::Test::printReportPageDifferences;
using QtRocket::Test::PrintReportText;

using Problems = std::vector<std::string>;

/// A switch of the generator and the marker of the OpenRocket bug it fixes.
struct SwitchMarker
{
    std::string_view switchName;
    std::string_view bug;
    /// False for the fix no case can show.
    bool changesACase{true};
};

// The three tool fixes, in the manifest's order. Each marker is on one line, unbroken, so that it
// is found when the bugs get their numbers.
// clang-format off
constexpr std::array<SwitchMarker, 3> kSwitches{{
    {.switchName = "mc-report-empty-table",
     .bug = "OpenRocket bug (to be numbered): A table without a body row is not printed"},
    {.switchName = "mc-report-locale",
     .bug = "OpenRocket bug (to be numbered): The report's numbers follow the JVM's locale",
     .changesACase = false},
    {.switchName = "mc-report-degrees",
     .bug = "OpenRocket bug (to be numbered): Degrees are printed two ways in one report"},
}};
// clang-format on

/// The family's hand-made cases, in the manifest's order.
constexpr std::array<std::string_view, 9> kHandMade{
    "edge-no-results", "edge-omitted",      "edge-two-entries",
    "edge-all-failed", "edge-one-landing",  "edge-empty-branch",
    "edge-no-nominal", "edge-every-spread", "edge-no-uncertainties",
};

/// The manifest, or after a failure of the current test an empty one.
[[nodiscard]] const MonteCarloReportManifest& manifestOrFail()
{
    static const MonteCarloReportManifest   kNone;
    const Result<MonteCarloReportManifest>& manifest = monteCarloReportManifest();
    if (!manifest.has_value())
    {
        ADD_FAILURE() << manifest.error().toString();
        return kNone;
    }
    return *manifest;
}

/// The file of @p reportCase, or after a failure of the current test an empty one.
[[nodiscard]] const MonteCarloReportCaseData& caseOrFail(const MonteCarloReportCase& reportCase)
{
    static const MonteCarloReportCaseData   kNone;
    const Result<MonteCarloReportCaseData>& data = loadMonteCarloReportCase(reportCase);
    if (!data.has_value())
    {
        ADD_FAILURE() << data.error().toString();
        return kNone;
    }
    return *data;
}

/// The cases as the plan names them: the JUnit scenario, the Monte Carlo goldens' cases in their
/// manifest's order, the hand-made ones.
[[nodiscard]] std::vector<std::string> plannedCases()
{
    std::vector<std::string> names{"junit-a4"};
    const auto&              goldens = goldenMonteCarloManifest();
    if (!goldens.has_value())
    {
        ADD_FAILURE() << goldens.error().toString();
        return names;
    }
    for (const GoldenMonteCarloCaseEntry& entry : goldens->cases)
    {
        names.push_back(entry.name);
    }
    names.insert(names.end(), kHandMade.begin(), kHandMade.end());
    return names;
}

/// The kind the name of a case promises.
[[nodiscard]] std::string_view kindNamedBy(std::string_view name)
{
    if (name == "junit-a4")
    {
        return kMonteCarloReportJUnit;
    }
    return name.starts_with("edge-") ? kMonteCarloReportHandMade : kMonteCarloReportMonteCarlo;
}

/// What is wrong with the kind, the paper and the counts of the manifest's cases: the Monte
/// Carlo goldens' cases are on Letter, the others on A4, all upright.
[[nodiscard]] Problems caseSettingProblems(const MonteCarloReportManifest& manifest)
{
    Problems problems;
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        const std::string_view kind = kindNamedBy(reportCase.name);
        const PaperSize        paper =
            kind == kMonteCarloReportMonteCarlo ? PaperSize::LETTER : PaperSize::A4;
        if (reportCase.kind != kind || reportCase.paper != paper ||
            reportCase.orientation != PaperOrientation::PORTRAIT)
        {
            problems.push_back(
                std::format("{}: another kind, paper or orientation", reportCase.name));
        }
        if (reportCase.about.empty() || reportCase.pages < 1 ||
            reportCase.file != reportCase.name + ".json")
        {
            problems.push_back(std::format("{}: its text, pages or file", reportCase.name));
        }
        const MonteCarloReportCaseData& data = caseOrFail(reportCase);
        if (data.info.name != reportCase.name || data.info.kind != reportCase.kind ||
            data.info.about != reportCase.about || data.info.paper != reportCase.paper ||
            data.info.orientation != reportCase.orientation ||
            data.info.entries != reportCase.entries || data.info.omitted != reportCase.omitted ||
            data.info.pages != reportCase.pages || data.info.pageSize != reportCase.pageSize)
        {
            problems.push_back(std::format("{}: the file says otherwise", reportCase.name));
        }
    }
    return problems;
}

/// The files of @p directory.
[[nodiscard]] std::set<std::string> filesIn(const std::filesystem::path& directory)
{
    std::set<std::string> files;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(directory))
    {
        if (entry.is_regular_file())
        {
            files.insert(entry.path().lexically_relative(directory).generic_string());
        }
    }
    return files;
}

[[nodiscard]] bool isACase(const MonteCarloReportManifest& manifest, std::string_view name)
{
    return std::ranges::any_of(manifest.cases, [&](const MonteCarloReportCase& reportCase) {
        return reportCase.name == name;
    });
}

/// What is wrong with the manifest's tool fixes against kSwitches.
[[nodiscard]] Problems toolFixProblems(const MonteCarloReportManifest& manifest)
{
    Problems problems;
    if (manifest.toolFixes.size() != kSwitches.size())
    {
        problems.push_back(std::format("{} tool fixes", manifest.toolFixes.size()));
        return problems;
    }
    for (std::size_t i = 0; i < kSwitches.size(); ++i)
    {
        const MonteCarloReportToolFix& fix      = manifest.toolFixes[i];
        const SwitchMarker&            expected = kSwitches.at(i);
        if (fix.switchName != expected.switchName || fix.bug != expected.bug)
        {
            problems.push_back(std::format("the fix {} is {}: \"{}\"", i, fix.switchName, fix.bug));
        }
        if (fix.source.empty() || fix.java.empty() || fix.qtrocket.empty() || fix.rule.empty())
        {
            problems.push_back(std::format("{}: a text is empty", fix.switchName));
        }
        if (fix.cases.empty() == expected.changesACase)
        {
            problems.push_back(
                std::format("{}: {} cases show it", fix.switchName, fix.cases.size()));
        }
        for (const std::string& name : fix.cases)
        {
            if (!isACase(manifest, name))
            {
                problems.push_back(std::format("{}: no case {}", fix.switchName, name));
            }
        }
    }
    return problems;
}

/// The switches of the manifest's fixes that list @p name, in the manifest's order.
[[nodiscard]] std::vector<std::string> fixesListing(const MonteCarloReportManifest& manifest,
                                                    std::string_view                name)
{
    std::vector<std::string> switches;
    for (const MonteCarloReportToolFix& fix : manifest.toolFixes)
    {
        if (std::ranges::find(fix.cases, name) != fix.cases.end())
        {
            switches.push_back(fix.switchName);
        }
    }
    return switches;
}

/// True when the two lists of pages hold the same things at the same places.
[[nodiscard]] bool samePages(const std::vector<PrintReportPage>& a,
                             const std::vector<PrintReportPage>& b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        const std::vector<PrintItem> items = printReportItemsOf(b[i]);
        if (!printReportPageDifferences(a[i], items).empty())
        {
            return false;
        }
    }
    return true;
}

/// What is wrong with the fixes the cases name: a case names the fixes that list it, and holds
/// OpenRocket's own pages exactly when it names one; they then differ from QtRocket's.
[[nodiscard]] Problems fixedCaseProblems(const MonteCarloReportManifest& manifest)
{
    Problems problems;
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        const MonteCarloReportCaseData& data = caseOrFail(reportCase);
        if (data.fixes != fixesListing(manifest, reportCase.name))
        {
            problems.push_back(
                std::format("{}: its fixes are not the manifest's", reportCase.name));
        }
        if (data.fixes.empty() != data.javaPages.empty())
        {
            problems.push_back(std::format("{}: {} fixes and {} pages of Java's", reportCase.name,
                                           data.fixes.size(), data.javaPages.size()));
        }
        if (!data.javaPages.empty() && samePages(data.pages, data.javaPages))
        {
            problems.push_back(std::format("{}: Java's pages are QtRocket's", reportCase.name));
        }
    }
    return problems;
}

/// The texts of @p pages that the reports' font does not make as wide as the family says, or
/// that are in no style of the reports.
[[nodiscard]] Problems textWidthProblems(const std::vector<PrintReportPage>& pages,
                                         std::string_view                    what)
{
    Problems problems;
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        for (const PrintReportText& text : pages[i].texts)
        {
            const ReportTextStyle style{.size = text.size, .bold = text.bold, .color = text.color};
            const auto            width =
                static_cast<double>(bundledReportMeasurer().textWidth(text.text, style));
            if (std::abs(width - text.width) > kPrintReportWidthTolerance)
            {
                problems.push_back(std::format("{} {}: \"{}\" is {} wide, measured {}", what, i + 1,
                                               text.text, text.width, width));
            }
            if (text.color != Color::black() || text.text.empty())
            {
                problems.push_back(
                    std::format("{} {}: \"{}\" is empty or not black", what, i + 1, text.text));
            }
        }
    }
    return problems;
}

[[nodiscard]] Problems everyTextWidthProblems(const MonteCarloReportManifest& manifest)
{
    Problems problems;
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        const MonteCarloReportCaseData& data = caseOrFail(reportCase);
        for (const std::string& problem : textWidthProblems(data.pages, reportCase.name + " page"))
        {
            problems.push_back(problem);
        }
        for (const std::string& problem :
             textWidthProblems(data.javaPages, reportCase.name + " Java's page"))
        {
            problems.push_back(problem);
        }
    }
    return problems;
}

/// What is wrong with the chart boxes of @p pages against the file's list of @p chartCount
/// charts: the boxes name the charts in the list's order, each once, each of a chart's size;
/// with @p complete every chart of the list has its box.
[[nodiscard]] Problems chartBoxProblems(const std::vector<PrintReportPage>& pages,
                                        std::size_t chartCount, bool complete,
                                        std::string_view what)
{
    const MonteCarloReportModel::FittedSize size = MonteCarloReportModel::chartSize();
    Problems                                problems;
    int                                     next = 0;
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        for (const PrintReportBox& box : pages[i].boxes)
        {
            if (box.kind != "chart" || box.chart < next ||
                std::cmp_greater_equal(box.chart, chartCount) || (complete && box.chart != next))
            {
                problems.push_back(std::format("{} {}: a box of the kind {} for the chart {}", what,
                                               i + 1, box.kind, box.chart));
            }
            next = box.chart + 1;
            if (std::abs(box.bounds.width - static_cast<double>(size.width)) >
                    kPrintReportPositionTolerance ||
                std::abs(box.bounds.height - static_cast<double>(size.height)) >
                    kPrintReportPositionTolerance)
            {
                problems.push_back(std::format("{} {}: a chart of {} x {}", what, i + 1,
                                               box.bounds.width, box.bounds.height));
            }
        }
    }
    if (complete && std::cmp_not_equal(next, chartCount))
    {
        problems.push_back(std::format("{}: {} boxes for {} charts", what, next, chartCount));
    }
    return problems;
}

[[nodiscard]] Problems everyChartBoxProblems(const MonteCarloReportManifest& manifest)
{
    Problems problems;
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        const MonteCarloReportCaseData& data = caseOrFail(reportCase);
        for (const std::string& problem :
             chartBoxProblems(data.pages, data.charts.size(), true, reportCase.name + " page"))
        {
            problems.push_back(problem);
        }
        // OpenRocket's own pages, where a case holds them, have the same charts: no fix adds or
        // removes one.
        const bool java = !data.javaPages.empty();
        for (const std::string& problem : chartBoxProblems(data.javaPages, data.charts.size(), java,
                                                           reportCase.name + " Java's page"))
        {
            problems.push_back(problem);
        }
        for (const MonteCarloReportChart& chart : data.charts)
        {
            if (chart.entry >= data.data.entries.size() || chart.id.empty())
            {
                problems.push_back(std::format("{}: a chart of no entry or id", reportCase.name));
            }
        }
    }
    return problems;
}

/// How many texts of @p pages are @p content.
[[nodiscard]] std::ptrdiff_t countText(const std::vector<PrintReportPage>& pages,
                                       std::string_view                    content)
{
    std::ptrdiff_t count = 0;
    for (const PrintReportPage& page : pages)
    {
        count += std::ranges::count_if(
            page.texts, [&](const PrintReportText& text) { return text.text == content; });
    }
    return count;
}

/// The case @p name of the manifest, or after a failure of the current test an empty one.
[[nodiscard]] const MonteCarloReportCaseData& caseNamedOrFail(std::string_view name)
{
    static const MonteCarloReportCaseData kNone;
    for (const MonteCarloReportCase& reportCase : manifestOrFail().cases)
    {
        if (reportCase.name == name)
        {
            return caseOrFail(reportCase);
        }
    }
    ADD_FAILURE() << "no case " << name;
    return kNone;
}

/// What the model's report of @p data differs in from the file's pages and charts: nothing.
[[nodiscard]] Problems modelProblems(const MonteCarloReportCaseData& data)
{
    Problems                            problems;
    const Result<MonteCarloReportModel> model =
        MonteCarloReportModel::create(data.data, data.info.pageSize, bundledReportMeasurer());
    if (!model.has_value())
    {
        problems.push_back(model.error().toString());
        return problems;
    }
    const std::span<const std::vector<PrintItem>> pages = model->pages();
    if (pages.size() != data.pages.size())
    {
        problems.push_back(std::format("{} pages, not {}", pages.size(), data.pages.size()));
    }
    for (std::size_t i = 0; i < pages.size() && i < data.pages.size(); ++i)
    {
        for (const std::string& difference : printReportPageDifferences(data.pages[i], pages[i]))
        {
            problems.push_back(std::format("page {}: {}", i + 1, difference));
        }
        for (const std::string& difference :
             monteCarloReportChartDifferences(data.pages[i], pages[i]))
        {
            problems.push_back(std::format("page {}: {}", i + 1, difference));
        }
    }
    const std::span<const MonteCarloReportChart> charts = model->charts();
    if (!std::ranges::equal(charts, data.charts))
    {
        problems.push_back(
            std::format("{} charts that are not the file's {}", charts.size(), data.charts.size()));
    }
    return problems;
}

/// What is wrong with the results of the cases that are the Monte Carlo goldens': each holds one
/// entry, of its golden's settings, runs and simulation.
[[nodiscard]] Problems goldenResultProblems(const MonteCarloReportManifest& manifest)
{
    Problems problems;
    int      count = 0;
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        if (reportCase.kind != kMonteCarloReportMonteCarlo)
        {
            continue;
        }
        count++;
        const MonteCarloReportCaseData& data   = caseOrFail(reportCase);
        const auto                      golden = loadGoldenMonteCarloCase(reportCase.name);
        if (!golden.has_value() || data.data.entries.size() != 1)
        {
            problems.push_back(std::format("{}: no golden or not one entry", reportCase.name));
            continue;
        }
        const MonteCarloReportData::Entry& entry  = data.data.entries.front();
        const MonteCarloResult&            result = *entry.result;
        if (result.getSettings() != golden->monteCarloSettings() ||
            result.getRunResults().size() != golden->runs().size() ||
            entry.simulationName != golden->simulationName)
        {
            problems.push_back(
                std::format("{}: another analysis than its golden's", reportCase.name));
        }
    }
    if (count != 4)
    {
        problems.push_back(std::format("{} cases of the Monte Carlo goldens", count));
    }
    return problems;
}

}  // namespace

TEST(MonteCarloReportGolden, TheManifestNamesThePlannedCases)
{
    const MonteCarloReportManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.family, "monte-carlo-report");
    EXPECT_EQ(manifest.itext, "5.5.13.3");
    EXPECT_EQ(manifest.openRocketCommit.size(), 40U);

    std::vector<std::string> names;
    names.reserve(manifest.cases.size());
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        names.push_back(reportCase.name);
    }
    EXPECT_EQ(names, plannedCases());
    EXPECT_EQ(names.size(), 14U);
    EXPECT_EQ(caseSettingProblems(manifest), Problems{});
}

TEST(MonteCarloReportGolden, EveryFileIsACasesOrTheManifest)
{
    const MonteCarloReportManifest& manifest = manifestOrFail();
    std::set<std::string>           promised{"manifest.json"};
    for (const MonteCarloReportCase& reportCase : manifest.cases)
    {
        promised.insert(reportCase.file);
    }
    EXPECT_EQ(filesIn(monteCarloReportGoldenDir()), promised);
}

TEST(MonteCarloReportGolden, TheToolFixesAreTheThreeSwitchesWithTheirMarkers)
{
    EXPECT_EQ(toolFixProblems(manifestOrFail()), Problems{});
}

// The locale's fix changes no case: the generator's JVM runs in en_US, where OpenRocket's own
// numbers have a point. MonteCarloReportModelTests pins QtRocket's rule under a locale with a
// decimal comma.
TEST(MonteCarloReportGolden, TheLocalesFixChangesNoCase)
{
    const MonteCarloReportManifest& manifest = manifestOrFail();
    ASSERT_EQ(manifest.toolFixes.size(), kSwitches.size());
    EXPECT_EQ(manifest.toolFixes[1].switchName, "mc-report-locale");
    EXPECT_EQ(manifest.toolFixes[1].cases, std::vector<std::string>{});
    const std::vector<std::string> emptyTables{"edge-all-failed", "edge-empty-branch"};
    EXPECT_EQ(manifest.toolFixes[0].cases, emptyTables);
    const std::vector<std::string> degrees{"junit-a4",
                                           "simple-default-spreads",
                                           "simple-mixed-distributions",
                                           "two-stage-high-power",
                                           "dual-parachute-deployment",
                                           "edge-two-entries",
                                           "edge-one-landing",
                                           "edge-every-spread"};
    EXPECT_EQ(manifest.toolFixes[2].cases, degrees);
}

TEST(MonteCarloReportGolden, ACaseNamesAFixExactlyWhenItHoldsJavasPages)
{
    EXPECT_EQ(fixedCaseProblems(manifestOrFail()), Problems{});
}

TEST(MonteCarloReportGolden, EveryTextIsAsWideAsTheReportsFontMakesIt)
{
    EXPECT_EQ(everyTextWidthProblems(manifestOrFail()), Problems{});
}

TEST(MonteCarloReportGolden, TheChartsSizesAreTheModels)
{
    const MonteCarloReportManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.chartPixelWidth,
              static_cast<double>(MonteCarloReportModel::kChartPixelWidth));
    EXPECT_EQ(manifest.chartPixelHeight,
              static_cast<double>(MonteCarloReportModel::kChartPixelHeight));
    EXPECT_EQ(manifest.chartPairGapPixels,
              static_cast<double>(MonteCarloReportModel::kChartPairGapPixel));
    EXPECT_EQ(manifest.chartMaximumWidth,
              static_cast<double>(MonteCarloReportModel::kChartMaximumWidth));
    EXPECT_EQ(manifest.chartMaximumHeight,
              static_cast<double>(MonteCarloReportModel::kChartMaximumHeight));
    EXPECT_EQ(manifest.pairMaximumHeight,
              static_cast<double>(MonteCarloReportModel::kPairMaximumHeight));
    EXPECT_EQ(manifest.nearTie, 1e-9);
}

TEST(MonteCarloReportGolden, TheBoxesAreTheFilesChartsInTheirOrder)
{
    EXPECT_EQ(everyChartBoxProblems(manifestOrFail()), Problems{});
}

// Kept as OpenRocket has it: the Mach number's unit has a name that is not printed, and its label
// keeps the parentheses.
TEST(MonteCarloReportGolden, WhatIsKeptIsThereToBeSeen)
{
    const MonteCarloReportManifest& manifest = manifestOrFail();
    ASSERT_EQ(manifest.kept.size(), 1U);
    EXPECT_EQ(manifest.kept.front().caseName, "junit-a4");
    EXPECT_NE(manifest.kept.front().text.find("Maximum Mach number ()"), std::string::npos);
    const MonteCarloReportCaseData& data = caseNamedOrFail(manifest.kept.front().caseName);
    EXPECT_EQ(countText(data.pages, "Maximum Mach number ()"), 1);
    EXPECT_EQ(countText(data.javaPages, "Maximum Mach number ()"), 1);
}

// What the three fixes change, as the cases show it: OpenRocket prints nothing of a table without
// a body row, and a blank before the degree sign of a spread.
TEST(MonteCarloReportGolden, TheFixesShowInTheirCases)
{
    const MonteCarloReportCaseData& failed = caseNamedOrFail("edge-all-failed");
    EXPECT_EQ(countText(failed.javaPages, "Flight branch or landing body"), 0);
    EXPECT_EQ(countText(failed.pages, "Flight branch or landing body"), 1);
    EXPECT_EQ(countText(failed.pages, "No landing body or flight branch was observed."), 1);

    const MonteCarloReportCaseData& branch = caseNamedOrFail("edge-empty-branch");
    EXPECT_EQ(countText(branch.javaPages, "No flight metric available"), 0);
    EXPECT_EQ(countText(branch.pages, "No flight metric available"), 1);

    const MonteCarloReportCaseData& junit = caseNamedOrFail("junit-a4");
    EXPECT_EQ(countText(junit.javaPages, "5 \xC2\xB0"), 1);
    EXPECT_EQ(countText(junit.pages, "5 \xC2\xB0"), 0);
    EXPECT_EQ(countText(junit.pages, "5\xC2\xB0"), 1);
}

// The entries' results are the Monte Carlo goldens' own for the four cases that are theirs: the
// same settings, as many runs, of the same simulation.
TEST(MonteCarloReportGolden, AMonteCarloCaseHoldsItsGoldensResult)
{
    EXPECT_EQ(goldenResultProblems(manifestOrFail()), Problems{});
}

// The model against the family: for every case the pages the file holds, and its charts.
namespace
{

class MonteCarloReportGoldenPages : public ::testing::TestWithParam<MonteCarloReportCase>
{ };

}  // namespace

TEST_P(MonteCarloReportGoldenPages, TheModelPrintsTheFilesPages)
{
    const MonteCarloReportCaseData& data = caseOrFail(GetParam());
    ASSERT_FALSE(data.pages.empty());
    EXPECT_EQ(modelProblems(data), Problems{});
}

INSTANTIATE_TEST_SUITE_P(Cases, MonteCarloReportGoldenPages,
                         ::testing::ValuesIn(monteCarloReportCases()),
                         monteCarloReportCaseTestName);

// Without the manifest the suite above has no test: say so here.
TEST(MonteCarloReportGolden, TheModelsSuiteHasEveryCase)
{
    EXPECT_EQ(monteCarloReportCases().size(), 14U);
}
