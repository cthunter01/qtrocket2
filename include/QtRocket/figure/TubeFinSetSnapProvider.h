#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"

namespace QtRocket
{

class RocketComponent;
class Transformation;

/// The caliper snap targets of a TubeFinSet (OpenRocket's TubeFinSetSnapProvider):
/// CoaxialSnapProvider's rectangle and circle about the tube fin's own centre, the
/// transformation's image of (0, R, 0) with R the outer radius (as TubeFinSetShapes draws it),
/// with the radius R.
namespace TubeFinSetSnapProvider
{

/// In the side and top views "Left edge" and "Right edge" (VERTICAL mode) or "Top edge" and
/// "Bottom edge" (any other mode) of the rectangle (c.x, c.y - R, length, 2 R), in the back view
/// the four BOTH points of the circle; c = transformation.transform((0, R, 0)). Nothing for a
/// component that is not a TubeFinSet.
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

}  // namespace TubeFinSetSnapProvider

}  // namespace QtRocket
