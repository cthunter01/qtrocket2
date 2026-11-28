#include "QtRocket/figure/CaliperSnapSearch.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::CaliperSnapSearch
{

Coordinate viewPointCoordinate(FigureView view, Point2D p) noexcept
{
    if (view == FigureView::BACK)
    {
        // Back view: the point's x is actually the Z coordinate
        return Coordinate{0, p.y, p.x};
    }
    // Side/Top view: the point's x is the X coordinate
    return Coordinate{p.x, p.y, 0};
}

std::optional<std::size_t> findNearestSnapTarget(std::span<const CaliperSnapTarget> targets,
                                                 Point2D modelPoint, FigureView view,
                                                 CaliperMode caliperMode, double modelTolerance)
{
    const Coordinate point = viewPointCoordinate(view, modelPoint);

    std::optional<std::size_t> nearest;
    double                     minDistance = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i < targets.size(); ++i)
    {
        const CaliperSnapTarget& target = targets[i];
        if (!target.isCompatibleWith(caliperMode))
        {
            continue;
        }

        const double distance = target.getDistanceToPoint(point, view);
        if (distance < modelTolerance && distance < minDistance)
        {
            minDistance = distance;
            nearest     = i;
        }
    }
    return nearest;
}

double oneDimensionalDistance(const CaliperSnapTarget& target, const Coordinate& point,
                              CaliperMode caliperMode, FigureView view) noexcept
{
    const double targetValue = target.getSnapValue(caliperMode, view);
    double       pointValue  = 0;
    if (caliperMode == CaliperMode::VERTICAL)
    {
        // Vertical caliper: the Z coordinate in the back view, else the X coordinate
        pointValue = view == FigureView::BACK ? point.z : point.x;
    }
    else
    {
        // Horizontal caliper: always use Y coordinate
        pointValue = point.y;
    }
    return std::abs(targetValue - pointValue);
}

std::optional<std::size_t> findNearestSnapTargetForCaliper(
    std::span<const CaliperSnapTarget> targets, CaliperMode caliperMode, double caliperX,
    double caliperY, FigureView view, double modelTolerance)
{
    // A point representing the caliper line's position
    const Coordinate point = viewPointCoordinate(view, Point2D{caliperX, caliperY});

    std::optional<std::size_t> nearest;
    double                     minDistance = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i < targets.size(); ++i)
    {
        const CaliperSnapTarget& target = targets[i];
        if (!target.isCompatibleWith(caliperMode))
        {
            continue;
        }

        // For drag snapping, calculate 1D distance in the relevant direction only
        const double distance = oneDimensionalDistance(target, point, caliperMode, view);
        if (distance < modelTolerance && distance < minDistance)
        {
            minDistance = distance;
            nearest     = i;
        }
    }
    return nearest;
}

}  // namespace QtRocket::CaliperSnapSearch
