#pragma once

// The snap targets of a cylinder (internal to the figure/ subsystem): the rectangle of the side
// view and the circle of the back view, which OpenRocket's CoaxialSnapProvider and
// TubeFinSetSnapProvider each compute with the same lines about their own centre.

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Detail
{

/// The side and top views' targets of a cylinder drawn as the rectangle (center.x, center.y -
/// radius, length, 2 radius): in VERTICAL mode the vertical lines of its left and right edges
/// ("Left edge" at x = center.x, "Right edge" at center.x + length, each from y = center.y -
/// radius to center.y + radius), in any other mode the horizontal lines of its top and bottom
/// edges ("Top edge" at y = center.y + radius, "Bottom edge" at center.y - radius, from x =
/// center.x to center.x + length); every point at center.z.
inline void addCylinderSideSnapTargets(std::vector<CaliperSnapTarget>& targets,
                                       const Uuid& component, const Coordinate& center,
                                       double length, double radius, CaliperMode caliperMode)
{
    // The rendering draws a rectangle at (center.getX(), center.getY()-radius, length, 2*radius)
    const Coordinate leftBottom{center.x, center.y - radius, center.z};
    const Coordinate leftTop{center.x, center.y + radius, center.z};
    const Coordinate rightBottom{center.x + length, center.y - radius, center.z};
    const Coordinate rightTop{center.x + length, center.y + radius, center.z};

    if (caliperMode == CaliperMode::VERTICAL)
    {
        // Vertical caliper mode: snap to left and right edges (vertical lines)
        targets.emplace_back(leftBottom, leftTop, CaliperMode::VERTICAL, component, "Left edge");
        targets.emplace_back(rightBottom, rightTop, CaliperMode::VERTICAL, component, "Right edge");
    }
    else
    {
        // Horizontal caliper mode: snap to top and bottom edges (horizontal lines)
        targets.emplace_back(leftTop, rightTop, CaliperMode::HORIZONTAL, component, "Top edge");
        targets.emplace_back(leftBottom, rightBottom, CaliperMode::HORIZONTAL, component,
                             "Bottom edge");
    }
}

/// The back view's targets of a circle of @p radius about @p center, whatever the mode: the BOTH
/// points "Outer circle left" and "right" (z -+ radius), then "Outer circle top" and "bottom"
/// (y +- radius). (Java's inner circle is commented out: it is not drawn in the back view.)
inline void addCircleBackSnapTargets(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                                     const Coordinate& center, double radius)
{
    // Snap to left and right points on circles
    targets.emplace_back(Coordinate{center.x, center.y, center.z - radius}, CaliperMode::BOTH,
                         component, "Outer circle left");
    targets.emplace_back(Coordinate{center.x, center.y, center.z + radius}, CaliperMode::BOTH,
                         component, "Outer circle right");

    // Snap to top and bottom points on circles
    targets.emplace_back(Coordinate{center.x, center.y + radius, center.z}, CaliperMode::BOTH,
                         component, "Outer circle top");
    targets.emplace_back(Coordinate{center.x, center.y - radius, center.z}, CaliperMode::BOTH,
                         component, "Outer circle bottom");
}

}  // namespace QtRocket::Detail
