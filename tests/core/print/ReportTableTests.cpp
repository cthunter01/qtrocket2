#include "QtRocket/print/ReportTable.h"

#include <array>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/ReportLayoutProbeTranscript.h"

// The tables of the printed reports. The cases named in the comments are those of
// tools/openrocket-print/probes/report-layout/probe/ReportLayoutProbe.java: each is built again
// here with the same texts and compared with what iText made of it.

namespace
{

using QtRocket::BugError;
using QtRocket::ComponentKind;
using QtRocket::PathSegment;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::Rectangle2D;
using QtRocket::ReportAlignment;
using QtRocket::ReportBox;
using QtRocket::ReportCell;
using QtRocket::ReportFlow;
using QtRocket::ReportParagraph;
using QtRocket::ReportTable;
using QtRocket::ReportTableRow;
using QtRocket::ReportTextStyle;
using QtRocket::Test::addProbeConfiguration;
using QtRocket::Test::addProbeHeaderRow;
using QtRocket::Test::addProbeLabelValue;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::kProbeA4;
using QtRocket::Test::kProbeA6;
using QtRocket::Test::kProbeWrappingTexts;
using QtRocket::Test::probeBodyCell;
using QtRocket::Test::probeCreatedCell;
using QtRocket::Test::probeFlow;
using QtRocket::Test::probeHeading;
using QtRocket::Test::probeHugeWord;
using QtRocket::Test::probeLine;
using QtRocket::Test::probeNameCell;
using QtRocket::Test::probeSubheading;
using QtRocket::Test::probeTable;
using QtRocket::Test::reportFlowMatchesProbe;
using QtRocket::Test::reportPagesMatchProbe;
using QtRocket::Test::ReportProbeCase;
using QtRocket::Test::ReportProbePage;
using QtRocket::Test::ReportProbeText;

/// ITextHelper.createCell(text, Rectangle.BOTTOM).
[[nodiscard]] ReportCell bottomCell(std::string_view text)
{
    ReportCell cell   = probeCreatedCell(text);
    cell.borderBottom = true;
    return cell;
}

/// ITextHelper.createCell(): no text, a bottom border.
[[nodiscard]] ReportCell emptyBottomCell()
{
    ReportCell cell;
    cell.borderBottom = true;
    return cell;
}

/// The rows of @p table laid out 200 points wide.
[[nodiscard]] std::vector<ReportTableRow> rowsOf(const ReportTable& table)
{
    return table.layOut(200.0F, bundledReportMeasurer());
}

/// What @p row draws at (36, 100), as high as it is.
[[nodiscard]] std::vector<PrintItem> itemsOf(const ReportTableRow& row)
{
    std::vector<PrintItem> items;
    row.appendItems(36.0F, 100.0F, row.height(), items);
    return items;
}

/// The texts among @p items, each "text@x,y".
[[nodiscard]] std::vector<std::string> textsAt(const std::vector<PrintItem>& items)
{
    std::vector<std::string> texts;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT)
        {
            texts.push_back(
                std::format("{}@{},{}", item.textString(), item.origin().x, item.origin().y));
        }
    }
    return texts;
}

/// The border lines among @p items, each "x1,y1-x2,y2", and an outline's corners the same way.
[[nodiscard]] std::vector<std::string> strokesAt(const std::vector<PrintItem>& items)
{
    std::vector<std::string> strokes;
    for (const PrintItem& item : items)
    {
        if (item.kind() != PrintItem::Kind::STROKE)
        {
            continue;
        }
        std::string text;
        for (const PathSegment& segment : item.path().segments())
        {
            text += segment.type == PathSegment::Type::CLOSE
                        ? "-close"
                        : std::format("{}{},{}", text.empty() ? "" : "-", segment.points.front().x,
                                      segment.points.front().y);
        }
        strokes.push_back(text);
    }
    return strokes;
}

using Texts = std::vector<std::string>;

// ---- ReportBox and ReportCell

TEST(ReportBox, AnIconNamesItsComponentsKind)
{
    const ReportBox box = ReportBox::forIcon(ComponentKind::NOSE_CONE, 19.2F, 14.4F);
    EXPECT_EQ(box.kind, PrintItem::Kind::ICON);
    EXPECT_EQ(box.width, 19.2F);
    EXPECT_EQ(box.height, 14.4F);
    EXPECT_EQ(PrintItem::box(box.kind, Rectangle2D{0.0, 0.0, 1.0, 1.0}, box.reference).iconKind(),
              ComponentKind::NOSE_CONE);
}

TEST(ReportCell, HasITextsDefaults)
{
    const ReportCell cell;
    EXPECT_TRUE(cell.paragraphs.empty());
    EXPECT_EQ(cell.table, nullptr);
    EXPECT_FALSE(cell.box.has_value());
    EXPECT_EQ(cell.paddingLeft, 2.0F);
    EXPECT_EQ(cell.paddingRight, 2.0F);
    EXPECT_EQ(cell.paddingTop, 2.0F);
    EXPECT_EQ(cell.paddingBottom, 2.0F);
    EXPECT_FALSE(cell.borderTop || cell.borderBottom || cell.borderLeft || cell.borderRight);
    EXPECT_EQ(cell.borderWidth, 0.5F);
    EXPECT_FALSE(cell.insetBorders);
    EXPECT_EQ(cell.colspan, 1);
    EXPECT_EQ(cell.horizontalAlignment, ReportAlignment::LEFT);
    EXPECT_EQ(cell.verticalAlignment, ReportCell::VerticalAlignment::TOP);
    EXPECT_EQ(cell.fixedHeight, 0.0F);
}

TEST(ReportCell, OfTextIsITextHelpersCell)
{
    const ReportCell cell = ReportCell::ofText("Altitude", ReportTextStyle::smallStyle());
    ASSERT_EQ(cell.paragraphs.size(), 1U);
    EXPECT_EQ(cell.paragraphs.front().runs.front().text, "Altitude");
    EXPECT_EQ(cell.paragraphs.front().runs.front().style, ReportTextStyle::smallStyle());
    EXPECT_EQ(cell.paragraphs.front().leading, 9.0F);
    EXPECT_EQ(cell.paddingTop, 2.0F);
}

TEST(ReportCell, OfPhraseHasTheFontsSizeAsItsLeadingAndThePadding)
{
    const ReportCell cell = ReportCell::ofPhrase("Seed", ReportTextStyle::boldStyle(), 3.0F);
    ASSERT_EQ(cell.paragraphs.size(), 1U);
    EXPECT_EQ(cell.paragraphs.front().leading, 9.0F);
    EXPECT_EQ(cell.paddingLeft, 3.0F);
    EXPECT_EQ(cell.paddingRight, 3.0F);
    EXPECT_EQ(cell.paddingTop, 3.0F);
    EXPECT_EQ(cell.paddingBottom, 3.0F);
}

TEST(ReportCell, ATableOrAPictureInACellHasNoPadding)
{
    const ReportCell nested = ReportCell::ofTable(ReportTable::ofColumns(2));
    ASSERT_NE(nested.table, nullptr);
    EXPECT_EQ(nested.table->columnCount(), 2);
    EXPECT_EQ(nested.paddingLeft, 0.0F);
    EXPECT_EQ(nested.paddingBottom, 0.0F);
    const ReportCell picture = ReportCell::ofBox(
        {.kind = PrintItem::Kind::CHART, .width = 4.0F, .height = 3.0F, .reference = 7});
    ASSERT_TRUE(picture.box.has_value());
    EXPECT_EQ(picture.box.value_or(ReportBox{}).reference, 7);
    EXPECT_EQ(picture.paddingTop, 0.0F);
    EXPECT_EQ(picture.paddingRight, 0.0F);
}

TEST(ReportCell, SetsItsBordersSideBySide)
{
    ReportCell cell;
    cell.setBorders(true, false, false, true);
    EXPECT_TRUE(cell.borderTop);
    EXPECT_FALSE(cell.borderBottom);
    EXPECT_FALSE(cell.borderLeft);
    EXPECT_TRUE(cell.borderRight);
}

// ---- ReportTable

TEST(ReportTable, NeedsColumnsOfAWidth)
{
    EXPECT_THROW(ReportTable(std::vector<float>{}), BugError);
    EXPECT_THROW(ReportTable({1.0F, 0.0F}), BugError);
    EXPECT_THROW(ReportTable({1.0F, -2.0F}), BugError);
    EXPECT_THROW((void)ReportTable::ofColumns(0), BugError);
}

TEST(ReportTable, HasNoSpacingsAndNoHeaderRowsAtFirst)
{
    ReportTable table({1.0F, 3.0F});
    EXPECT_EQ(table.columnCount(), 2);
    EXPECT_EQ(table.relativeWidths(), (std::vector<float>{1.0F, 3.0F}));
    EXPECT_EQ(table.spacingBefore(), 0.0F);
    EXPECT_EQ(table.spacingAfter(), 0.0F);
    EXPECT_EQ(table.headerRows(), 0);
    table.setSpacingBefore(5.0F);
    table.setSpacingAfter(10.0F);
    table.setHeaderRows(1);
    EXPECT_EQ(table.spacingBefore(), 5.0F);
    EXPECT_EQ(table.spacingAfter(), 10.0F);
    EXPECT_EQ(table.headerRows(), 1);
    EXPECT_EQ(ReportTable::ofColumns(3).relativeWidths(), (std::vector<float>{1.0F, 1.0F, 1.0F}));
}

TEST(ReportTable, FillsItsRowsCellByCell)
{
    ReportTable table = ReportTable::ofColumns(3);
    EXPECT_EQ(table.completeRowCount(), 0U);
    EXPECT_FALSE(table.isPrinted());
    table.addCell(probeBodyCell("a"));
    table.addCell(probeBodyCell("b"));
    EXPECT_EQ(table.rows().size(), 1U);
    EXPECT_EQ(table.completeRowCount(), 0U);
    table.addCell(probeBodyCell("c"));
    EXPECT_EQ(table.completeRowCount(), 1U);
    EXPECT_TRUE(table.isPrinted());
    table.addCell(probeBodyCell("d"));
    ASSERT_EQ(table.rows().size(), 2U);
    EXPECT_EQ(table.rows()[0].size(), 3U);
    EXPECT_EQ(table.rows()[1].size(), 1U);
    EXPECT_EQ(table.completeRowCount(), 1U);
    EXPECT_EQ(rowsOf(table).size(), 1U);
}

TEST(ReportTable, ACellTakesItsColumnsAndNoMoreThanItsRowHasLeft)
{
    ReportTable table = ReportTable::ofColumns(3);
    ReportCell  two   = probeBodyCell("two");
    two.colspan       = 2;
    table.addCell(two);
    ReportCell five = probeBodyCell("five");
    five.colspan    = 5;
    table.addCell(five);
    ASSERT_EQ(table.rows().size(), 1U);
    EXPECT_EQ(table.rows()[0][1].colspan, 1);
    EXPECT_EQ(table.completeRowCount(), 1U);
    ReportCell none = probeBodyCell("none");
    none.colspan    = 0;
    EXPECT_THROW(table.addCell(none), BugError);
}

TEST(ReportTable, IsPrintedOnlyWithARowBelowItsHeaderRows)
{
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(probeBodyCell("head"));
    table.setHeaderRows(1);
    EXPECT_FALSE(table.isPrinted());
    table.addCell(probeBodyCell("row"));
    EXPECT_TRUE(table.isPrinted());
    table.setHeaderRows(2);
    EXPECT_FALSE(table.isPrinted());
}

TEST(ReportTable, AColumnIsAsWideAsItsPartOfTheWidths)
{
    ReportTable table({1.0F, 3.0F});
    table.addCell(probeCreatedCell("a"));
    table.addCell(probeCreatedCell("b"));
    const std::vector<ReportTableRow> rows = rowsOf(table);
    ASSERT_EQ(rows.size(), 1U);
    // 50 and 150 points wide: the texts two points right of 36 and of 86, 2 + 13.5 below 100.
    EXPECT_EQ(textsAt(itemsOf(rows.front())), (Texts{"a@38,115.5", "b@88,115.5"}));
}

TEST(ReportTable, ARowIsAsHighAsItsHighestCell)
{
    ReportTable table = ReportTable::ofColumns(3);
    table.addCell(probeBodyCell("small"));
    table.addCell(ReportCell::ofPhrase("bold", ReportTextStyle::boldStyle(), 3.0F));
    table.addCell(probeCreatedCell("one\ntwo"));
    const std::vector<ReportTableRow> rows = rowsOf(table);
    ASSERT_EQ(rows.size(), 1U);
    // 3 + 6 + 3, 3 + 9 + 3 and 2 + 2 * 13.5 + 2.
    EXPECT_EQ(rows.front().height(), 31.0F);
    ReportTable fixed = ReportTable::ofColumns(1);
    ReportCell  cell  = probeBodyCell("small");
    cell.fixedHeight  = 40.0F;
    fixed.addCell(cell);
    EXPECT_EQ(rowsOf(fixed).front().height(), 40.0F);
    ReportTable empty = ReportTable::ofColumns(1);
    empty.addCell(ReportCell{});
    EXPECT_EQ(rowsOf(empty).front().height(), 4.0F);
}

TEST(ReportTable, DrawsABorderAlongEachSideAndAllFourAsOneOutline)
{
    ReportTable table = ReportTable::ofColumns(2);
    ReportCell  sides;
    sides.setBorders(true, true, true, false);
    sides.fixedHeight = 20.0F;
    table.addCell(sides);
    ReportCell box;
    box.setBorders(true, true, true, true);
    table.addCell(box);
    const std::vector<PrintItem> items = itemsOf(rowsOf(table).front());
    EXPECT_EQ(strokesAt(items), (Texts{"36,100-136,100", "36,120-136,120", "36,100-36,120",
                                       "136,120-236,120-236,100-136,100-close"}));
    ASSERT_FALSE(items.empty());
    EXPECT_EQ(items.front().stroke().getLineWidth(), 0.5F);
}

TEST(ReportTable, DrawsInsetBordersHalfTheirWidthInsideTheCell)
{
    ReportTable table = ReportTable::ofColumns(2);
    ReportCell  right;
    right.borderRight  = true;
    right.insetBorders = true;
    right.fixedHeight  = 20.0F;
    table.addCell(right);
    ReportCell all;
    all.setBorders(true, true, true, true);
    all.insetBorders = true;
    table.addCell(all);
    EXPECT_EQ(strokesAt(itemsOf(rowsOf(table).front())),
              (Texts{"135.75,100-135.75,120", "136,100.25-236,100.25", "136,119.75-236,119.75",
                     "136.25,100-136.25,120", "235.75,100-235.75,120"}));
}

TEST(ReportTable, ACellWithoutABorderWidthHasNoBorder)
{
    ReportTable table = ReportTable::ofColumns(1);
    ReportCell  cell;
    cell.setBorders(true, true, true, true);
    cell.borderWidth = 0.0F;
    table.addCell(cell);
    EXPECT_TRUE(itemsOf(rowsOf(table).front()).empty());
}

TEST(ReportTable, PutsAPictureAtTheLeftOrInTheMiddleOfItsCell)
{
    ReportTable table = ReportTable::ofColumns(2);
    table.addCell(ReportCell::ofBox(
        {.kind = PrintItem::Kind::CHART, .width = 40.0F, .height = 30.0F, .reference = 3}));
    ReportCell centred =
        ReportCell::ofBox(ReportBox::forIcon(ComponentKind::BODY_TUBE, 20.0F, 10.0F));
    centred.horizontalAlignment = ReportAlignment::CENTER;
    centred.verticalAlignment   = ReportCell::VerticalAlignment::MIDDLE;
    table.addCell(centred);
    const std::vector<ReportTableRow> rows = rowsOf(table);
    EXPECT_EQ(rows.front().height(), 30.0F);
    const std::vector<PrintItem> items = itemsOf(rows.front());
    ASSERT_EQ(items.size(), 2U);
    EXPECT_EQ(items[0], PrintItem::box(PrintItem::Kind::CHART, {36.0, 100.0, 40.0, 30.0}, 3));
    EXPECT_EQ(items[1], PrintItem::icon({176.0, 110.0, 20.0, 10.0}, ComponentKind::BODY_TUBE));
}

TEST(ReportTable, StretchesTheLastRowOfATableInACell)
{
    ReportTable nested = ReportTable::ofColumns(1);
    nested.addCell(bottomCell("first"));
    nested.addCell(bottomCell("last"));
    ReportTable table = ReportTable::ofColumns(2);
    table.addCell(ReportCell::ofTable(nested));
    ReportCell high;
    high.fixedHeight = 60.0F;
    table.addCell(high);
    const std::vector<ReportTableRow> rows = rowsOf(table);
    ASSERT_EQ(rows.size(), 1U);
    EXPECT_EQ(rows.front().height(), 60.0F);
    // The first row's bottom border is 17.5 below the top, the last one's at the cell's bottom.
    EXPECT_EQ(strokesAt(itemsOf(rows.front())), (Texts{"36,117.5-136,117.5", "36,160-136,160"}));
}

// ---- ReportTableRow::split()

/// A row of a cell with @p lines lines of 13.5 points and a cell with one line.
[[nodiscard]] ReportTableRow rowOfLines(int lines)
{
    std::string text;
    for (int i = 0; i < lines; ++i)
    {
        text += std::format("{}line {}", i == 0 ? "" : "\n", i);
    }
    ReportTable table = ReportTable::ofColumns(2);
    table.addCell(bottomCell(text));
    table.addCell(bottomCell("one"));
    return rowsOf(table).front();
}

TEST(ReportTableRow, SplitsIntoTheLinesThatFitAndTheRest)
{
    const ReportTableRow row = rowOfLines(4);
    EXPECT_EQ(row.height(), 58.0F);
    // 2 + 2 * 13.5 + 2 = 31 is room for two lines; 30.9 is not.
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> parts = row.split(31.0F);
    ASSERT_TRUE(parts.has_value());
    const ReportTableRow first = parts.has_value() ? parts->first : ReportTableRow{};
    const ReportTableRow rest  = parts.has_value() ? parts->second : ReportTableRow{};
    EXPECT_EQ(textsAt(itemsOf(first)),
              (Texts{"line 0@38,115.5", "line 1@38,129", "one@138,115.5"}));
    // The rest keeps the paddings: its second cell is empty and four points high.
    EXPECT_EQ(rest.height(), 31.0F);
    EXPECT_EQ(textsAt(itemsOf(rest)), (Texts{"line 2@38,115.5", "line 3@38,129"}));
    // Both parts keep the borders, which follow the height they are drawn with.
    std::vector<PrintItem> drawn;
    first.appendItems(36.0F, 100.0F, 50.0F, drawn);
    EXPECT_EQ(strokesAt(drawn), (Texts{"36,150-136,150", "136,150-236,150"}));
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> one = row.split(30.9F);
    ASSERT_TRUE(one.has_value());
    EXPECT_EQ(one.has_value() ? one->second.height() : 0.0F, 2.0F + (3.0F * 13.5F) + 2.0F);
}

TEST(ReportTableRow, IsNotSplitWhenNothingOfItFits)
{
    EXPECT_FALSE(rowOfLines(4).split(17.4F).has_value());
    EXPECT_TRUE(rowOfLines(4).split(17.5F).has_value());
    EXPECT_FALSE(rowOfLines(4).split(0.0F).has_value());
}

// iText starts a row where a cell's first line ends above the room's foot, not exactly at it; once
// it does, a line may end exactly there.
TEST(ReportTableRow, StartsOnlyWhereALineEndsAboveTheFoot)
{
    const ReportTableRow lines = rowOfLines(4);
    EXPECT_FALSE(lines.startsWithin(0.0F));
    EXPECT_FALSE(lines.startsWithin(17.4F));
    EXPECT_FALSE(lines.startsWithin(17.5F));
    EXPECT_TRUE(lines.startsWithin(17.51F));
    // A cell of a smaller style beside it: 3 + 6 + 3.
    ReportTable table = ReportTable::ofColumns(2);
    table.addCell(probeCreatedCell("one\ntwo"));
    table.addCell(probeBodyCell("small"));
    const ReportTableRow both = rowsOf(table).front();
    EXPECT_FALSE(both.startsWithin(12.0F));
    EXPECT_TRUE(both.startsWithin(12.5F));
}

TEST(ReportTableRow, StartsWhereAPictureFitsOrANestedTableHasRoom)
{
    ReportTable picture = ReportTable::ofColumns(1);
    picture.addCell(ReportCell::ofBox({.width = 50.0F, .height = 20.0F}));
    EXPECT_FALSE(rowsOf(picture).front().startsWithin(19.9F));
    EXPECT_TRUE(rowsOf(picture).front().startsWithin(20.0F));
    // A nested table starts whether a row of it fits or not.
    ReportTable nested = ReportTable::ofColumns(1);
    nested.addCell(probeCreatedCell("one"));
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(ReportCell::ofTable(nested));
    EXPECT_FALSE(rowsOf(table).front().startsWithin(0.0F));
    EXPECT_TRUE(rowsOf(table).front().startsWithin(1.0F));
}

// A nested row that does not fit is left to the second part, and split only when that part is
// split again.
TEST(ReportTableRow, SplitsANestedRowThatWasLeftToTheNextPage)
{
    ReportTable nested = ReportTable::ofColumns(1);
    nested.addCell(probeCreatedCell("one\ntwo\nthree\nfour"));
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(ReportCell::ofTable(nested));
    const ReportTableRow                                           row   = rowsOf(table).front();
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> parts = row.split(31.0F);
    ASSERT_TRUE(parts.has_value());
    const ReportTableRow left = parts.has_value() ? parts->second : ReportTableRow{};
    EXPECT_EQ(textsAt(itemsOf(parts.has_value() ? parts->first : row)), Texts{});
    EXPECT_EQ(left.height(), row.height());
    // The part that was left is split at its lines, below the nested cell's padding.
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> again = left.split(31.0F);
    ASSERT_TRUE(again.has_value());
    EXPECT_EQ(textsAt(itemsOf(again.has_value() ? again->first : row)),
              (Texts{"one@38,115.5", "two@38,129"}));
    EXPECT_EQ(textsAt(itemsOf(again.has_value() ? again->second : row)),
              (Texts{"three@38,115.5", "four@38,129"}));
}

TEST(ReportTableRow, KeepsTheRowsOfANestedTableWhole)
{
    ReportTable nested = ReportTable::ofColumns(1);
    nested.addCell(probeCreatedCell("a"));
    nested.addCell(probeCreatedCell("b\nc"));
    nested.addCell(probeCreatedCell("d"));
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(ReportCell::ofTable(nested));
    const ReportTableRow row = rowsOf(table).front();
    EXPECT_EQ(row.height(), 17.5F + 31.0F + 17.5F);
    // Room for the first row and half of the second: the second goes with the rest.
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> parts = row.split(40.0F);
    ASSERT_TRUE(parts.has_value());
    EXPECT_EQ(textsAt(itemsOf(parts.has_value() ? parts->first : ReportTableRow{})),
              (Texts{"a@38,115.5"}));
    EXPECT_EQ(parts.has_value() ? parts->second.height() : 0.0F, 48.5F);
    // Room for less than the first row: iText leaves the first part empty (the probe's case
    // "oversize-row/nested-row") and all of it to the rest.
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> none = row.split(17.0F);
    ASSERT_TRUE(none.has_value());
    EXPECT_EQ(textsAt(itemsOf(none.has_value() ? none->first : row)), Texts{});
    EXPECT_EQ(none.has_value() ? none->second.height() : 0.0F, row.height());
}

TEST(ReportTableRow, APictureGoesWhereItFitsAsAWhole)
{
    ReportTable table = ReportTable::ofColumns(2);
    table.addCell(ReportCell::ofBox(
        {.kind = PrintItem::Kind::FIGURE, .width = 10.0F, .height = 30.0F, .reference = 1}));
    table.addCell(probeCreatedCell("a\nb\nc"));
    const ReportTableRow                                           row   = rowsOf(table).front();
    const std::optional<std::pair<ReportTableRow, ReportTableRow>> parts = row.split(20.0F);
    ASSERT_TRUE(parts.has_value());
    const ReportTableRow first = parts.has_value() ? parts->first : ReportTableRow{};
    const ReportTableRow rest  = parts.has_value() ? parts->second : ReportTableRow{};
    EXPECT_EQ(itemsOf(first).size(), 1U);
    EXPECT_EQ(textsAt(itemsOf(first)), (Texts{"a@138,115.5"}));
    ASSERT_EQ(itemsOf(rest).size(), 3U);
    EXPECT_EQ(itemsOf(rest).front(),
              PrintItem::box(PrintItem::Kind::FIGURE, {36.0, 100.0, 10.0, 30.0}, 1));
}

// ---- the probe's cases of tables

// textCells(): MonteCarloReport's tables, cells made from a phrase.
[[nodiscard]] ReportFlow textCellsCase()
{
    ReportFlow flow = probeFlow(kProbeA4);
    flow.add(probeHeading("Simulation 1"));
    ReportTable summary = probeTable({1.2F, 2.3F, 1.2F, 2.3F});
    addProbeLabelValue(summary, "Flight configuration", "[A8-0]");
    addProbeLabelValue(summary, "Seed", "1234");
    addProbeLabelValue(summary, "Dispersed runs", "2");
    addProbeLabelValue(summary, "Analysis runtime", "0 s");
    flow.add(summary);
    flow.add(probeSubheading("Input uncertainties"));
    ReportTable uncertainties = probeTable({2.4F, 1.4F, 1.2F});
    addProbeHeaderRow(uncertainties, {"Parameter", "Distribution", "Spread"});
    uncertainties.addCell(probeBodyCell("Wind direction"));
    uncertainties.addCell(probeBodyCell("Uniform (\u00b1)"));
    uncertainties.addCell(probeBodyCell("5 \u00b0"));
    ReportCell none = probeBodyCell("No input uncertainty was enabled.");
    none.colspan    = 3;
    uncertainties.addCell(none);
    uncertainties.addCell(probeBodyCell("Launch rod angle"));
    ReportCell two = probeBodyCell("spans two columns");
    two.colspan    = 2;
    uncertainties.addCell(two);
    flow.add(uncertainties);
    flow.add(probeSubheading("Trajectory outcomes"));
    ReportTable outcomes = probeTable({2.4F, 1.0F, 1.0F, 1.0F});
    addProbeHeaderRow(outcomes, {"Trajectory", "Valid", "Failed", "Total"});
    for (const std::string_view value : {"Landing: Sustainer", "2", "0", "2"})
    {
        outcomes.addCell(probeBodyCell(value));
    }
    flow.add(outcomes);
    ReportTable metrics = probeTable({2.2F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F});
    addProbeHeaderRow(
        metrics, {"Metric", "Nominal", "Mean", "Median", "Std. dev.", "P5", "P95", "Valid runs"});
    for (const std::string_view value :
         {"Apogee (m)", "123.456", "123.456", "123.456", "123.456", "123.456", "123.456", "2 / 2"})
    {
        metrics.addCell(probeBodyCell(value));
    }
    flow.add(metrics);
    ReportTable narrow = probeTable({1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 9.0F});
    addProbeHeaderRow(narrow,
                      {"Standard deviation", "Valid runs", "A", "B", "C", "D", "E", "wide"});
    for (int i = 0; i < 8; ++i)
    {
        narrow.addCell(probeBodyCell(std::format("v{}", i)));
    }
    flow.add(narrow);
    return flow;
}

TEST(ReportTable, LaysOutCellsMadeFromAPhraseAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(textCellsCase(), "text-cells"));
}

/// One motor's row of DesignReport's motor table.
[[nodiscard]] std::vector<std::string> motorRow(std::string_view name, std::string_view size)
{
    return {std::string(name), "3.48 N", "0.663 s", "9.73 N",
            "2.32 Ns",         "5.49:1", "3.3 g",   std::string(size)};
}

[[nodiscard]] std::vector<std::string> c6Row()
{
    return {"C6", "4.74 N", "1.86 s", "14.1 N", "8.82 Ns", "1.18:1", "12.3 g", "18/70 mm"};
}

// compositeCells(): DesignReport's parent table with its two nested tables.
[[nodiscard]] ReportFlow compositeCellsCase()
{
    ReportFlow flow = probeFlow(kProbeA4);
    flow.add(ReportParagraph::ofText("Rocket Design", ReportTextStyle::bigBoldStyle(),
                                     ReportParagraph::kDefaultLeading));
    ReportParagraph space;
    space.spacingAfter = 120.0F;
    flow.add(space);
    addProbeConfiguration(flow, "[C6-3]", 0.0F, 8, {motorRow("E12 (\u00d72)", "54/156 mm")}, true);
    addProbeConfiguration(flow, "[AeroTech-H128W-M; C6-0]", 25.0F, 8,
                          {motorRow("AeroTech-H128W-M", "Supercalifragilistic"), c6Row()}, false);
    // Without motors: the motor table's header row is its last row, as high as its cell.
    addProbeConfiguration(flow, "[No motors]", 25.0F, 8, {}, false);
    // Without flight data: the parent table has one cell, an incomplete row.
    addProbeConfiguration(flow, std::nullopt, 25.0F, 0, {c6Row()}, false);
    flow.add(ReportParagraph::ofText("after the incomplete table", ReportTextStyle::normalStyle(),
                                     ReportParagraph::kDefaultLeading));
    return flow;
}

TEST(ReportTable, LaysOutTheDesignReportsNestedTablesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(compositeCellsCase(), "composite-cells"));
}

// wrapping(): WRAPPING_TEXTS in cells made from a phrase and in cells made by createCell().
[[nodiscard]] ReportFlow wrappingCase()
{
    ReportFlow  flow = probeFlow(kProbeA4);
    ReportTable text = probeTable({2.2F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F});
    addProbeHeaderRow(
        text, {"Metric", "Nominal", "Mean", "Median", "Std. dev.", "P5", "P95", "Valid runs"});
    ReportTable composite = ReportTable::ofColumns(8);
    for (std::size_t i = 0; i < kProbeWrappingTexts.size(); ++i)
    {
        for (std::size_t k = 0; k < 8; ++k)
        {
            const std::string_view value =
                kProbeWrappingTexts.at((i + k) % kProbeWrappingTexts.size());
            text.addCell(probeBodyCell(value));
            ReportCell cell  = probeCreatedCell(value);
            cell.paddingLeft = k == 0 ? 10.0F : cell.paddingLeft;
            composite.addCell(cell);
        }
    }
    flow.add(text);
    flow.add(composite);
    return flow;
}

TEST(ReportTable, BreaksLinesInCellsAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(wrappingCase(), "wrapping"));
}

// wrappingDates(): DATE_TEXTS and TWO_DATES on the page, in cells made from a phrase and in
// cells made by createCell(), each 68 points wide or nearly.
[[nodiscard]] ReportFlow wrappingDatesCase()
{
    static constexpr std::array<std::string_view, 4> kDateTexts{
        "Day 2026-12-24", "Day 2026-12-24 and 2026-12-24", "Day 2026-12-24 and 1999-01-02",
        "and 1999-01-02 was a day"};
    static constexpr std::string_view kTwoDates = "1999-01-02 2026-12-24 x";
    ReportFlow  flow      = probeFlow({.width = 140.0F, .height = 1000.0F, .rotation = 0});
    ReportTable text      = ReportTable::ofColumns(1);
    ReportTable composite = ReportTable::ofColumns(1);
    text.setSpacingBefore(5.0F);
    text.setSpacingAfter(10.0F);
    for (const std::string_view value : kDateTexts)
    {
        flow.add(ReportParagraph::ofText(std::string(value), ReportTextStyle::normalStyle()));
        text.addCell(
            ReportCell::ofPhrase(std::string(value), ReportTextStyle::normalStyle(), 3.0F));
        composite.addCell(probeCreatedCell(value));
    }
    flow.add(ReportParagraph::ofText(std::string(kTwoDates), ReportTextStyle::smallStyle()));
    text.addCell(probeBodyCell(kTwoDates));
    composite.addCell(probeCreatedCell(kTwoDates, ReportTextStyle::smallStyle()));
    flow.add(text);
    flow.add(composite);
    return flow;
}

TEST(ReportTable, KeepsADatesHyphensAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(wrappingDatesCase(), "wrapping-dates"));
}

/// A table of one column with a cell made by createCell() for each of @p texts.
[[nodiscard]] ReportTable oneColumnOf(std::initializer_list<std::string_view> texts)
{
    ReportTable table = ReportTable::ofColumns(1);
    for (const std::string_view text : texts)
    {
        table.addCell(probeCreatedCell(text));
    }
    return table;
}

// wrappingEdges(), "wrapping-edges/cell-blank-N": the room for the word, N - 1 blanks and a point
// between a cell's paddings.
[[nodiscard]] ReportFlow cellBlankCase(float blanks)
{
    const ReportTextStyle normal = ReportTextStyle::normalStyle();
    const float           room   = bundledReportMeasurer().textWidth("abcdefgh", normal) +
                                   (blanks * bundledReportMeasurer().textWidth(" ", normal)) + 1.0F;
    ReportFlow flow = probeFlow({.width = 72.0F + 4.0F + room, .height = 300.0F, .rotation = 0});
    flow.add(oneColumnOf({"abcdefgh   ij", "abcdefgh   ", "next"}));
    return flow;
}

TEST(ReportTable, ACellsLineLosesTheBlanksAtItsEnds)
{
    EXPECT_TRUE(reportFlowMatchesProbe(cellBlankCase(0.0F), "wrapping-edges/cell-blank-1"));
    EXPECT_TRUE(reportFlowMatchesProbe(cellBlankCase(1.0F), "wrapping-edges/cell-blank-2"));
    EXPECT_TRUE(reportFlowMatchesProbe(cellBlankCase(2.0F), "wrapping-edges/cell-blank-3"));
}

// blanksAndHugeWords(), "wrapping-edges/cell-leading-blank": a text that begins with a blank, or
// goes on with one after a line feed, and whose next word does not fit behind it leaves the line
// empty, and blanks alone are a line.
[[nodiscard]] ReportFlow cellLeadingBlankCase()
{
    ReportFlow  flow  = probeFlow({.width = 72.0F + 4.0F + 68.0F, .height = 400.0F, .rotation = 0});
    ReportTable table = ReportTable::ofColumns(1);
    for (const std::string_view text :
         {" supercalifragilistic", " ", "   ", " a b", "\n supercalifragilistic", "a\n   "})
    {
        table.addCell(probeBodyCell(text));
        ReportCell boxed = probeCreatedCell(text);
        boxed.setBorders(true, true, true, true);
        table.addCell(boxed);
    }
    table.addCell(probeBodyCell("next"));
    flow.add(table);
    return flow;
}

TEST(ReportTable, ABlankBeforeAWordThatDoesNotFitLeavesALineAsITextDoes)
{
    EXPECT_TRUE(
        reportFlowMatchesProbe(cellLeadingBlankCase(), "wrapping-edges/cell-leading-blank"));
}

// blanksAndHugeWords(), "wrapping-edges/cell-huge-word": a word of several lines, and the row
// they make over the page's foot.
[[nodiscard]] ReportFlow cellHugeWordCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("before", 13.5F, 0.0F, 0.0F));
    ReportTable table = ReportTable::ofColumns(4);
    table.addCell(probeBodyCell(probeHugeWord(700)));
    ReportCell boxed = probeCreatedCell(probeHugeWord(300));
    boxed.setBorders(true, true, true, true);
    table.addCell(boxed);
    table.addCell(probeBodyCell("short"));
    table.addCell(probeBodyCell("cell"));
    flow.add(table);
    flow.add(probeLine("next", 13.5F, 0.0F, 0.0F));
    return flow;
}

TEST(ReportTable, BreaksAWordOfManyLinesInACellAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(cellHugeWordCase(), "wrapping-edges/cell-huge-word"));
}

// wrappingEdges(), "wrapping-edges/cell-too-narrow".
TEST(ReportTable, ACellNarrowerThanACharacterTakesOneOnEachLine)
{
    ReportFlow flow = probeFlow({.width = 81.0F, .height = 300.0F, .rotation = 0});
    flow.add(oneColumnOf({"WW i"}));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "wrapping-edges/cell-too-narrow"));
}

/// A paragraph of a plain and a bold run with a date each.
[[nodiscard]] ReportParagraph twoDateRuns(float leading)
{
    ReportParagraph paragraph;
    paragraph.leading = leading;
    paragraph.runs.push_back({.text = "Day 2026-12-24 ", .style = ReportTextStyle::normalStyle()});
    paragraph.runs.push_back({.text = "and 1999-01-02", .style = ReportTextStyle::boldStyle()});
    return paragraph;
}

// wrappingEdges(), "wrapping-edges/runs-and-line-feeds".
[[nodiscard]] ReportFlow runsAndLineFeedsCase()
{
    ReportFlow  flow  = probeFlow({.width = 144.0F, .height = 400.0F, .rotation = 0});
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(ReportCell::ofParagraph(twoDateRuns(12.0F)));
    table.addCell(probeBodyCell("a\n\nb"));
    table.addCell(probeBodyCell("c \n d"));
    table.addCell(probeCreatedCell("e\n\nf"));
    flow.add(table);
    flow.add(ReportParagraph::ofText("g \n h", ReportTextStyle::normalStyle()));
    flow.add(twoDateRuns(14.0F));
    return flow;
}

TEST(ReportTable, TakesRunsAndLineFeedsInCellsAsITextDoes)
{
    EXPECT_TRUE(
        reportFlowMatchesProbe(runsAndLineFeedsCase(), "wrapping-edges/runs-and-line-feeds"));
}

// wrappingEdges(), "wrapping-edges/trailing-line-feed": no empty line behind a line feed at a
// text's end, in a cell or on the page.
[[nodiscard]] ReportFlow trailingLineFeedCase()
{
    ReportFlow  flow  = probeFlow({.width = 144.0F, .height = 400.0F, .rotation = 0});
    ReportTable table = ReportTable::ofColumns(1);
    table.addCell(probeBodyCell("i\n"));
    table.addCell(probeCreatedCell("j\n"));
    table.addCell(probeBodyCell("after the cells"));
    flow.add(table);
    flow.add(ReportParagraph::ofText("k\n", ReportTextStyle::normalStyle()));
    flow.add(ReportParagraph::ofText("l", ReportTextStyle::normalStyle()));
    return flow;
}

TEST(ReportTable, ALineFeedAtATextsEndStartsNoLine)
{
    EXPECT_TRUE(
        reportFlowMatchesProbe(trailingLineFeedCase(), "wrapping-edges/trailing-line-feed"));
}

// wrappingEdges(), "wrapping-edges/middle": cells aligned to the middle of a row of three lines.
[[nodiscard]] ReportFlow middleCase()
{
    ReportFlow  flow  = probeFlow(kProbeA6);
    ReportTable table = ReportTable::ofColumns(3);
    ReportCell  box   = probeCreatedCell("one\ntwo\nthree");
    box.setBorders(true, true, true, true);
    table.addCell(box);
    ReportCell middle        = bottomCell("middle");
    middle.verticalAlignment = ReportCell::VerticalAlignment::MIDDLE;
    table.addCell(middle);
    ReportCell middleText        = probeBodyCell("text mode");
    middleText.verticalAlignment = ReportCell::VerticalAlignment::MIDDLE;
    table.addCell(middleText);
    flow.add(table);
    return flow;
}

TEST(ReportTable, LowersAMiddleAlignedCellByHalfTheRoomItHasLeft)
{
    EXPECT_TRUE(reportFlowMatchesProbe(middleCase(), "wrapping-edges/middle"));
}

// headerOnlyTable(): a table with header rows alone, or with nothing, is not printed and takes
// no room.
[[nodiscard]] ReportFlow headerOnlyTableCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeSubheading("Before"));
    ReportTable headerOnly = probeTable({2.4F, 1.4F, 1.2F});
    addProbeHeaderRow(headerOnly, {"Parameter", "Distribution", "Spread"});
    flow.add(headerOnly);
    flow.add(probeSubheading("After the header-only table"));
    flow.add(probeTable({2.4F, 1.4F, 1.2F}));
    flow.add(probeSubheading("After the empty table"));
    return flow;
}

TEST(ReportTable, ATableOfHeaderRowsAloneIsNotPrinted)
{
    EXPECT_TRUE(reportFlowMatchesProbe(headerOnlyTableCase(), "header-only-table"));
}

// incompleteRow(): a row that lacks cells is dropped.
[[nodiscard]] ReportFlow incompleteRowCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeSubheading("Before"));
    ReportTable lonely = probeTable({1.0F, 1.0F});
    lonely.addCell(probeBodyCell("lonely"));
    flow.add(lonely);
    flow.add(probeSubheading("After the table of one cell"));
    ReportTable threeCells = probeTable({1.0F, 1.0F});
    for (const std::string_view value : {"first", "second", "third"})
    {
        threeCells.addCell(probeBodyCell(value));
    }
    flow.add(threeCells);
    flow.add(probeSubheading("After the table of three cells"));
    ReportTable headerAndHalf = probeTable({1.0F, 1.0F});
    addProbeHeaderRow(headerAndHalf, {"Head 1", "Head 2"});
    headerAndHalf.addCell(probeBodyCell("half a row"));
    flow.add(headerAndHalf);
    flow.add(probeSubheading("After the header and half a row"));
    return flow;
}

TEST(ReportTable, ARowThatLacksCellsIsDropped)
{
    EXPECT_TRUE(reportFlowMatchesProbe(incompleteRowCase(), "incomplete-row"));
}

/// A paragraph of @p leading whose runs are @p runs.
[[nodiscard]] ReportParagraph runsOf(
    float leading, std::initializer_list<std::pair<std::string_view, ReportTextStyle>> runs)
{
    ReportParagraph paragraph;
    paragraph.leading = leading;
    for (const auto& [text, style] : runs)
    {
        paragraph.runs.push_back({.text = std::string(text), .style = style});
    }
    return paragraph;
}

/// mixedRuns()'s grid: PartsDetailVisitorStrategy's diameter and material cells.
[[nodiscard]] ReportTable mixedRunsGrid()
{
    const ReportTextStyle normal = ReportTextStyle::normalStyle();
    const ReportTextStyle little = ReportTextStyle::smallStyle();
    ReportTable           grid   = ReportTable::ofColumns(3);
    ReportCell            dia    = emptyBottomCell();
    dia.paragraphs.push_back(
        runsOf(12.0F, {{"Dia", normal}, {"out", little}, {" 2.5 cm", normal}}));
    dia.paragraphs.push_back(
        runsOf(14.0F, {{"Dia", normal}, {"in ", little}, {"  2.4 cm", normal}}));
    grid.addCell(dia);
    ReportCell material = emptyBottomCell();
    material.paragraphs.push_back(ReportParagraph::ofText("Polystyrene", normal));
    material.paragraphs.push_back(ReportParagraph::ofText(" (1.05 g/cm\u00b3)", little));
    grid.addCell(material);
    ReportCell wrapped = emptyBottomCell();
    wrapped.paragraphs.push_back(runsOf(12.0F, {{"Dia", normal},
                                                {"out", little},
                                                {" 1234.5678 cm and ", normal},
                                                {"a small run that wraps", little},
                                                {" Join", normal},
                                                {"edAcrossRuns", ReportTextStyle::boldStyle()}}));
    grid.addCell(wrapped);
    return grid;
}

// mixedRuns(): runs of several styles on one line, on the page and in cells.
[[nodiscard]] ReportFlow mixedRunsCase()
{
    const ReportTextStyle normal = ReportTextStyle::normalStyle();
    const ReportTextStyle little = ReportTextStyle::smallStyle();
    const ReportTextStyle bold   = ReportTextStyle::boldStyle();
    ReportFlow            flow   = probeFlow(kProbeA6);
    flow.add(
        runsOf(14.0F, {{"Dia", normal},
                       {"out", little},
                       {" 2.5 cm and then ", normal},
                       {"a bold run that is long enough to wrap", bold},
                       {" and a small one that wraps again onto a third line of the page", little},
                       {" and big.", ReportTextStyle::bigBoldStyle()}}));
    flow.add(runsOf(14.0F, {{"Some words before ", normal},
                            {"AnUnbrokenRunThatDoesNotFitTheRestOfTheLine", bold},
                            {" after", normal}}));
    flow.add(runsOf(14.0F, {{"Some words before and some more Join", normal},
                            {"edAcrossTwoRunsWithoutABlank", bold},
                            {" after", normal}}));
    flow.add(mixedRunsGrid());
    return flow;
}

TEST(ReportTable, LaysOutRunsOfSeveralStylesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(mixedRunsCase(), "mixed-runs"));
}

// indentAndLineFeed(): the parts detail's name cell, and a line feed in a text.
[[nodiscard]] ReportFlow indentAndLineFeedCase()
{
    ReportFlow  flow = probeFlow(kProbeA6);
    ReportTable grid = ReportTable::ofColumns(4);
    grid.addCell(probeNameCell("Nose cone", 2, std::nullopt));
    grid.addCell(probeNameCell("Nose cone", 3, "Estes PNC-50"));
    grid.addCell(probeNameCell("Body tube", 4, "Estes BT-50"));
    grid.addCell(probeNameCell("A name long enough to wrap in its cell", 5,
                               "A preset's line that wraps as well"));
    grid.addCell(probeNameCell("Level two", 2, "With a preset's line"));
    grid.addCell(probeNameCell("Deep", 12, "Deeper than the cell is wide: 100 points"));
    flow.add(grid);
    flow.add(ReportParagraph::ofText("first line\nsecond line\n\nfourth line after an empty one",
                                     ReportTextStyle::normalStyle()));
    ReportTable table = probeTable({1.0F, 1.0F});
    table.addCell(probeBodyCell("first\nsecond\r\nthird\rfourth"));
    table.addCell(probeCreatedCell("first\nsecond"));
    flow.add(table);
    return flow;
}

TEST(ReportTable, IndentsTheNameCellsLinesAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(indentAndLineFeedCase(), "indent-and-line-feed"));
}

/// The shock cord's and the mass object's empty cell: middle-aligned, a bottom padding of 12.
[[nodiscard]] ReportCell paddedMiddleCell()
{
    ReportCell cell        = emptyBottomCell();
    cell.verticalAlignment = ReportCell::VerticalAlignment::MIDDLE;
    cell.paddingBottom     = 12.0F;
    return cell;
}

/// partsDetailRow()'s row of an icon @p width by @p height pixels.
void addIconRow(ReportTable& grid, int width, int height)
{
    // iconToImage(): the icon at 0.6 of its size in a cell of that fixed height.
    ReportCell icon  = ReportCell::ofBox(ReportBox::forIcon(ComponentKind::SHOCK_CORD,
                                                            static_cast<float>(width) * 0.6F,
                                                            static_cast<float>(height) * 0.6F));
    icon.fixedHeight = static_cast<float>(height) * 0.6F;
    icon.horizontalAlignment = ReportAlignment::CENTER;
    icon.verticalAlignment   = ReportCell::VerticalAlignment::MIDDLE;
    grid.addCell(icon);
    grid.addCell(
        probeNameCell("Shock cord", 3,
                      width == 48 ? std::optional<std::string_view>("Estes SC-1") : std::nullopt));
    grid.addCell(bottomCell("Elastic cord"));
    grid.addCell(paddedMiddleCell());
    grid.addCell(bottomCell("Len: 40 cm"));
    grid.addCell(bottomCell("Mass: 1.2 g"));
}

// partsDetailRow(): the parts detail's rows with their icons and middle-aligned cells.
[[nodiscard]] ReportFlow partsDetailRowCase()
{
    ReportFlow  flow = probeFlow(kProbeA4);
    ReportTable grid = ReportTable::ofColumns(7);
    addIconRow(grid, 32, 32);
    addIconRow(grid, 48, 24);
    addIconRow(grid, 20, 64);
    // A mass object's row: no icon, the name cell middle-aligned with a bottom padding of 12.
    ReportCell noIcon;
    noIcon.horizontalAlignment = ReportAlignment::CENTER;
    noIcon.verticalAlignment   = ReportCell::VerticalAlignment::MIDDLE;
    grid.addCell(noIcon);
    ReportCell name        = probeNameCell("Mass component", 3, std::nullopt);
    name.verticalAlignment = ReportCell::VerticalAlignment::MIDDLE;
    name.paddingBottom     = 12.0F;
    grid.addCell(name);
    grid.addCell(paddedMiddleCell());
    grid.addCell(bottomCell("Dia 2.5 cm"));
    grid.addCell(paddedMiddleCell());
    grid.addCell(bottomCell("Mass: 12.5 g"));
    flow.add(grid);
    return flow;
}

TEST(ReportTable, LaysOutThePartsDetailsRowsAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(partsDetailRowCase(), "parts-detail-row"));
}

// missingGlyph(): a character the font lacks, and a tab.
[[nodiscard]] ReportFlow missingGlyphCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(ReportParagraph::ofText("A\u4e2dB tab[\t] end", ReportTextStyle::normalStyle()));
    ReportTable table = probeTable({1.0F, 1.0F});
    table.addCell(probeBodyCell("cell \u4e2d\u6587 end"));
    table.addCell(probeCreatedCell("composite \u4e2d\u6587 tab[\t] end"));
    flow.add(table);
    ReportTable narrow = probeTable({1.0F, 1.0F, 1.0F, 1.0F});
    narrow.addCell(
        probeBodyCell("\u4e2d\u6587\u4e2d\u6587\u4e2d\u6587 wraps \u4e2d\u6587\u4e2d\u6587 where"));
    narrow.addCell(
        probeBodyCell("a\tb\tc\td\te\tf\tg\th\ti\tj\tk\tl\tm\tn\to\tp\tq\tr\ts\tt\tu\tv\tw"));
    narrow.addCell(probeBodyCell("x"));
    narrow.addCell(probeBodyCell("y"));
    flow.add(narrow);
    return flow;
}

/// A text of the page QtRocket makes of the case "missing-glyph", measured by the reports'
/// measurer.
[[nodiscard]] ReportProbeText glyphText(double x, double y, float size, std::string_view text)
{
    const ReportTextStyle style{.size = size, .bold = false, .color = QtRocket::Color::black()};
    return {.origin = Point2D{x, y},
            .width  = static_cast<double>(bundledReportMeasurer().textWidth(text, style)),
            .size   = size,
            .bold   = false,
            .text   = std::string(text)};
}

// OpenRocket bug (to be numbered): Characters DejaVu Serif lacks vanish from the reports. The
// probe's case "missing-glyph" shows iText's page: "AB tab[] end", "cell  end",
// "composite  tab[] end" and " wraps  where" on one line. QtRocket's page keeps the characters,
// each as wide as the font's box for a missing one (5.4 points at 9, 3.6 at 6), so the narrow
// cell needs its second line for them; the tabs are gone as in iText's, and everything else
// stands where iText puts it.
TEST(ReportTable, KeepsTheCharactersTheFontLacks)
{
    ReportProbePage page;
    page.texts = {
        glyphText(36.0, 49.5, 9.0F, "A\u4e2dB tab[] end"),
        glyphText(39.0, 63.5, 6.0F, "cell \u4e2d\u6587 end"),
        glyphText(150.5, 70.0, 9.0F, "composite \u4e2d\u6587 tab[] end"),
        glyphText(39.0, 96.0, 6.0F, "\u4e2d\u6587\u4e2d\u6587\u4e2d\u6587 wraps \u4e2d"),
        glyphText(39.0, 102.0, 6.0F, "\u6587\u4e2d\u6587 where"),
        glyphText(95.25, 96.0, 6.0F, "abcdefghijklmn"),
        glyphText(95.25, 102.0, 6.0F, "opqrstuvw"),
        glyphText(151.5, 96.0, 6.0F, "x"),
        glyphText(207.75, 96.0, 6.0F, "y"),
    };
    const ReportProbeCase expected{.name = "missing-glyph, with QtRocket's fix", .pages = {page}};
    const ReportFlow      flow = missingGlyphCase();
    EXPECT_TRUE(reportPagesMatchProbe(flow.pages(), expected));
    // The widths iText leaves out: one character on the page, two in each cell of the first
    // table.
    EXPECT_NEAR(page.texts[0].width, 57.438 + 5.4, 0.001);
    EXPECT_NEAR(page.texts[1].width, 25.788 + (2.0 * 3.6), 0.001);
    EXPECT_NEAR(page.texts[2].width, 93.771 + (2.0 * 5.4), 0.001);
    // What iText makes of it is not what QtRocket makes of it.
    EXPECT_FALSE(reportFlowMatchesProbe(flow, "missing-glyph"));
}

}  // namespace
