#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"

namespace QtRocket
{

class RocketComponent;
class Transformation;

/// The caliper snap targets of a fin set (OpenRocket's FinSetSnapProvider): its fin points from
/// the side, the corners of the fin's cross-section from behind.
namespace FinSetSnapProvider
{

/// In the side and top views, with the fin points p = getFinPoints() taken through
/// transformation.applyTransformation(getCantRotation()) (as FinSetShapes draws them):
/// - a TrapezoidFinSet: the BOTH point "Fin point i" for every point, and when the cant angle is
///   0 (MathUtil::equals) in HORIZONTAL mode also the HORIZONTAL lines "Root chord" (from the
///   first point to the last, with at least two) and "Tip chord" (from point 1 to point 2, with
///   at least four);
/// - an EllipticalFinSet: the BOTH points "Fin start" (the first point), "Fin end" (the last) and
///   "Fin top", nothing when there are no points;
/// - a FreeformFinSet: the BOTH point "Fin point i" for every point.
/// In the back view only an uncanted fin set (cant angle 0) has targets, whatever the mode: the
/// BOTH corners "Bottom left", "Bottom right", "Top right" and "Top left" of the rectangle
/// (0, 0, -+t/2) to (0, span, +-t/2), moved by the smallest y of the fin points and transformed
/// (as FinSetShapes' uncanted back view). Nothing for a component that is not a FinSet.
///
/// Fixes OpenRocket bug 87: Java takes the elliptical fin's "Fin top" as the transformed point of
/// the greatest y, which is the tip only for a fin that points up in the figure: for one that
/// points down (turned by more than 90 degrees from straight up, as the fins of a set of three at
/// 120 and 240 degrees in the side view; in a rotated figure or the top view, other fins) it is a
/// root point, and the tip is no target. Here "Fin top" is the transformed point at the index of
/// the greatest y of the untransformed fin points (the first of equal ones), the tip of the fin.
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

}  // namespace FinSetSnapProvider

}  // namespace QtRocket
