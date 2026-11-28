#include "QtRocket/figure/CaliperSnapTarget.h"

#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

/// "(x,y,z)" with std::format's shortest round-trip form of each coordinate.
[[nodiscard]] std::string coordinateText(const Coordinate& c)
{
    return std::format("({},{},{})", c.x, c.y, c.z);
}

/// The distance from @p p to the segment from @p start to @p end, all three already in the view
/// plane (CaliperSnapTarget.distanceToLineSegment after its choice of coordinates).
[[nodiscard]] double distanceToLineSegment(Point2D p, Point2D start, Point2D end) noexcept
{
    // Calculate perpendicular distance to line segment in 2D
    const double dx           = end.x - start.x;
    const double dy           = end.y - start.y;
    const double lineLengthSq = (dx * dx) + (dy * dy);

    if (lineLengthSq < 1e-10)
    {
        // Line is essentially a point, return distance to that point
        const double dpx = p.x - start.x;
        const double dpy = p.y - start.y;
        return std::sqrt((dpx * dpx) + (dpy * dpy));
    }

    // Calculate projection parameter t
    double t = (((p.x - start.x) * dx) + ((p.y - start.y) * dy)) / lineLengthSq;

    // Clamp t to [0, 1] to stay on the line segment
    t = MathUtil::javaMax(0.0, MathUtil::javaMin(1.0, t));

    // Find closest point on line segment
    const double closestX = start.x + (t * dx);
    const double closestY = start.y + (t * dy);

    // Calculate distance from point to closest point on line
    const double dpx = p.x - closestX;
    const double dpy = p.y - closestY;
    return std::sqrt((dpx * dpx) + (dpy * dpy));
}

}  // namespace

CaliperSnapTarget::CaliperSnapTarget(const Coordinate& position, CaliperMode orientation,
                                     const Uuid& component, std::string description)
  : m_type(SnapType::POINT),
    m_orientation(orientation),
    m_position(position),
    m_component(component),
    m_description(std::move(description))
{
}

CaliperSnapTarget::CaliperSnapTarget(const Coordinate& lineStart, const Coordinate& lineEnd,
                                     CaliperMode orientation, const Uuid& component,
                                     std::string description)
  : m_type(SnapType::LINE),
    m_orientation(orientation),
    // For line targets, position is the midpoint (used for general position)
    // The actual snap value will be determined by view type in getSnapValue()
    m_position((lineStart.x + lineEnd.x) / 2.0, (lineStart.y + lineEnd.y) / 2.0,
               (lineStart.z + lineEnd.z) / 2.0),
    m_component(component),
    m_description(std::move(description)),
    m_lineStart(lineStart),
    m_lineEnd(lineEnd)
{
}

bool CaliperSnapTarget::isCompatibleWith(CaliperMode caliperMode) const noexcept
{
    // BOTH targets are compatible with both VERTICAL and HORIZONTAL modes
    if (m_orientation == CaliperMode::BOTH)
    {
        return caliperMode == CaliperMode::VERTICAL || caliperMode == CaliperMode::HORIZONTAL;
    }
    return m_orientation == caliperMode;
}

double CaliperSnapTarget::getDistanceToPoint(const Coordinate& point,
                                             FigureView        view) const noexcept
{
    // The view plane: screen X = Z and screen Y = Y in the back view, screen X = X and screen
    // Y = Y in the side and top views. (Java's distanceToLineSegment chooses the back view's
    // coordinates in two identical branches, one for each orientation.)
    const Point2D p = projectToView(view, point);
    if (m_type == SnapType::POINT)
    {
        // Calculate true 2D distance in the view plane (both dimensions)
        const Point2D position = projectToView(view, m_position);
        const double  dx       = position.x - p.x;
        const double  dy       = position.y - p.y;
        return std::sqrt((dx * dx) + (dy * dy));
    }
    // For LINE targets, calculate perpendicular distance to the line segment in 2D
    return distanceToLineSegment(p, projectToView(view, m_lineStart.value_or(m_position)),
                                 projectToView(view, m_lineEnd.value_or(m_position)));
}

double CaliperSnapTarget::getSnapValue(CaliperMode caliperMode, FigureView view) const noexcept
{
    // For LINE targets, use the line's constant coordinate (vertical lines have a constant X, or Z
    // in the back view, horizontal lines a constant Y); for POINT targets the position.
    const Coordinate& reference =
        m_type == SnapType::LINE && m_lineStart.has_value() ? *m_lineStart : m_position;
    if (caliperMode == CaliperMode::VERTICAL)
    {
        if (view == FigureView::BACK)
        {
            return reference.z;
        }
        return reference.x;
    }
    // Horizontal line: Y is constant
    return reference.y;
}

std::string CaliperSnapTarget::toString() const
{
    const std::string_view type = m_type == SnapType::POINT ? "POINT" : "LINE";
    std::string            text =
        std::format("{} {} [{}] ", type, caliperModeName(m_orientation), m_description);
    if (m_type == SnapType::LINE && m_lineStart.has_value() && m_lineEnd.has_value())
    {
        text += coordinateText(*m_lineStart) + "-" + coordinateText(*m_lineEnd);
    }
    else
    {
        text += coordinateText(m_position);
    }
    return text;
}

}  // namespace QtRocket
