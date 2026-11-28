#pragma once

#include <cstddef>
#include <optional>
#include <span>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::CaliperSnapSearch
{

/// The searches of OpenRocket's CaliperManager over a list of snap targets (findNearestSnapTarget,
/// findNearestSnapTargetForCaliper and getOneDimensionalDistance), without its GUI state: the
/// caller (the design view's caliper manager, the golden tests) owns the list, usually
/// CaliperSnapRegistry::figureSnapTargets(), and converts its pixel tolerance into metres
/// (kSnapPixelTolerance / the figure's absolute scale).
///
/// A search answers the index of the nearest compatible target strictly within the tolerance, the
/// first of equally near ones (Java's strict comparison with the minimum so far), or nullopt.

/// The tolerance of the snap mode's hover and click, in pixels (SNAP_PIXEL_TOLERANCE).
inline constexpr double kSnapPixelTolerance = 8.0;

/// The tolerance of snapping while a caliper is dragged with Snap on or Shift held, in pixels
/// (SHIFT_DRAG_SNAP_PIXEL_TOLERANCE; not scaled by the screen's resolution).
inline constexpr double kShiftDragSnapPixelTolerance = 20;

/// The figure coordinate a point of the view plane stands for, as CaliperManager builds it:
/// (0, p.y, p.x) in the back view (its screen x is the model's z), (p.x, p.y, 0) in the side and
/// top views.
[[nodiscard]] Coordinate viewPointCoordinate(FigureView view, Point2D p) noexcept;

/// The target of @p targets nearest to the point @p modelPoint of the view plane (the figure's
/// model coordinates under the mouse: ScaleFigure::toModel()), among those compatible with
/// @p caliperMode, by CaliperSnapTarget::getDistanceToPoint() (2D) strictly below
/// @p modelTolerance (CaliperManager.findNearestSnapTarget: the snap mode's hover and click).
[[nodiscard]] std::optional<std::size_t> findNearestSnapTarget(
    std::span<const CaliperSnapTarget> targets, Point2D modelPoint, FigureView view,
    CaliperMode caliperMode, double modelTolerance);

/// |target.getSnapValue(caliperMode, view) - the point's coordinate in the moved direction|: z
/// (in the back view) or x for VERTICAL calipers, y for any other mode
/// (CaliperManager.getOneDimensionalDistance).
[[nodiscard]] double oneDimensionalDistance(const CaliperSnapTarget& target,
                                            const Coordinate& point, CaliperMode caliperMode,
                                            FigureView view) noexcept;

/// The target of @p targets nearest to a caliper of @p caliperMode being dragged to
/// (@p caliperX, @p caliperY) of the view plane (for a VERTICAL caliper the mouse's x is its
/// position, for a HORIZONTAL one the mouse's y), among those compatible with @p caliperMode, by
/// oneDimensionalDistance() strictly below @p modelTolerance
/// (CaliperManager.findNearestSnapTargetForCaliper).
[[nodiscard]] std::optional<std::size_t> findNearestSnapTargetForCaliper(
    std::span<const CaliperSnapTarget> targets, CaliperMode caliperMode, double caliperX,
    double caliperY, FigureView view, double modelTolerance);

}  // namespace QtRocket::CaliperSnapSearch
