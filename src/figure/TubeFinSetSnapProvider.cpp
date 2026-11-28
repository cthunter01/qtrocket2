#include "QtRocket/figure/TubeFinSetSnapProvider.h"

#include <vector>

#include "CoaxialSnapSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Transformation.h"

namespace QtRocket::TubeFinSetSnapProvider
{

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    std::vector<CaliperSnapTarget> targets;

    const auto* const finSet = dynamic_cast<const TubeFinSet*>(&component);
    if (finSet == nullptr)
    {
        return targets;
    }

    // (Java also reads the inner radius, which neither view uses.)
    const double length      = component.getLength();
    const double outerRadius = finSet->getOuterRadius();

    // TubeFinSet local coordinate system: tube fin center is at (0, outerRadius, 0) relative to
    // component origin (body surface); transform it (same as TubeFinSetShapes does)
    const Coordinate center = transformation.transform(Coordinate{0, outerRadius, 0});

    if (usesSideShapes(view))
    {
        // Side/Top view: tube fin appears as a rectangle
        Detail::addCylinderSideSnapTargets(targets, component.getId(), center, length, outerRadius,
                                           caliperMode);
    }
    else
    {
        // Back view: tube fin appears as a circle
        Detail::addCircleBackSnapTargets(targets, component.getId(), center, outerRadius);
    }
    return targets;
}

}  // namespace QtRocket::TubeFinSetSnapProvider
