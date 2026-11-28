#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"

namespace QtRocket
{

class RocketComponent;
class Transformation;

/// The caliper snap targets of a RailButton (OpenRocket's RailButtonSnapProvider): its three
/// stacked cylinders (the base, the inner part and the flange), seen at the button's angle as
/// RailButtonShapes draws them. The screw is ignored.
namespace RailButtonSnapProvider
{

/// With loc = transformation.transform(origin) and the view angle a = the angle offset + PI/2 -
/// atan2(u.y, u.z), u the transformed unit y vector (RailButtonShapes' angle):
/// - side and top views: for the base (when its height is above 0), the inner part, then the
///   flange (when its height is above 0), stacked from loc.y by their heights times cos(a), each
///   with its radius R (the outer radius for the base and the flange, the inner one for the
///   inner part) and its bottom y0 and top y1: in VERTICAL (or BOTH) mode the VERTICAL lines
///   "<Section> left edge" and "<Section> right edge" at loc.x -+ R from y0 to y1, then whatever
///   the mode the BOTH points "<Section> top ellipse top", "left", "right" and "bottom" at
///   (loc.x, y1 - R |sin(a)|), (loc.x -+ R, y1), (loc.x, y1 + R |sin(a)|), and the same four of
///   the "bottom ellipse" at y0, with <Section> "Base", "Inner" or "Flange";
/// - back view, whatever the mode: for the same sections the BOTH points "<Section> corner 1" to
///   "4" of the rectangle of half width R and the section's height rotated by a about its bottom
///   centre (each section's centre moved by the heights below it along (sin(a), cos(a)) in
///   (z, y)), all with x = 0 as Java writes them.
/// Nothing for a component that is not a RailButton.
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

}  // namespace RailButtonSnapProvider

}  // namespace QtRocket
