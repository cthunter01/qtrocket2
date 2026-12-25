#include "QtRocket/print/ReportFlow.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

namespace
{

/// What of a table's rows goes on a page.
struct TableFit
{
    /// The first row that does not go on the page as a whole.
    std::size_t behind{0};
    /// Where the rows that do go end, from the top margin.
    float bottom{0.0F};
    /// The two parts of the row `behind` when its first part goes on the page as well.
    std::optional<std::pair<ReportTableRow, ReportTableRow>> parts;
};

/// The rows from @p next on that fit between @p top and @p room. The first of them is split when
/// it does not fit and @p maySplit says so; when nothing of it fits and @p alone says that the
/// page offers all the room a page has, it is taken as it is.
[[nodiscard]] TableFit fitRows(std::span<const ReportTableRow> rows, std::size_t next, float top,
                               float room, bool maySplit, bool alone)
{
    TableFit fit{.behind = next, .bottom = top, .parts = std::nullopt};
    while (fit.behind < rows.size() && fit.bottom + rows[fit.behind].height() <= room)
    {
        fit.bottom += rows[fit.behind].height();
        ++fit.behind;
    }
    if (fit.behind != next || !maySplit)
    {
        return fit;
    }
    fit.parts = rows[next].split(room - top);
    if (!fit.parts.has_value() && alone)
    {
        fit.bottom += rows[next].height();
        ++fit.behind;
    }
    return fit;
}

[[nodiscard]] float heightOf(std::span<const ReportTableRow> rows) noexcept
{
    float sum = 0.0F;
    for (const ReportTableRow& row : rows)
    {
        sum += row.height();
    }
    return sum;
}

}  // namespace

ReportFlow::ReportFlow(const PageSize& pageSize, const ReportTextMeasurer& measurer)
  : m_pageSize(pageSize), m_measurer(&measurer), m_pages(1)
{
}

void ReportFlow::add(const ReportParagraph& paragraph)
{
    addSpacingBefore(paragraph.spacingBefore);
    m_leading = paragraph.leading;
    for (const ReportLine& line :
         paragraph.lines(contentWidth(), *m_measurer, ReportLineBreaking::PAGE))
    {
        if (m_used + m_leading > contentHeight())
        {
            newPage(false);
        }
        m_used += m_leading;
        line.appendItems(paragraph.alignment, kMargin, contentWidth(), kMargin + m_used, page());
        m_flowEmpty = false;
    }
    addSpacingAfter(paragraph.spacingAfter);
}

void ReportFlow::addSpacingBefore(float spacing)
{
    if (spacing == 0.0F || m_flowEmpty)
    {
        return;
    }
    if (m_used + m_leading > contentHeight())
    {
        newPage(false);
        return;
    }
    m_used += spacing;
    if (m_used > contentHeight())
    {
        newPage(false);
        m_used = spacing;
    }
}

void ReportFlow::addSpacingAfter(float spacing)
{
    if (spacing == 0.0F || m_flowEmpty)
    {
        return;
    }
    if (m_used + spacing > contentHeight())
    {
        newPage(false);
        return;
    }
    m_used += spacing;
}

void ReportFlow::add(const ReportTable& table)
{
    if (table.isPrinted())
    {
        addRows(table, table.layOut(contentWidth(), *m_measurer));
    }
}

void ReportFlow::add(const ReportParagraph& heading, const ReportTable& table)
{
    if (!table.isPrinted())
    {
        add(heading);
        return;
    }
    std::vector<ReportTableRow> rows = table.layOut(contentWidth(), *m_measurer);
    if (!m_flowEmpty)
    {
        const std::size_t lines =
            heading.lines(contentWidth(), *m_measurer, ReportLineBreaking::PAGE).size();
        const std::size_t headerRows = static_cast<std::size_t>(std::max(table.headerRows(), 0));
        const float needed = (static_cast<float>(lines) * heading.leading) + heading.spacingAfter +
                             heightOf(std::span(rows).first(headerRows + 1));
        if (m_used + needed > contentHeight())
        {
            newPage(false);
        }
    }
    add(heading);
    addRows(table, std::move(rows));
}

void ReportFlow::addRows(const ReportTable& table, std::vector<ReportTableRow> rows)
{
    const std::size_t headerRows   = static_cast<std::size_t>(std::max(table.headerRows(), 0));
    const float       headerHeight = heightOf(std::span(rows).first(headerRows));
    const float       room         = contentHeight();
    // Nothing of the page's height used: no spacing before, on this page or a later one.
    bool        spacingDue = m_used != 0.0F && table.spacingBefore() != 0.0F;
    bool        firstPage  = true;
    std::size_t next       = headerRows;
    while (next < rows.size())
    {
        float before = m_used;
        if (spacingDue)
        {
            m_used += table.spacingBefore();
            if (m_used > room)
            {
                newPage(false);
                before = 0.0F;
                m_used = table.spacingBefore();
            }
            spacingDue = headerRows == 0;
        }
        const float top = m_used + headerHeight;
        TableFit    fit{.behind = next, .bottom = top, .parts = std::nullopt};
        if (top <= room || m_flowEmpty)
        {
            fit = fitRows(rows, next, top, room, headerRows > 0 || !firstPage, m_flowEmpty);
        }
        firstPage = false;
        if (fit.behind == next && !fit.parts.has_value())
        {
            // Nothing of the table goes on this page, not even its header rows.
            m_used = before;
            newPage(false);
            continue;
        }
        float y = kMargin + m_used;
        for (std::size_t i = 0; i < headerRows; ++i)
        {
            rows[i].appendItems(kMargin, y, rows[i].height(), page());
            y += rows[i].height();
        }
        for (std::size_t i = next; i < fit.behind; ++i)
        {
            rows[i].appendItems(kMargin, y, rows[i].height(), page());
            y += rows[i].height();
        }
        m_used      = fit.bottom;
        m_flowEmpty = false;
        spacingDue  = false;
        next        = fit.behind;
        if (fit.parts.has_value())
        {
            // The first part down to the page's foot; the rest is the next page's first row.
            fit.parts->first.appendItems(kMargin, y, kMargin + room - y, page());
            rows[next] = std::move(fit.parts->second);
            m_used     = room;
        }
        if (next < rows.size())
        {
            newPage(false);
        }
    }
    m_used = std::min(m_used + table.spacingAfter(), room);
}

Rectangle2D ReportFlow::addBox(PrintItem::Kind kind, float width, float height, int reference)
{
    if (m_used != 0.0F && m_used + height > contentHeight())
    {
        newPage(false);
    }
    const float       top  = m_used + (m_leading / 2.0F);
    const float       left = kMargin + ((contentWidth() - width) / 2.0F);
    const Rectangle2D bounds{.x      = static_cast<double>(left),
                             .y      = static_cast<double>(kMargin + top),
                             .width  = static_cast<double>(width),
                             .height = static_cast<double>(height)};
    page().push_back(PrintItem::box(kind, bounds, reference));
    m_used      = top + height;
    m_flowEmpty = false;
    return bounds;
}

void ReportFlow::placeBox(PrintItem::Kind kind, const Rectangle2D& bounds, int reference)
{
    addItem(PrintItem::box(kind, bounds, reference));
}

void ReportFlow::addItem(PrintItem item)
{
    page().push_back(std::move(item));
    m_hasPlacedItems = true;
}

void ReportFlow::newPage(bool forced)
{
    if (!forced && isPageEmpty())
    {
        return;
    }
    m_pages.emplace_back();
    m_used           = 0.0F;
    m_flowEmpty      = true;
    m_hasPlacedItems = false;
}

std::span<const std::vector<PrintItem>> ReportFlow::pages() const noexcept
{
    const std::span<const std::vector<PrintItem>> all(m_pages);
    return isPageEmpty() ? all.first(all.size() - 1) : all;
}

}  // namespace QtRocket
