#pragma once

#include <cstddef>
#include <vector>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintUnit.h"

namespace QtRocket
{

class PrintableComponent;

/// The page-fit layout of the printed templates (OpenRocket's Swing
/// gui/print/visitor/PageFitPrintStrategy): every part that fits a page within the margins
/// (AbstractPrintStrategy::fitsOnOnePage()), and the rule, placed on as few pages as it can in
/// rows. It is written after everything else Print design info prints.
///
/// Java's fitPrintComponents(): the parts sorted stably, the widest first and of equal widths the
/// tallest first (PrintableComponent.compareTo()); then page by page, from pageY = kMargin, rows:
/// a row starts at (kMargin, pageY) and walks every part not yet placed, in order, placing each
/// whose right edge plus kMargin is within the page's width and whose bottom plus kMargin within
/// its height at the row's x and y, the row's x then advancing by its width plus kMargin and pageY
/// becoming its bottom plus kMargin when that is further down; after each walk pageY advances by
/// kMargin more (so rows are 2 x kMargin apart below the tallest part), and a page ends with a
/// walk that placed nothing. The checks are Java's int arithmetic (wrapping) against the page's
/// float width and height. A part whose width or height is 0 or negative is placed too, keeps its
/// place and draws nothing (PrintableComponent::print()).
///
/// The layout sets each part's print offset (setPrintOffset()) where Java does: the part's
/// print() then draws it there.
///
/// Deviations from Java: the sort compares the sizes exactly where Java's compareTo() subtracts
/// them as ints, which wraps for sizes more than Integer.MAX_VALUE apart (a template whose int
/// cast saturated: a nose cone hundreds of kilometres long) and makes Java's order inconsistent
/// (its TimSort may then throw, std::stable_sort would read out of bounds); for every other size
/// the order is Java's. And a page on which no part fits (a part larger than the page minus its
/// margins, which neither the templates nor the rule send here on any paper OpenRocket offers:
/// the strategies tile those, and the 176-point rule fits the smallest, A5) gets the first part
/// left at (kMargin, kMargin) on its own, drawn as far as the page goes, where Java loops
/// forever.
class PageFitLayout
{
public:
    /// PageFitPrintStrategy.MARGIN, (int) (POINTS_PER_INCH * 0.3f): 21 points around and between
    /// the parts.
    static constexpr int kMargin = static_cast<int>(static_cast<float>(kPrintPointsPerInch) * 0.3F);

    /// A layout on pages of @p pageSize (Document.getPageSize(): the paper in its orientation).
    explicit PageFitLayout(const PageSize& pageSize) noexcept : m_pageSize(pageSize) { }

    /// addComponent(component): adds @p component to the parts to lay out. The layout keeps a
    /// pointer to it (not owned): the part must outlive fitPrintComponents().
    void addComponent(PrintableComponent& component);

    /// The parts added, in order.
    [[nodiscard]] const std::vector<PrintableComponent*>& getComponents() const noexcept
    {
        return m_components;
    }

    /// writeToDocument() (fitPrintComponents()): lays out every part added (see the class
    /// comment) and gives the pages in order, each the parts placed on it, in the order they were
    /// placed, as their indices in getComponents(); each part's print offset is set to its place.
    /// No page without parts.
    [[nodiscard]] std::vector<std::vector<std::size_t>> fitPrintComponents();

private:
    PageSize                         m_pageSize;
    std::vector<PrintableComponent*> m_components;
};

}  // namespace QtRocket
