#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"

namespace QtRocket
{

class RocketComponent;
class Transformation;

/// The caliper snap targets of a Transition or NoseCone (OpenRocket's TransitionSnapProvider): its
/// ends and its shoulders.
namespace TransitionSnapProvider
{

/// The smallest radius or shoulder length that counts as a feature (Java's MINFEATURE): an end
/// of a radius not above it is a point, a shoulder whose length or radius is not above it has no
/// targets.
inline constexpr double kMinFeature = 0.001;

/// With the length L, the fore and aft radii r1 and r2 and the centres c(x) =
/// transformation.transform((x, 0, 0)) of the axis:
/// - side and top views, VERTICAL mode: "Fore end", the vertical line from c(0) - r1 to
///   c(0) + r1 (in y), or the point c(0) when r1 <= kMinFeature; "Aft end" likewise at L with r2;
/// - side and top views, any other mode: the HORIZONTAL points "Fore end top" (c(0) + r1) and
///   "Fore end bottom" (c(0) - r1), or the point "Fore end" c(0) when r1 <= kMinFeature; the same
///   for the aft end ("Aft end top", "Aft end bottom" or "Aft end");
/// - then, for a fore shoulder longer and wider than kMinFeature (length Lf, radius rf), in
///   VERTICAL mode the line "Fore shoulder left" at -Lf (from c(-Lf) - rf to c(-Lf) + rf), in
///   HORIZONTAL mode the lines "Fore shoulder top" and "Fore shoulder bottom" from -Lf to 0 at
///   +-rf; for an aft shoulder (La, ra) likewise "Aft shoulder right" at L + La, or "Aft shoulder
///   top" and "Aft shoulder bottom" from L to L + La (in BOTH mode no shoulder target);
/// - back view, whatever the mode: the BOTH points "Fore outer left" and "right"
///   (c(0).z -+ r1), "Aft outer left" and "right", "Fore outer top" and "bottom"
///   (c(0).y +- r1), "Aft outer top" and "bottom", each end only when its radius is above
///   kMinFeature.
/// Nothing for a component that is not a Transition.
///
/// Fixes OpenRocket bug 86: Java transforms the points (x, +-r, 0) themselves, and the
/// transformation holds the figure's rotation and the angle of the pod or booster set the
/// transition is in, so with the figure rotated, or in a pod or booster set at an angle, the end
/// and shoulder targets sit at +-r cos(angle) from the axis, where TransitionShapes draws the
/// outline at +-r (at 180 degrees their top and bottom swap), and in the top view (a further
/// quarter turn) they collapse onto the axis: a horizontal caliper snapped to a nose cone's aft
/// corner measured 0. Here the centre of the axis is transformed and the radius added to its y,
/// as CoaxialSnapProvider does; a transition on the rocket's axis in an unrotated side view gets
/// Java's targets bit for bit.
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

}  // namespace TransitionSnapProvider

}  // namespace QtRocket
