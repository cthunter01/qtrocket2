#include "QtRocket/print/AbstractPrintable.h"

#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

std::vector<PrintItem> AbstractPrintable::paintComponent() const
{
    const Point2D          offset = translation();
    std::vector<PrintItem> items  = draw();
    for (PrintItem& item : items)
    {
        item = item.translated(offset.x, offset.y);
    }
    return items;
}

Point2D AbstractPrintable::translation() const noexcept
{
    return {static_cast<double>(getOffsetX()), static_cast<double>(getOffsetY())};
}

}  // namespace QtRocket
