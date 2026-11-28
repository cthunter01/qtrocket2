#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"

namespace QtRocket
{

class RocketComponent;
class Transformation;

/// The caliper snap targets of a MassObject (OpenRocket's MassObjectSnapProvider): mass
/// components, shock cords, parachutes and streamers, drawn as a rounded rectangle from the side
/// and a circle from behind.
namespace MassObjectSnapProvider
{

/// With the length L, the radius r (read in that order, as the mass objects' shapes read them),
/// the arc a = min(L, 2 r) * 0.7 of the rounded corners and p the transformed axis position
/// (radial position rp and direction phi: transformation.transform((0, rp cos(phi),
/// rp sin(phi)))):
/// - side and top views: the straight parts of the rounded rectangle (p.x, p.y - r, L, 2 r), in
///   HORIZONTAL (or BOTH) mode the HORIZONTAL lines "Top edge" at y = p.y - r and "Bottom edge"
///   at p.y + r from x = p.x + a/2 to p.x + L - a/2 (Java's names: "Top edge" is the lower one),
///   in VERTICAL (or BOTH) mode the VERTICAL lines "Left edge" at x = p.x and "Right edge" at
///   p.x + L from y = p.y - r + a/2 to p.y + r - a/2;
/// - back view, whatever the mode: the BOTH points "Top" and "Bottom" (p.y +- r), "Left" and
///   "Right" (p.z -+ r) of the circle.
/// Nothing for a component that is not a MassObject.
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

}  // namespace MassObjectSnapProvider

}  // namespace QtRocket
