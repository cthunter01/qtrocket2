#include "QtRocket/figure/CaliperSnapRegistry.h"

#include <cmath>
#include <iterator>
#include <limits>
#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/CoaxialSnapProvider.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure/FinSetSnapProvider.h"
#include "QtRocket/figure/MassObjectSnapProvider.h"
#include "QtRocket/figure/RailButtonSnapProvider.h"
#include "QtRocket/figure/RocketFigureGeometry.h"
#include "QtRocket/figure/TransitionSnapProvider.h"
#include "QtRocket/figure/TubeFinSetSnapProvider.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Transformation.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::CaliperSnapRegistry
{

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    switch (component.kind())
    {
        case ComponentKind::BODY_TUBE:
        case ComponentKind::LAUNCH_LUG:
        case ComponentKind::INNER_TUBE:
        case ComponentKind::TUBE_COUPLER:
        case ComponentKind::ENGINE_BLOCK:
        case ComponentKind::CENTERING_RING:
        case ComponentKind::BULKHEAD:
        // Java's walk reaches RocketComponent, whose provider is the Coaxial one: nothing for
        // these, which are not Coaxial.
        case ComponentKind::ROCKET:
        case ComponentKind::AXIAL_STAGE:
        case ComponentKind::PARALLEL_STAGE:
        case ComponentKind::POD_SET:
            return CoaxialSnapProvider::getSnapTargets(component, view, caliperMode,
                                                       transformation);
        case ComponentKind::TRANSITION:
        case ComponentKind::NOSE_CONE:
            return TransitionSnapProvider::getSnapTargets(component, view, caliperMode,
                                                          transformation);
        case ComponentKind::TUBE_FIN_SET:
            return TubeFinSetSnapProvider::getSnapTargets(component, view, caliperMode,
                                                          transformation);
        case ComponentKind::TRAPEZOID_FIN_SET:
        case ComponentKind::ELLIPTICAL_FIN_SET:
        case ComponentKind::FREEFORM_FIN_SET:
            return FinSetSnapProvider::getSnapTargets(component, view, caliperMode, transformation);
        case ComponentKind::MASS_COMPONENT:
        case ComponentKind::SHOCK_CORD:
        case ComponentKind::PARACHUTE:
        case ComponentKind::STREAMER:
            return MassObjectSnapProvider::getSnapTargets(component, view, caliperMode,
                                                          transformation);
        case ComponentKind::RAIL_BUTTON:
            return RailButtonSnapProvider::getSnapTargets(component, view, caliperMode,
                                                          transformation);
    }
    QTROCKET_UNREACHABLE();
}

std::vector<CaliperSnapTarget> figureSnapTargets(const FlightConfiguration& config, FigureView view,
                                                 double rotation, CaliperMode caliperMode,
                                                 Point2D cg, Point2D cp)
{
    std::vector<CaliperSnapTarget> targets;

    // Get component transformations from the figure (the marker filter of the figure leaves out
    // only pod sets and booster sets, which have no targets)
    for (const RocketFigureGeometry::ComponentTransformations& entry :
         RocketFigureGeometry::componentTransformations(config, view, rotation, {}, false))
    {
        for (const Transformation& transform : entry.transformations)
        {
            std::vector<CaliperSnapTarget> componentTargets =
                getSnapTargets(*entry.component, view, caliperMode, transform);
            targets.insert(targets.end(), std::make_move_iterator(componentTargets.begin()),
                           std::make_move_iterator(componentTargets.end()));
        }
    }

    // Add CG and CP snap targets if positions are valid. Only add for side/top view (not back
    // view, as CG/CP are 2D positions); their component is the rocket itself.
    if (usesSideShapes(view))
    {
        const Uuid& rocket = config.getRocket().getId();
        if (!std::isnan(cg.x) && !std::isnan(cg.y))
        {
            targets.emplace_back(Coordinate{cg.x, cg.y, 0}, CaliperMode::BOTH, rocket,
                                 "Center of Gravity");
        }
        if (!std::isnan(cp.x) && !std::isnan(cp.y))
        {
            targets.emplace_back(Coordinate{cp.x, cp.y, 0}, CaliperMode::BOTH, rocket,
                                 "Center of Pressure");
        }
    }
    return targets;
}

std::vector<CaliperSnapTarget> figureSnapTargets(const FlightConfiguration& config, FigureView view,
                                                 double rotation, CaliperMode caliperMode)
{
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    return figureSnapTargets(config, view, rotation, caliperMode, Point2D{kNaN, kNaN},
                             Point2D{kNaN, kNaN});
}

}  // namespace QtRocket::CaliperSnapRegistry
