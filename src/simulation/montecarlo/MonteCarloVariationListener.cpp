#include "QtRocket/simulation/montecarlo/MonteCarloVariationListener.h"

#include <cmath>
#include <limits>
#include <optional>

#include "QtRocket/aero/AerodynamicForces.h"
#include "QtRocket/mass/RigidBody.h"
#include "QtRocket/models/AtmosphericConditions.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// Java's multiplier(): max(MIN_MULTIPLIER, 1 + the variation of @p parameter).
[[nodiscard]] double multiplier(const MonteCarloSample& sample, MonteCarloParameter parameter)
{
    return MathUtil::javaMax(MonteCarloVariationListener::kMinMultiplier,
                             1 + sample.getVariation(parameter));
}

/// Java's scale(): @p value times @p factor when it is finite, else @p value.
[[nodiscard]] double scale(double value, double factor) noexcept
{
    return std::isfinite(value) ? value * factor : value;
}

/// Sets a flag for as long as it lives (Java: the try/finally around the re-entrant addEvent()).
class FlagGuard
{
public:
    explicit FlagGuard(bool& flag) noexcept : m_flag(&flag) { *m_flag = true; }
    FlagGuard(const FlagGuard&)            = delete;
    FlagGuard(FlagGuard&&)                 = delete;
    FlagGuard& operator=(const FlagGuard&) = delete;
    FlagGuard& operator=(FlagGuard&&)      = delete;
    ~FlagGuard() { *m_flag = false; }

private:
    bool* m_flag;
};

}  // namespace

MonteCarloVariationListener::MonteCarloVariationListener(const MonteCarloSample& sample) noexcept
  : m_densityMultiplier(multiplier(sample, MonteCarloParameter::AIR_DENSITY)),
    m_massMultiplier(multiplier(sample, MonteCarloParameter::TOTAL_MASS)),
    m_axialCgOffset(sample.getVariation(MonteCarloParameter::CG_AXIAL)),
    m_dragMultiplier(multiplier(sample, MonteCarloParameter::AXIAL_DRAG)),
    m_normalForceMultiplier(multiplier(sample, MonteCarloParameter::NORMAL_FORCE)),
    m_thrustMultiplier(multiplier(sample, MonteCarloParameter::THRUST)),
    m_ignitionDelayOffset(sample.getVariation(MonteCarloParameter::IGNITION_DELAY)),
    m_recoveryDragMultiplier(multiplier(sample, MonteCarloParameter::RECOVERY_DRAG)),
    m_deploymentDelayOffset(sample.getVariation(MonteCarloParameter::DEPLOYMENT_DELAY))
{
}

std::optional<AtmosphericConditions> MonteCarloVariationListener::postAtmosphericModel(
    SimulationStatus& /*status*/, const AtmosphericConditions& atmosphericConditions)
{
    if (m_densityMultiplier == 1)
    {
        return std::nullopt;
    }
    AtmosphericConditions varied = atmosphericConditions;
    // At a fixed temperature, pressure scales density linearly through the ideal gas law.
    varied.setPressure(atmosphericConditions.getPressure() * m_densityMultiplier);
    return varied;
}

std::optional<RigidBody> MonteCarloVariationListener::postMassCalculation(
    SimulationStatus& /*status*/, const RigidBody& massData)
{
    if (m_massMultiplier == 1 && m_axialCgOffset == 0)
    {
        return std::nullopt;
    }

    const Coordinate& center = massData.getCenterOfMass();
    const Coordinate  variedCenter(center.x + m_axialCgOffset, center.y, center.z,
                                   center.weight * m_massMultiplier);
    return RigidBody(variedCenter, massData.getIxx() * m_massMultiplier,
                     massData.getIyy() * m_massMultiplier, massData.getIzz() * m_massMultiplier);
}

std::optional<AerodynamicForces> MonteCarloVariationListener::postAerodynamicCalculation(
    SimulationStatus& status, const AerodynamicForces& forces)
{
    double effectiveDragMultiplier = m_dragMultiplier;
    if (!status.getDeployedRecoveryDevices().empty())
    {
        effectiveDragMultiplier *= m_recoveryDragMultiplier;
    }

    if (effectiveDragMultiplier == 1 && m_normalForceMultiplier == 1)
    {
        return std::nullopt;
    }

    AerodynamicForces varied = forces;
    if (effectiveDragMultiplier != 1)
    {
        varied.setCDaxial(scale(varied.getCDaxial(), effectiveDragMultiplier));
        varied.setCD(scale(varied.getCD(), effectiveDragMultiplier));
        varied.setPressureCD(scale(varied.getPressureCD(), effectiveDragMultiplier));
        varied.setBaseCD(scale(varied.getBaseCD(), effectiveDragMultiplier));
        varied.setFrictionCD(scale(varied.getFrictionCD(), effectiveDragMultiplier));
        varied.setOverrideCD(scale(varied.getOverrideCD(), effectiveDragMultiplier));
    }

    if (m_normalForceMultiplier != 1)
    {
        const Coordinate centerOfPressure = varied.getCP();
        varied.setCP(Coordinate(centerOfPressure.x, centerOfPressure.y, centerOfPressure.z,
                                centerOfPressure.weight * m_normalForceMultiplier));
        varied.setCN(scale(varied.getCN(), m_normalForceMultiplier));
        varied.setCm(scale(varied.getCm(), m_normalForceMultiplier));
        varied.setCside(scale(varied.getCside(), m_normalForceMultiplier));
        varied.setCyaw(scale(varied.getCyaw(), m_normalForceMultiplier));
        varied.setPitchDampingMoment(
            scale(varied.getPitchDampingMoment(), m_normalForceMultiplier));
        varied.setYawDampingMoment(scale(varied.getYawDampingMoment(), m_normalForceMultiplier));
    }
    return varied;
}

double MonteCarloVariationListener::postSimpleThrustCalculation(SimulationStatus& /*status*/,
                                                                double thrust)
{
    if (m_thrustMultiplier == 1)
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return MathUtil::javaMax(0.0, thrust * m_thrustMultiplier);
}

double MonteCarloVariationListener::offsetOf(const SimulationStatus& status,
                                             const FlightEvent&      event) const
{
    if (event.getType() == FlightEvent::Type::IGNITION)
    {
        // Shifting the pad ignition only translates the flight in time, so apply the variation
        // to air-started and upper-stage motors.
        // OpenRocket bug 158 (see the class comment): Java tests status.isLiftoff() only, which
        // a launch-triggered air start, queued while the LAUNCH event is handled, never passes;
        // an ignition queued for a later time than now is moved too.
        const bool delayed = event.getTime() > status.getSimulationTime();
        return (status.isLiftoff() || delayed) ? m_ignitionDelayOffset : 0.0;
    }
    if (event.getType() == FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT)
    {
        return m_deploymentDelayOffset;
    }
    return 0.0;
}

bool MonteCarloVariationListener::addFlightEvent(SimulationStatus& status, const FlightEvent& event)
{
    if (m_reschedulingEvent)
    {
        return true;
    }

    const double offset = offsetOf(status, event);
    if (offset == 0)
    {
        return true;
    }

    // Re-entering addEvent() is intentional. The guard lets the replacement event pass through
    // this listener while retaining the original motor/deployment payload.
    const FlagGuard rescheduling(m_reschedulingEvent);
    // Events cannot be moved before the step that triggered them. This truncates a negative
    // offset when deployment is triggered immediately at apogee.
    const double earliestTime = status.getSimulationTime() + kMinEventDelay;
    const double variedTime   = MathUtil::javaMax(earliestTime, event.getTime() + offset);
    status.addEvent(FlightEvent(event.getType(), variedTime, event.getSource(), event.getData()));
    return false;
}

bool MonteCarloVariationListener::isSystemListener() const
{
    return true;
}

}  // namespace QtRocket
