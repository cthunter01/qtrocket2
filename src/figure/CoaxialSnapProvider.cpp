#include "QtRocket/figure/CoaxialSnapProvider.h"

#include <vector>

#include "CoaxialSnapSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Transformation.h"

namespace QtRocket::CoaxialSnapProvider
{

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    std::vector<CaliperSnapTarget> targets;

    const auto* const coaxial = dynamic_cast<const Coaxial*>(&component);
    if (coaxial == nullptr)
    {
        return targets;
    }

    // (Java also reads the inner radius, for the inner circle it has commented out.)
    const double length      = component.getLength();
    const double outerRadius = coaxial->getOuterRadius();

    // Match the rendering code: transform the origin to get the center
    const Coordinate center = transformation.transform(Coordinate::kZero);

    if (usesSideShapes(view))
    {
        // Side/Top view: coaxial component appears as a rectangle
        Detail::addCylinderSideSnapTargets(targets, component.getId(), center, length, outerRadius,
                                           caliperMode);
    }
    else
    {
        // Back view: coaxial component appears as circles
        Detail::addCircleBackSnapTargets(targets, component.getId(), center, outerRadius);
    }
    return targets;
}

}  // namespace QtRocket::CoaxialSnapProvider
