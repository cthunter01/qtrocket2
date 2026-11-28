#pragma once

#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

class FlightConfiguration;
class RocketComponent;
class Transformation;

/// The snap targets of the design view's calipers (OpenRocket's CaliperSnapRegistry, with the
/// collection of CaliperManager.updateSnapTargets() over
/// RocketFigure.getComponentTransformations()).
///
/// Java finds a component's provider through a ServiceLoader, walking the component's class up its
/// superclasses and trying, at each level, the providers in the order of META-INF/services
/// (Coaxial, Transition, TubeFinSet, FinSet, MassObject, RailButton); CoaxialSnapProvider claims
/// RocketComponent itself and returns nothing for a component that is not Coaxial. Here a switch
/// on ComponentKind gives each kind the provider Java's walk ends at:
/// - BODY_TUBE, LAUNCH_LUG, INNER_TUBE, TUBE_COUPLER, ENGINE_BLOCK, CENTERING_RING, BULKHEAD:
///   CoaxialSnapProvider;
/// - TRANSITION, NOSE_CONE: TransitionSnapProvider;
/// - TUBE_FIN_SET: TubeFinSetSnapProvider (found at its own class, before Tube's Coaxial);
/// - TRAPEZOID_FIN_SET, ELLIPTICAL_FIN_SET, FREEFORM_FIN_SET: FinSetSnapProvider;
/// - MASS_COMPONENT, SHOCK_CORD, PARACHUTE, STREAMER: MassObjectSnapProvider;
/// - RAIL_BUTTON: RailButtonSnapProvider;
/// - ROCKET, AXIAL_STAGE, PARALLEL_STAGE, POD_SET: CoaxialSnapProvider, which gives them nothing.
namespace CaliperSnapRegistry
{

/// The targets of @p component in @p view for calipers of @p caliperMode, through its provider
/// (see the namespace comment), with @p transformation from the component's frame into the
/// figure's. Empty for a component without targets.
[[nodiscard]] std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component,
                                                            FigureView             view,
                                                            CaliperMode            caliperMode,
                                                            const Transformation&  transformation);

/// Every target of the figure of @p config in @p view, rotated by @p rotation radians about the
/// rocket's axis, for calipers of @p caliperMode (CaliperManager.updateSnapTargets() without its
/// GUI state):
/// - for every visible component (RocketComponent::isVisible(); hidden ones are skipped, as the
///   figure skips drawing them) of the active instances, then of the extra render instances,
///   each instance's getSnapTargets() with the transformation RocketFigureGeometry::
///   componentTransformations() gives it;
/// - then, in the side and top views only, the BOTH point "Center of Gravity" at (cg.x, cg.y, 0)
///   unless either is NaN, and the BOTH point "Center of Pressure" at (cp.x, cp.y, 0) likewise,
///   both with the rocket's id. @p cg and @p cp are the figure positions of the carets (the CG
///   and CP RocketPanel gives the calipers: DesignPhysics' carets), NaN when there is none.
///
/// The order is the components' tree order (InstanceMap), a component's instances in order, each
/// instance's targets in its provider's order, the CG and CP last; a search that keeps the first
/// of equally near targets (findNearestSnapTarget()) gives ties to that order. Deviation from
/// OpenRocket: its targets come in the iteration order of a HashMap keyed by component
/// (RocketFigure.java:522), which follows the components' hash codes and so changes between runs;
/// among tied targets (most often the same edge of two adjoining components, such as a nose cone's
/// aft end and its body tube's front) it may highlight another one, at the same position.
[[nodiscard]] std::vector<CaliperSnapTarget> figureSnapTargets(const FlightConfiguration& config,
                                                               FigureView view, double rotation,
                                                               CaliperMode caliperMode, Point2D cg,
                                                               Point2D cp);

/// figureSnapTargets() without the CG and CP targets.
[[nodiscard]] std::vector<CaliperSnapTarget> figureSnapTargets(const FlightConfiguration& config,
                                                               FigureView view, double rotation,
                                                               CaliperMode caliperMode);

}  // namespace CaliperSnapRegistry

}  // namespace QtRocket
