#pragma once

#include <memory>
#include <vector>

namespace QtRocket
{

class OptimizableParameter;

/// The optimizable parameters (OpenRocket's
/// optimization/services/DefaultOptimizableParameterService: what the Rocket optimization dialog
/// offers as "Optimized value"), in OpenRocket's order: MaximumAltitudeParameter ("Apogee
/// altitude"), MaximumVelocityParameter, MaximumAccelerationParameter, the relative
/// StabilityParameter ("Stability (cal)"), the absolute one ("Stability (cm)" with the default
/// length unit cm), GroundHitVelocityParameter, LandingDistanceParameter,
/// TotalFlightTimeParameter and DeploymentVelocityParameter. The dialog sorts them by name.
///
/// Deviations from OpenRocket: no ServiceLoader (OptimizationServiceHelper and the interface
/// OptimizableParameterService are not ported: this is the only service); getParameters() takes
/// the Mach number of the stability parameters (Preferences::getDefaultMach(), which Java's
/// StabilityParameter reads at every computation) instead of the document, which Java's ignores;
/// the parameters come as std::shared_ptr to const (a parameter has no state); getParameters() is
/// static (the service has no state).
class DefaultOptimizableParameterService
{
public:
    /// New instances of the nine parameters, in OpenRocket's order (see the class comment); the
    /// stability parameters at the Mach number @p mach.
    [[nodiscard]] static std::vector<std::shared_ptr<const OptimizableParameter>> getParameters(
        double mach);
};

}  // namespace QtRocket
