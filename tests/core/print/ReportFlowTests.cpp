#include "QtRocket/print/ReportFlow.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "TestPaths.h"
#include "print/ReportLayoutProbeTranscript.h"

// The pages of the printed reports. The cases named in the comments are those of
// tools/openrocket-print/probes/report-layout/probe/ReportLayoutProbe.java: each is built again
// here with the same texts and compared with what iText made of it. An A6 page has 348 points
// between its top and bottom margins and 225 between the side ones.

namespace
{

using QtRocket::Color;
using QtRocket::PageSize;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::Rectangle2D;
using QtRocket::ReportAlignment;
using QtRocket::ReportCell;
using QtRocket::ReportFlow;
using QtRocket::ReportParagraph;
using QtRocket::ReportTable;
using QtRocket::ReportTextStyle;
using QtRocket::Test::addProbeConfiguration;
using QtRocket::Test::addProbeHeaderRow;
using QtRocket::Test::addProbeLabelValue;
using QtRocket::Test::addProbeLines;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::kProbeA5Landscape;
using QtRocket::Test::kProbeA6;
using QtRocket::Test::kProbeA6Landscape;
using QtRocket::Test::kProbeLongText;
using QtRocket::Test::probeBodyCell;
using QtRocket::Test::probeCreatedCell;
using QtRocket::Test::probeFlow;
using QtRocket::Test::probeHeading;
using QtRocket::Test::probeLine;
using QtRocket::Test::probeNameCell;
using QtRocket::Test::probeParagraph;
using QtRocket::Test::probeSubheading;
using QtRocket::Test::probeTable;
using QtRocket::Test::reportFlowMatchesProbe;
using QtRocket::Test::reportProbeCase;
using QtRocket::Test::reportProbeCaseNames;
using QtRocket::Test::ReportProbePage;
using QtRocket::Test::reportProbeTexts;
using QtRocket::Test::testDataDir;

/// A paragraph without text, with spacings (DesignReport.java:288-293).
[[nodiscard]] ReportParagraph emptyParagraph(float before, float after)
{
    ReportParagraph paragraph;
    paragraph.spacingBefore = before;
    paragraph.spacingAfter  = after;
    return paragraph;
}

/// ITextHelper.createParagraph(text, BOLD) with a leading and DesignReport's spacing after of 3.
[[nodiscard]] ReportParagraph configurationHeading(std::string_view text, float leading,
                                                   float after)
{
    ReportParagraph paragraph =
        ReportParagraph::ofText(std::string(text), ReportTextStyle::boldStyle(), leading);
    paragraph.spacingAfter = after;
    return paragraph;
}

/// table() with one label and value.
[[nodiscard]] ReportTable labelValueTable(std::string_view label, std::string_view value)
{
    ReportTable table = probeTable({1.2F, 2.3F});
    addProbeLabelValue(table, label, value);
    return table;
}

/// image(): a picture in the flow.
void addImage(ReportFlow& flow, float width, float height)
{
    flow.addBox(PrintItem::Kind::CHART, width, height, 0);
}

/// absoluteText(): a text in the normal style placed at (@p x, @p y).
void addAbsoluteText(ReportFlow& flow, std::string_view text, double x, double y)
{
    const ReportTextStyle normal = ReportTextStyle::normalStyle();
    flow.addItem(PrintItem::reportText(std::string(text), {x, y}, normal.size, false,
                                       Color::black(),
                                       bundledReportMeasurer().textWidth(text, normal)));
}

/// The code of the test file @p name beside this one, without its lines of comment; empty after a
/// failure of the current test when it cannot be read.
[[nodiscard]] std::string codeOfTestFile(std::string_view name)
{
    const std::filesystem::path path =
        testDataDir().parent_path() / "core" / "print" / std::string(name);
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        ADD_FAILURE() << "cannot read " << name;
        return {};
    }
    std::string code;
    for (std::string line; std::getline(file, line);)
    {
        const std::size_t start = line.find_first_not_of(' ');
        if (start != std::string::npos && !std::string_view(line).substr(start).starts_with("//"))
        {
            code += line;
            code += '\n';
        }
    }
    return code;
}

/// The cases of the transcript that no test names in its code, in quotes.
[[nodiscard]] std::vector<std::string> casesWithoutATest()
{
    std::string code;
    for (const std::string_view file : {"ReportFlowTests.cpp", "ReportParagraphTests.cpp",
                                        "ReportTableTests.cpp", "ReportTextMeasurerTests.cpp"})
    {
        code += codeOfTestFile(file);
    }
    std::vector<std::string> missing;
    for (const std::string& name : reportProbeCaseNames())
    {
        if (!code.contains(std::format("\"{}\"", name)))
        {
            missing.push_back(name);
        }
    }
    return missing;
}

// Every case of the transcript is built again by a test of ReportParagraph, ReportTable or
// ReportFlow, which gives its name to reportFlowMatchesProbe(): a case added to the probe needs
// one, and a test that is removed leaves its case behind here. Two cases are there to show what
// QtRocket does otherwise: "phrase-unprinted-grid" (ATableThatIsNotPrintedLeavesTheLineOpen) and
// "phrase-then-image" (APictureEndsTheOpenLineUnlikeITexts).
TEST(ReportFlow, EveryCaseOfTheTranscriptIsBuiltByATest)
{
    EXPECT_EQ(reportProbeCaseNames().size(), 116U);
    EXPECT_EQ(casesWithoutATest(), std::vector<std::string>{});
    EXPECT_EQ(reportProbeCase("phrase-then-table").pages.size(), 2U);
}

// ---- the flow itself

TEST(ReportFlow, StartsOnAnEmptyPageBetweenMarginsOf36Points)
{
    const ReportFlow flow = probeFlow(kProbeA6);
    EXPECT_EQ(ReportFlow::kMargin, 36.0F);
    EXPECT_EQ(ReportFlow::left(), 36.0F);
    EXPECT_EQ(flow.pageSize(), kProbeA6);
    EXPECT_EQ(flow.contentWidth(), 225.0F);
    EXPECT_EQ(flow.contentHeight(), 348.0F);
    EXPECT_EQ(flow.y(), 36.0F);
    EXPECT_TRUE(flow.isPageEmpty());
    EXPECT_EQ(flow.currentLeading(), 16.0F);
    // The page that is being filled is no page yet.
    EXPECT_TRUE(flow.pages().empty());
}

TEST(ReportFlow, AParagraphsLinesGoOneLeadingBelowEachOther)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("one\ntwo", 10.0F, 0.0F, 4.0F));
    EXPECT_FALSE(flow.isPageEmpty());
    EXPECT_EQ(flow.currentLeading(), 10.0F);
    EXPECT_EQ(flow.y(), 36.0F + 20.0F + 4.0F);
    ASSERT_EQ(flow.pages().size(), 1U);
    const std::vector<PrintItem>& page = flow.pages().front();
    ASSERT_EQ(page.size(), 2U);
    EXPECT_EQ(page[0].origin().x, 36.0);
    EXPECT_EQ(page[0].origin().y, 46.0);
    EXPECT_EQ(page[1].origin().y, 56.0);
    EXPECT_EQ(page[1].font(), PrintItem::Font::REPORT_SERIF);
}

TEST(ReportFlow, AParagraphWithoutTextLeavesItsLeadingAndNoLine)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(emptyParagraph(0.0F, 50.0F));
    // Its spacing counts for nothing on an empty page, and the page stays empty.
    EXPECT_TRUE(flow.isPageEmpty());
    EXPECT_EQ(flow.y(), 36.0F);
    flow.add(probeLine("x", 10.0F, 0.0F, 0.0F));
    ReportParagraph empty = emptyParagraph(0.0F, 50.0F);
    empty.leading         = 30.0F;
    flow.add(empty);
    EXPECT_EQ(flow.y(), 36.0F + 10.0F + 50.0F);
    EXPECT_EQ(flow.currentLeading(), 30.0F);
}

TEST(ReportFlow, ANewPageThatIsNotForcedLeavesAnEmptyPage)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.newPage(false);
    flow.add(probeLine("first", 16.0F, 0.0F, 0.0F));
    EXPECT_EQ(flow.pages().size(), 1U);
    flow.newPage(false);
    flow.newPage(false);
    EXPECT_TRUE(flow.isPageEmpty());
    EXPECT_EQ(flow.y(), 36.0F);
    // The new page is none before something is on it.
    EXPECT_EQ(flow.pages().size(), 1U);
    flow.add(probeLine("second", 16.0F, 0.0F, 0.0F));
    EXPECT_EQ(flow.pages().size(), 2U);
}

TEST(ReportFlow, AForcedNewPageAlwaysStartsAPage)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.newPage(true);
    flow.newPage(true);
    flow.add(probeLine("third page", 16.0F, 0.0F, 0.0F));
    ASSERT_EQ(flow.pages().size(), 3U);
    EXPECT_TRUE(flow.pages()[0].empty());
    EXPECT_TRUE(flow.pages()[1].empty());
    EXPECT_EQ(flow.pages()[2].size(), 1U);
}

TEST(ReportFlow, AnItemPlacedOnAPageMakesItAPage)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.placeBox(PrintItem::Kind::FIGURE, {.x = 40.0, .y = 50.0, .width = 200.0, .height = 100.0},
                  2);
    EXPECT_FALSE(flow.isPageEmpty());
    // The flow has not moved, and a paragraph's spacing before still counts for nothing.
    EXPECT_EQ(flow.y(), 36.0F);
    flow.add(probeLine("below the top", 16.0F, 30.0F, 0.0F));
    ASSERT_EQ(flow.pages().size(), 1U);
    ASSERT_EQ(flow.pages().front().size(), 2U);
    EXPECT_EQ(flow.pages().front()[0],
              PrintItem::box(PrintItem::Kind::FIGURE,
                             {.x = 40.0, .y = 50.0, .width = 200.0, .height = 100.0}, 2));
    EXPECT_EQ(flow.pages().front()[1].origin().y, 52.0);
    // A new page that is not forced leaves a page with a placed item alone behind it.
    ReportFlow placedOnly = probeFlow(kProbeA6);
    addAbsoluteText(placedOnly, "placed", 100.0, 300.0);
    placedOnly.newPage(false);
    EXPECT_TRUE(placedOnly.isPageEmpty());
    EXPECT_EQ(placedOnly.pages().size(), 1U);
}

TEST(ReportFlow, APictureInTheFlowIsCentredHalfALeadingBelow)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("leading 10", 10.0F, 0.0F, 0.0F));
    const Rectangle2D bounds = flow.addBox(PrintItem::Kind::CHART, 40.0F, 20.0F, 5);
    EXPECT_EQ(bounds, (Rectangle2D{128.5, 51.0, 40.0, 20.0}));
    EXPECT_EQ(flow.y(), 71.0F);
    ASSERT_EQ(flow.pages().size(), 1U);
    EXPECT_EQ(flow.pages().front().back(), PrintItem::box(PrintItem::Kind::CHART, bounds, 5));
}

// ---- keeping a heading with its table (QtRocket's own rule: iText has none)

/// footTable(): a table of one column with @p headerRows header rows and @p rows rows.
[[nodiscard]] ReportTable footTable(float before, float after, int headerRows, int rows,
                                    std::string_view tag)
{
    ReportTable table = ReportTable::ofColumns(1);
    table.setSpacingBefore(before);
    table.setSpacingAfter(after);
    for (int i = 0; i < headerRows; ++i)
    {
        table.addCell(probeBodyCell(std::format("{} head {}", tag, i)));
    }
    table.setHeaderRows(headerRows);
    for (int i = 0; i < rows; ++i)
    {
        table.addCell(probeBodyCell(std::format("{} row {}", tag, i)));
    }
    return table;
}

/// The texts of @p page with their baselines, each "text@y".
[[nodiscard]] std::vector<std::string> textsOn(const std::vector<PrintItem>& page)
{
    std::vector<std::string> texts;
    texts.reserve(page.size());
    for (const PrintItem& item : page)
    {
        texts.push_back(std::format("{}@{}", item.textString(), item.origin().y));
    }
    return texts;
}

using Texts = std::vector<std::string>;

// The case "tables-at-page-foot/heading-left-alone" is what iText makes of DesignReport's heading
// and table at a page's foot. With 19 lines above, the heading (25), its spacing (3) and the
// first row (12) still fit, and add(heading, table) changes nothing.
TEST(ReportFlow, AHeadingThatFitsWithItsTablesFirstRowStaysWhereItIs)
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, 19, 16.0F);
    flow.add(configurationHeading("[A8-3]", 25.0F, 3.0F), footTable(0.0F, 0.0F, 0, 3, "T"));
    flow.add(probeLine("after the table", 13.5F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "tables-at-page-foot/heading-left-alone"));
}

// With 20 lines above (320 of 348 points), the heading fits (345) and its table's first row does
// not (348 + 12): iText leaves the heading alone at the foot; QtRocket takes it to the next page.
TEST(ReportFlow, AHeadingGoesToTheNextPageWithItsTable)
{
    ReportFlow alone = probeFlow(kProbeA6);
    addProbeLines(alone, 20, 16.0F);
    alone.add(configurationHeading("[A8-3]", 25.0F, 3.0F));
    alone.add(footTable(0.0F, 0.0F, 0, 2, "T"));
    ASSERT_EQ(alone.pages().size(), 2U);
    EXPECT_EQ(textsOn(alone.pages()[0]).back(), "[A8-3]@381");
    EXPECT_EQ(textsOn(alone.pages()[1]), (Texts{"T row 0@45", "T row 1@57"}));

    ReportFlow kept = probeFlow(kProbeA6);
    addProbeLines(kept, 20, 16.0F);
    kept.add(configurationHeading("[A8-3]", 25.0F, 3.0F), footTable(0.0F, 0.0F, 0, 2, "T"));
    ASSERT_EQ(kept.pages().size(), 2U);
    EXPECT_EQ(textsOn(kept.pages()[0]).back(), "line 19@356");
    EXPECT_EQ(textsOn(kept.pages()[1]), (Texts{"[A8-3]@61", "T row 0@73", "T row 1@85"}));
}

TEST(ReportFlow, AHeadingsTableCountsWithItsHeaderRowsAndItsFirstRow)
{
    // 19 lines: 304. The heading (25 + 3), a header row (12) and a row (12) are 356.
    ReportFlow kept = probeFlow(kProbeA6);
    addProbeLines(kept, 19, 16.0F);
    kept.add(configurationHeading("[A8-3]", 25.0F, 3.0F), footTable(0.0F, 0.0F, 1, 1, "T"));
    ASSERT_EQ(kept.pages().size(), 2U);
    EXPECT_EQ(textsOn(kept.pages()[1]), (Texts{"[A8-3]@61", "T head 0@73", "T row 0@85"}));
    // 18 lines: 288, and 340 with them: everything stays.
    ReportFlow stays = probeFlow(kProbeA6);
    addProbeLines(stays, 18, 16.0F);
    stays.add(configurationHeading("[A8-3]", 25.0F, 3.0F), footTable(0.0F, 0.0F, 1, 1, "T"));
    EXPECT_EQ(stays.pages().size(), 1U);
}

/// @p count words "word0", "word1", ... with a line feed behind each.
[[nodiscard]] std::string wordLines(int count)
{
    std::string text;
    for (int i = 0; i < count; ++i)
    {
        text += std::format("{}word{}", i == 0 ? "" : "\n", i);
    }
    return text;
}

// A first row higher than a page: no page holds the heading and the row, and the row is split
// below the heading, on a page the heading starts or on one that is empty but for a placed item.
TEST(ReportFlow, AHeadingStaysWithATableHigherThanAPage)
{
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(probeBodyCell(wordLines(80)));
    // 348 points less the heading's 3 and the paddings' 6: 56 lines of 6.
    ReportFlow placed = probeFlow(kProbeA6);
    placed.placeBox(PrintItem::Kind::FIGURE,
                    {.x = 40.0, .y = 50.0, .width = 200.0, .height = 100.0}, 0);
    placed.add(configurationHeading("[A8-0]", 0.0F, 3.0F), table);
    ASSERT_EQ(placed.pages().size(), 2U);
    ASSERT_EQ(placed.pages()[0].size(), 2U + 56U);
    EXPECT_EQ(placed.pages()[0][1].textString(), "[A8-0]");
    EXPECT_EQ(placed.pages()[0][1].origin().y, 36.0);
    EXPECT_EQ(textsOn(placed.pages()[1]).front(), "word56@45");
    // Below a line of text the heading starts the new page, and the table with it: 52 lines.
    ReportFlow below = probeFlow(kProbeA6);
    below.add(probeLine("before", 16.0F, 0.0F, 0.0F));
    below.add(configurationHeading("[A8-0]", 25.0F, 3.0F), table);
    ASSERT_EQ(below.pages().size(), 3U);
    EXPECT_EQ(textsOn(below.pages()[0]), (Texts{"before@52"}));
    ASSERT_EQ(below.pages()[1].size(), 1U + 52U);
    EXPECT_EQ(textsOn(below.pages()[1]).front(), "[A8-0]@61");
    EXPECT_EQ(textsOn(below.pages()[1])[1], "word0@73");
    EXPECT_EQ(textsOn(below.pages()[2]).front(), "word52@45");
}

// A row that would fit an empty page, but not below its heading there: 25 + 3 + 330 > 348.
TEST(ReportFlow, AHeadingStaysWithARowThatOnlyFitsAPageWithoutIt)
{
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(probeBodyCell(wordLines(54)));
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("before", 16.0F, 0.0F, 0.0F));
    flow.add(configurationHeading("[A8-0]", 25.0F, 3.0F), table);
    ASSERT_EQ(flow.pages().size(), 3U);
    EXPECT_EQ(flow.pages()[1].size(), 1U + 52U);
    EXPECT_EQ(textsOn(flow.pages()[2]), (Texts{"word52@45", "word53@51"}));
}

TEST(ReportFlow, AHeadingWhoseTableIsNotPrintedIsAddedAlone)
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, 20, 16.0F);
    flow.add(configurationHeading("[A8-3]", 25.0F, 3.0F), footTable(0.0F, 0.0F, 1, 0, "T"));
    ASSERT_EQ(flow.pages().size(), 1U);
    EXPECT_EQ(textsOn(flow.pages()[0]).back(), "[A8-3]@381");
}

// ---- the probe's cases

// spacingAtPageTop(): spacings at the top of a page; a table first on a page.
[[nodiscard]] ReportFlow spacingAtPageTopCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeHeading("Top heading"));
    flow.add(labelValueTable("Seed", "1234"));
    flow.add(probeSubheading("Input uncertainties"));
    flow.newPage(true);
    flow.add(labelValueTable("Dispersed runs", "2"));
    flow.add(probeParagraph("After the first table"));
    flow.newPage(true);
    flow.add(emptyParagraph(0.0F, 20.0F));
    flow.add(configurationHeading("[A8-0]", 0.0F, 3.0F));
    flow.add(labelValueTable("After", "heading"));
    flow.newPage(true);
    flow.add(configurationHeading("[A8-5]", 0.0F, 0.0F));
    flow.add(labelValueTable("After", "zero"));
    flow.newPage(true);
    flow.add(configurationHeading("[A8-7]", 0.0F, 0.0F));
    flow.add(probeSubheading("After a heading of leading 0"));
    return flow;
}

TEST(ReportFlow, LeavesOutSpacingsAtAPagesTopAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(spacingAtPageTopCase(), "spacing-at-page-top"));
}

// emptyParagraph(): an empty paragraph's spacings and the leading it leaves.
[[nodiscard]] ReportFlow emptyParagraphCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("leading 10", 10.0F, 0.0F, 0.0F));
    flow.add(emptyParagraph(0.0F, 50.0F));
    addImage(flow, 40.0F, 20.0F);
    flow.add(probeLine("after the image", 10.0F, 0.0F, 0.0F));
    flow.add(emptyParagraph(7.0F, 9.0F));
    flow.add(probeLine("after spacings 7 and 9", 12.0F, 0.0F, 0.0F));
    return flow;
}

TEST(ReportFlow, TakesAnEmptyParagraphsSpacingsAndLeadingAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(emptyParagraphCase(), "empty-paragraph"));
}

// absoluteContent(): content at coordinates of its own and the page's emptiness.
[[nodiscard]] ReportFlow absoluteContentCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    addAbsoluteText(flow, "absolute 1", 100.0, 300.0);
    flow.add(probeHeading("After absolute content"));
    flow.newPage(false);
    addAbsoluteText(flow, "absolute 2", 100.0, 300.0);
    flow.newPage(false);
    flow.add(probeHeading("After an unforced new page"));
    flow.newPage(false);
    flow.newPage(false);
    flow.add(probeLine("after two unforced new pages", 10.0F, 0.0F, 0.0F));
    flow.newPage(true);
    flow.newPage(true);
    flow.add(probeLine("after two forced new pages", 10.0F, 0.0F, 0.0F));
    return flow;
}

TEST(ReportFlow, StartsNewPagesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(absoluteContentCase(), "absolute-content"));
}

// absoluteContent(), "trailing-new-page/...": the page a new page starts last in the document is
// not written, forced or not; an empty page before it is.
TEST(ReportFlow, WritesNoEmptyLastPage)
{
    ReportFlow unforced = probeFlow(kProbeA6);
    unforced.add(probeLine("before an unforced new page", 10.0F, 0.0F, 0.0F));
    unforced.newPage(false);
    EXPECT_TRUE(reportFlowMatchesProbe(unforced, "trailing-new-page/unforced"));

    ReportFlow forced = probeFlow(kProbeA6);
    forced.add(probeLine("before a forced new page", 10.0F, 0.0F, 0.0F));
    forced.newPage(true);
    EXPECT_TRUE(reportFlowMatchesProbe(forced, "trailing-new-page/forced"));

    ReportFlow twice = probeFlow(kProbeA6);
    twice.add(probeLine("before two forced new pages", 10.0F, 0.0F, 0.0F));
    twice.newPage(true);
    twice.newPage(true);
    EXPECT_TRUE(reportFlowMatchesProbe(twice, "trailing-new-page/forced-twice"));
}

// tableOverPages(): a table longer than a page, its header rows again on each page.
[[nodiscard]] ReportFlow tableOverPagesCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeHeading("Heading"));
    ReportTable table = probeTable({2.4F, 1.4F, 1.2F});
    addProbeHeaderRow(table, {"Parameter", "Distribution", "Spread"});
    for (int i = 0; i < 60; ++i)
    {
        table.addCell(probeBodyCell(std::format("row {}", i)));
        table.addCell(probeBodyCell("Uniform"));
        table.addCell(probeBodyCell("5"));
    }
    flow.add(table);
    flow.add(probeParagraph("After the long table"));
    ReportTable plain = probeTable({1.0F, 1.0F});
    for (int i = 0; i < 40; ++i)
    {
        addProbeLabelValue(plain, std::format("label {}", i), std::format("value {}", i));
    }
    flow.add(plain);
    flow.add(probeParagraph("After the plain table"));
    return flow;
}

TEST(ReportFlow, TakesATableOverPagesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(tableOverPagesCase(), "table-over-pages"));
}

/// The motor rows "M0", "M1", ... of the oversize rows' motor tables.
[[nodiscard]] std::vector<std::vector<std::string>> numberedMotors(int count)
{
    std::vector<std::vector<std::string>> motors;
    motors.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i)
    {
        motors.push_back(
            {std::format("M{}", i), "1 N", "2 s", "3 N", "4 Ns", "5:1", "6 g", "7 mm"});
    }
    return motors;
}

// tablesUntilTheBreak(): DesignReport's configurations, one after the other, on A5 landscape.
[[nodiscard]] ReportFlow tablesUntilTheBreakCase()
{
    ReportFlow flow = probeFlow(kProbeA5Landscape);
    for (int k = 0; k < 5; ++k)
    {
        addProbeConfiguration(flow, std::format("[CFG-{}]", k), k == 0 ? 0.0F : 25.0F, 4 + k,
                              {{"E12 (\u00d72)", "3.48 N", "0.663 s", "9.73 N", "2.32 Ns", "5.49:1",
                                "3.3 g", "54/156 mm"}},
                              k % 2 == 0);
    }
    return flow;
}

TEST(ReportFlow, TakesTheDesignReportsConfigurationsOverPagesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(tablesUntilTheBreakCase(), "tables-until-the-break"));
}

/// oversizeTable(): a table whose first row holds a label and @p words words, both in a box.
[[nodiscard]] ReportTable oversizeTable(int words)
{
    std::string longText;
    for (int i = 0; i < words; ++i)
    {
        longText += std::format("word{} ", i);
    }
    ReportTable table = probeTable({1.0F, 3.0F});
    ReportCell  label = probeBodyCell("A row higher than a page");
    label.setBorders(true, true, true, true);
    table.addCell(label);
    ReportCell text = probeBodyCell(longText);
    text.setBorders(true, true, true, true);
    table.addCell(text);
    table.addCell(probeBodyCell("next row"));
    table.addCell(probeBodyCell("its value"));
    return table;
}

// oversizeRow(), "oversize-row/text": a row higher than a page, after a subheading.
[[nodiscard]] ReportFlow oversizeTextCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeSubheading("Before"));
    flow.add(oversizeTable(450));
    flow.add(probeParagraph("After the table"));
    return flow;
}

// "oversize-row/text-first-on-the-page": the page stays, the row is split on it.
[[nodiscard]] ReportFlow oversizeTextFirstCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(oversizeTable(450));
    flow.add(probeParagraph("After the table"));
    return flow;
}

// "oversize-row/text-that-fits-a-page": the row moves as a whole.
[[nodiscard]] ReportFlow oversizeTextThatFitsCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, 15, 16.0F);
    flow.add(oversizeTable(150));
    flow.add(probeParagraph("After the table"));
    return flow;
}

// "oversize-row/nested": DesignReport's row of two nested tables, higher than a page.
[[nodiscard]] ReportFlow oversizeNestedCase()
{
    ReportFlow                                  flow   = probeFlow(kProbeA6Landscape);
    const std::vector<std::vector<std::string>> motors = numberedMotors(14);
    addProbeConfiguration(flow, "[CFG-0]", 0.0F, 12, motors, true);
    addProbeConfiguration(flow, "[CFG-1]", 25.0F, 2, {motors.front()}, false);
    return flow;
}

// "oversize-row/nested-after-text".
[[nodiscard]] ReportFlow oversizeNestedAfterTextCase()
{
    ReportFlow flow = probeFlow(kProbeA6Landscape);
    flow.add(ReportParagraph::ofText("Rocket Design", ReportTextStyle::bigBoldStyle(),
                                     ReportParagraph::kDefaultLeading));
    flow.add(emptyParagraph(0.0F, 60.0F));
    addProbeConfiguration(flow, "[CFG-0]", 0.0F, 16, numberedMotors(3), true);
    flow.add(ReportParagraph::ofText("after the split table", ReportTextStyle::normalStyle(),
                                     ReportParagraph::kDefaultLeading));
    return flow;
}

TEST(ReportFlow, SplitsARowHigherThanAPageAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(oversizeTextCase(), "oversize-row/text"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(oversizeTextFirstCase(), "oversize-row/text-first-on-the-page"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(oversizeTextThatFitsCase(), "oversize-row/text-that-fits-a-page"));
}

TEST(ReportFlow, SplitsARowOfNestedTablesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(oversizeNestedCase(), "oversize-row/nested"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(oversizeNestedAfterTextCase(), "oversize-row/nested-after-text"));
}

/// rowsOfLines() in a cell: a table of one column whose rows hold @p lines lines each, boxed.
[[nodiscard]] ReportCell nestedRowsOfLines(std::initializer_list<int> lines)
{
    ReportTable table = ReportTable::ofColumns(1);
    int         row   = 0;
    for (const int count : lines)
    {
        std::string text = std::format("row {} line 0", row);
        for (int i = 1; i < count; ++i)
        {
            text += std::format("\nrow {} line {}", row, i);
        }
        ReportCell cell = probeBodyCell(text);
        cell.setBorders(true, true, true, true);
        table.addCell(cell);
        ++row;
    }
    ReportCell nested = ReportCell::ofTable(std::move(table));
    nested.setBorders(true, true, true, true);
    return nested;
}

/// nestedRowHigherThanAPage(): a line, a table of one row with the cells @p cells and a line.
[[nodiscard]] ReportFlow nestedRowCase(std::initializer_list<ReportCell> cells)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("before", 13.5F, 0.0F, 0.0F));
    ReportTable table = ReportTable::ofColumns(static_cast<int>(cells.size()));
    for (const ReportCell& cell : cells)
    {
        table.addCell(cell);
    }
    flow.add(table);
    flow.add(probeLine("next", 13.5F, 0.0F, 0.0F));
    return flow;
}

// nestedRowHigherThanAPage(): a nested row that does not fit a page is left to the next page
// first, also where that leaves a page (or the cell's part of it) blank, and split there.
TEST(ReportFlow, SplitsANestedRowHigherThanAPageAsITextDoes)
{
    const ReportFlow first = nestedRowCase({nestedRowsOfLines({70, 1})});
    EXPECT_TRUE(reportFlowMatchesProbe(first, "oversize-row/nested-row"));
    EXPECT_TRUE(reportFlowMatchesProbe(nestedRowCase({nestedRowsOfLines({1, 70, 1})}),
                                       "oversize-row/nested-row-after-a-row"));
    std::string beside = "beside 0";
    for (int i = 1; i < 40; ++i)
    {
        beside += std::format("\nbeside {}", i);
    }
    EXPECT_TRUE(
        reportFlowMatchesProbe(nestedRowCase({nestedRowsOfLines({70, 1}), probeBodyCell(beside)}),
                               "oversize-row/nested-row-beside-lines"));
}

// nestedRowHigherThanAPage(), "oversize-row/nested-below-its-heading": the design report's
// heading and row of nested tables, higher than a page: iText's own split once its parent table
// may split at once (PdfPTable.setSplitLate(false)), below the heading.
TEST(ReportFlow, SplitsTheDesignReportsRowBelowItsHeadingAsITextCan)
{
    ReportFlow flow = probeFlow(kProbeA6Landscape);
    addProbeLines(flow, 2, 16.0F);
    const std::vector<std::vector<std::string>> motors = numberedMotors(14);
    addProbeConfiguration(flow, "[CFG-0]", 25.0F, 12, motors, true, true);
    addProbeConfiguration(flow, "[CFG-1]", 25.0F, 2, {motors.front()}, false, true);
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "oversize-row/nested-below-its-heading"));
}

// A nested row of which not even a line fits a page is placed as it is once nothing else of its
// row is left (iText would never end).
TEST(ReportFlow, PlacesANestedRowNoPageHoldsALineOfAsItIs)
{
    ReportTable     nested = ReportTable::ofColumns(1);
    ReportParagraph high =
        ReportParagraph::ofText("too high", ReportTextStyle::normalStyle(), 400.0F);
    nested.addCell(ReportCell::ofParagraph(high));
    nested.addCell(ReportCell::ofText("below it", ReportTextStyle::normalStyle()));
    const ReportFlow flow = nestedRowCase({ReportCell::ofTable(std::move(nested))});
    ASSERT_FALSE(flow.pages().empty());
    const Texts last = textsOn(flow.pages().back());
    EXPECT_EQ(std::ranges::count(last, "next@49.5"), 1);
    std::size_t placed = 0;
    for (const std::vector<PrintItem>& page : flow.pages())
    {
        placed += page.size();
    }
    EXPECT_EQ(placed, 4U);
}

// A row whose first line does not fit an empty page is placed as it is, over the page's foot (iText
// would never end).
TEST(ReportFlow, PlacesARowNoPageHoldsALineOfAsItIs)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("before", 13.5F, 0.0F, 0.0F));
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(ReportCell::ofParagraph(
        ReportParagraph::ofText("too high", ReportTextStyle::normalStyle(), 400.0F)));
    table.addCell(ReportCell::ofText("below", ReportTextStyle::normalStyle()));
    flow.add(table);
    ASSERT_EQ(flow.pages().size(), 3U);
    EXPECT_EQ(textsOn(flow.pages()[0]), (Texts{"before@49.5"}));
    EXPECT_EQ(textsOn(flow.pages()[1]), (Texts{"too high@438"}));
    EXPECT_EQ(textsOn(flow.pages()[2]), (Texts{"below@51.5"}));
}

// paragraphOverPages(): a paragraph longer than a page.
[[nodiscard]] ReportFlow paragraphOverPagesCase()
{
    std::string longText;
    for (int i = 0; i < 260; ++i)
    {
        longText += std::format("word{} ", i);
    }
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeHeading("Heading"));
    flow.add(probeParagraph(longText));
    flow.add(probeParagraph("After the long paragraph"));
    return flow;
}

TEST(ReportFlow, TakesAParagraphOverPagesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(paragraphOverPagesCase(), "paragraph-over-pages"));
}

/// spacingAtPageFoot()'s cases of @p count lines of 16 points and then the paragraphs @p then.
[[nodiscard]] ReportFlow linesThen(int count, std::initializer_list<ReportParagraph> then)
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, count, 16.0F);
    for (const ReportParagraph& paragraph : then)
    {
        flow.add(paragraph);
    }
    return flow;
}

// spacingAtPageFoot(): a spacing after that does not fit starts a new page, without it.
TEST(ReportFlow, DropsASpacingAfterThatDoesNotFit)
{
    EXPECT_TRUE(
        reportFlowMatchesProbe(linesThen(20, {probeLine("X after 20", 16.0F, 0.0F, 20.0F),
                                              probeLine("Y leading 10", 10.0F, 0.0F, 0.0F)}),
                               "spacing-at-page-foot/after-20-then-leading-10"));
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(20, {probeLine("X after 8", 16.0F, 0.0F, 8.0F),
                                                      probeLine("Y leading 4", 4.0F, 0.0F, 0.0F),
                                                      probeLine("Z leading 4", 4.0F, 0.0F, 0.0F)}),
                                       "spacing-at-page-foot/after-8-then-leading-4"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(linesThen(20, {probeLine("X after 12", 16.0F, 0.0F, 12.0F),
                                              probeLine("Y leading 0", 0.0F, 0.0F, 0.0F),
                                              probeLine("Z leading 16", 16.0F, 0.0F, 0.0F)}),
                               "spacing-at-page-foot/after-12-exactly"));
}

/// DesignReport's empty paragraph with a spacing after of @p after, below its title.
[[nodiscard]] ReportFlow emptyParagraphAfter(float after)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("title", 16.0F, 0.0F, 0.0F));
    flow.add(emptyParagraph(0.0F, after));
    flow.add(probeLine("heading leading 0", 0.0F, 0.0F, 3.0F));
    flow.add(probeLine("next", 16.0F, 0.0F, 0.0F));
    return flow;
}

TEST(ReportFlow, AnEmptyParagraphsSpacingAfterFitsOrStartsAPage)
{
    EXPECT_TRUE(reportFlowMatchesProbe(emptyParagraphAfter(400.0F),
                                       "spacing-at-page-foot/empty-paragraph-after-400"));
    EXPECT_TRUE(reportFlowMatchesProbe(emptyParagraphAfter(200.0F),
                                       "spacing-at-page-foot/empty-paragraph-after-200"));
}

// spacingAtPageFoot(): a spacing before starts a new page without it when the leading of the
// paragraph above no longer fits, and is carried over when it does not fit itself.
TEST(ReportFlow, TakesASpacingBeforeAtAPagesFootAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(
        linesThen(21, {probeLine("X before 12 leading 10", 10.0F, 12.0F, 0.0F)}),
        "spacing-at-page-foot/before-12-leading-10-after-21-lines"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(linesThen(21, {probeLine("X leading 10", 10.0F, 0.0F, 0.0F)}),
                               "spacing-at-page-foot/no-spacing-leading-10-after-21-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(
        linesThen(20, {probeLine("S6", 6.0F, 0.0F, 0.0F), probeLine("S6b", 6.0F, 0.0F, 0.0F),
                       probeLine("X before 8 leading 13.5", 13.5F, 8.0F, 0.0F)}),
        "spacing-at-page-foot/before-8-previous-leading-6"));
    EXPECT_TRUE(reportFlowMatchesProbe(
        linesThen(20, {probeLine("S6", 6.0F, 0.0F, 0.0F), probeLine("S6b", 6.0F, 0.0F, 0.0F),
                       probeLine("X before 8 leading 8", 8.0F, 8.0F, 0.0F)}),
        "spacing-at-page-foot/before-8-previous-leading-6-fits"));
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(20, {probeLine("X before 20", 16.0F, 20.0F, 0.0F),
                                                      probeLine("Y", 16.0F, 0.0F, 0.0F)}),
                                       "spacing-at-page-foot/before-20-after-20-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(19, {probeLine("X before 20", 16.0F, 20.0F, 0.0F),
                                                      probeLine("Y", 16.0F, 0.0F, 0.0F)}),
                                       "spacing-at-page-foot/before-20-after-19-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(20, {probeLine("X before 30", 16.0F, 30.0F, 0.0F),
                                                      probeLine("Y", 16.0F, 0.0F, 0.0F)}),
                                       "spacing-at-page-foot/before-30-after-20-lines"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(linesThen(21, {probeLine("X before 30", 16.0F, 30.0F, 0.0F)}),
                               "spacing-at-page-foot/before-30-after-21-lines"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(linesThen(20, {probeLine("X before 28 leading 0", 0.0F, 28.0F, 0.0F),
                                              probeLine("Y", 16.0F, 0.0F, 0.0F)}),
                               "spacing-at-page-foot/before-28-exactly"));
}

/// carriedSpacing(): a line, a paragraph with a spacing before of @p before and a line.
[[nodiscard]] ReportFlow carriedSpacingCase(float before)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("first", 13.5F, 0.0F, 0.0F));
    flow.add(probeLine("spaced", 13.5F, before, 0.0F));
    flow.add(probeLine("next", 13.5F, 0.0F, 0.0F));
    return flow;
}

// carriedSpacing(): a spacing before that is carried to a new page and leaves the paragraph's
// line no room there uses that page: it stays blank, and the paragraph starts the next one.
TEST(ReportFlow, ASpacingThatFillsAPageLeavesItBlankAsITextDoes)
{
    const ReportFlow higher = carriedSpacingCase(400.0F);
    EXPECT_TRUE(reportFlowMatchesProbe(higher, "spacing-at-page-foot/before-400-after-a-line"));
    ASSERT_EQ(higher.pages().size(), 3U);
    EXPECT_TRUE(higher.pages()[1].empty());
    EXPECT_TRUE(reportFlowMatchesProbe(carriedSpacingCase(340.0F),
                                       "spacing-at-page-foot/before-340-after-a-line"));
}

// spacingAtPageFoot(): MonteCarloReport's heading, subheading and paragraph at a foot.
TEST(ReportFlow, TakesTheMonteCarloReportsHeadingsAtAPagesFootAsITextDoes)
{
    const std::initializer_list<ReportParagraph> headings = {
        probeHeading("Heading"), probeSubheading("Subheading"), probeParagraph("Paragraph"),
        probeSubheading("Second subheading")};
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(19, headings),
                                       "spacing-at-page-foot/headings-after-19-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(20, headings),
                                       "spacing-at-page-foot/headings-after-20-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(linesThen(21, headings),
                                       "spacing-at-page-foot/headings-after-21-lines"));
}

/// tablesAtPageFoot()'s first five cases for a table with @p headerRows header rows.
[[nodiscard]] ReportFlow footTableCase(int which, int headerRows)
{
    ReportFlow flow = probeFlow(kProbeA6);
    switch (which)
    {
        case 0:  // the spacing before does not fit
            addProbeLines(flow, 21, 16.0F);
            flow.add(footTable(20.0F, 0.0F, headerRows, 1, "T"));
            return flow;
        case 1:  // the spacing fits, the first row (or the header row) does not
            addProbeLines(flow, 21, 16.0F);
            flow.add(footTable(5.0F, 0.0F, headerRows, 2, "T"));
            break;
        case 2:  // the spacing and one row fit
            addProbeLines(flow, 20, 16.0F);
            flow.add(footTable(5.0F, 10.0F, headerRows, 3, "T"));
            break;
        case 3:  // the spacing and two rows fit
            addProbeLines(flow, 19, 16.0F);
            flow.add(footTable(5.0F, 10.0F, headerRows, 6, "T"));
            break;
        default:  // two tables, the second moves
            addProbeLines(flow, 19, 16.0F);
            flow.add(footTable(5.0F, 10.0F, headerRows, 2 - headerRows, "A"));
            flow.add(footTable(5.0F, 10.0F, headerRows, 2, "B"));
            flow.add(probeLine("after B", 13.5F, 0.0F, 0.0F));
            return flow;
    }
    flow.add(probeLine("after the table", 13.5F, 0.0F, 0.0F));
    return flow;
}

// tablesAtPageFoot(): where a table without header rows starts that does not fit.
TEST(ReportFlow, MovesATableWithoutHeaderRowsAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(0, 0),
                                       "tables-at-page-foot/plain-before-20-after-21-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(1, 0),
                                       "tables-at-page-foot/plain-before-5-after-21-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(2, 0),
                                       "tables-at-page-foot/plain-before-5-after-20-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(3, 0),
                                       "tables-at-page-foot/plain-before-5-after-19-lines"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(footTableCase(4, 0), "tables-at-page-foot/plain-two-tables"));
}

// tablesAtPageFoot(): the same for a table with a header row, whose spacing before is not added
// again once it fit.
TEST(ReportFlow, MovesATableWithAHeaderRowAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(0, 1),
                                       "tables-at-page-foot/header-before-20-after-21-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(1, 1),
                                       "tables-at-page-foot/header-before-5-after-21-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(2, 1),
                                       "tables-at-page-foot/header-before-5-after-20-lines"));
    EXPECT_TRUE(reportFlowMatchesProbe(footTableCase(3, 1),
                                       "tables-at-page-foot/header-before-5-after-19-lines"));
    EXPECT_TRUE(
        reportFlowMatchesProbe(footTableCase(4, 1), "tables-at-page-foot/header-two-tables"));
}

/// footTableWithLongRow(): footTable() whose body row @p longRow holds a text of three lines.
[[nodiscard]] ReportTable footTableWithLongRow(int headerRows, int longRow, int rows)
{
    ReportTable table = ReportTable::ofColumns(1);
    table.setSpacingBefore(5.0F);
    table.setSpacingAfter(10.0F);
    for (int i = 0; i < headerRows; ++i)
    {
        table.addCell(probeBodyCell(std::format("T head {}", i)));
    }
    table.setHeaderRows(headerRows);
    for (int i = 0; i < rows; ++i)
    {
        table.addCell(probeBodyCell(i == longRow
                                        ? std::format("T long row {}: {}", i, kProbeLongText)
                                        : std::format("T row {}", i)));
    }
    return table;
}

/// tablesAtPageFoot()'s cases of a long row: @p count lines, a line of leading 8 or not, the
/// table.
[[nodiscard]] ReportFlow longRowCase(int count, bool leadingEight, const ReportTable& table)
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, count, 16.0F);
    if (leadingEight)
    {
        flow.add(probeLine("leading 8", 8.0F, 0.0F, 0.0F));
    }
    flow.add(table);
    flow.add(probeLine("after the table", 13.5F, 0.0F, 0.0F));
    return flow;
}

// tablesAtPageFoot(): a row of three lines of which two would fit the rest of the page.
TEST(ReportFlow, SplitsARowAtAPagesFootOnlyWhereITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(longRowCase(20, false, footTableWithLongRow(0, 0, 2)),
                                       "tables-at-page-foot/plain-long-first-row"));
    EXPECT_TRUE(reportFlowMatchesProbe(longRowCase(19, true, footTableWithLongRow(1, 0, 2)),
                                       "tables-at-page-foot/header-long-first-row"));
    EXPECT_TRUE(reportFlowMatchesProbe(longRowCase(19, true, footTableWithLongRow(0, 1, 3)),
                                       "tables-at-page-foot/plain-long-second-row"));
    EXPECT_TRUE(reportFlowMatchesProbe(longRowCase(19, false, footTableWithLongRow(1, 1, 3)),
                                       "tables-at-page-foot/header-long-second-row"));
}

/// oneLineAtTheFoot(): a line with a spacing after of @p after, a table with one header row and
/// the rows @p rows, and a line.
[[nodiscard]] ReportFlow oneLineAtTheFootCase(float after, int columns,
                                              std::initializer_list<ReportCell> rows)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("first", 16.0F, 0.0F, after));
    ReportTable table = ReportTable::ofColumns(columns);
    for (int i = 0; i < columns; ++i)
    {
        table.addCell(probeBodyCell("head"));
    }
    table.setHeaderRows(1);
    for (const ReportCell& cell : rows)
    {
        table.addCell(cell);
    }
    flow.add(table);
    flow.add(probeLine("after the table", 13.5F, 0.0F, 0.0F));
    return flow;
}

// oneLineAtTheFoot(): below header rows a row is not started where exactly its first line would
// fit; it is where the second line ends exactly at the foot, or where another cell's first line
// ends above it.
TEST(ReportFlow, StartsARowOnlyWhereITextFindsRoomForALine)
{
    EXPECT_TRUE(reportFlowMatchesProbe(
        oneLineAtTheFootCase(308.0F, 1, {probeBodyCell("one\ntwo"), probeBodyCell("last row")}),
        "tables-at-page-foot/header-one-line-exactly"));
    EXPECT_TRUE(reportFlowMatchesProbe(
        oneLineAtTheFootCase(302.0F, 1,
                             {probeBodyCell("one\ntwo\nthree"), probeBodyCell("last row")}),
        "tables-at-page-foot/header-two-lines-exactly"));
    EXPECT_TRUE(reportFlowMatchesProbe(
        oneLineAtTheFootCase(
            302.5F, 2,
            {probeCreatedCell("one\ntwo"), probeBodyCell("small one\nsmall two\nsmall three")}),
        "tables-at-page-foot/header-one-line-exactly-beside-another"));
}

/// tablesAtPageFoot()'s cases of a table with a spacing after of 10 below 20 lines.
[[nodiscard]] ReportFlow tableAfterTenCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, 20, 16.0F);
    flow.add(footTable(0.0F, 10.0F, 0, 2, "T"));
    return flow;
}

// tablesAtPageFoot(): a table's spacing after is no more than the page has left.
TEST(ReportFlow, CutsATablesSpacingAfterAtThePagesFoot)
{
    ReportFlow zero = tableAfterTenCase();
    zero.add(probeLine("after the table, leading 0", 0.0F, 0.0F, 0.0F));
    zero.add(probeLine("next", 16.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(zero, "tables-at-page-foot/after-10-then-leading-0"));
    ReportFlow six = tableAfterTenCase();
    six.add(probeLine("after the table, leading 6", 6.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(six, "tables-at-page-foot/after-10-then-leading-6"));
    ReportFlow three = tableAfterTenCase();
    three.add(probeLine("after the table, leading 3", 3.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(three, "tables-at-page-foot/after-10-then-leading-3"));
    ReportFlow table = tableAfterTenCase();
    table.add(footTable(5.0F, 10.0F, 0, 2, "U"));
    EXPECT_TRUE(reportFlowMatchesProbe(table, "tables-at-page-foot/after-10-then-a-table"));
}

// tablesAtPageFoot(), "exactly" and "heading-left-alone".
TEST(ReportFlow, ATableMayEndExactlyAtThePagesFoot)
{
    ReportTable three = footTable(0.0F, 0.0F, 0, 3, "T");
    EXPECT_TRUE(
        reportFlowMatchesProbe(longRowCase(19, true, three), "tables-at-page-foot/exactly"));
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, 19, 16.0F);
    flow.add(configurationHeading("[A8-3]", 25.0F, 3.0F));
    flow.add(three);
    flow.add(probeLine("after the table", 13.5F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "tables-at-page-foot/heading-left-alone"));
}

/// boxes()'s cases of 15 lines of 16 points and an image 100 wide.
[[nodiscard]] ReportFlow imageAfterFifteenLines(float height)
{
    ReportFlow flow = probeFlow(kProbeA6);
    addProbeLines(flow, 15, 16.0F);
    addImage(flow, 100.0F, height);
    flow.add(probeLine("after the image", 16.0F, 0.0F, 0.0F));
    return flow;
}

// boxes(), "boxes/fitting": images in the flow.
[[nodiscard]] ReportFlow boxesFittingCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeHeading("Heading"));
    addImage(flow, 100.0F, 150.0F);
    flow.add(probeLine("after the image", 16.0F, 0.0F, 0.0F));
    addImage(flow, 225.0F, 30.0F);
    addImage(flow, 60.0F, 30.0F);
    flow.add(probeSubheading("After three images"));
    return flow;
}

TEST(ReportFlow, PutsPicturesIntoTheFlowAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(boxesFittingCase(), "boxes/fitting"));
    ReportFlow notFitting = imageAfterFifteenLines(150.0F);
    notFitting.newPage(true);
    notFitting.add(probeLine("next page", 16.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(notFitting, "boxes/not-fitting"));
    // The fit: the picture's height against the room left, without the half leading above it.
    EXPECT_TRUE(reportFlowMatchesProbe(imageAfterFifteenLines(108.0F), "boxes/fits-exactly"));
    EXPECT_TRUE(reportFlowMatchesProbe(imageAfterFifteenLines(108.5F), "boxes/just-too-high"));
}

// boxes(): an image higher than a page.
TEST(ReportFlow, PutsAPictureHigherThanAPageAsITextDoes)
{
    ReportFlow first = probeFlow(kProbeA6);
    first.add(probeLine("first", 16.0F, 0.0F, 0.0F));
    first.newPage(true);
    addImage(first, 100.0F, 400.0F);
    first.add(probeLine("after the high image", 16.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(first, "boxes/higher-than-a-page-first"));

    ReportFlow afterText = probeFlow(kProbeA6);
    afterText.add(probeLine("heading", 16.0F, 0.0F, 0.0F));
    addImage(afterText, 100.0F, 400.0F);
    afterText.add(probeLine("after the high image", 16.0F, 0.0F, 0.0F));
    afterText.newPage(true);
    afterText.add(probeLine("next page", 16.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(afterText, "boxes/higher-than-a-page-after-text"));

    // After a paragraph of leading 0 at the page's top nothing of the page's height is used.
    ReportFlow atTheTop = probeFlow(kProbeA6);
    atTheTop.add(probeLine("leading 0", 0.0F, 0.0F, 0.0F));
    addImage(atTheTop, 100.0F, 400.0F);
    atTheTop.add(probeLine("after the high image", 16.0F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(atTheTop, "boxes/after-leading-0-at-the-top"));
}

// boxes(), "boxes/heading-table-image": MonteCarloReport's landing page.
[[nodiscard]] ReportFlow headingTableImageCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeHeading("Landing dispersion: Sustainer"));
    ReportTable table = probeTable({1.4F, 1.4F, 1.4F, 1.4F});
    for (int i = 0; i < 12; ++i)
    {
        addProbeLabelValue(table, std::format("L{}", i), std::format("v{}", i));
    }
    flow.add(table);
    addImage(flow, 225.0F, 131.79F);
    flow.newPage(true);
    flow.add(probeHeading("Flight metrics: Sustainer"));
    return flow;
}

// boxes(), "boxes/table-after-image".
[[nodiscard]] ReportFlow tableAfterImageCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeHeading("Heading"));
    addImage(flow, 100.0F, 50.0F);
    ReportTable table = probeTable({1.0F, 1.0F});
    addProbeLabelValue(table, "label", "value");
    flow.add(table);
    addImage(flow, 100.0F, 50.0F);
    flow.add(probeHeading("After the image"));
    return flow;
}

TEST(ReportFlow, PutsPicturesAndTablesBelowEachOtherAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(headingTableImageCase(), "boxes/heading-table-image"));
    EXPECT_TRUE(reportFlowMatchesProbe(tableAfterImageCase(), "boxes/table-after-image"));
}

// ---- the open line: the parts detail's phrases and tabs

/// ITextHelper.createCell(text, BOTTOM).
[[nodiscard]] ReportCell gridCell(std::string_view text)
{
    ReportCell cell   = probeCreatedCell(text);
    cell.borderBottom = true;
    return cell;
}

/// emptyGrid(): the parts detail's grid, without a row.
[[nodiscard]] ReportTable emptyGrid()
{
    return ReportTable::ofColumns(7);
}

/// grid(): a grid with one row, an empty icon cell, a name over two columns and four cells with
/// a bottom border. On an A6 page it is 44.5 high.
[[nodiscard]] ReportTable gridOf(std::string_view name)
{
    ReportTable grid = emptyGrid();
    ReportCell  icon;
    icon.horizontalAlignment = ReportAlignment::CENTER;
    icon.verticalAlignment   = ReportCell::VerticalAlignment::MIDDLE;
    grid.addCell(icon);
    grid.addCell(probeNameCell(name, 2, std::nullopt));
    grid.addCell(gridCell("Cardboard"));
    ReportCell empty;
    empty.borderBottom = true;
    grid.addCell(empty);
    grid.addCell(gridCell("Len: 10 cm"));
    grid.addCell(gridCell("Mass: 12.5 g"));
    return grid;
}

/// ITextHelper.createPhrase(text), or new Phrase(leading, text, NORMAL).
[[nodiscard]] ReportParagraph phraseOf(std::string_view text,
                                       float            leading = ReportParagraph::kDefaultLeading)
{
    return ReportParagraph::ofText(std::string(text), ReportTextStyle::normalStyle(), leading);
}

/// PrintUtilities.addText(d, BIG_BOLD, "Parts Detail").
void addPartsDetailTitle(ReportFlow& flow)
{
    flow.add(ReportParagraph::ofText("Parts Detail", ReportTextStyle::bigBoldStyle(),
                                     ReportParagraph::kDefaultLeading));
}

/// tab(): the tab before an assembly's phrase at @p level.
void addLevelTab(ReportFlow& flow, int level)
{
    flow.addTab(static_cast<float>((level - 1) * 10));
}

/// fill(): two paragraphs of one line, the second's baseline @p used below the top margin.
void fillTo(ReportFlow& flow, float used)
{
    const ReportTextStyle normal = ReportTextStyle::normalStyle();
    flow.add(ReportParagraph::ofText("Filled", normal, used - 16.0F));
    flow.add(ReportParagraph::ofText(std::format("to {:.1f}", used), normal, 16.0F));
}

constexpr std::string_view kLongStage =
    "Stage: A stage whose name is long enough to need a second line on a page as narrow as this "
    "one";

// phraseThenTable(): the parts detail's document level.
[[nodiscard]] ReportFlow phraseThenTableCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    addPartsDetailTitle(flow);
    // A stage at level 1: no tab.
    flow.addPhrase(phraseOf("Stage: Sustainer"));
    // A pod set at level 2: the grid so far, a tab, the phrase.
    flow.add(gridOf("Nose cone"));
    addLevelTab(flow, 2);
    flow.addPhrase(phraseOf("Pod set: Pods"));
    // A booster at level 3, and in it an assembly without a part: its grid is empty.
    flow.add(gridOf("Pod body"));
    addLevelTab(flow, 3);
    flow.addPhrase(phraseOf("Booster set: Boosters"));
    flow.add(emptyGrid());
    addLevelTab(flow, 4);
    flow.addPhrase(phraseOf("Pod set: Empty pods"));
    // The next stage at level 1: no tab, the phrase goes on the open line.
    flow.add(emptyGrid());
    flow.addPhrase(phraseOf("Stage: Booster"));
    flow.add(gridOf("Body tube"));
    // What follows the parts detail: a new page.
    flow.newPage(false);
    addPartsDetailTitle(flow);
    flow.addPhrase(phraseOf(kLongStage));
    flow.add(gridOf("Nose cone"));
    flow.addPhrase(phraseOf("Stage: Last"));
    return flow;
}

TEST(ReportFlow, PutsThePartsDetailsPhrasesAndGridsAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(phraseThenTableCase(), "phrase-then-table"));
}

TEST(ReportFlow, APhraseStaysOnALineThatIsOpen)
{
    ReportFlow flow = probeFlow(kProbeA6);
    EXPECT_FALSE(flow.isLineOpen());
    flow.addPhrase(phraseOf("Stage: One ", 20.0F));
    EXPECT_TRUE(flow.isLineOpen());
    EXPECT_FALSE(flow.isPageEmpty());
    EXPECT_EQ(flow.currentLeading(), 20.0F);
    // Nothing of the page's height is used until the line ends, and the line is on its page.
    EXPECT_EQ(flow.y(), 36.0F);
    ASSERT_EQ(flow.pages().size(), 1U);
    ASSERT_EQ(flow.pages().front().size(), 1U);
    EXPECT_EQ(flow.pages().front().front().textString(), "Stage: One ");
    EXPECT_EQ(flow.pages().front().front().origin(), (Point2D{36.0, 56.0}));
    // The next phrase goes on behind it; a higher leading lowers the whole line.
    flow.addPhrase(phraseOf("and more", 30.0F));
    ASSERT_EQ(flow.pages().front().size(), 2U);
    EXPECT_EQ(flow.pages().front()[0].origin().y, 66.0);
    EXPECT_EQ(flow.pages().front()[1].origin().y, 66.0);
    EXPECT_EQ(flow.pages().front()[1].origin().x,
              static_cast<double>(36.0F + flow.pages().front()[0].width()));
    // A table ends the line and starts one leading lower.
    flow.add(gridOf("Nose cone"));
    EXPECT_FALSE(flow.isLineOpen());
    EXPECT_EQ(flow.y(), 36.0F + 30.0F + 30.0F + 44.5F);
}

TEST(ReportFlow, ATabMovesWhatFollowsOnTheOpenLine)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.addTab(20.0F);
    // A tab alone holds the line and the page, with nothing to draw.
    EXPECT_TRUE(flow.isLineOpen());
    EXPECT_FALSE(flow.isPageEmpty());
    ASSERT_EQ(flow.pages().size(), 1U);
    EXPECT_TRUE(flow.pages().front().empty());
    flow.addPhrase(phraseOf("Pod set: Pods"));
    ASSERT_EQ(flow.pages().front().size(), 1U);
    EXPECT_EQ(flow.pages().front().front().origin(), (Point2D{56.0, 52.0}));
}

// phraseAtThePageFoot(): an assembly's phrase where the page ends.
TEST(ReportFlow, AnOpenLineThatDoesNotFitMovesToANewPageWhenItEnds)
{
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, 340.0F);
    addLevelTab(flow, 2);
    flow.addPhrase(phraseOf("Pod set: Pods"));
    // Until the grid ends it, the line stands below the page's foot.
    ASSERT_EQ(flow.pages().size(), 1U);
    EXPECT_EQ(flow.pages().front().back().origin(), (Point2D{46.0, 392.0}));
    flow.add(gridOf("Pod body"));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "phrase-foot-line"));
}

/// A phrase and a grid on a page filled to @p used.
[[nodiscard]] ReportFlow phraseAtTheFootCase(float used)
{
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, used);
    flow.addPhrase(phraseOf("Stage: Booster"));
    flow.add(gridOf("Body tube"));
    return flow;
}

TEST(ReportFlow, AGridBelowAnOpenLineAtThePageFootGoesToTheNextPage)
{
    // The line fits, the leading below it does not: 325 + 16 + 16 > 348.
    EXPECT_TRUE(reportFlowMatchesProbe(phraseAtTheFootCase(325.0F), "phrase-foot-leading"));
    // The line and the leading fit, the grid's row does not: 310 + 16 + 16 + 44.5 > 348.
    EXPECT_TRUE(reportFlowMatchesProbe(phraseAtTheFootCase(310.0F), "phrase-foot-row"));
    // Everything fits, to the point: 271.5 + 16 + 16 + 44.5 = 348.
    EXPECT_TRUE(reportFlowMatchesProbe(phraseAtTheFootCase(271.5F), "phrase-foot-fits"));
}

TEST(ReportFlow, ANewPageLeavesTheOpenLineWhereItIsAlsoBelowTheFoot)
{
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, 340.0F);
    flow.addPhrase(phraseOf("Stage: Empty"));
    flow.add(emptyGrid());
    flow.newPage(false);
    EXPECT_FALSE(flow.isLineOpen());
    addPartsDetailTitle(flow);
    flow.addPhrase(phraseOf("Stage: Another empty one"));
    flow.add(emptyGrid());
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "phrase-foot-open"));
}

/// A phrase that wraps and a grid on a page filled to @p used.
[[nodiscard]] ReportFlow wrappedPhraseAtTheFootCase(float used)
{
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, used);
    flow.addPhrase(phraseOf(kLongStage));
    flow.add(gridOf("Nose cone"));
    return flow;
}

TEST(ReportFlow, APhraseThatWrapsAtThePageFootGoesOnOnTheNextPage)
{
    // Its first line does not fit.
    EXPECT_TRUE(reportFlowMatchesProbe(wrappedPhraseAtTheFootCase(340.0F), "phrase-foot-wrap"));
    // Its first line fits, the second starts the next page.
    EXPECT_TRUE(
        reportFlowMatchesProbe(wrappedPhraseAtTheFootCase(330.0F), "phrase-foot-wrap-second"));
}

TEST(ReportFlow, AnOpenLineUnderALowerLeadingNeedsRoomForBoth)
{
    // The line of 16 fits, 328 + 16 <= 348, but under the leading of 10 that is current when it
    // ends it needs 26.
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, 328.0F);
    flow.addPhrase(phraseOf("Stage: Sixteen "));
    flow.addPhrase(phraseOf("and ten", 10.0F));
    flow.add(gridOf("Nose cone"));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "phrase-foot-leadings"));
}

/// paragraphAfterAPhrase(): a phrase and a paragraph with a spacing before on a page filled to
/// @p used.
[[nodiscard]] ReportFlow phraseThenParagraphCase(float used, float before)
{
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, used);
    flow.addPhrase(phraseOf("Stage: Booster"));
    flow.add(probeLine("next", 13.5F, before, 0.0F));
    return flow;
}

// paragraphAfterAPhrase(): the paragraph's leading, or its spacing before, is the current one when
// it ends the open line.
TEST(ReportFlow, AnOpenLineMovesWithTheParagraphBelowItAsITextDoes)
{
    // 325 + 16 <= 348 < 325 + 16 + 13.5.
    EXPECT_TRUE(
        reportFlowMatchesProbe(phraseThenParagraphCase(325.0F, 0.0F), "phrase-foot-paragraph"));
    EXPECT_TRUE(reportFlowMatchesProbe(phraseThenParagraphCase(317.0F, 0.0F),
                                       "phrase-foot-paragraph-fits"));
    // 330 + 16 <= 348 < 330 + 16 + 6.
    EXPECT_TRUE(reportFlowMatchesProbe(phraseThenParagraphCase(330.0F, 6.0F),
                                       "phrase-foot-spaced-paragraph"));
    // 348 < 340 + 16: the line stays, below the foot, and the spacing is dropped.
    EXPECT_TRUE(reportFlowMatchesProbe(phraseThenParagraphCase(340.0F, 6.0F),
                                       "phrase-foot-spaced-paragraph-alone"));
}

TEST(ReportFlow, AnOpenLineUnderALowerLeadingStaysAboveASpacing)
{
    // 328 + 16 <= 348, but under the leading of 10 that is current the line needs 26: the
    // paragraph starts the next page, without its spacing.
    ReportFlow flow = probeFlow(kProbeA6);
    fillTo(flow, 328.0F);
    flow.addPhrase(phraseOf("Stage: Sixteen "));
    flow.addPhrase(phraseOf("and ten", 10.0F));
    flow.add(probeLine("next", 13.5F, 6.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "phrase-foot-spaced-paragraph-leadings"));
}

// phraseTabsAndLeadings(), "phrase-tab-wrap".
[[nodiscard]] ReportFlow phraseTabWrapCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    // A tab and a phrase that wraps: its first line starts at the tab, the second at the margin.
    addLevelTab(flow, 3);
    flow.addPhrase(
        phraseOf("Booster set: A booster whose name is long enough to need a second "
                 "line on a page as narrow as this one"));
    flow.add(gridOf("Body tube"));
    // A phrase after another whose first word does not fit what the line has left.
    flow.addPhrase(phraseOf("Stage: A name that takes most of it "));
    flow.addPhrase(phraseOf("Unbreakablewordthatdoesnotfit and more"));
    flow.add(gridOf("Nose cone"));
    // A tab far to the right and a word longer than what is left of the line, then one longer
    // than a line.
    flow.addTab(200.0F);
    flow.addPhrase(phraseOf("Awordlongerthantherest of the line"));
    flow.add(gridOf("Transition"));
    flow.addTab(200.0F);
    flow.addPhrase(phraseOf("AnUnbreakableWordThatIsLongerThanAWholeLineOfThisNarrowPageIsWide"));
    flow.add(gridOf("Fins"));
    // A tab behind a phrase: back over it, and forward.
    flow.addPhrase(phraseOf("Stage: Over"));
    addLevelTab(flow, 2);
    flow.addPhrase(phraseOf("printed"));
    addLevelTab(flow, 16);
    flow.addPhrase(phraseOf("and on"));
    flow.add(gridOf("Launch lug"));
    return flow;
}

TEST(ReportFlow, BreaksAPhraseForWhatTheOpenLineHasLeft)
{
    EXPECT_TRUE(reportFlowMatchesProbe(phraseTabWrapCase(), "phrase-tab-wrap"));
}

// phraseTabsAndLeadings(), "phrase-leadings".
[[nodiscard]] ReportFlow phraseLeadingsCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    addPartsDetailTitle(flow);
    // Two phrases on one line, the second with a higher leading; then one with a lower leading.
    flow.addPhrase(phraseOf("Stage: Sixteen "));
    flow.addPhrase(phraseOf("and twenty-four", 24.0F));
    flow.add(gridOf("Nose cone"));
    flow.addPhrase(phraseOf("Stage: Twenty-four ", 24.0F));
    flow.addPhrase(phraseOf("and ten", 10.0F));
    flow.add(gridOf("Body tube"));
    // A tab under one leading and a phrase with a lower one.
    flow.addPhrase(phraseOf("Stage: Twenty-four", 24.0F));
    flow.add(gridOf("Transition"));
    addLevelTab(flow, 2);
    flow.addPhrase(phraseOf("Pod set: Ten", 10.0F));
    flow.add(gridOf("Pod body"));
    // A paragraph ends the open line, and a phrase after it starts a new one.
    flow.addPhrase(phraseOf("Stage: Before a paragraph"));
    flow.add(ReportParagraph::ofText("A paragraph", ReportTextStyle::normalStyle()));
    flow.addPhrase(phraseOf("Stage: After it"));
    flow.add(gridOf("Fins"));
    return flow;
}

TEST(ReportFlow, AnOpenLineIsAsHighAsTheHighestLeadingOnIt)
{
    EXPECT_TRUE(reportFlowMatchesProbe(phraseLeadingsCase(), "phrase-leadings"));
}

// phraseTabsAndLeadings(), "phrase-empty".
TEST(ReportFlow, AGridBelowAPhraseWithoutTextStartsLowerOnlyAfterALine)
{
    ReportFlow flow = probeFlow(kProbeA6);
    // A phrase without a chunk after a grid, and then a grid: nothing between them.
    flow.add(gridOf("Nose cone"));
    flow.addPhrase(ReportParagraph{});
    EXPECT_FALSE(flow.isLineOpen());
    flow.add(gridOf("Body tube"));
    // The same after a paragraph: the phrase's leading between them.
    flow.add(ReportParagraph::ofText("A paragraph", ReportTextStyle::normalStyle()));
    flow.addPhrase(ReportParagraph{});
    flow.add(gridOf("Transition"));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "phrase-empty"));
}

// phraseTabsAndLeadings(), "phrase-line-feed".
[[nodiscard]] ReportFlow phraseLineFeedCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    addPartsDetailTitle(flow);
    // A line feed in a name, at its end, and two of them.
    flow.addPhrase(phraseOf("Stage: Two\nlines"));
    flow.add(gridOf("Nose cone"));
    flow.addPhrase(phraseOf("Stage: Ends with a line feed\n"));
    flow.add(emptyGrid());
    addLevelTab(flow, 2);
    flow.addPhrase(phraseOf("Pod set: Next"));
    flow.add(gridOf("Pod body"));
    flow.addPhrase(phraseOf("Stage: Ends with one before a grid\n"));
    flow.add(gridOf("Body tube"));
    flow.addPhrase(phraseOf("Stage: Two\n\nline feeds"));
    flow.add(gridOf("Transition"));
    return flow;
}

TEST(ReportFlow, ALineFeedInAPhraseEndsTheOpenLine)
{
    EXPECT_TRUE(reportFlowMatchesProbe(phraseLineFeedCase(), "phrase-line-feed"));
    ReportFlow flow = probeFlow(kProbeA6);
    flow.addPhrase(phraseOf("Stage: Ends with a line feed\n"));
    EXPECT_FALSE(flow.isLineOpen());
    EXPECT_EQ(flow.y(), 52.0F);
}

/// Where the first text @p text of @p flow's first page starts; (-1, -1) and a failure when the
/// page has none.
[[nodiscard]] Point2D originOf(const ReportFlow& flow, std::string_view text)
{
    for (const PrintItem& item : flow.pages().front())
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.textString() == text)
        {
            return item.origin();
        }
    }
    ADD_FAILURE() << "no text \"" << text << "\" on the page";
    return {-1.0, -1.0};
}

// paragraphAfterAPhrase(), "phrase-then-image": a picture behind a phrase, which no report has.
// iText does not end the open line: it draws the picture over it, 8 below where the line starts,
// and the line takes its height afterwards. QtRocket ends the line first, so that the picture
// stands below it; what follows is where iText puts it.
TEST(ReportFlow, APictureEndsTheOpenLineUnlikeITexts)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("first", 16.0F, 0.0F, 0.0F));
    flow.addPhrase(phraseOf("Stage: Sustainer"));
    const Rectangle2D bounds = flow.addBox(PrintItem::Kind::CHART, 100.0F, 50.0F, 0);
    EXPECT_FALSE(flow.isLineOpen());
    flow.add(probeLine("next", 13.5F, 0.0F, 0.0F));
    EXPECT_EQ(originOf(flow, "Stage: Sustainer"), (Point2D{36.0, 68.0}));
    EXPECT_EQ(bounds, (Rectangle2D{98.5, 76.0, 100.0, 50.0}));
    EXPECT_EQ(originOf(flow, "next"), (Point2D{36.0, 139.5}));
    EXPECT_FALSE(reportFlowMatchesProbe(flow, "phrase-then-image"));
    const ReportProbePage& iText = reportProbeCase("phrase-then-image").pages.front();
    ASSERT_EQ(iText.images.size(), 1U);
    EXPECT_EQ(iText.images.front(), (Rectangle2D{98.5, 60.0, 100.0, 50.0}));
}

// phraseTabsAndLeadings(), "phrase-unprinted-grid": a grid without a row and then one with a row
// behind a phrase, which no report has (in the parts detail a phrase follows every grid but the
// last). iText forgets the phrase there: it draws the grid over the open line, from where the
// title ends, and puts what follows lower by the line's height. QtRocket ends the line as after a
// phrase, so that the grid stands below it.
TEST(ReportFlow, ATableThatIsNotPrintedLeavesTheLineOpen)
{
    ReportFlow flow = probeFlow(kProbeA6);
    addPartsDetailTitle(flow);
    flow.addPhrase(phraseOf("Stage: Before two grids"));
    flow.add(emptyGrid());
    EXPECT_TRUE(flow.isLineOpen());
    flow.add(gridOf("Nose cone"));
    EXPECT_FALSE(flow.isLineOpen());
    // The grid from 84 to 128.5, the paragraph 13.5 below it.
    EXPECT_EQ(flow.y(), 128.5F);
    flow.add(ReportParagraph::ofText("A paragraph", ReportTextStyle::normalStyle()));
    ASSERT_EQ(flow.pages().size(), 1U);
    EXPECT_EQ(originOf(flow, "Parts Detail"), (Point2D{36.0, 52.0}));
    EXPECT_EQ(originOf(flow, "Stage: Before two grids"), (Point2D{36.0, 68.0}));
    EXPECT_EQ(originOf(flow, "Nose cone").y, 98.0);
    EXPECT_EQ(originOf(flow, "A paragraph"), (Point2D{36.0, 142.0}));
    // What iText makes of it is not what QtRocket makes of it: the grid from 52, the paragraph
    // at 126.
    EXPECT_FALSE(reportFlowMatchesProbe(flow, "phrase-unprinted-grid"));
    const std::vector<std::string> iText =
        reportProbeTexts(reportProbeCase("phrase-unprinted-grid").pages.front());
    EXPECT_EQ(std::ranges::count(iText, "Stage: Before two grids"), 1);
}

}  // namespace
