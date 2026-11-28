#include "QtRocket/figure/FinSetSnapProvider.h"

#include <cstddef>
#include <format>
#include <limits>
#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Transformation.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::FinSetSnapProvider
{

namespace
{

/// The BOTH point "Fin point i" of every point of @p points.
void addFinPointSnapTargets(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                            const std::vector<Coordinate>& points)
{
    for (std::size_t i = 0; i < points.size(); i++)
    {
        const Coordinate& p = points[i];
        targets.emplace_back(Coordinate{p.x, p.y, p.z}, CaliperMode::BOTH, component,
                             std::format("Fin point {}", i));
    }
}

/// The index of the first point of @p points with the greatest y (0 for an empty list).
[[nodiscard]] std::size_t indexOfGreatestY(const std::vector<Coordinate>& points) noexcept
{
    if (points.empty())
    {
        return 0;
    }
    double      maxY     = points[0].y;
    std::size_t maxIndex = 0;
    for (std::size_t i = 1; i < points.size(); i++)
    {
        if (points[i].y > maxY)
        {
            maxY     = points[i].y;
            maxIndex = i;
        }
    }
    return maxIndex;
}

/// EllipticalFinSet: snap to start point, end point, and top of ellipse.
void addEllipticalSnapTargets(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                              const std::vector<Coordinate>& finPoints,
                              const std::vector<Coordinate>& transformedPoints)
{
    if (transformedPoints.empty())
    {
        return;
    }
    // Start point (first point)
    const Coordinate& start = transformedPoints.front();
    targets.emplace_back(Coordinate{start.x, start.y, start.z}, CaliperMode::BOTH, component,
                         "Fin start");

    // End point (last point)
    const Coordinate& end = transformedPoints.back();
    targets.emplace_back(Coordinate{end.x, end.y, end.z}, CaliperMode::BOTH, component, "Fin end");

    // Top of ellipse: the point with maximum Y of the fin itself. OpenRocket bug 87, fixed: Java
    // takes the maximum Y of the transformed points (FinSetSnapProvider.java:101-114), the root
    // for a fin that does not point up in the figure.
    const Coordinate& top = transformedPoints.at(indexOfGreatestY(finPoints));
    targets.emplace_back(Coordinate{top.x, top.y, top.z}, CaliperMode::BOTH, component, "Fin top");
}

/// TrapezoidFinSet: snap to fin points, and if cant is 0 and horizontal caliper mode, also to the
/// root chord and the tip chord.
void addTrapezoidSnapTargets(std::vector<CaliperSnapTarget>& targets, const FinSet& finSet,
                             const std::vector<Coordinate>& transformedPoints,
                             CaliperMode                    caliperMode)
{
    const Uuid& id = finSet.getId();
    addFinPointSnapTargets(targets, id, transformedPoints);

    if (!MathUtil::equals(finSet.getCantAngle(), 0) || caliperMode != CaliperMode::HORIZONTAL)
    {
        return;
    }
    // Root chord: from first point to last point (at y=0)
    if (transformedPoints.size() >= 2)
    {
        const Coordinate& rootStart = transformedPoints.front();
        const Coordinate& rootEnd   = transformedPoints.back();
        targets.emplace_back(Coordinate{rootStart.x, rootStart.y, rootStart.z},
                             Coordinate{rootEnd.x, rootEnd.y, rootEnd.z}, CaliperMode::HORIZONTAL,
                             id, "Root chord");
    }

    // Tip chord: from second point to third point (at y=height)
    // TrapezoidFinSet.getFinPoints() returns: [0,0], [sweep,height], [sweep+tipChord,height],
    // [length,0]
    if (transformedPoints.size() >= 4)
    {
        const Coordinate& tipStart = transformedPoints[1];
        const Coordinate& tipEnd   = transformedPoints[2];
        targets.emplace_back(Coordinate{tipStart.x, tipStart.y, tipStart.z},
                             Coordinate{tipEnd.x, tipEnd.y, tipEnd.z}, CaliperMode::HORIZONTAL, id,
                             "Tip chord");
    }
}

/// Java's getSideViewSnapTargets: the fin points transformed with the cant rotation, matching
/// the rendering code.
void addSideViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const FinSet& finSet,
                            const Transformation& transformation, CaliperMode caliperMode)
{
    // Apply cant rotation to the transformation (matching FinSetShapes.getShapesSide)
    const Transformation cantRotation       = finSet.getCantRotation();
    const Transformation compositeTransform = transformation.applyTransformation(cantRotation);

    // Get fin points and transform them
    const std::vector<Coordinate> finPoints         = finSet.getFinPoints();
    const std::vector<Coordinate> transformedPoints = compositeTransform.transform(finPoints);

    const ComponentKind kind = finSet.kind();
    if (kind == ComponentKind::ELLIPTICAL_FIN_SET)
    {
        addEllipticalSnapTargets(targets, finSet.getId(), finPoints, transformedPoints);
    }
    else if (kind == ComponentKind::TRAPEZOID_FIN_SET)
    {
        addTrapezoidSnapTargets(targets, finSet, transformedPoints, caliperMode);
    }
    else
    {
        // FreeformFinSet (Java tests it first) and Java's generic FinSet: snap to all fin points
        addFinPointSnapTargets(targets, finSet.getId(), transformedPoints);
    }
}

/// Java's getBackViewSnapTargets (only called when the cant angle is 0): the rectangle of span and
/// thickness, matching the rendering code in FinSetShapes.uncantedShapesBack.
void addBackViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const FinSet& finSet,
                            const Transformation& transformation)
{
    const double span      = finSet.getSpan();
    const double thickness = finSet.getThickness();

    // Get the fin points to find the minimum Y offset (matching FinSetShapes.uncantedShapesBack)
    double yOffset = std::numeric_limits<double>::max();
    for (const Coordinate& point : finSet.getFinPoints())
    {
        yOffset = MathUtil::javaMin(yOffset, point.y);
    }

    // Apply Y offset transformation (matching rendering code)
    const Transformation translateOffsetY   = Transformation::translation(0, yOffset, 0);
    const Transformation compositeTransform = transformation.applyTransformation(translateOffsetY);

    // Create rectangle corners in local coordinates (matching FinSetShapes.uncantedShapesBack);
    // in back view rendering, Z is screen X, Y is screen Y
    const Uuid& id = finSet.getId();
    targets.emplace_back(compositeTransform.transform(Coordinate{0, 0, -thickness / 2}),
                         CaliperMode::BOTH, id, "Bottom left");
    targets.emplace_back(compositeTransform.transform(Coordinate{0, 0, thickness / 2}),
                         CaliperMode::BOTH, id, "Bottom right");
    targets.emplace_back(compositeTransform.transform(Coordinate{0, span, thickness / 2}),
                         CaliperMode::BOTH, id, "Top right");
    targets.emplace_back(compositeTransform.transform(Coordinate{0, span, -thickness / 2}),
                         CaliperMode::BOTH, id, "Top left");
}

}  // namespace

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    std::vector<CaliperSnapTarget> targets;

    const auto* const finSet = dynamic_cast<const FinSet*>(&component);
    if (finSet == nullptr)
    {
        return targets;
    }

    if (usesSideShapes(view))
    {
        // Side/Top view: snap to fin points
        addSideViewSnapTargets(targets, *finSet, transformation, caliperMode);
    }
    else if (MathUtil::equals(finSet->getCantAngle(), 0))
    {
        // Back view: only if cant is 0, create rectangle snap targets
        addBackViewSnapTargets(targets, *finSet, transformation);
    }
    return targets;
}

}  // namespace QtRocket::FinSetSnapProvider
