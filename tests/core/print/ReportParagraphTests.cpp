#include "QtRocket/print/ReportParagraph.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Color.h"
#include "print/ReportLayoutProbeTranscript.h"

// The paragraphs of the printed reports and their two line breakers. The cases named in the
// comments are those of tools/openrocket-print/probes/report-layout/probe/ReportLayoutProbe.java:
// each is built again here with the same texts and compared with what iText made of it.

namespace
{

using QtRocket::PrintItem;
using QtRocket::ReportAlignment;
using QtRocket::ReportFlow;
using QtRocket::ReportLine;
using QtRocket::ReportLineBreaking;
using QtRocket::ReportOpenLine;
using QtRocket::ReportParagraph;
using QtRocket::ReportPhraseLines;
using QtRocket::ReportTextStyle;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::kProbeA4;
using QtRocket::Test::kProbeA6;
using QtRocket::Test::kProbeLongText;
using QtRocket::Test::kProbeWrappingTexts;
using QtRocket::Test::probeFlow;
using QtRocket::Test::probeHeading;
using QtRocket::Test::probeHugeWord;
using QtRocket::Test::probeLine;
using QtRocket::Test::probeParagraph;
using QtRocket::Test::probeSubheading;
using QtRocket::Test::probeTitle;
using QtRocket::Test::reportFlowMatchesProbe;

/// The texts of @p lines, the pieces of a line joined by '|'.
[[nodiscard]] std::vector<std::string> textsOf(const std::vector<ReportLine>& lines)
{
    std::vector<std::string> texts;
    for (const ReportLine& line : lines)
    {
        std::string text;
        for (std::size_t i = 0; i < line.pieces.size(); ++i)
        {
            text += (i == 0 ? "" : "|") + line.pieces[i].text;
        }
        texts.push_back(text);
    }
    return texts;
}

/// The lines of @p text in the normal style for @p width, broken as @p breaking says.
[[nodiscard]] std::vector<std::string> linesOf(std::string_view text, float width,
                                               ReportLineBreaking breaking)
{
    return textsOf(ReportParagraph::ofText(std::string(text), ReportTextStyle::normalStyle())
                       .lines(width, bundledReportMeasurer(), breaking));
}

/// The width of @p text in the normal style.
[[nodiscard]] float normalWidth(std::string_view text)
{
    return bundledReportMeasurer().textWidth(text, ReportTextStyle::normalStyle());
}

/// A paragraph of the runs' texts @p plain and @p bold, with the leading 14.
[[nodiscard]] ReportParagraph twoRuns(std::string_view plain, std::string_view bold)
{
    ReportParagraph paragraph;
    paragraph.leading = 14.0F;
    paragraph.runs.push_back({.text = std::string(plain), .style = ReportTextStyle::normalStyle()});
    paragraph.runs.push_back({.text = std::string(bold), .style = ReportTextStyle::boldStyle()});
    return paragraph;
}

using Lines = std::vector<std::string>;

TEST(ReportParagraph, HasITextsDefaultLeadingAndNoSpacings)
{
    const ReportParagraph paragraph;
    EXPECT_EQ(paragraph.leading, 16.0F);
    EXPECT_EQ(ReportParagraph::kDefaultLeading, 16.0F);
    EXPECT_EQ(paragraph.spacingBefore, 0.0F);
    EXPECT_EQ(paragraph.spacingAfter, 0.0F);
    EXPECT_EQ(paragraph.alignment, ReportAlignment::LEFT);
    EXPECT_EQ(paragraph.indent, 0.0F);
    EXPECT_FALSE(paragraph.hasText());
}

TEST(ReportParagraph, OfTextHasOneRunAndOneAndAHalfSizesOfLeading)
{
    // The probe's line "default leading ... paragraph(text, SMALL)=9.0" and its "style" lines.
    const ReportParagraph smallParagraph =
        ReportParagraph::ofText("x", ReportTextStyle::smallStyle());
    ASSERT_EQ(smallParagraph.runs.size(), 1U);
    EXPECT_EQ(smallParagraph.runs.front().text, "x");
    EXPECT_EQ(smallParagraph.runs.front().style, ReportTextStyle::smallStyle());
    EXPECT_EQ(smallParagraph.leading, 9.0F);
    EXPECT_TRUE(smallParagraph.hasText());
    EXPECT_EQ(ReportParagraph::ofText("x", ReportTextStyle::normalStyle()).leading, 13.5F);
    EXPECT_EQ(ReportParagraph::ofText("x", ReportTextStyle::boldStyle()).leading, 13.5F);
    EXPECT_EQ(ReportParagraph::ofText("x", ReportTextStyle::bigBoldStyle()).leading, 18.0F);
}

TEST(ReportParagraph, OfTextTakesALeading)
{
    const ReportParagraph paragraph =
        ReportParagraph::ofText("x", ReportTextStyle::bigBoldStyle(), 25.0F);
    EXPECT_EQ(paragraph.leading, 25.0F);
    EXPECT_EQ(paragraph.runs.front().style, ReportTextStyle::bigBoldStyle());
    EXPECT_FALSE(ReportParagraph::ofText("", ReportTextStyle::normalStyle()).hasText());
}

TEST(ReportParagraph, AParagraphWithoutTextHasNoLine)
{
    EXPECT_TRUE(linesOf("", 100.0F, ReportLineBreaking::PAGE).empty());
    EXPECT_TRUE(linesOf("", 100.0F, ReportLineBreaking::CELL).empty());
    EXPECT_TRUE(
        ReportParagraph().lines(100.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE).empty());
}

// The case "wrapping-edges/page-blank-N" and "cell-blank-N": a line that ends where one of three
// blanks would begin.
TEST(ReportParagraph, BlanksAtALinesEndGoWithItButOnThePageOneMayStay)
{
    const float word  = normalWidth("abcdefgh");
    const float blank = normalWidth(" ");
    EXPECT_EQ(linesOf("abcdefgh   ij", word + 1.0F, ReportLineBreaking::PAGE),
              (Lines{"abcdefgh", "  ij"}));
    EXPECT_EQ(linesOf("abcdefgh   ij", word + blank + 1.0F, ReportLineBreaking::PAGE),
              (Lines{"abcdefgh", "ij"}));
    EXPECT_EQ(linesOf("abcdefgh   ij", word + (2.0F * blank) + 1.0F, ReportLineBreaking::PAGE),
              (Lines{"abcdefgh", "ij"}));
    for (const float blanks : {0.0F, 1.0F, 2.0F})
    {
        EXPECT_EQ(
            linesOf("abcdefgh   ij", word + (blanks * blank) + 1.0F, ReportLineBreaking::CELL),
            (Lines{"abcdefgh", "ij"}))
            << blanks;
        EXPECT_EQ(linesOf("abcdefgh   ", word + (blanks * blank) + 1.0F, ReportLineBreaking::CELL),
                  (Lines{"abcdefgh"}))
            << blanks;
    }
}

// The same cases' second paragraph: the blanks that move on are a line of their own on the page,
// unless none is left.
TEST(ReportParagraph, BlanksThatMoveOnAreALineOfTheirOwnOnThePage)
{
    const float word  = normalWidth("abcdefgh");
    const float blank = normalWidth(" ");
    EXPECT_EQ(linesOf("abcdefgh   ", word + 1.0F, ReportLineBreaking::PAGE),
              (Lines{"abcdefgh", "  "}));
    EXPECT_EQ(linesOf("abcdefgh   ", word + blank + 1.0F, ReportLineBreaking::PAGE),
              (Lines{"abcdefgh", " "}));
    EXPECT_EQ(linesOf("abcdefgh   ", word + (2.0F * blank) + 1.0F, ReportLineBreaking::PAGE),
              (Lines{"abcdefgh"}));
}

// The cases "wrapping-edges/page-too-narrow" and "cell-too-narrow": 5 points for a "W" of 9.
TEST(ReportParagraph, ALineHoldsOneCharacterAtLeast)
{
    EXPECT_EQ(linesOf("WW i", 5.0F, ReportLineBreaking::PAGE), (Lines{"W", "W", "i"}));
    EXPECT_EQ(linesOf("WW i", 5.0F, ReportLineBreaking::CELL), (Lines{"W", "W", "i"}));
}

// The case "wrapping-dates" (68 points wide): no line ends at a hyphen of the first date or of
// its repeats; another date is broken in a cell, and on the page unless it is the first of what
// is left when its line starts.
TEST(ReportParagraph, ADateIsNotBrokenAtItsHyphens)
{
    EXPECT_EQ(linesOf("Day 2026-12-24", 68.0F, ReportLineBreaking::PAGE),
              (Lines{"Day", "2026-12-24"}));
    EXPECT_EQ(linesOf("Day 2026-12-24", 68.0F, ReportLineBreaking::CELL),
              (Lines{"Day", "2026-12-24"}));
    EXPECT_EQ(linesOf("Day 2026-12-24 and 2026-12-24", 68.0F, ReportLineBreaking::CELL),
              (Lines{"Day", "2026-12-24", "and", "2026-12-24"}));
    EXPECT_EQ(linesOf("Day 2026-12-24 and 1999-01-02", 68.0F, ReportLineBreaking::CELL),
              (Lines{"Day", "2026-12-24", "and 1999-01-", "02"}));
    EXPECT_EQ(linesOf("Day 2026-12-24 and 1999-01-02", 68.0F, ReportLineBreaking::PAGE),
              (Lines{"Day", "2026-12-24", "and", "1999-01-02"}));
    EXPECT_EQ(linesOf("and 1999-01-02 was a day", 68.0F, ReportLineBreaking::CELL),
              (Lines{"and", "1999-01-02", "was a day"}));
}

// The case "wrapping-on-the-page", its text "Launched ... 1-2-3 or 12-24": what is no date of two
// to four digits, two digits and two to four digits is broken at its hyphens.
TEST(ReportParagraph, OnlyADateKeepsItsHyphens)
{
    const ReportParagraph smallParagraph = ReportParagraph::ofText(
        "Launched 2026-12-24 or 24-12-2026 or 1-2-3 or 12-24", ReportTextStyle::smallStyle());
    EXPECT_EQ(
        textsOf(smallParagraph.lines(68.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE)),
        (Lines{"Launched 2026-12-24", "or 24-12-2026 or 1-2-", "3 or 12-24"}));
}

// The case "indent-and-line-feed": "first\nsecond\r\nthird\rfourth" and an empty line.
TEST(ReportParagraph, ALineFeedEndsALine)
{
    EXPECT_EQ(linesOf("first\nsecond\r\nthird\rfourth", 200.0F, ReportLineBreaking::CELL),
              (Lines{"first", "second", "third", "fourth"}));
    EXPECT_EQ(linesOf("first\nsecond\r\nthird\rfourth", 200.0F, ReportLineBreaking::PAGE),
              (Lines{"first", "second", "third", "fourth"}));
    EXPECT_EQ(linesOf("first line\nsecond line\n\nfourth line after an empty one", 225.0F,
                      ReportLineBreaking::PAGE),
              (Lines{"first line", "second line", "", "fourth line after an empty one"}));
    // The case "wrapping-edges/trailing-line-feed": none behind a line feed at the text's end.
    EXPECT_EQ(linesOf("last\n", 200.0F, ReportLineBreaking::PAGE), (Lines{"last"}));
    EXPECT_EQ(linesOf("last\n", 200.0F, ReportLineBreaking::CELL), (Lines{"last"}));
}

// The case "wrapping-edges/runs-and-line-feeds": an empty line in a cell, and blanks around a
// line feed: those before it go, those after it stay.
TEST(ReportParagraph, BlanksBeforeALineFeedGoAndThoseAfterItStay)
{
    EXPECT_EQ(linesOf("a\n\nb", 66.0F, ReportLineBreaking::CELL), (Lines{"a", "", "b"}));
    EXPECT_EQ(linesOf("c \n d", 66.0F, ReportLineBreaking::CELL), (Lines{"c", " d"}));
    EXPECT_EQ(linesOf("g \n h", 72.0F, ReportLineBreaking::PAGE), (Lines{"g", " h"}));
}

// The case "wrapping-edges/cell-leading-blank": the first word does not fit behind the blank at the
// text's start or after a line feed, and the line stays empty; blanks alone are a line with nothing
// on it.
TEST(ReportParagraph, ABlankBeforeAWordThatDoesNotFitIsALine)
{
    EXPECT_EQ(linesOf(" supercalifragilistic", 64.0F, ReportLineBreaking::CELL),
              (Lines{"", "supercalifragi", "listic"}));
    EXPECT_EQ(linesOf("\n supercalifragilistic", 64.0F, ReportLineBreaking::CELL),
              (Lines{"", "", "supercalifragi", "listic"}));
    EXPECT_EQ(linesOf("   ", 64.0F, ReportLineBreaking::CELL), (Lines{""}));
    EXPECT_EQ(linesOf("a\n   ", 64.0F, ReportLineBreaking::CELL), (Lines{"a", ""}));
    EXPECT_EQ(linesOf(" a b", 64.0F, ReportLineBreaking::CELL), (Lines{" a b"}));
}

// The same case's runs with a date each: in a cell the date is the paragraph's first, on the
// page a run that has no place to break moves as a whole.
TEST(ReportParagraph, RunsAreOneTextInACellAndOneAfterTheOtherOnThePage)
{
    const ReportParagraph runs = twoRuns("Day 2026-12-24 ", "and 1999-01-02");
    EXPECT_EQ(textsOf(runs.lines(68.0F, bundledReportMeasurer(), ReportLineBreaking::CELL)),
              (Lines{"Day", "2026-12-24", "and 1999-01-", "02"}));
    EXPECT_EQ(textsOf(runs.lines(72.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE)),
              (Lines{"Day", "2026-12-24", "and 1999-01-02"}));
}

// The case "wrapping-edges/page-runs", its first paragraph: the piece before a run that moves as
// a whole loses one blank of its two.
TEST(ReportParagraph, ARunWithoutAPlaceToBreakMovesAsAWholeOnThePage)
{
    const std::vector<ReportLine> lines =
        twoRuns("Some words before  ", "AnUnbrokenRunThatDoesNotFitTheRestOfTheLine")
            .lines(225.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE);
    EXPECT_EQ(textsOf(lines),
              (Lines{"Some words before ", "AnUnbrokenRunThatDoesNotFitTheRestOfTheLi", "ne"}));
    ASSERT_EQ(lines.size(), 3U);
    EXPECT_NEAR(lines[0].width(), 91.233, 0.001);
    EXPECT_NEAR(lines[1].width(), 223.092, 0.001);
    // In a cell the runs are one text: the line ends after the blanks.
    EXPECT_EQ(textsOf(twoRuns("Some words before  ", "AnUnbrokenRunThatDoesNotFitTheRestOfTheLine")
                          .lines(225.0F, bundledReportMeasurer(), ReportLineBreaking::CELL)),
              (Lines{"Some words before", "AnUnbrokenRunThatDoesNotFitTheRestOfTheLi", "ne"}));
}

// The case "indent-and-line-feed", its cell "Deep" at level 12: an indent of 100 points in a
// cell 108.5 wide, on the name's line and on the preset's.
TEST(ReportParagraph, TheIndentIsForTheFirstLineAndTheFirstAfterALineFeed)
{
    ReportParagraph paragraph;
    paragraph.leading = 12.0F;
    paragraph.indent  = 100.0F;
    paragraph.runs.push_back({.text = "Deep\n", .style = ReportTextStyle::normalStyle()});
    paragraph.runs.push_back({.text  = "Deeper than the cell is wide: 100 points",
                              .style = ReportTextStyle::smallStyle()});
    const std::vector<ReportLine> lines =
        paragraph.lines(108.5F, bundledReportMeasurer(), ReportLineBreaking::CELL);
    EXPECT_EQ(textsOf(lines),
              (Lines{"D", "eep", "De", "eper than the cell is wide: 100", "points"}));
    ASSERT_EQ(lines.size(), 5U);
    EXPECT_EQ(lines[0].indent, 100.0F);
    EXPECT_EQ(lines[1].indent, 0.0F);
    EXPECT_EQ(lines[2].indent, 100.0F);
    EXPECT_EQ(lines[3].indent, 0.0F);
    EXPECT_EQ(lines[4].indent, 0.0F);
}

// The case "wrapping-on-the-page" against "wrapping": a zero width space ends a line on the page
// and stays in its text; a cell's text loses it.
TEST(ReportParagraph, AZeroWidthSpaceEndsALineOnThePageOnly)
{
    EXPECT_EQ(linesOf("zero\u200bwidth\u200bspaces", 68.0F, ReportLineBreaking::PAGE),
              (Lines{"zero\u200bwidth\u200b", "spaces"}));
    EXPECT_EQ(linesOf("zero\u200bwidth\u200bspaces", 68.0F, ReportLineBreaking::CELL),
              (Lines{"zerowidthspac", "es"}));
}

// A soft hyphen is a hyphen on the page, and a cell's text loses it: iText's PdfChunk.noPrint()
// names it with the zero width marks, and only BidiLine, the cells' breaker, leaves those out. No
// case of the probe report-layout holds one. The widths are those of the lines iText 5.5.13.3 made
// of "so\u00adft" in a paragraph and in a table's cell, in DejaVu Serif of 10 points.
TEST(ReportParagraph, ASoftHyphenIsPrintedOnThePageOnly)
{
    const ReportParagraph paragraph =
        ReportParagraph::ofText("so\u00adft", ReportTextStyle{.size = 10.0F});
    const std::vector<ReportLine> page =
        paragraph.lines(225.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE);
    EXPECT_EQ(textsOf(page), (Lines{"so\u00adft"}));
    ASSERT_EQ(page.size(), 1U);
    EXPECT_NEAR(page[0].width(), 22.23F, 1e-4F);
    // It takes no room when the line is filled: the line may run over by its width.
    const std::string twice = "so\u00adft so\u00adft";
    EXPECT_EQ(textsOf(ReportParagraph::ofText(twice, ReportTextStyle{.size = 10.0F})
                          .lines(46.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE)),
              (Lines{twice}));
    EXPECT_EQ(textsOf(ReportParagraph::ofText(twice, ReportTextStyle{.size = 10.0F})
                          .lines(40.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE)),
              (Lines{"so\u00adft", "so\u00adft"}));
    const std::vector<ReportLine> cell =
        paragraph.lines(225.0F, bundledReportMeasurer(), ReportLineBreaking::CELL);
    EXPECT_EQ(textsOf(cell), (Lines{"soft"}));
    ASSERT_EQ(cell.size(), 1U);
    EXPECT_NEAR(cell[0].width(), 18.86F, 1e-4F);
}

// The case "missing-glyph": a tab is in no line's text, and has no width.
TEST(ReportParagraph, AControlCharacterIsNotPrinted)
{
    const std::vector<ReportLine> lines =
        ReportParagraph::ofText("tab[\t] end", ReportTextStyle::normalStyle())
            .lines(225.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE);
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_EQ(textsOf(lines), (Lines{"tab[] end"}));
    EXPECT_FLOAT_EQ(lines.front().width(), normalWidth("tab[] end"));
    // A line may end after it.
    EXPECT_EQ(linesOf("abcdefgh\tij", normalWidth("abcdefgh") + 1.0F, ReportLineBreaking::CELL),
              (Lines{"abcdefgh", "ij"}));
}

// OpenRocket bug 239: Characters DejaVu Serif lacks vanish from the reports. iText lays the probe's
// "A\u4e2dB tab[\t] end" out as "AB tab[] end", 57.438 points wide; QtRocket keeps the character,
// as wide as the font's box for a missing one (5.4 points at 9).
TEST(ReportParagraph, ACharacterTheFontLacksStaysInItsLineAndTakesRoom)
{
    const std::vector<ReportLine> lines =
        ReportParagraph::ofText("A\u4e2dB tab[\t] end", ReportTextStyle::normalStyle())
            .lines(225.0F, bundledReportMeasurer(), ReportLineBreaking::PAGE);
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_EQ(textsOf(lines), (Lines{"A\u4e2dB tab[] end"}));
    EXPECT_NEAR(lines.front().width(), 57.438 + 5.4, 0.001);
    // It takes room when a line is broken: ten of them are 54 points, six fit 36.
    EXPECT_EQ(linesOf("\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d", 36.0F,
                      ReportLineBreaking::CELL),
              (Lines{"\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d\u4e2d", "\u4e2d\u4e2d\u4e2d\u4e2d"}));
}

TEST(ReportLine, IsAsWideAsItsPieces)
{
    ReportLine line;
    EXPECT_EQ(line.width(), 0.0F);
    line.pieces.push_back({.text = "a", .style = ReportTextStyle::normalStyle(), .width = 1.5F});
    line.pieces.push_back({.text = "b", .style = ReportTextStyle::boldStyle(), .width = 2.25F});
    EXPECT_EQ(line.width(), 3.75F);
}

TEST(ReportLine, AppendsItsPiecesAsReportTextsOneAfterTheOther)
{
    ReportLine line;
    line.indent = 10.0F;
    line.pieces.push_back({.text = "Dia", .style = ReportTextStyle::normalStyle(), .width = 15.5F});
    line.pieces.push_back({.text = "  ", .style = ReportTextStyle::smallStyle(), .width = 4.0F});
    line.pieces.push_back({.text = "out", .style = ReportTextStyle::boldStyle(), .width = 10.0F});
    std::vector<PrintItem> items;
    line.appendItems(ReportAlignment::LEFT, 36.0F, 200.0F, 50.0F, items);
    // The blanks move what follows them and are no item.
    ASSERT_EQ(items.size(), 2U);
    EXPECT_EQ(items[0], PrintItem::reportText("Dia", {46.0, 50.0}, 9.0F, false,
                                              QtRocket::Color::black(), 15.5F));
    EXPECT_EQ(items[1], PrintItem::reportText("out", {65.5, 50.0}, 9.0F, true,
                                              QtRocket::Color::black(), 10.0F));
}

TEST(ReportLine, ACentredLineHasHalfTheFreeWidthOnEachSide)
{
    ReportLine line;
    line.pieces.push_back({.text = "x", .style = ReportTextStyle::normalStyle(), .width = 20.0F});
    std::vector<PrintItem> items;
    line.appendItems(ReportAlignment::CENTER, 36.0F, 100.0F, 50.0F, items);
    ASSERT_EQ(items.size(), 1U);
    EXPECT_EQ(items.front().origin().x, 76.0);
    EXPECT_EQ(items.front().origin().y, 50.0);
}

// ---- the probe's cases of paragraphs on the page

// paragraphs(): the reports' paragraphs, their leadings and spacings, centred ones.
[[nodiscard]] ReportFlow paragraphsCase()
{
    ReportFlow flow = probeFlow(kProbeA4);
    flow.add(probeTitle("Monte Carlo analysis report"));
    flow.add(probeHeading("Report simulation"));
    flow.add(probeSubheading("Input uncertainties"));
    flow.add(probeParagraph(kProbeLongText));
    flow.add(probeParagraph("Next paragraph"));
    flow.add(ReportParagraph::ofText("Rocket Design", ReportTextStyle::bigBoldStyle(),
                                     ReportParagraph::kDefaultLeading));
    ReportParagraph heading =
        ReportParagraph::ofText("[A8-3]", ReportTextStyle::boldStyle(), 25.0F);
    heading.spacingAfter = 3.0F;
    flow.add(heading);
    ReportParagraph centred =
        ReportParagraph::ofText("Centred on the page", ReportTextStyle::normalStyle());
    centred.alignment = ReportAlignment::CENTER;
    flow.add(centred);
    ReportParagraph centredLong =
        ReportParagraph::ofText(std::string(kProbeLongText), ReportTextStyle::smallStyle());
    centredLong.alignment     = ReportAlignment::CENTER;
    centredLong.spacingBefore = 4.0F;
    flow.add(centredLong);
    return flow;
}

TEST(ReportParagraph, TheReportsParagraphsAreLaidOutAsITextLaysThemOut)
{
    EXPECT_TRUE(reportFlowMatchesProbe(paragraphsCase(), "paragraphs"));
}

// wrappingOnThePage(): WRAPPING_TEXTS on a page 68 points wide between its margins.
[[nodiscard]] ReportFlow wrappingOnThePageCase()
{
    ReportFlow flow = probeFlow({.width = 140.0F, .height = 2000.0F, .rotation = 0});
    for (const ReportTextStyle& style :
         {ReportTextStyle::normalStyle(), ReportTextStyle::smallStyle()})
    {
        for (const std::string_view text : kProbeWrappingTexts)
        {
            flow.add(ReportParagraph::ofText(std::string(text), style));
        }
    }
    return flow;
}

TEST(ReportParagraph, BreaksLinesOnThePageAsITextDoes)
{
    EXPECT_TRUE(reportFlowMatchesProbe(wrappingOnThePageCase(), "wrapping-on-the-page"));
}

// wrappingEdges(), "wrapping-edges/page-blank-N": the room for the word, N - 1 blanks and a point.
[[nodiscard]] ReportFlow pageBlankCase(float blanks)
{
    const float room = normalWidth("abcdefgh") + (blanks * normalWidth(" ")) + 1.0F;
    ReportFlow  flow = probeFlow({.width = 72.0F + room, .height = 300.0F, .rotation = 0});
    flow.add(ReportParagraph::ofText("abcdefgh   ij", ReportTextStyle::normalStyle()));
    flow.add(ReportParagraph::ofText("abcdefgh   ", ReportTextStyle::normalStyle()));
    flow.add(ReportParagraph::ofText("next", ReportTextStyle::normalStyle()));
    return flow;
}

TEST(ReportParagraph, ALineOfBlanksAloneTakesItsLeadingOnThePage)
{
    EXPECT_TRUE(reportFlowMatchesProbe(pageBlankCase(0.0F), "wrapping-edges/page-blank-1"));
    EXPECT_TRUE(reportFlowMatchesProbe(pageBlankCase(1.0F), "wrapping-edges/page-blank-2"));
    EXPECT_TRUE(reportFlowMatchesProbe(pageBlankCase(2.0F), "wrapping-edges/page-blank-3"));
}

// wrappingEdges(), "wrapping-edges/page-runs": runs that move to the next line as a whole.
[[nodiscard]] ReportFlow pageRunsCase()
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(twoRuns("Some words before  ", "AnUnbrokenRunThatDoesNotFitTheRestOfTheLine"));
    ReportParagraph afterBlank =
        twoRuns("Some words before and some more words", " AnUnbrokenRunAfterABlank");
    afterBlank.runs.push_back({.text = " and more", .style = ReportTextStyle::normalStyle()});
    flow.add(afterBlank);
    return flow;
}

TEST(ReportParagraph, RunsOnThePageMoveAsITextMovesThem)
{
    EXPECT_TRUE(reportFlowMatchesProbe(pageRunsCase(), "wrapping-edges/page-runs"));
}

// blanksAndHugeWords(), "wrapping-edges/page-huge-word": a word longer than a page of lines.
TEST(ReportParagraph, BreaksAWordOfManyLinesOnThePageAsITextDoes)
{
    ReportFlow flow = probeFlow(kProbeA6);
    flow.add(probeLine("before", 13.5F, 0.0F, 0.0F));
    flow.add(probeLine(probeHugeWord(1500), 13.5F, 0.0F, 0.0F));
    flow.add(probeLine("next", 13.5F, 0.0F, 0.0F));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "wrapping-edges/page-huge-word"));
}

// wrappingEdges(), "wrapping-edges/page-too-narrow".
TEST(ReportParagraph, APageNarrowerThanACharacterTakesOneOnEachLine)
{
    ReportFlow flow = probeFlow({.width = 77.0F, .height = 300.0F, .rotation = 0});
    flow.add(ReportParagraph::ofText("WW i", ReportTextStyle::normalStyle()));
    EXPECT_TRUE(reportFlowMatchesProbe(flow, "wrapping-edges/page-too-narrow"));
}

// linesFrom(): a phrase on a line of the page that is open (ReportFlow::addPhrase(), whose
// tests compare the pages with iText's; these say what the breaker hands the flow).

/// The phrase @p text in the normal style broken from a line with @p room left, occupied or
/// not, the lines after it 100 points wide.
[[nodiscard]] ReportPhraseLines phraseLinesFrom(std::string_view text, float room, bool occupied)
{
    return ReportParagraph::ofText(std::string(text), ReportTextStyle::normalStyle())
        .linesFrom(ReportOpenLine{.room = room, .occupied = occupied}, 100.0F,
                   bundledReportMeasurer());
}

/// The one text of @p line; all its pieces joined by '|'.
[[nodiscard]] std::string textOf(const ReportLine& line)
{
    return textsOf({line}).front();
}

TEST(ReportParagraph, APhraseThatFitsStaysOnTheOpenLine)
{
    // No line ends: neither the one the phrase finds nor its own.
    const ReportPhraseLines lines = phraseLinesFrom("Stage: One", 100.0F, false);
    EXPECT_EQ(textsOf(lines.ended), Lines{});
    EXPECT_EQ(textOf(lines.open), "Stage: One");
    EXPECT_EQ(lines.open.indent, 0.0F);
    EXPECT_FALSE(lines.trimsLineBefore);

    // ... also behind what the line holds already, with room for it and no more.
    const ReportPhraseLines behind =
        phraseLinesFrom("Stage: One", normalWidth("Stage: One") + 0.5F, true);
    EXPECT_EQ(textsOf(behind.ended), Lines{});
    EXPECT_EQ(textOf(behind.open), "Stage: One");
    EXPECT_FALSE(behind.trimsLineBefore);
}

TEST(ReportParagraph, APhraseBreaksForTheRoomTheOpenLineHasLeft)
{
    // Room for the first word alone: it ends the line it found, and the others go on on lines
    // of the whole width, the last of which stays open.
    const ReportPhraseLines lines =
        phraseLinesFrom("Stage: Booster stage", normalWidth("Stage: ") + 1.0F, true);
    EXPECT_EQ(textsOf(lines.ended), Lines{"Stage:"});
    EXPECT_EQ(textOf(lines.open), "Booster stage");
    EXPECT_FALSE(lines.trimsLineBefore);

    // The width of the lines after the first: 100 points take "Stage: Booster stage" whole but
    // not with another word.
    const ReportPhraseLines longer =
        phraseLinesFrom("Stage: Booster stage and more", normalWidth("Stage: ") + 1.0F, false);
    EXPECT_EQ(textsOf(longer.ended), (Lines{"Stage:", "Booster stage and"}));
    EXPECT_EQ(textOf(longer.open), "more");
}

TEST(ReportParagraph, APhraseWithoutABreakPlaceMovesOffAnOccupiedLineAsAWhole)
{
    // The line holds something and has no room for the word: the line ends as it is, without a
    // piece of the phrase, and what stands last on it loses a blank (the flow's to take off).
    const ReportPhraseLines moved = phraseLinesFrom("Unbroken", 10.0F, true);
    EXPECT_EQ(textsOf(moved.ended), Lines{""});
    EXPECT_EQ(textOf(moved.open), "Unbroken");
    EXPECT_TRUE(moved.trimsLineBefore);

    // A line that holds nothing keeps what fits of the word, as a paragraph's does.
    const ReportPhraseLines split = phraseLinesFrom("Unbroken", normalWidth("Unb") + 0.5F, false);
    EXPECT_EQ(textsOf(split.ended), Lines{"Unb"});
    EXPECT_EQ(textOf(split.open), "roken");
    EXPECT_FALSE(split.trimsLineBefore);
}

TEST(ReportParagraph, ALineFeedEndsAPhrasesLine)
{
    // The line feed ends the line; what stays open is a new one, without a piece when the feed
    // is the phrase's last character.
    const ReportPhraseLines last = phraseLinesFrom("One\n", 100.0F, false);
    EXPECT_EQ(textsOf(last.ended), Lines{"One"});
    EXPECT_TRUE(last.open.pieces.empty());

    const ReportPhraseLines between = phraseLinesFrom("One\nTwo", 100.0F, true);
    EXPECT_EQ(textsOf(between.ended), Lines{"One"});
    EXPECT_EQ(textOf(between.open), "Two");

    // A feed alone on a line that holds something ends that line; on one that holds nothing
    // it still ends a line, which takes its height.
    EXPECT_EQ(textsOf(phraseLinesFrom("\n", 40.0F, true).ended), Lines{""});
    EXPECT_EQ(textsOf(phraseLinesFrom("\n", 100.0F, false).ended), Lines{""});
}

TEST(ReportParagraph, APhrasesIndentCountsForNothing)
{
    ReportParagraph phrase = ReportParagraph::ofText("One\nTwo", ReportTextStyle::normalStyle());
    phrase.indent          = 30.0F;
    const ReportPhraseLines lines = phrase.linesFrom(
        ReportOpenLine{.room = 100.0F, .occupied = false}, 100.0F, bundledReportMeasurer());
    ASSERT_EQ(lines.ended.size(), 1U);
    EXPECT_EQ(lines.ended.front().indent, 0.0F);
    EXPECT_EQ(lines.open.indent, 0.0F);
}

}  // namespace
