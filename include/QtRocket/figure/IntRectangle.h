#pragma once

#include <iosfwd>

#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

class FigurePath;

/// An axis-aligned rectangle of integers (java.awt.Rectangle): the corner (x, y) and the extents
/// from it, as Java's int fields, kept as given. OpenRocket's print templates size and place their
/// parts with the int rectangle that encloses a shape (Shape.getBounds()), which boundsOf() gives.
struct IntRectangle
{
    int x{0};
    int y{0};
    int width{0};
    int height{0};

    /// RectangularShape.getBounds() of @p rect (Rectangle2D.getBounds(), so Path2D.getBounds() of
    /// a path with these bounds2D): (0, 0, 0, 0) when the width or the height is negative;
    /// otherwise, with x0 = floor(x), y0 = floor(y), x1 = ceil(x + width) and y1 = ceil(y +
    /// height) as doubles, ((int) x0, (int) y0, (int) (x1 - x0), (int) (y1 - y0)), every (int)
    /// Java's narrowing (MathUtil::javaIntCast: a NaN gives 0, a value beyond the int range
    /// saturates). So the floor of the minimum and the ceiling of the maximum, the extents
    /// taken before the narrowing.
    [[nodiscard]] static IntRectangle boundsOf(const Rectangle2D& rect) noexcept;

    /// Path2D.getBounds(): boundsOf(path.bounds()), the int rectangle around JDK 17's bounds of
    /// the stored coordinates (control points included; float arithmetic for a FLOAT path).
    [[nodiscard]] static IntRectangle boundsOf(const FigurePath& path) noexcept;

    [[nodiscard]] constexpr bool operator==(const IntRectangle&) const noexcept = default;
};

/// Writes "IntRectangle[x=.., y=.., w=.., h=..]", for a test's failure message.
std::ostream& operator<<(std::ostream& os, const IntRectangle& rect);

}  // namespace QtRocket
