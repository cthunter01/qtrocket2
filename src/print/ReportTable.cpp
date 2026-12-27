#include "QtRocket/print/ReportTable.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

namespace
{

/// A border line from (@p x1, @p y1) to (@p x2, @p y2).
void appendBorderLine(const ReportCell& frame, float x1, float y1, float x2, float y2,
                      std::vector<PrintItem>& items)
{
    FigurePath path;
    path.moveTo(static_cast<double>(x1), static_cast<double>(y1));
    path.lineTo(static_cast<double>(x2), static_cast<double>(y2));
    items.push_back(
        PrintItem::stroke(std::move(path), PrintStroke(frame.borderWidth), Color::black()));
}

/// The borders of a cell whose edges are @p left, @p right, @p top and @p bottom.
void appendBorders(const ReportCell& frame, float left, float right, float top, float bottom,
                   std::vector<PrintItem>& items)
{
    if (frame.borderWidth <= 0.0F)
    {
        return;
    }
    if (!frame.insetBorders && frame.borderTop && frame.borderBottom && frame.borderLeft &&
        frame.borderRight)
    {
        // The whole box as one outline, from its lower left corner as iText draws it.
        FigurePath path;
        path.moveTo(static_cast<double>(left), static_cast<double>(bottom));
        path.lineTo(static_cast<double>(right), static_cast<double>(bottom));
        path.lineTo(static_cast<double>(right), static_cast<double>(top));
        path.lineTo(static_cast<double>(left), static_cast<double>(top));
        path.closePath();
        items.push_back(
            PrintItem::stroke(std::move(path), PrintStroke(frame.borderWidth), Color::black()));
        return;
    }
    const float inset = frame.insetBorders ? frame.borderWidth / 2.0F : 0.0F;
    if (frame.borderTop)
    {
        appendBorderLine(frame, left, top + inset, right, top + inset, items);
    }
    if (frame.borderBottom)
    {
        appendBorderLine(frame, left, bottom - inset, right, bottom - inset, items);
    }
    if (frame.borderLeft)
    {
        appendBorderLine(frame, left + inset, top, left + inset, bottom, items);
    }
    if (frame.borderRight)
    {
        appendBorderLine(frame, right - inset, top, right - inset, bottom, items);
    }
}

/// @p cell without what it holds.
[[nodiscard]] ReportCell frameOf(const ReportCell& cell)
{
    ReportCell frame = cell;
    frame.paragraphs.clear();
    frame.table.reset();
    frame.box.reset();
    return frame;
}

}  // namespace

// ---- ReportBox and ReportCell

ReportBox ReportBox::forIcon(ComponentKind component, float width, float height) noexcept
{
    return {.kind      = PrintItem::Kind::ICON,
            .width     = width,
            .height    = height,
            .reference = static_cast<int>(component)};
}

ReportCell ReportCell::ofText(std::string text, const ReportTextStyle& style)
{
    return ofParagraph(ReportParagraph::ofText(std::move(text), style));
}

ReportCell ReportCell::ofPhrase(std::string text, const ReportTextStyle& style, float padding)
{
    ReportCell cell = ofParagraph(ReportParagraph::ofText(std::move(text), style, style.size));
    cell.setPadding(padding);
    return cell;
}

ReportCell ReportCell::ofParagraph(ReportParagraph paragraph)
{
    ReportCell cell;
    cell.paragraphs.push_back(std::move(paragraph));
    return cell;
}

ReportCell ReportCell::ofTable(ReportTable nested)
{
    ReportCell cell;
    cell.table = std::make_shared<const ReportTable>(std::move(nested));
    cell.setPadding(0.0F);
    return cell;
}

ReportCell ReportCell::ofBox(const ReportBox& picture)
{
    ReportCell cell;
    cell.box = picture;
    cell.setPadding(0.0F);
    return cell;
}

void ReportCell::setPadding(float padding) noexcept
{
    paddingLeft   = padding;
    paddingRight  = padding;
    paddingTop    = padding;
    paddingBottom = padding;
}

void ReportCell::setBorders(bool top, bool bottom, bool left, bool right) noexcept
{
    borderTop    = top;
    borderBottom = bottom;
    borderLeft   = left;
    borderRight  = right;
}

// ---- ReportTableRow

/// A measured cell: its settings and place in the row, and what it holds, laid out.
struct ReportTableRow::Cell
{
    /// A line with what its paragraph says of every line.
    struct Line
    {
        ReportLine      line;
        float           leading{0.0F};
        ReportAlignment alignment{ReportAlignment::LEFT};
    };

    /// The cell's settings; of what it holds only the picture.
    ReportCell frame;
    /// The cell's left edge from the row's, and its width.
    float left{0.0F};
    float width{0.0F};
    /// The paragraphs' lines, or the nested table's rows.
    std::vector<Line>           lines;
    std::vector<ReportTableRow> rows;
    /// True of what a page before left of a cell with a nested table: only then is a nested
    /// row that is higher than the page's room split.
    bool resumed{false};

    /// The width between the side paddings.
    [[nodiscard]] float innerWidth() const noexcept
    {
        return width - frame.paddingLeft - frame.paddingRight;
    }

    /// The height of what the cell holds.
    [[nodiscard]] float contentHeight() const noexcept
    {
        float sum = frame.box.has_value() ? frame.box->height : 0.0F;
        for (const Line& line : lines)
        {
            sum += line.leading;
        }
        for (const ReportTableRow& row : rows)
        {
            sum += row.height();
        }
        return sum;
    }

    /// The height of the cell around what it holds.
    [[nodiscard]] float naturalHeight() const noexcept
    {
        return frame.paddingTop + contentHeight() + frame.paddingBottom;
    }

    [[nodiscard]] float height() const noexcept
    {
        return frame.fixedHeight > 0.0F ? frame.fixedHeight : naturalHeight();
    }

    /// Lays out what @p cell holds for the measured width.
    void measure(const ReportCell& cell, const ReportTextMeasurer& measurer)
    {
        if (cell.table != nullptr)
        {
            rows = cell.table->layOut(innerWidth(), measurer);
            return;
        }
        if (cell.box.has_value())
        {
            frame.box = cell.box;
            return;
        }
        for (const ReportParagraph& paragraph : cell.paragraphs)
        {
            for (ReportLine& line :
                 paragraph.lines(innerWidth(), measurer, ReportLineBreaking::CELL))
            {
                lines.push_back({.line      = std::move(line),
                                 .leading   = paragraph.leading,
                                 .alignment = paragraph.alignment});
            }
        }
    }

    void appendItems(float rowLeft, float top, float rowHeight, std::vector<PrintItem>& items) const
    {
        const float x      = rowLeft + left;
        const float bottom = top + rowHeight;
        const float lower  = frame.verticalAlignment == ReportCell::VerticalAlignment::MIDDLE
                                 ? std::max(0.0F, (rowHeight - naturalHeight()) / 2.0F)
                                 : 0.0F;
        float       y      = top + lower + frame.paddingTop;
        for (const Line& line : lines)
        {
            y += line.leading;
            line.line.appendItems(line.alignment, x + frame.paddingLeft, innerWidth(), y, items);
        }
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            // The last row of a table in a cell goes down to the cell's bottom padding.
            const float down = bottom - frame.paddingBottom - y;
            const float height =
                i + 1 == rows.size() ? std::max(rows[i].height(), down) : rows[i].height();
            rows[i].appendItems(x + frame.paddingLeft, y, height, items);
            y += height;
        }
        if (frame.box.has_value())
        {
            const float       shift = frame.horizontalAlignment == ReportAlignment::CENTER
                                          ? (innerWidth() - frame.box->width) / 2.0F
                                          : 0.0F;
            const Rectangle2D bounds{.x      = static_cast<double>(x + frame.paddingLeft + shift),
                                     .y      = static_cast<double>(y),
                                     .width  = static_cast<double>(frame.box->width),
                                     .height = static_cast<double>(frame.box->height)};
            items.push_back(PrintItem::box(frame.box->kind, bounds, frame.box->reference));
        }
        appendBorders(frame, x, x + width, top, bottom, items);
    }

    /// ReportTableRow::startsWithin() of this cell.
    [[nodiscard]] bool startsWithin(float available) const noexcept
    {
        if (lines.empty() && rows.empty())
        {
            return frame.box.has_value() && height() <= available;
        }
        const float foot = (frame.paddingBottom - available) + kFootTolerance;
        return -frame.paddingTop - (lines.empty() ? 0.0F : lines.front().leading) >= foot;
    }

    /// Parts this cell for a room of @p available points into @p first and @p rest; true when
    /// @p first got anything or @p rest goes on otherwise than this cell.
    [[nodiscard]] bool splitInto(float available, Cell& first, Cell& rest) const
    {
        first.frame = frame;
        first.left  = left;
        first.width = width;
        first.frame.box.reset();
        first.frame.fixedHeight = 0.0F;
        rest                    = first;
        rest.resumed            = !rows.empty();
        const float room        = available - frame.paddingTop - frame.paddingBottom;
        float       used        = 0.0F;
        std::size_t keptLines   = 0;
        while (keptLines < lines.size() && used + lines[keptLines].leading <= room)
        {
            used += lines[keptLines].leading;
            ++keptLines;
        }
        std::size_t keptRows = 0;
        while (keptRows < rows.size() && used + rows[keptRows].height() <= room)
        {
            used += rows[keptRows].height();
            ++keptRows;
        }
        const std::span<const Line>           allLines(lines);
        const std::span<const ReportTableRow> allRows(rows);
        first.lines.assign(allLines.begin(), allLines.begin() + asOffset(keptLines));
        rest.lines.assign(allLines.begin() + asOffset(keptLines), allLines.end());
        first.rows.assign(allRows.begin(), allRows.begin() + asOffset(keptRows));
        rest.rows.assign(allRows.begin() + asOffset(keptRows), allRows.end());
        const bool splitsRow =
            keptRows == 0 && !rows.empty() && resumed && splitFirstRow(room, first, rest);
        const bool boxFits = frame.box.has_value() && height() <= available;
        if (frame.box.has_value())
        {
            Cell& holder             = boxFits ? first : rest;
            holder.frame.box         = frame.box;
            holder.frame.fixedHeight = frame.fixedHeight;
        }
        return keptLines > 0 || keptRows > 0 || splitsRow || (!rows.empty() && !resumed) || boxFits;
    }

    /// Splits this cell's first nested row for a room of @p available points: its first part is
    /// @p first's row, the rest is @p rest's first. False when it cannot be split there.
    [[nodiscard]] bool splitFirstRow(float available, Cell& first, Cell& rest) const
    {
        std::optional<std::pair<ReportTableRow, ReportTableRow>> parts =
            rows.front().split(available);
        if (!parts.has_value())
        {
            return false;
        }
        first.rows.push_back(std::move(parts->first));
        rest.rows.front() = std::move(parts->second);
        return true;
    }

    [[nodiscard]] static std::ptrdiff_t asOffset(std::size_t count) noexcept
    {
        return static_cast<std::ptrdiff_t>(count);
    }

    /// What a line must stand above the foot for startsWithin() (iText's PdfPRow.splitRow()).
    static constexpr float kFootTolerance = 0.00001F;
};

ReportTableRow::ReportTableRow()                                           = default;
ReportTableRow::~ReportTableRow()                                          = default;
ReportTableRow::ReportTableRow(const ReportTableRow& other)                = default;
ReportTableRow& ReportTableRow::operator=(const ReportTableRow& other)     = default;
ReportTableRow::ReportTableRow(ReportTableRow&& other) noexcept            = default;
ReportTableRow& ReportTableRow::operator=(ReportTableRow&& other) noexcept = default;

float ReportTableRow::height() const noexcept
{
    float highest = 0.0F;
    for (const Cell& cell : m_cells)
    {
        highest = std::max(highest, cell.height());
    }
    return highest;
}

void ReportTableRow::appendItems(float left, float top, float height,
                                 std::vector<PrintItem>& items) const
{
    for (const Cell& cell : m_cells)
    {
        cell.appendItems(left, top, height, items);
    }
}

bool ReportTableRow::startsWithin(float available) const noexcept
{
    return std::ranges::any_of(
        m_cells, [available](const Cell& cell) { return cell.startsWithin(available); });
}

std::optional<std::pair<ReportTableRow, ReportTableRow>> ReportTableRow::split(
    float available) const
{
    std::pair<ReportTableRow, ReportTableRow> parts;
    bool                                      any = false;
    for (const Cell& cell : m_cells)
    {
        Cell first;
        Cell rest;
        any = cell.splitInto(available, first, rest) || any;
        parts.first.m_cells.push_back(std::move(first));
        parts.second.m_cells.push_back(std::move(rest));
    }
    if (!any)
    {
        return std::nullopt;
    }
    return parts;
}

// ---- ReportTable

ReportTable::ReportTable(std::vector<float> relativeWidths)
  : m_relativeWidths(std::move(relativeWidths))
{
    QTROCKET_ASSERT(!m_relativeWidths.empty());
    QTROCKET_ASSERT(std::ranges::all_of(m_relativeWidths, [](float w) { return w > 0.0F; }));
}

ReportTable ReportTable::ofColumns(int columns)
{
    QTROCKET_ASSERT(columns > 0);
    return ReportTable(std::vector<float>(static_cast<std::size_t>(columns), 1.0F));
}

void ReportTable::addCell(ReportCell cell)
{
    QTROCKET_ASSERT(cell.colspan >= 1);
    if (m_rows.empty() || m_filled == columnCount())
    {
        m_rows.emplace_back();
        m_filled = 0;
    }
    cell.colspan = std::min(cell.colspan, columnCount() - m_filled);
    m_filled += cell.colspan;
    m_rows.back().push_back(std::move(cell));
}

std::size_t ReportTable::completeRowCount() const noexcept
{
    if (m_rows.empty())
    {
        return 0;
    }
    return m_filled == columnCount() ? m_rows.size() : m_rows.size() - 1;
}

bool ReportTable::isPrinted() const noexcept
{
    return completeRowCount() > static_cast<std::size_t>(std::max(m_headerRows, 0));
}

std::vector<ReportTableRow> ReportTable::layOut(float                     width,
                                                const ReportTextMeasurer& measurer) const
{
    float total = 0.0F;
    for (const float relative : m_relativeWidths)
    {
        total += relative;
    }
    // The columns' left edges, and the table's right one.
    std::vector<float> edges{0.0F};
    for (const float relative : m_relativeWidths)
    {
        edges.push_back(edges.back() + (width * relative / total));
    }
    std::vector<ReportTableRow> rows;
    for (std::size_t r = 0; r < completeRowCount(); ++r)
    {
        ReportTableRow row;
        std::size_t    column = 0;
        for (const ReportCell& cell : m_rows[r])
        {
            const std::size_t    behind = column + static_cast<std::size_t>(cell.colspan);
            ReportTableRow::Cell measured;
            measured.frame = frameOf(cell);
            measured.left  = edges[column];
            measured.width = edges[behind] - edges[column];
            measured.measure(cell, measurer);
            row.m_cells.push_back(std::move(measured));
            column = behind;
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

}  // namespace QtRocket
