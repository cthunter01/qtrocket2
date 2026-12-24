#include "QtRocket/figure/IntRectangle.h"

#include <cmath>
#include <format>
#include <ostream>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

IntRectangle IntRectangle::boundsOf(const Rectangle2D& rect) noexcept
{
    if (rect.width < 0 || rect.height < 0)
    {
        return {};
    }
    const double left   = std::floor(rect.x);
    const double top    = std::floor(rect.y);
    const double right  = std::ceil(rect.x + rect.width);
    const double bottom = std::ceil(rect.y + rect.height);
    return {.x      = MathUtil::javaIntCast(left),
            .y      = MathUtil::javaIntCast(top),
            .width  = MathUtil::javaIntCast(right - left),
            .height = MathUtil::javaIntCast(bottom - top)};
}

IntRectangle IntRectangle::boundsOf(const FigurePath& path) noexcept
{
    return boundsOf(path.bounds());
}

std::ostream& operator<<(std::ostream& os, const IntRectangle& rect)
{
    return os << std::format("IntRectangle[x={}, y={}, w={}, h={}]", rect.x, rect.y, rect.width,
                             rect.height);
}

}  // namespace QtRocket
