#pragma once

#include <vector>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Color.h"

namespace QtRocket::Test
{

/// A part of a given size whose drawing is its outline from (0, 0), a thin black stroke (an
/// AbstractPrintable, as the component templates are), with a name to follow it through a sort:
/// a stand-in for the templates in the tests of the printables' base and of the page layout.
class OutlinePrintable : public AbstractPrintable
{
public:
    OutlinePrintable(int width, int height, char name = ' ') : m_name(name)
    {
        setSize(width, height);
    }

    [[nodiscard]] char name() const noexcept { return m_name; }

    /// The outline draw() makes, moved to (@p x, @p y).
    [[nodiscard]] std::vector<PathSegment> outlineAt(double x, double y) const
    {
        return {PathSegment::moveTo({x, y}), PathSegment::lineTo({x + getWidth(), y}),
                PathSegment::lineTo({x + getWidth(), y + getHeight()}), PathSegment::close()};
    }

protected:
    [[nodiscard]] std::vector<PrintItem> draw() const override
    {
        FigurePath outline;
        outline.moveTo(0, 0);
        outline.lineTo(getWidth(), 0);
        outline.lineTo(getWidth(), getHeight());
        outline.closePath();
        return {PrintItem::stroke(outline, thinStroke(), Color::black())};
    }

private:
    char m_name;
};

}  // namespace QtRocket::Test
