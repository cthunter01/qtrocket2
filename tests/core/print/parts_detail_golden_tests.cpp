#include <algorithm>
#include <cstddef>
#include <expected>
#include <format>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PartsDetail.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Error.h"
#include "print/PrintReportGoldens.h"
#include "print/ReportLayoutProbeTranscript.h"

// The parts detail's model against the golden family print-report (tools/openrocket-print): for
// each of the family's 25 parts details, PartsDetail::create() of the case's design on the case's
// paper with the case's stages gives the family's pages (every text, border line and icon box,
// printReportPageDifferences()). The family is OpenRocket's own report read back from iText's
// PDF, with QtRocket's fix of the stage selection applied by the generator (PrintReportGoldens.h;
// the cases example-three-stage-low-power-rocket-stage-2 and
// example-parallel-booster-staging-stage-2, where the second stage alone is ticked, in the latter
// the booster set of a sustainer that is not), so this is the comparison of QtRocket's report with
// OpenRocket's.
//
// The default units are the ones UnitGroup starts with, as the generator's; parts-presets is
// loaded with the examples' component presets, every other design without presets.

namespace
{

using QtRocket::LoadedDocument;
using QtRocket::PartsDetail;
using QtRocket::PrintItem;
using QtRocket::Result;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::kPrintReportPartsDetail;
using QtRocket::Test::loadPrintReportCase;
using QtRocket::Test::loadPrintReportDesign;
using QtRocket::Test::PrintReportCase;
using QtRocket::Test::PrintReportCaseData;
using QtRocket::Test::printReportCases;
using QtRocket::Test::printReportCaseTestName;
using QtRocket::Test::printReportPageDifferences;

using Problems = std::vector<std::string>;

/// The parts detail of @p reportCase's design, on its paper and with its stages, as the family's
/// generator made OpenRocket's: the design loaded as the case says and settled, the bundled
/// font's widths.
[[nodiscard]] Result<PartsDetail> partsDetailOf(const PrintReportCase& reportCase)
{
    const Result<LoadedDocument> loaded = loadPrintReportDesign(reportCase);
    if (!loaded.has_value())
    {
        return std::unexpected(loaded.error());
    }
    const std::set<int> stages(reportCase.stages.begin(), reportCase.stages.end());
    return PartsDetail::create(loaded->document->getRocket(), stages, reportCase.pageSize,
                               bundledReportMeasurer());
}

/// What differs between the pages of the parts detail of @p reportCase and the family's.
[[nodiscard]] Problems partsDetailPageProblems(const PrintReportCase& reportCase)
{
    Problems                           problems;
    const Result<PrintReportCaseData>& data   = loadPrintReportCase(reportCase);
    const Result<PartsDetail>          report = partsDetailOf(reportCase);
    if (!data.has_value() || !report.has_value())
    {
        problems.push_back(!data.has_value() ? data.error().toString() : report.error().toString());
        return problems;
    }
    const std::span<const std::vector<PrintItem>> pages = report->pages();
    if (pages.size() != data->pages.size())
    {
        problems.push_back(
            std::format("{} pages, the family has {}", pages.size(), data->pages.size()));
    }
    const std::size_t common = std::min(pages.size(), data->pages.size());
    for (std::size_t i = 0; i < common; ++i)
    {
        for (const std::string& difference : printReportPageDifferences(data->pages[i], pages[i]))
        {
            problems.push_back(std::format("page {}: {}", i + 1, difference));
        }
    }
    return problems;
}

/// How many pages the parts detail of @p reportCase has; -1 when it cannot be made.
[[nodiscard]] int partsDetailPageCount(const PrintReportCase& reportCase)
{
    const Result<PartsDetail> report = partsDetailOf(reportCase);
    return report.has_value() ? static_cast<int>(report->pages().size()) : -1;
}

class PartsDetailGolden : public ::testing::TestWithParam<PrintReportCase>
{ };

}  // namespace

TEST(PartsDetailGoldenFamily, HasTheTwentyFivePartsDetails)
{
    EXPECT_EQ(printReportCases(kPrintReportPartsDetail).size(), 25U);
}

TEST_P(PartsDetailGolden, HasTheFamilysPageCount)
{
    EXPECT_EQ(partsDetailPageCount(GetParam()), GetParam().pages);
}

TEST_P(PartsDetailGolden, PrintsTheFamilysPages)
{
    EXPECT_EQ(partsDetailPageProblems(GetParam()), Problems{});
}

INSTANTIATE_TEST_SUITE_P(Cases, PartsDetailGolden,
                         ::testing::ValuesIn(printReportCases(kPrintReportPartsDetail)),
                         printReportCaseTestName);
