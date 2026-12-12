#pragma once

#include <stop_token>
#include <string>
#include <string_view>

#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class Simulation;

/// A value of a rocket or of its flight that an optimization can optimize, such as the apogee
/// altitude or the stability (OpenRocket's optimization/rocketoptimization/OptimizableParameter).
/// The nine of OpenRocket's DefaultOptimizableParameterService are MaximumAltitudeParameter,
/// MaximumVelocityParameter, MaximumAccelerationParameter, two StabilityParameters,
/// GroundHitVelocityParameter, LandingDistanceParameter, TotalFlightTimeParameter and
/// DeploymentVelocityParameter; all but the stability fly the simulation
/// (SimulationBasedParameter).
///
/// Texts: getName() is the English text of OpenRocket's messages.properties for getNameKey()
/// ("<Java class name>.name", Java's ClassBasedTranslator), followed by getNameSuffix() (the
/// stability's unit); the GUI shows the translation of the key followed by the suffix.
///
/// A parameter has no state: its methods are const, and one object may compute the values of any
/// number of simulations.
///
/// Deviations from OpenRocket:
/// - computeValue() returns a Result: NaN for a value that cannot be computed (Java's NaN), an
///   Error with ErrorCode::CANCELLED when a stop was requested through @p stopToken during the
///   computation (Java's InterruptedException), another Error when the optimization cannot go on
///   (Java's OptimizationException).
/// - getUnitGroup() gives the id of a process-wide group (unitGroup()), not the group object.
class OptimizableParameter
{
public:
    virtual ~OptimizableParameter() = default;

    OptimizableParameter& operator=(const OptimizableParameter&) = delete;
    OptimizableParameter& operator=(OptimizableParameter&&)      = delete;

    /// The name of the parameter in English ("Apogee altitude", "Stability (cal)").
    [[nodiscard]] virtual std::string getName() const = 0;

    /// The translation key of the name without its suffix ("MaximumAltitudeParameter.name").
    [[nodiscard]] virtual std::string_view getNameKey() const = 0;

    /// What getName() appends to the text of getNameKey(): empty, or the stability's unit
    /// (" (cal)"; StabilityParameter).
    [[nodiscard]] virtual std::string getNameSuffix() const { return {}; }

    /// The value of the parameter for @p simulation, any double; NaN when it cannot be computed;
    /// see the class comment for the Errors. @p simulation is not changed (a flight flies a copy:
    /// SimulationBasedParameter).
    [[nodiscard]] virtual Result<double> computeValue(const Simulation&      simulation,
                                                      const std::stop_token& stopToken) const = 0;

    /// The unit group of the value.
    [[nodiscard]] virtual UnitGroupId getUnitGroup() const = 0;

protected:
    OptimizableParameter()                            = default;
    OptimizableParameter(const OptimizableParameter&) = default;
    OptimizableParameter(OptimizableParameter&&)      = default;
};

}  // namespace QtRocket
