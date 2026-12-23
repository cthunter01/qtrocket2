#pragma once

#include <vector>

#include "QtRocket/print/PrintItem.h"

namespace QtRocket
{

/// A part that is printed on its own (OpenRocket's Swing gui/print/PrintableComponent, a JPanel):
/// the base of the templates (through AbstractPrintable) and of the rule, which the page-fit
/// layout places on the pages. It has an integer size in points and an integer print offset, the
/// place the layout gives it on its page; paintComponent() gives its drawing at that offset, as
/// PrintItems in page points.
///
/// Java's Printable.print(Graphics, PageFormat, int) is not ported (OpenRocket never calls it,
/// as its comment says); print() is JComponent.print(Graphics), the page-fit layout's call.
/// Parts are made once and owned by the caller (a std::unique_ptr: neither copied nor moved).
class PrintableComponent
{
public:
    virtual ~PrintableComponent() = default;

    PrintableComponent(const PrintableComponent&)            = delete;
    PrintableComponent& operator=(const PrintableComponent&) = delete;
    PrintableComponent(PrintableComponent&&)                 = delete;
    PrintableComponent& operator=(PrintableComponent&&)      = delete;

    /// The width in points (JComponent.getWidth(), set by the part).
    [[nodiscard]] int getWidth() const noexcept { return m_width; }
    /// The height in points (JComponent.getHeight()).
    [[nodiscard]] int getHeight() const noexcept { return m_height; }

    /// setPrintOffset(x, y): where the part is printed on its page.
    void setPrintOffset(int x, int y) noexcept
    {
        m_offsetX = x;
        m_offsetY = y;
    }
    [[nodiscard]] int getOffsetX() const noexcept { return m_offsetX; }
    [[nodiscard]] int getOffsetY() const noexcept { return m_offsetY; }

    /// compareTo(other): negative when this part comes first in the page-fit layout's order,
    /// positive when @p other does, 0 when neither: the wider first, then the taller ("Bin
    /// packing theory says that trying to fit the biggest items first may have a better
    /// outcome"). Exactly Java's: 1 when other.getWidth() - getWidth() is positive, -1 when it is
    /// negative, else other.getHeight() - getHeight(), each difference in Java's wrapping int
    /// arithmetic. Java sorts with it stably (Collections.sort): std::stable_sort with
    /// compareTo(a, b) < 0.
    [[nodiscard]] int compareTo(const PrintableComponent& other) const noexcept;

    /// JComponent.print(Graphics), the page-fit layout's call: nothing for a part whose width or
    /// height is not positive (JComponent.paint() returns at once; such a part keeps its place
    /// in the layout), else paintComponent().
    [[nodiscard]] std::vector<PrintItem> print() const;

    /// paintComponent(Graphics): the part's drawing at its print offset, in page points.
    [[nodiscard]] virtual std::vector<PrintItem> paintComponent() const = 0;

protected:
    PrintableComponent() = default;

    /// JComponent.setSize(width, height), which a part calls once it knows its extent.
    void setSize(int width, int height) noexcept
    {
        m_width  = width;
        m_height = height;
    }

private:
    int m_width{0};
    int m_height{0};
    int m_offsetX{0};
    int m_offsetY{0};
};

}  // namespace QtRocket
