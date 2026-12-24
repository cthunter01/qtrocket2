#include "QtRocket/print/PageFitLayout.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/print/PrintableComponent.h"

namespace QtRocket
{

namespace
{

using Detail::javaIntAdd;

/// Whether @p a comes before @p b in the layout's order (Collections.sort with
/// PrintableComponent.compareTo()): the wider first, then the taller. Compared exactly (see the
/// class comment): Java's int differences give the same order unless they wrap.
[[nodiscard]] bool comesFirst(const PrintableComponent& a, const PrintableComponent& b) noexcept
{
    const auto widthA = static_cast<std::int64_t>(a.getWidth());
    const auto widthB = static_cast<std::int64_t>(b.getWidth());
    if (widthA != widthB)
    {
        return widthA > widthB;
    }
    return static_cast<std::int64_t>(a.getHeight()) > static_cast<std::int64_t>(b.getHeight());
}

}  // namespace

void PageFitLayout::addComponent(PrintableComponent& component)
{
    m_components.push_back(&component);
}

std::vector<std::vector<std::size_t>> PageFitLayout::fitPrintComponents()
{
    // final Dimension pageSize = getPageSize(): the page's float sides, compared as doubles.
    const auto wPage   = static_cast<double>(m_pageSize.width);
    const auto hPage   = static_cast<double>(m_pageSize.height);
    const int  marginX = kMargin;
    const int  marginY = kMargin;

    std::vector<std::size_t> componentToPrint;
    componentToPrint.reserve(m_components.size());
    for (std::size_t index = 0; index < m_components.size(); ++index)
    {
        componentToPrint.push_back(index);
    }
    std::ranges::stable_sort(componentToPrint, [this](std::size_t a, std::size_t b) {
        return comesFirst(*m_components[a], *m_components[b]);
    });

    std::vector<std::vector<std::size_t>> pages;
    while (!componentToPrint.empty())
    {
        std::vector<std::size_t> page;
        int                      pageY = marginY;
        // Java's do-while: a row is tried at least once.
        bool anyAddedToRow = true;
        while (anyAddedToRow)
        {
            // Fill the row
            int       rowX = marginX;
            const int rowY = pageY;
            anyAddedToRow  = false;
            auto entry     = componentToPrint.begin();
            while (entry != componentToPrint.end())
            {
                PrintableComponent& component = *m_components[*entry];
                const int           width     = component.getWidth();
                const int           height    = component.getHeight();
                if (javaIntAdd(javaIntAdd(rowX, width), marginX) <= wPage &&
                    javaIntAdd(javaIntAdd(rowY, height), marginY) <= hPage)
                {
                    component.setPrintOffset(rowX, rowY);
                    // Separate each component horizontally by a space equal to the margin
                    rowX  = javaIntAdd(rowX, javaIntAdd(width, marginX));
                    pageY = std::max(pageY, javaIntAdd(javaIntAdd(rowY, height), marginY));
                    page.push_back(*entry);
                    entry         = componentToPrint.erase(entry);
                    anyAddedToRow = true;
                }
                else
                {
                    ++entry;
                }
            }
            // Separate each component vertically by a space equal to the margin
            pageY = javaIntAdd(pageY, marginY);
        }

        if (page.empty())
        {
            // Java loops forever here, making a page after page with nothing on it: no part fits
            // even an empty page. The first part goes on a page of its own (see the class
            // comment).
            m_components[componentToPrint.front()]->setPrintOffset(marginX, marginY);
            page.push_back(componentToPrint.front());
            componentToPrint.erase(componentToPrint.begin());
        }
        pages.push_back(std::move(page));
    }
    return pages;
}

}  // namespace QtRocket
