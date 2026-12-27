#pragma once

// The golden family monte-carlo-report (tools/openrocket-print, its README.md): what OpenRocket's
// Print design info prints as the Monte Carlo report, read back from the PDF iText 5.5.13.3
// writes, with QtRocket's fixes of three OpenRocket bugs applied by the generator, in
// tests/data/goldens/print/monte-carlo-report/. Its manifest.json lists the cases (a report of
// some analyses on a paper: the scenario of OpenRocket's MonteCarloReportTest, the four cases of
// the monte-carlo goldens and the family's hand-made results), the fixes with the cases each
// changes, and what is kept as OpenRocket has it; each case's <name>.json holds the analyses'
// results (in the monte-carlo goldens' own schema), their names, the omitted simulations, the
// report's charts in its order and the pages in PrintItem's frame, in the family print-report's
// form (PrintReportGoldens.h): the text runs, the tables' border lines and the charts' boxes,
// each with its chart's index. Where a fix changes a case, the file holds OpenRocket's own pages
// beside QtRocket's ("javaPages") and names the fixes.

#include <filesystem>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Error.h"
#include "print/PrintReportGoldens.h"

namespace QtRocket::Test
{

/// The kinds of the family's cases.
inline constexpr std::string_view kMonteCarloReportJUnit      = "junit";
inline constexpr std::string_view kMonteCarloReportMonteCarlo = "monte-carlo";
inline constexpr std::string_view kMonteCarloReportHandMade   = "hand-made";

/// A case of the family: a report on a paper.
struct MonteCarloReportCase
{
    /// Its name, unique in the family: "junit-a4", a monte-carlo golden's ("simple-default-
    /// spreads") or a hand-made one's ("edge-no-results").
    std::string name;
    /// kMonteCarloReportJUnit, kMonteCarloReportMonteCarlo or kMonteCarloReportHandMade.
    std::string kind;
    /// What the case is there for.
    std::string about;
    PaperSize   paper{PaperSize::LETTER};
    /// The paper's orientation (the case's key "orientation").
    PaperOrientation orientation{PaperOrientation::PORTRAIT};
    /// The page the report is laid out on: orient(orientation, paperPageSize(paper)).
    PageSize pageSize;
    /// How many entries and omitted simulations the report has.
    int entries{0};
    int omitted{0};
    /// Its file of the family ("junit-a4.json").
    std::string file;
    /// How many pages it has.
    int pages{0};
};

/// What GoogleTest prints for the case of a test that failed: its name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const MonteCarloReportCase& reportCase, std::ostream* out)
{
    *out << reportCase.name;
}

/// A case's file.
struct MonteCarloReportCaseData
{
    /// The file's own description of the case (as the manifest's, but for the counts, which are
    /// those of what the file holds).
    MonteCarloReportCase info;
    /// The switches of the fixes that change the case, in the manifest's order.
    std::vector<std::string> fixes;
    /// What the report is made from: the entries' names and results (each a MonteCarloResult of
    /// the embedded settings, nominal trajectory and runs with the entry's elapsed time) and the
    /// omitted simulations' names.
    MonteCarloReportData data;
    /// The report's charts, in its order: what a box's chart index names.
    std::vector<MonteCarloReportChart> charts;
    /// The pages with every fix: what QtRocket prints.
    std::vector<PrintReportPage> pages;
    /// OpenRocket's own pages; empty unless a fix changes the case.
    std::vector<PrintReportPage> javaPages;
};

/// A fix the generator applies (a "toolFixes" entry of the manifest).
struct MonteCarloReportToolFix
{
    /// Its switch ("mc-report-empty-table").
    std::string switchName;
    /// Its marker: what names the OpenRocket bug it fixes, before the bug has its number.
    std::string bug;
    std::string source;
    std::string java;
    std::string qtrocket;
    /// The rule, stated exactly.
    std::string rule;
    /// The names of the cases it changes.
    std::vector<std::string> cases;
};

/// What the family keeps as OpenRocket has it, and the case that shows it.
struct MonteCarloReportKept
{
    std::string caseName;
    std::string text;
};

/// The family's manifest.
struct MonteCarloReportManifest
{
    std::string family;
    /// The commit of the OpenRocket checkout the family was made from.
    std::string openRocketCommit;
    /// iText's release.
    std::string itext;
    /// OpenRocket's chart images and what they are fitted into (the manifest's "constants").
    double chartPixelWidth{0.0};
    double chartPixelHeight{0.0};
    double chartPairGapPixels{0.0};
    double chartMaximumWidth{0.0};
    double chartMaximumHeight{0.0};
    double pairMaximumHeight{0.0};
    /// How near a printed number may be to a tie of its last decimal before the generator
    /// refuses the case, relative.
    double                               nearTie{0.0};
    std::vector<MonteCarloReportToolFix> toolFixes;
    std::vector<MonteCarloReportKept>    kept;
    std::vector<MonteCarloReportCase>    cases;
};

/// tests/data/goldens/print/monte-carlo-report in the source tree.
[[nodiscard]] std::filesystem::path monteCarloReportGoldenDir();

/// The family's manifest (read once per test process), or why it cannot be read.
[[nodiscard]] const Result<MonteCarloReportManifest>& monteCarloReportManifest();

/// The cases in the manifest's order; none when the manifest cannot be read, which
/// MonteCarloReportGolden reports.
[[nodiscard]] std::vector<MonteCarloReportCase> monteCarloReportCases();

/// The name of the test of a case, for INSTANTIATE_TEST_SUITE_P: its name with '_' for '-'.
[[nodiscard]] std::string monteCarloReportCaseTestName(
    const ::testing::TestParamInfo<MonteCarloReportCase>& info);

/// The file of @p reportCase (each file is read and parsed once per test process and kept), or
/// why it cannot be read.
[[nodiscard]] const Result<MonteCarloReportCaseData>& loadMonteCarloReportCase(
    const MonteCarloReportCase& reportCase);

/// What differs between the charts of @p expected's boxes and those of the CHART items of a
/// page, one line each: every box that names a chart has a CHART item at its place (within
/// kPrintReportPositionTolerance) whose reference is the chart's index. The places themselves
/// are printReportPageDifferences()'s to compare.
[[nodiscard]] std::vector<std::string> monteCarloReportChartDifferences(
    const PrintReportPage& expected, std::span<const PrintItem> items);

}  // namespace QtRocket::Test
