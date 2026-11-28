#include "QtRocket/figure/TransitionSnapProvider.h"

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Transformation.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::TransitionSnapProvider
{

namespace
{

/// The point of the side view's outline at @p x along the transition's axis, @p radius above
/// the axis (below for a negative one): the axis' centre transformation.transform((x, 0, 0)),
/// then @p radius added to its y.
///
/// OpenRocket bug 86, fixed: Java transforms (x, radius, 0) itself, whose y the rotations in the
/// transformation (the figure's, a pod or booster set's angle) shorten to radius * cos(angle),
/// down to 0 in the top view, while TransitionShapes and the shoulders' TubeShapes draw the
/// outline at centre.y +- radius.
[[nodiscard]] Coordinate outlinePoint(const Transformation& transformation, double x, double radius)
{
    const Coordinate center = transformation.transform(Coordinate{x, 0, 0});
    return Coordinate{center.x, center.y + radius, center.z};
}

/// The side view's end targets in VERTICAL mode: the end line at @p x (from -radius to +radius)
/// or, for a radius not above kMinFeature, the point on the axis.
void addEndSnapTargetVertical(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                              const Transformation& transformation, double x, double radius,
                              const char* description)
{
    if (radius > kMinFeature)
    {
        // Draw vertical line from y=-radius to y=+radius at x
        targets.emplace_back(outlinePoint(transformation, x, -radius),
                             outlinePoint(transformation, x, radius), CaliperMode::VERTICAL,
                             component, description);
    }
    else
    {
        // Radius is 0 or very small, draw a point
        targets.emplace_back(transformation.transform(Coordinate{x, 0, 0}), CaliperMode::VERTICAL,
                             component, description);
    }
}

/// The side view's end targets in HORIZONTAL mode: the top and bottom corners at @p x or, for a
/// radius not above kMinFeature, the point on the axis.
void addEndSnapTargetsHorizontal(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                                 const Transformation& transformation, double x, double radius,
                                 const char* top, const char* bottom, const char* center)
{
    if (radius > kMinFeature)
    {
        // Top corner: (x, radius)
        targets.emplace_back(outlinePoint(transformation, x, radius), CaliperMode::HORIZONTAL,
                             component, top);
        // Bottom corner: (x, -radius)
        targets.emplace_back(outlinePoint(transformation, x, -radius), CaliperMode::HORIZONTAL,
                             component, bottom);
    }
    else
    {
        // Radius is 0 or very small, draw a point at center
        targets.emplace_back(transformation.transform(Coordinate{x, 0, 0}), CaliperMode::HORIZONTAL,
                             component, center);
    }
}

/// The horizontal edges of a shoulder from @p x0 to @p x1 at +-@p radius (HORIZONTAL mode).
void addShoulderEdgesHorizontal(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                                const Transformation& transformation, double x0, double x1,
                                double radius, const char* top, const char* bottom)
{
    targets.emplace_back(outlinePoint(transformation, x0, radius),
                         outlinePoint(transformation, x1, radius), CaliperMode::HORIZONTAL,
                         component, top);
    targets.emplace_back(outlinePoint(transformation, x0, -radius),
                         outlinePoint(transformation, x1, -radius), CaliperMode::HORIZONTAL,
                         component, bottom);
}

/// Java's getSideViewSnapTargets.
void addSideViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const Transition& transition,
                            double length, double foreRadius, double aftRadius,
                            const Transformation& transformation, CaliperMode caliperMode)
{
    const Uuid& id = transition.getId();
    if (caliperMode == CaliperMode::VERTICAL)
    {
        // Vertical caliper mode: snap to fore and aft end edges (vertical lines or points)
        addEndSnapTargetVertical(targets, id, transformation, 0, foreRadius, "Fore end");
        addEndSnapTargetVertical(targets, id, transformation, length, aftRadius, "Aft end");
    }
    else
    {
        // Horizontal caliper mode: snap to top and bottom corners of fore and aft ends
        addEndSnapTargetsHorizontal(targets, id, transformation, 0, foreRadius, "Fore end top",
                                    "Fore end bottom", "Fore end");
        addEndSnapTargetsHorizontal(targets, id, transformation, length, aftRadius, "Aft end top",
                                    "Aft end bottom", "Aft end");
    }

    // Shoulders: rectangles with edges that can be snapped to
    // Vertical calipers can snap to left/right edges (vertical lines)
    // Horizontal calipers can snap to top/bottom edges (horizontal lines)

    // Fore shoulder: x from -foreShoulderLength to 0, y from -foreShoulderRadius to
    // +foreShoulderRadius (its right edge is the fore end's)
    const double foreShoulderLength = transition.getForeShoulderLength();
    const double foreShoulderRadius = transition.getForeShoulderRadius();
    if (foreShoulderLength > kMinFeature && foreShoulderRadius > kMinFeature)
    {
        if (caliperMode == CaliperMode::VERTICAL)
        {
            // Left edge (vertical line at x=-foreShoulderLength)
            targets.emplace_back(
                outlinePoint(transformation, -foreShoulderLength, -foreShoulderRadius),
                outlinePoint(transformation, -foreShoulderLength, foreShoulderRadius),
                CaliperMode::VERTICAL, id, "Fore shoulder left");
        }
        if (caliperMode == CaliperMode::HORIZONTAL)
        {
            addShoulderEdgesHorizontal(targets, id, transformation, -foreShoulderLength, 0,
                                       foreShoulderRadius, "Fore shoulder top",
                                       "Fore shoulder bottom");
        }
    }

    // Aft shoulder: x from length to length+aftShoulderLength, y from -aftShoulderRadius to
    // +aftShoulderRadius (its left edge is the aft end's)
    const double aftShoulderLength = transition.getAftShoulderLength();
    const double aftShoulderRadius = transition.getAftShoulderRadius();
    if (aftShoulderLength > kMinFeature && aftShoulderRadius > kMinFeature)
    {
        if (caliperMode == CaliperMode::VERTICAL)
        {
            // Right edge (vertical line at x=length+aftShoulderLength)
            targets.emplace_back(
                outlinePoint(transformation, length + aftShoulderLength, -aftShoulderRadius),
                outlinePoint(transformation, length + aftShoulderLength, aftShoulderRadius),
                CaliperMode::VERTICAL, id, "Aft shoulder right");
        }
        if (caliperMode == CaliperMode::HORIZONTAL)
        {
            addShoulderEdgesHorizontal(targets, id, transformation, length,
                                       length + aftShoulderLength, aftShoulderRadius,
                                       "Aft shoulder top", "Aft shoulder bottom");
        }
    }
}

/// Java's getBackViewSnapTargets: the transition appears as circles at fore and aft ends.
void addBackViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const Transition& transition,
                            double foreRadius, double aftRadius,
                            const Transformation& transformation)
{
    const Uuid& id = transition.getId();

    // Transform the fore end center (x=0, y=0, z=0 in component coordinates)
    const Coordinate foreCenter = transformation.transform(Coordinate::kZero);

    // Transform the aft end center (x=length, y=0, z=0 in component coordinates)
    const Coordinate aftCenter = transformation.transform(Coordinate{transition.getLength(), 0, 0});

    //// Snap to left and right points on outer circles
    if (foreRadius > kMinFeature)
    {
        targets.emplace_back(Coordinate{foreCenter.x, foreCenter.y, foreCenter.z - foreRadius},
                             CaliperMode::BOTH, id, "Fore outer left");
        targets.emplace_back(Coordinate{foreCenter.x, foreCenter.y, foreCenter.z + foreRadius},
                             CaliperMode::BOTH, id, "Fore outer right");
    }
    if (aftRadius > kMinFeature)
    {
        targets.emplace_back(Coordinate{aftCenter.x, aftCenter.y, aftCenter.z - aftRadius},
                             CaliperMode::BOTH, id, "Aft outer left");
        targets.emplace_back(Coordinate{aftCenter.x, aftCenter.y, aftCenter.z + aftRadius},
                             CaliperMode::BOTH, id, "Aft outer right");
    }

    //// Snap to top and bottom points on outer circles
    if (foreRadius > kMinFeature)
    {
        targets.emplace_back(Coordinate{foreCenter.x, foreCenter.y + foreRadius, foreCenter.z},
                             CaliperMode::BOTH, id, "Fore outer top");
        targets.emplace_back(Coordinate{foreCenter.x, foreCenter.y - foreRadius, foreCenter.z},
                             CaliperMode::BOTH, id, "Fore outer bottom");
    }
    if (aftRadius > kMinFeature)
    {
        targets.emplace_back(Coordinate{aftCenter.x, aftCenter.y + aftRadius, aftCenter.z},
                             CaliperMode::BOTH, id, "Aft outer top");
        targets.emplace_back(Coordinate{aftCenter.x, aftCenter.y - aftRadius, aftCenter.z},
                             CaliperMode::BOTH, id, "Aft outer bottom");
    }
}

}  // namespace

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    std::vector<CaliperSnapTarget> targets;

    const auto* const transition = dynamic_cast<const Transition*>(&component);
    if (transition == nullptr)
    {
        return targets;
    }

    const double length     = transition->getLength();
    const double foreRadius = transition->getForeRadius();
    const double aftRadius  = transition->getAftRadius();

    if (usesSideShapes(view))
    {
        // Side/Top view: transition appears as a shape with edges and shoulders
        addSideViewSnapTargets(targets, *transition, length, foreRadius, aftRadius, transformation,
                               caliperMode);
    }
    else
    {
        // Back view: transition appears as circles at fore and aft ends
        addBackViewSnapTargets(targets, *transition, foreRadius, aftRadius, transformation);
    }
    return targets;
}

}  // namespace QtRocket::TransitionSnapProvider
