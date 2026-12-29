#pragma once

#include <string>
#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"

namespace QtRocket
{

/// Where a line stands between the edges it is laid out for, or a picture in its cell (iText's
/// Element.ALIGN_LEFT and ALIGN_CENTER, the two the reports use).
enum class ReportAlignment
{
    LEFT,
    CENTER,
};

/// Which of iText's two line breakers breaks a paragraph. They differ, and OpenRocket's reports
/// go through both, so QtRocket has both (the probe report-layout of tools/openrocket-print
/// showed each rule; ReportParagraph::lines() lists them).
enum class ReportLineBreaking
{
    /// A paragraph added to the document itself.
    PAGE,
    /// A paragraph in a table's cell.
    CELL,
};

/// A stretch of a paragraph's text in one style (an iText Chunk).
struct ReportRun
{
    /// The text, in UTF-8. A line feed, a carriage return or the two together end a line.
    std::string     text;
    ReportTextStyle style;
};

/// A part of a line in one style.
struct ReportLinePiece
{
    std::string     text;
    ReportTextStyle style;
    /// The width of the text, as the layout's ReportTextMeasurer gave it.
    float width{0.0F};
};

/// One line of a paragraph broken for a width.
struct ReportLine
{
    /// The line's texts from left to right, each directly after the one before it. A line feed
    /// right after another gives a line without pieces, which still takes its leading.
    std::vector<ReportLinePiece> pieces;
    /// How far right of the left edge the line starts: the paragraph's indent on its first line
    /// and on the first line after a line feed, 0 on the others.
    float indent{0.0F};

    /// The sum of the pieces' widths.
    [[nodiscard]] float width() const noexcept;

    /// Appends the line's texts as report texts (PrintItem::reportText()) to @p items: on the
    /// baseline @p baseline, between @p left and @p left + @p width, where @p alignment puts
    /// them. A piece of blanks alone moves the next one and gives no item.
    void appendItems(ReportAlignment alignment, float left, float width, float baseline,
                     std::vector<PrintItem>& items) const;
};

/// A line of the page that is still open (ReportFlow::addPhrase()), as the next phrase finds it.
struct ReportOpenLine
{
    /// The width the line has left.
    float room{0.0F};
    /// True when the line holds something already, a text or a tab.
    bool occupied{false};
};

/// A phrase broken for a line of the page that is open (ReportParagraph::linesFrom()).
struct ReportPhraseLines
{
    /// The lines that ended, from the top. The first is the open line with what the phrase put
    /// on it, which may be nothing; the others are the phrase's own. Each of them takes its
    /// height, also one without a piece.
    std::vector<ReportLine> ended;
    /// What the phrase leaves on the line that stays open: on the line it found when none
    /// ended, on a new one otherwise.
    ReportLine open;
    /// True when the phrase's first run moved on to a new line as a whole: what stands last on
    /// the line it found then loses one blank from its end (lines()' rule for ReportLineBreaking::
    /// PAGE, here for a text that is not the phrase's own).
    bool trimsLineBefore{false};
};

/// A paragraph of a printed report (an iText Paragraph, or a Phrase in a table's cell): runs of
/// text, the distance between its lines' baselines and the room it keeps above and below.
/// ReportFlow lays a paragraph out on the page, ReportTable in a cell.
///
/// Everything is in PDF points and in float, as iText computes it.
struct ReportParagraph
{
    /// The leading of an iText Paragraph or Phrase made without a text and a font, whatever
    /// fonts its chunks have: PrintUtilities.addText()'s titles, ITextHelper.createParagraph()
    /// and createPhrase().
    static constexpr float kDefaultLeading = 16.0F;

    /// The leading of new Paragraph(text, font), as a multiple of the font's size: 13.5 points
    /// for the normal style, 9 for the small one and 18 for the big one.
    static constexpr float kTextLeadingFactor = 1.5F;

    std::vector<ReportRun> runs;
    /// The distance from one baseline to the next, and from what is above the paragraph to its
    /// first baseline. Every line has it, whatever the sizes of its runs.
    float leading{kDefaultLeading};
    /// Room above and below the paragraph on the page (ReportFlow says when it is left out); a
    /// cell takes no notice of them.
    float           spacingBefore{0.0F};
    float           spacingAfter{0.0F};
    ReportAlignment alignment{ReportAlignment::LEFT};
    /// How far right its first line starts, and the first line after each line feed (the parts
    /// detail's name cell, PartsDetailVisitorStrategy.createNameCell(): a tab at the start of
    /// the name's line and of the preset's line). The lines a long line wraps onto start at the
    /// left edge.
    float indent{0.0F};

    /// new Paragraph(text, font): one run, the leading kTextLeadingFactor times the size.
    [[nodiscard]] static ReportParagraph ofText(std::string text, const ReportTextStyle& style);

    /// One run with the leading @p leading: new Paragraph(leading, text, font), or with
    /// kDefaultLeading ITextHelper.createParagraph(text, font).
    [[nodiscard]] static ReportParagraph ofText(std::string text, const ReportTextStyle& style,
                                                float leading);

    /// True when a run holds text. A paragraph without text has no line, yet the page keeps its
    /// spacings and its leading (ReportFlow::add()).
    [[nodiscard]] bool hasText() const noexcept;

    /// The paragraph's lines for the width @p width, its texts measured by @p measurer.
    ///
    /// Both breakers go through the characters from the left and add up their widths, each
    /// measured alone. A line may end after a split character: a blank or control character,
    /// '-', U+2010, U+2002 to U+200B and the CJK characters (U+2E80 to U+D79F, U+F900 to
    /// U+FAFF, U+FE30 to U+FE4F, U+FF61 to U+FF9F); but not after a hyphen of a date: of the
    /// first text that looks like one (two to four digits, '-', two digits, '-', two to four
    /// digits) and of that same text where it stands again. A line that has no such place ends
    /// before the first character that does not fit, and holds one character at least. A line
    /// feed ends a line wherever it stands. A control character (a tab) is never printed and
    /// has no width (ReportTextMeasurer says what becomes of a character the font lacks).
    ///
    /// CELL takes the runs as one text. It leaves out U+00AD (the soft hyphen), U+200B to U+200F
    /// and U+202A to U+202E, ends a line after the last split character that fits (but at a blank
    /// that does not fit, so that the word before it stays), and takes the white space off the end
    /// of every line and off the start of a line that another one wrapped onto. A line of white
    /// space alone, which only the text's start or a line feed leaves (before a word that does not
    /// fit behind it, or with nothing after it), is an empty line. The date is the first of the
    /// whole paragraph.
    ///
    /// PAGE takes run after run, each for what is left of the line. A run that has no place to
    /// break in what fits moves to the next line as a whole when the line holds something
    /// already, and the piece before it then loses one blank from its end. Where the character
    /// that does not fit is a blank or follows blanks, the line ends after the last of them
    /// rather than after an earlier split character. The piece that stays loses the white space
    /// at its end, what moves on loses one blank from its start when it is longer than that
    /// blank, and what is then left of blanks alone is a line of its own. The date is the first
    /// of what is left of the run when a line starts, and what CELL leaves out stays in the text:
    /// U+00AD is printed as a hyphen, as wide as '-', but takes no room while the line is filled
    /// (PdfChunk.getCharWidth()), so the line may run over by the hyphen's width.
    ///
    /// The first line and the first after a line feed are shorter by indent.
    [[nodiscard]] std::vector<ReportLine> lines(float width, const ReportTextMeasurer& measurer,
                                                ReportLineBreaking breaking) const;

    /// The paragraph as a phrase on a line of the page that is open (an iText Phrase added to
    /// the Document itself, which ends no line: neither the one it finds nor its own last one),
    /// broken as ReportLineBreaking::PAGE breaks it. Its first run goes on with @p start: it has
    /// the room that line has left, and a run that has no place to break in that room moves to
    /// the next line as a whole when the line is occupied. The lines after it are @p width
    /// wide. The indent counts for nothing here.
    [[nodiscard]] ReportPhraseLines linesFrom(const ReportOpenLine& start, float width,
                                              const ReportTextMeasurer& measurer) const;
};

}  // namespace QtRocket
