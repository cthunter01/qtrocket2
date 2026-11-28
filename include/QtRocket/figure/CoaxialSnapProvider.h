#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"

namespace QtRocket
{

class RocketComponent;
class Transformation;

/// The caliper snap targets of a Coaxial component (OpenRocket's CoaxialSnapProvider): body
/// tubes, launch lugs and the ring components (inner tubes, tube couplers, engine blocks,
/// centering rings, bulkheads), drawn as a rectangle from the side and a circle from behind.
///
/// Like every snap provider here (a namespace named after Java's class, with getSnapTargets()),
/// it takes the component, the view, the caliper mode and the transformation from the
/// component's frame into the figure's (figureRotation(view, rotation).applyTransformation(
/// context.transform), as the shape providers take it), and returns the targets in Java's order,
/// in figure coordinates, each holding the component's id. CaliperSnapRegistry chooses the
/// provider.
namespace CoaxialSnapProvider
{

/// With the centre c = transformation.transform(origin) and the outer radius r, in the side and
/// top views the rectangle (c.x, c.y - r, length, 2 r): in VERTICAL mode the lines "Left edge"
/// and "Right edge", in any other mode the lines "Top edge" and "Bottom edge"; in the back view
/// the four BOTH points "Outer circle left", "right" (c.z -+ r), "top" and "bottom" (c.y +- r),
/// whatever the mode. Nothing for a component that is not Coaxial (the Rocket, the stages and
/// the pod sets, which Java's registry hands this provider as the one for RocketComponent).
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

}  // namespace CoaxialSnapProvider

}  // namespace QtRocket
