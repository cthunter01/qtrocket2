#include "QtRocket/print/ReportParagraph.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

constexpr char32_t kBlank  = U' ';
constexpr char32_t kHyphen = U'-';

/// One character of a paragraph: its code point, the run it belongs to and its width there.
struct Character
{
    char32_t    codePoint{0};
    std::size_t run{0};
    float       width{0.0F};
};

[[nodiscard]] constexpr bool isLineEnd(char32_t c) noexcept
{
    return c == U'\n' || c == U'\r';
}

/// What the breakers take off a line's ends: a blank and the control characters.
[[nodiscard]] constexpr bool isWhiteSpace(char32_t c) noexcept
{
    return c <= kBlank;
}

/// A control character is in no line's text.
[[nodiscard]] constexpr bool isPrinted(char32_t c) noexcept
{
    return c >= kBlank;
}

/// The soft hyphen and the zero width and direction marks, which a cell's text loses before it is
/// broken (iText's PdfChunk.noPrint()), and which take no room where a page's line is filled.
[[nodiscard]] constexpr bool isLeftOutOfCells(char32_t c) noexcept
{
    return c == 0x00AD || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E);
}

/// A character a line may end after.
[[nodiscard]] constexpr bool isSplitCharacter(char32_t c) noexcept
{
    if (c <= kBlank || c == kHyphen || c == 0x2010)
    {
        return true;
    }
    if (c < 0x2002)
    {
        return false;
    }
    return c <= 0x200B || (c >= 0x2E80 && c < 0xD7A0) || (c >= 0xF900 && c < 0xFB00) ||
           (c >= 0xFE30 && c < 0xFE50) || (c >= 0xFF61 && c < 0xFFA0);
}

/// The characters of the run @p run of @p paragraph, each measured alone.
void appendCharacters(const ReportParagraph& paragraph, std::size_t run,
                      const ReportTextMeasurer& measurer, bool forCell,
                      std::vector<Character>& characters)
{
    const std::string_view text     = paragraph.runs[run].text;
    std::size_t            position = 0;
    while (position < text.size())
    {
        const std::size_t start     = position;
        const char32_t    codePoint = Strings::nextCodePoint(text, position);
        if (forCell && isLeftOutOfCells(codePoint))
        {
            continue;
        }
        // On the page they stay in the text, but take no room when a line is filled
        // (PdfChunk.getCharWidth()); appendPieces() measures what is printed.
        const float width = isLeftOutOfCells(codePoint)
                                ? 0.0F
                                : measurer.textWidth(text.substr(start, position - start),
                                                     paragraph.runs[run].style);
        characters.push_back({.codePoint = codePoint, .run = run, .width = width});
    }
}

/// How many ASCII digits @p text holds from @p position on, counted up to @p most.
[[nodiscard]] std::size_t digitsAt(std::span<const Character> text, std::size_t position,
                                   std::size_t most) noexcept
{
    std::size_t count = 0;
    while (count < most && position + count < text.size() &&
           text[position + count].codePoint >= U'0' && text[position + count].codePoint <= U'9')
    {
        ++count;
    }
    return count;
}

[[nodiscard]] bool isHyphenAt(std::span<const Character> text, std::size_t position) noexcept
{
    return position < text.size() && text[position].codePoint == kHyphen;
}

/// Where a date starting at @p start ends: two to four digits, a hyphen, two digits, a hyphen
/// and two to four digits (java.util.regex's \d{2,4}-\d{2}-\d{2,4} matched at @p start).
[[nodiscard]] std::optional<std::size_t> dateEndAt(std::span<const Character> text,
                                                   std::size_t                start) noexcept
{
    // Five digits in a row leave no hyphen behind the first four.
    const std::size_t year = digitsAt(text, start, 5);
    if (year < 2 || year > 4 || !isHyphenAt(text, start + year))
    {
        return std::nullopt;
    }
    const std::size_t month = start + year + 1;
    if (digitsAt(text, month, 3) != 2 || !isHyphenAt(text, month + 2))
    {
        return std::nullopt;
    }
    const std::size_t day = digitsAt(text, month + 3, 4);
    if (day < 2)
    {
        return std::nullopt;
    }
    return month + 3 + day;
}

[[nodiscard]] bool sameCharactersAt(std::span<const Character> text, std::size_t first,
                                    std::size_t second, std::size_t length) noexcept
{
    for (std::size_t i = 0; i < length; ++i)
    {
        if (text[first + i].codePoint != text[second + i].codePoint)
        {
            return false;
        }
    }
    return true;
}

/// For each character of @p text whether it stands in the text's first date or in a repeat of
/// that date: a hyphen there ends no line.
[[nodiscard]] std::vector<bool> dateCharacters(std::span<const Character> text)
{
    std::vector<bool> inDate(text.size(), false);
    for (std::size_t start = 0; start < text.size(); ++start)
    {
        const std::optional<std::size_t> end = dateEndAt(text, start);
        if (!end.has_value())
        {
            continue;
        }
        const std::size_t length = *end - start;
        for (std::size_t at = start; at + length <= text.size(); ++at)
        {
            for (std::size_t i = 0; sameCharactersAt(text, start, at, length) && i < length; ++i)
            {
                inDate[at + i] = true;
            }
        }
        break;
    }
    return inDate;
}

[[nodiscard]] bool endsALine(std::span<const Character> text, const std::vector<bool>& inDate,
                             std::size_t position) noexcept
{
    const char32_t c = text[position].codePoint;
    return isSplitCharacter(c) && (c != kHyphen || !inDate[position]);
}

/// The position behind the line end at @p position: "\r\n" is one.
[[nodiscard]] std::size_t behindLineEnd(std::span<const Character> text,
                                        std::size_t                position) noexcept
{
    const bool pair = text[position].codePoint == U'\r' && position + 1 < text.size() &&
                      text[position + 1].codePoint == U'\n';
    return position + (pair ? 2 : 1);
}

/// @p text without the white space at its end.
[[nodiscard]] std::span<const Character> withoutTrailingWhiteSpace(
    std::span<const Character> text) noexcept
{
    std::size_t length = text.size();
    while (length > 0 && isWhiteSpace(text[length - 1].codePoint))
    {
        --length;
    }
    return text.first(length);
}

/// Appends @p text to @p line, a piece for each run it comes from, without the characters that
/// are not printed.
void appendPieces(const ReportParagraph& paragraph, std::span<const Character> text,
                  const ReportTextMeasurer& measurer, ReportLine& line)
{
    std::size_t position = 0;
    while (position < text.size())
    {
        const std::size_t run = text[position].run;
        std::u32string    codePoints;
        for (; position < text.size() && text[position].run == run; ++position)
        {
            if (isPrinted(text[position].codePoint))
            {
                codePoints.push_back(text[position].codePoint);
            }
        }
        if (!codePoints.empty())
        {
            const ReportTextStyle& style = paragraph.runs[run].style;
            std::string            piece = Strings::fromCodePoints(codePoints);
            const float            width = measurer.textWidth(piece, style);
            line.pieces.push_back({.text = std::move(piece), .style = style, .width = width});
        }
    }
}

// ---- a cell's lines

/// Where a cell's line ends.
struct CellLineEnd
{
    /// The first character that is no longer on the line.
    std::size_t end{0};
    /// The first character of what follows.
    std::size_t next{0};
    /// True when a line feed ended it.
    bool lineFeed{false};
};

[[nodiscard]] CellLineEnd cellLineEnd(std::span<const Character> text,
                                      const std::vector<bool>& inDate, std::size_t start,
                                      float room) noexcept
{
    float                      rest = room;
    std::optional<std::size_t> afterSplit;
    for (std::size_t i = start; i < text.size(); ++i)
    {
        if (isLineEnd(text[i].codePoint))
        {
            return {.end = i, .next = behindLineEnd(text, i), .lineFeed = true};
        }
        if (rest - text[i].width < 0.0F)
        {
            // A blank that does not fit ends the line where it stands, whatever is before it.
            // Another character ends it after the last split character that fits, or before
            // itself. But never a line without a character.
            const std::size_t fitting =
                isWhiteSpace(text[i].codePoint) ? i : afterSplit.value_or(i);
            const std::size_t end = std::max(fitting, start + 1);
            return {.end = end, .next = end, .lineFeed = false};
        }
        rest -= text[i].width;
        if (endsALine(text, inDate, i))
        {
            afterSplit = i + 1;
        }
    }
    return {.end = text.size(), .next = text.size(), .lineFeed = false};
}

/// The start of a line another one wrapped onto: behind the white space, and behind a line feed
/// that then only ends the wrapped line.
[[nodiscard]] std::size_t wrappedLineStart(std::span<const Character> text,
                                           std::size_t                position) noexcept
{
    while (position < text.size() && isWhiteSpace(text[position].codePoint) &&
           !isLineEnd(text[position].codePoint))
    {
        ++position;
    }
    if (position < text.size() && isLineEnd(text[position].codePoint))
    {
        return behindLineEnd(text, position);
    }
    return position;
}

[[nodiscard]] std::vector<ReportLine> cellLines(const ReportParagraph& paragraph, float width,
                                                const ReportTextMeasurer& measurer)
{
    std::vector<Character> text;
    for (std::size_t run = 0; run < paragraph.runs.size(); ++run)
    {
        appendCharacters(paragraph, run, measurer, true, text);
    }
    const std::vector<bool> inDate = dateCharacters(text);
    std::vector<ReportLine> lines;
    std::size_t             position = 0;
    // The paragraph's start counts as the start after a line feed.
    bool afterLineFeed = true;
    while (position < text.size())
    {
        const std::size_t start = afterLineFeed ? position : wrappedLineStart(text, position);
        if (start != position)
        {
            // A line feed behind the white space starts a line as any other does.
            afterLineFeed = start > 0 && isLineEnd(text[start - 1].codePoint);
            position      = start;
            continue;
        }
        ReportLine line;
        line.indent           = afterLineFeed ? paragraph.indent : 0.0F;
        const CellLineEnd end = cellLineEnd(text, inDate, start, width - line.indent);
        appendPieces(paragraph,
                     withoutTrailingWhiteSpace(std::span(text).subspan(start, end.end - start)),
                     measurer, line);
        // A line of blanks alone, which only the text's start or a line feed leaves (a wrapped line
        // begins behind its blanks), is an empty line.
        lines.push_back(std::move(line));
        position      = end.next;
        afterLineFeed = end.lineFeed;
    }
    return lines;
}

// ---- a page's lines

/// What becomes of a run in the room a line has left.
struct RunSplit
{
    enum class Kind
    {
        /// The run fits.
        FITS,
        /// A line feed at `at` ends the line; the run goes on at `next`.
        LINE_FEED,
        /// The character at `at` does not fit.
        DOES_NOT_FIT,
    };
    Kind        kind{Kind::FITS};
    std::size_t at{0};
    std::size_t next{0};
    /// Of DOES_NOT_FIT: where the run may be broken, if anywhere.
    std::optional<std::size_t> breakAt;
};

[[nodiscard]] RunSplit splitRun(std::span<const Character> text, float room)
{
    const std::vector<bool>    inDate = dateCharacters(text);
    float                      used   = 0.0F;
    std::optional<std::size_t> afterSplit;
    std::optional<std::size_t> afterBlank;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (isLineEnd(text[i].codePoint))
        {
            return {.kind    = RunSplit::Kind::LINE_FEED,
                    .at      = i,
                    .next    = behindLineEnd(text, i),
                    .breakAt = std::nullopt};
        }
        if (text[i].codePoint == kBlank)
        {
            afterBlank = i + 1;
        }
        if (used + text[i].width > room)
        {
            // The blanks up to this character belong to the line's end, but they make no place
            // to break where there is none before them.
            if (afterSplit.has_value() && afterBlank.has_value())
            {
                afterSplit = std::max(*afterSplit, *afterBlank);
            }
            return {
                .kind = RunSplit::Kind::DOES_NOT_FIT, .at = i, .next = 0, .breakAt = afterSplit};
        }
        used += text[i].width;
        if (endsALine(text, inDate, i))
        {
            afterSplit = i + 1;
        }
    }
    return {.kind = RunSplit::Kind::FITS, .at = 0, .next = 0, .breakAt = std::nullopt};
}

/// The lines of a paragraph on the page, run by run.
class PageLines
{
public:
    PageLines(const ReportParagraph& paragraph, float width, const ReportTextMeasurer& measurer)
      : m_paragraph(&paragraph), m_width(width), m_indent(paragraph.indent), m_measurer(&measurer)
    {
        startLine(true);
    }

    /// The lines of a phrase whose first line is the open line @p start (which has no indent).
    PageLines(const ReportParagraph& paragraph, const ReportOpenLine& start, float width,
              const ReportTextMeasurer& measurer)
      : m_paragraph(&paragraph),
        m_width(width),
        m_measurer(&measurer),
        m_room(start.room),
        m_holdsEarlier(start.occupied)
    {
    }

    void addRun(std::span<const Character> text)
    {
        std::size_t start = 0;
        while (start < text.size())
        {
            const std::span<const Character> rest  = text.subspan(start);
            const RunSplit                   split = splitRun(rest, m_room);
            if (split.kind == RunSplit::Kind::FITS)
            {
                addPiece(rest);
                return;
            }
            if (split.kind == RunSplit::Kind::LINE_FEED)
            {
                addPiece(withoutTrailingWhiteSpace(rest.first(split.at)));
                endLine(true);
                start += split.next;
            }
            else
            {
                start += breakRun(rest, split);
            }
        }
    }

    [[nodiscard]] std::vector<ReportLine> finish()
    {
        endLine(false);
        return std::move(m_lines);
    }

    /// The lines that ended and the one that stays open.
    [[nodiscard]] ReportPhraseLines finishPhrase()
    {
        return {.ended           = std::move(m_lines),
                .open            = std::move(m_line),
                .trimsLineBefore = m_trimsLineBefore};
    }

private:
    /// Ends the line at a character of @p rest that does not fit; how many characters of
    /// @p rest are done with.
    [[nodiscard]] std::size_t breakRun(std::span<const Character> rest, const RunSplit& split)
    {
        if (!split.breakAt.has_value() && (m_holdsEarlier || !m_line.pieces.empty()))
        {
            // The run moves to the next line as a whole.
            if (m_line.pieces.empty())
            {
                // What holds the line is not the phrase's: its owner drops the blank.
                m_trimsLineBefore = true;
            }
            else
            {
                dropOneTrailingBlank();
            }
            endLine(false);
            return 0;
        }
        const std::size_t cut = split.breakAt.value_or(std::max<std::size_t>(split.at, 1));
        addPiece(withoutTrailingWhiteSpace(rest.first(cut)));
        endLine(false);
        const std::span<const Character> moved = rest.subspan(cut);
        return cut + (moved.size() > 1 && moved.front().codePoint == kBlank ? 1 : 0);
    }

    void addPiece(std::span<const Character> text)
    {
        const std::size_t before = m_line.pieces.size();
        appendPieces(*m_paragraph, text, *m_measurer, m_line);
        for (std::size_t i = before; i < m_line.pieces.size(); ++i)
        {
            m_room -= m_line.pieces[i].width;
        }
    }

    void dropOneTrailingBlank()
    {
        ReportLinePiece& last = m_line.pieces.back();
        if (last.text.ends_with(' '))
        {
            last.text.pop_back();
            last.width = m_measurer->textWidth(last.text, last.style);
        }
    }

    /// A line a line feed ended counts even when it is empty; another one only with a piece, or
    /// as the open line that held something before the phrase.
    void endLine(bool lineFeed)
    {
        if (lineFeed || m_holdsEarlier || !m_line.pieces.empty())
        {
            m_lines.push_back(std::move(m_line));
        }
        startLine(lineFeed);
    }

    void startLine(bool afterLineFeed)
    {
        m_line         = ReportLine{};
        m_line.indent  = afterLineFeed ? m_indent : 0.0F;
        m_room         = m_width - m_line.indent;
        m_holdsEarlier = false;
    }

    const ReportParagraph* m_paragraph;
    float                  m_width;
    /// The paragraph's indent; none for a phrase on an open line.
    float                     m_indent{0.0F};
    const ReportTextMeasurer* m_measurer;
    std::vector<ReportLine>   m_lines;
    ReportLine                m_line;
    float                     m_room{0.0F};
    /// True while the line is the open line a phrase found, and that line held something.
    bool m_holdsEarlier{false};
    bool m_trimsLineBefore{false};
};

[[nodiscard]] std::vector<ReportLine> pageLines(const ReportParagraph& paragraph, float width,
                                                const ReportTextMeasurer& measurer)
{
    PageLines              lines(paragraph, width, measurer);
    std::vector<Character> text;
    for (std::size_t run = 0; run < paragraph.runs.size(); ++run)
    {
        text.clear();
        appendCharacters(paragraph, run, measurer, false, text);
        lines.addRun(text);
    }
    return lines.finish();
}

[[nodiscard]] bool isBlank(std::string_view text) noexcept
{
    return std::ranges::all_of(text, [](char c) { return c == ' '; });
}

}  // namespace

float ReportLine::width() const noexcept
{
    float sum = 0.0F;
    for (const ReportLinePiece& piece : pieces)
    {
        sum += piece.width;
    }
    return sum;
}

void ReportLine::appendItems(ReportAlignment alignment, float left, float width, float baseline,
                             std::vector<PrintItem>& items) const
{
    float x = left + indent;
    if (alignment == ReportAlignment::CENTER)
    {
        x += (width - indent - this->width()) / 2.0F;
    }
    for (const ReportLinePiece& piece : pieces)
    {
        if (!isBlank(piece.text))
        {
            items.push_back(PrintItem::reportText(
                piece.text, Point2D{static_cast<double>(x), static_cast<double>(baseline)},
                piece.style.size, piece.style.bold, piece.style.color, piece.width));
        }
        x += piece.width;
    }
}

ReportParagraph ReportParagraph::ofText(std::string text, const ReportTextStyle& style)
{
    return ofText(std::move(text), style, kTextLeadingFactor * style.size);
}

ReportParagraph ReportParagraph::ofText(std::string text, const ReportTextStyle& style,
                                        float leading)
{
    ReportParagraph paragraph;
    paragraph.runs.push_back({.text = std::move(text), .style = style});
    paragraph.leading = leading;
    return paragraph;
}

bool ReportParagraph::hasText() const noexcept
{
    return std::ranges::any_of(runs, [](const ReportRun& run) { return !run.text.empty(); });
}

std::vector<ReportLine> ReportParagraph::lines(float width, const ReportTextMeasurer& measurer,
                                               ReportLineBreaking breaking) const
{
    return breaking == ReportLineBreaking::CELL ? cellLines(*this, width, measurer)
                                                : pageLines(*this, width, measurer);
}

ReportPhraseLines ReportParagraph::linesFrom(const ReportOpenLine& start, float width,
                                             const ReportTextMeasurer& measurer) const
{
    PageLines              lines(*this, start, width, measurer);
    std::vector<Character> text;
    for (std::size_t run = 0; run < runs.size(); ++run)
    {
        text.clear();
        appendCharacters(*this, run, measurer, false, text);
        lines.addRun(text);
    }
    return lines.finishPhrase();
}

}  // namespace QtRocket
