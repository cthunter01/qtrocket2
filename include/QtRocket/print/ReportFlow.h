#pragma once

#include <span>
#include <vector>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

/// The pages of a printed report as they fill: what OpenRocket's reports hand to an iText
/// Document (paragraphs, tables and images, one below the other between margins of 36 points,
/// a new page where one is full) laid out into PrintItems, in PrintItem's frame (points from the
/// page's top left corner, y down). The three reports (the design report, the parts detail and
/// the Monte Carlo report) build their pages with it; the GUI paints the items.
///
/// The rules are iText 5.5.13.3's as the probe report-layout of tools/openrocket-print shows
/// them (its transcript: tests/core/print/ReportLayoutProbeTranscript.h; the tests build every
/// case of it again). They are stated here in QtRocket's words; nothing of iText is copied.
/// "Used" below is the height taken from the top margin down, "room" the page's height less both
/// margins, and everything is computed in float, as iText does.
///
/// - A line of a paragraph goes one leading below what is used; when that is below the room, a
///   new page starts first.
/// - A paragraph's spacing, before or after, is left out while nothing of the flow is on the
///   page yet. The spacing before: when the leading of the paragraph before this one (the
///   current leading) no longer fits, a new page starts and the spacing is dropped; otherwise it
///   is added, and when that passes the room a new page starts with the spacing at its top. That
///   page is then used as if text stood there: a line that does not fit below the spacing goes on
///   to one more page and leaves this one blank. The spacing after: when it does not fit, a new
///   page starts without it.
/// - A paragraph without text has no line; its spacings count, and its leading becomes the
///   current one.
/// - A table (add(const ReportTable&)) and a picture (addBox()) are placed as they say.
/// - A page is empty while it has neither content of the flow nor an item placed on it
///   (addItem(), placeBox()); a new page that is not forced leaves an empty page as it is.
/// - A phrase (addPhrase()) and a tab (addTab()) go on a line that stays open, as they say: the
///   parts detail's lines of a stage, a pod set or a booster set.
class ReportFlow
{
public:
    /// iText's default margin on every side of the page.
    static constexpr float kMargin = 36.0F;

    /// A report on pages of @p pageSize, its texts measured by @p measurer, which must outlive
    /// the flow. It starts on its first page, empty.
    ReportFlow(const PageSize& pageSize, const ReportTextMeasurer& measurer);

    /// Adds @p paragraph below what is there, its lines broken as ReportLineBreaking::PAGE
    /// breaks them for the width between the margins. A line that is open (addPhrase()) ends
    /// first.
    void add(const ReportParagraph& paragraph);

    /// Adds @p phrase to the line that is open, behind what stands there (an iText Phrase added
    /// to the Document itself, as PartsDetailVisitorStrategy adds an assembly's line): it ends
    /// neither that line nor its own last one. Its spacings, alignment and indent count for
    /// nothing; its leading becomes the current one.
    ///
    /// - The open line starts at the left margin with nothing on it, as wide as the page between
    ///   its margins. The phrase is broken for what the line has left
    ///   (ReportParagraph::linesFrom()); a line of it that ends, by a line feed or because the
    ///   next word does not fit, is ended as below, and the rest goes on a new open line.
    /// - A line is as high as the highest leading of what was put on it: of a phrase its own
    ///   leading, of a tab the current leading (a text of one blank alone does not count, nor
    ///   does the line feed a line ends with; without anything that counts it is the leading
    ///   that was current when the line started). Its baseline is that height below what is
    ///   used.
    /// - A line ends with a line feed in a phrase, with a phrase's word that does not fit, with
    ///   a paragraph and with a printed table. A line that holds nothing just goes. Another one
    ///   takes its height: when what is used, its height and, where that is not the current
    ///   leading, the current leading too pass the room while something of the page's height is
    ///   used, the line moves to a new page first. A paragraph's leading, or its spacing before
    ///   where it has one, is the current one by then: a line at the page's foot moves along with
    ///   the paragraph below it, although the line itself still fits. But where a paragraph with
    ///   a spacing before starts a new page (as above, with that height for the leading), the
    ///   line stays.
    /// - A printed table that follows a phrase or a tab (add(const ReportTable&)) ends the line
    ///   and starts one current leading lower, whether that fits the page or not, when a line
    ///   was ended since the last table, picture or new page (so not below a phrase without
    ///   text right after a table). A table that is not printed leaves the line open: the next
    ///   phrase goes on with it. (In iText a printed table right after such a table is drawn
    ///   over the open line, and what follows stands lower by the line's height. No report has
    ///   that sequence, and QtRocket ends the line there as after a phrase.)
    /// - A new page, and so the end of the report, leaves the open line where it is, its
    ///   height below what is used, also below the bottom margin: iText checks no room there.
    /// - A picture (addBox()) ends the line first and stands below it. (iText does not end it: it
    ///   draws the picture over the open line. No report has a picture after a phrase.)
    void addPhrase(const ReportParagraph& phrase);

    /// Adds a tab to the line that is open (an iText Chunk of a VerticalPositionMark with a
    /// position, added to the Document itself: the parts detail's indent of an assembly's line
    /// by its level): what follows starts @p position right of the left margin, also when that
    /// is left of where the line's texts end, and has the page's width between its margins less
    /// @p position. The line holds something from then on, so that a phrase whose first word
    /// does not fit behind the tab starts on the next line.
    void addTab(float position);

    /// Adds @p table, as wide as the page between its margins. A table that is not printed
    /// (ReportTable::isPrinted()) changes nothing. Otherwise (after a phrase or a tab: below
    /// the open line, addPhrase()):
    /// - its spacing before is left out for good when nothing of the page's height is used as
    ///   it is added. Else it is added on each page the table tries, as long as no row has been
    ///   placed; a table with header rows adds it only until it once fit. A spacing that passes
    ///   the room starts a new page with the spacing at its top;
    /// - the header rows are placed, on the first page and again on every further one, when
    ///   they fit; if not, a new page starts;
    /// - rows are placed while they fit (a row may end exactly at the foot). A row that does not
    ///   fit goes to a new page as a whole when rows were placed above it on this page. The
    ///   first row a page is to take is split instead (ReportTableRow::split(): its first part
    ///   goes down to the page's foot), except in a table without header rows on the first page
    ///   that table tries: there the table moves to a new page (and stays, if the page is
    ///   empty), and is split only from then on. A row that iText does not start in the room it
    ///   has (ReportTableRow::startsWithin(): a first line exactly at the foot is not enough)
    ///   starts a new page, with its header rows;
    /// - its spacing after is added, but no further than the page's foot.
    ///
    /// Where iText would loop forever (a row of which nothing fits an empty page), the row is
    /// placed as it is, over the page's foot.
    void add(const ReportTable& table);

    /// Adds @p heading and @p table as add() adds one after the other, but keeps the heading
    /// from standing alone at a page's foot: when the heading's lines, its spacing after and the
    /// table's header rows and first row do not fit what a page that is not empty has left, a
    /// new page starts before the heading. Where they do not fit an empty page either, the first
    /// row is split below the heading, also in a table without header rows
    /// (PdfPTable.setSplitLate(false)). (iText has no such rule: OpenRocket's design report
    /// leaves a configuration's heading behind, which QtRocket's does not.)
    void add(const ReportParagraph& heading, const ReportTable& table);

    /// Adds a picture @p width by @p height below what is there, centred between the margins
    /// (an iText Image with ALIGN_CENTER, MonteCarloReport's charts), and returns where it is.
    /// When something of the page's height is used and the picture's height does not fit the
    /// rest, a new page starts first. Its top is half the current leading below what is used,
    /// and what is used ends at its bottom, even below the room.
    Rectangle2D addBox(PrintItem::Kind kind, float width, float height, int reference);

    /// Places a picture at @p bounds on the current page, outside the flow (the design report's
    /// figure).
    void placeBox(PrintItem::Kind kind, const Rectangle2D& bounds, int reference);

    /// Places @p item on the current page, outside the flow (what a report draws at coordinates
    /// of its own).
    void addItem(PrintItem item);

    /// Starts a new page. One that is not @p forced does nothing on an empty page (iText's
    /// Document.newPage()); a forced one always starts a page (MonteCarloReport's
    /// startNewPage(), which first tells the writer that the page is not empty).
    void newPage(bool forced);

    /// The pages so far, each its items in the order they were added: without the current page
    /// while it is empty, as iText writes no empty last page. A line that is open is on its
    /// page, where the page's end would leave it.
    [[nodiscard]] std::span<const std::vector<PrintItem>> pages() const noexcept;

    /// The y where the flow goes on: the top margin and what is used of the current page.
    [[nodiscard]] float y() const noexcept { return kMargin + m_used; }

    /// True while the current page is empty.
    [[nodiscard]] bool isPageEmpty() const noexcept { return m_flowEmpty && !m_hasPlacedItems; }

    /// The leading of the last paragraph or phrase added (ReportParagraph::kDefaultLeading
    /// before the first): a new page keeps it.
    [[nodiscard]] float currentLeading() const noexcept { return m_leading; }

    /// True while the open line holds something, a text or a tab.
    [[nodiscard]] bool isLineOpen() const noexcept { return m_line.occupied; }

    [[nodiscard]] const PageSize& pageSize() const noexcept { return m_pageSize; }
    /// The left margin's x.
    [[nodiscard]] static constexpr float left() noexcept { return kMargin; }
    /// The width and the height between the margins.
    [[nodiscard]] float contentWidth() const noexcept
    {
        return m_pageSize.width - (2.0F * kMargin);
    }
    [[nodiscard]] float contentHeight() const noexcept
    {
        return m_pageSize.height - (2.0F * kMargin);
    }

private:
    /// The line that is open.
    struct OpenLine
    {
        /// Its texts in stretches that each start at their indent, right of the left margin: a
        /// tab starts a new one.
        std::vector<ReportLine> stretches;
        /// Where the items that draw the stretches are in the current page's.
        std::vector<std::size_t> items;
        /// The width it has left.
        float room{0.0F};
        float height{0.0F};
        /// True once it holds a text or a tab.
        bool occupied{false};
        /// True while a tab is the last on it.
        bool endsWithTab{false};
    };

    void addSpacingBefore(float spacing);
    void addSpacingAfter(float spacing);
    /// @p splitsAtOnce: also a table without header rows splits its first row on the first page
    /// it tries.
    void addRows(const ReportTable& table, std::vector<ReportTableRow> rows, bool splitsAtOnce);
    void appendToLine(const ReportLine& line);
    void trimLine();
    void eraseLine();
    void drawLine();
    /// What the open line takes of the page's height when it ends: its height and, where that is
    /// not the current leading, the current leading too.
    [[nodiscard]] float                   lineRoom() const noexcept;
    void                                  endLine();
    void                                  startLine();
    void                                  startPage();
    [[nodiscard]] std::vector<PrintItem>& page() noexcept { return m_pages.back(); }

    PageSize                            m_pageSize;
    const ReportTextMeasurer*           m_measurer;
    std::vector<std::vector<PrintItem>> m_pages;
    /// The height used of the current page, from the top margin.
    float m_used{0.0F};
    /// False once the flow put something on the current page.
    bool m_flowEmpty{true};
    /// True once an item was placed on the current page outside the flow.
    bool     m_hasPlacedItems{false};
    float    m_leading{ReportParagraph::kDefaultLeading};
    OpenLine m_line;
    /// True when a phrase or a tab was the last that was added.
    bool m_afterPhrase{false};
    /// True when a line ended since the last table, picture or new page.
    bool m_linesEnded{false};
};

}  // namespace QtRocket
