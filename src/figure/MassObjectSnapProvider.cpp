#include "QtRocket/figure/MassObjectSnapProvider.h"

#include <vector>

#include "MassObjectShapeSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Transformation.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::MassObjectSnapProvider
{

namespace
{

/// Java's getSideViewSnapTargets: the straight edges of the rounded rectangle, whose corners are
/// rounded with arc = Math.min(length, 2*radius) * 0.7.
void addSideViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const MassObject& massObject,
                            const Transformation& transformation, CaliperMode caliperMode)
{
    const double length = massObject.getLength();
    const double radius = massObject.getRadius();
    const double arc    = MathUtil::javaMin(length, 2 * radius) * 0.7;

    // Calculate local position with radial offset (matching MassComponentShapes.getShapesSide)
    const Coordinate renderPosition = Detail::massObjectRenderPosition(massObject, transformation);

    // The rounded rectangle is drawn at x = renderPosition.x, y = renderPosition.y - radius,
    // width = length, height = 2*radius
    const double x = renderPosition.x;
    const double y = renderPosition.y - radius;
    const double z = renderPosition.z;

    const double halfArc = arc / 2.0;
    const Uuid&  id      = massObject.getId();

    const bool horizontal =
        caliperMode == CaliperMode::HORIZONTAL || caliperMode == CaliperMode::BOTH;
    const bool vertical = caliperMode == CaliperMode::VERTICAL || caliperMode == CaliperMode::BOTH;

    if (horizontal)
    {
        // Top edge (horizontal): the straight portion
        targets.emplace_back(Coordinate{x + halfArc, y, z}, Coordinate{x + length - halfArc, y, z},
                             CaliperMode::HORIZONTAL, id, "Top edge");
        // Bottom edge (horizontal)
        targets.emplace_back(Coordinate{x + halfArc, y + (2 * radius), z},
                             Coordinate{x + length - halfArc, y + (2 * radius), z},
                             CaliperMode::HORIZONTAL, id, "Bottom edge");
    }
    if (vertical)
    {
        // Left edge (vertical): the straight portion
        targets.emplace_back(Coordinate{x, y + halfArc, z},
                             Coordinate{x, y + (2 * radius) - halfArc, z}, CaliperMode::VERTICAL,
                             id, "Left edge");
        // Right edge (vertical)
        targets.emplace_back(Coordinate{x + length, y + halfArc, z},
                             Coordinate{x + length, y + (2 * radius) - halfArc, z},
                             CaliperMode::VERTICAL, id, "Right edge");
    }
}

/// Java's getBackViewSnapTargets: 4 points at top, bottom, left and right of the circle (in back
/// view, Z is screen X, Y is screen Y).
void addBackViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const MassObject& massObject,
                            const Transformation& transformation)
{
    const double radius = massObject.getRadius();

    // Calculate local position with radial offset (matching MassComponentShapes.getShapesBack)
    const Coordinate p  = Detail::massObjectRenderPosition(massObject, transformation);
    const Uuid&      id = massObject.getId();

    targets.emplace_back(Coordinate{p.x, p.y + radius, p.z}, CaliperMode::BOTH, id, "Top");
    targets.emplace_back(Coordinate{p.x, p.y - radius, p.z}, CaliperMode::BOTH, id, "Bottom");
    targets.emplace_back(Coordinate{p.x, p.y, p.z - radius}, CaliperMode::BOTH, id, "Left");
    targets.emplace_back(Coordinate{p.x, p.y, p.z + radius}, CaliperMode::BOTH, id, "Right");
}

}  // namespace

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    std::vector<CaliperSnapTarget> targets;

    const auto* const massObject = dynamic_cast<const MassObject*>(&component);
    if (massObject == nullptr)
    {
        return targets;
    }

    if (usesSideShapes(view))
    {
        // Side/Top view: snap to straight edges of rounded rectangle
        addSideViewSnapTargets(targets, *massObject, transformation, caliperMode);
    }
    else
    {
        // Back view: snap to circle points
        addBackViewSnapTargets(targets, *massObject, transformation);
    }
    return targets;
}

}  // namespace QtRocket::MassObjectSnapProvider
