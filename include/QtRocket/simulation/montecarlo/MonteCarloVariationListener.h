#pragma once

#include <optional>

#include "QtRocket/aero/AerodynamicForces.h"
#include "QtRocket/mass/RigidBody.h"
#include "QtRocket/models/AtmosphericConditions.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"

namespace QtRocket
{

class FlightEvent;
class MonteCarloSample;
class SimulationStatus;

/// Applies the sampled model uncertainties of one trajectory of a landing-dispersion (Monte
/// Carlo) analysis to its simulation, without changing the rocket (OpenRocket's
/// simulation/montecarlo/MonteCarloVariationListener). The multipliers are fixed for the whole
/// trajectory, so that the sampled vehicle stays consistent during its flight. A system listener
/// (isSystemListener()): it adds no "listeners affected the simulation" warning, and it stays in
/// the engine's nested run of the optimum coast time.
///
/// From the sample (MonteCarloSample::getVariation()), a relative parameter's multiplier is
/// max(0.01, 1 + variation) (kMinMultiplier), the others are offsets:
/// - the atmosphere: the pressure times the AIR_DENSITY multiplier (at a fixed temperature, the
///   density scales with the pressure through the ideal gas law);
/// - the mass: the centre of mass moved axially by CG_AXIAL, m (the radial components stay: no
///   stepper reads a radial offset), its weight and the three moments of inertia times the
///   TOTAL_MASS multiplier;
/// - the aerodynamics: the axial drag CDaxial and the drag CD with its pressure, base, friction
///   and override parts times the AXIAL_DRAG multiplier, which while any recovery device is
///   deployed is also times the RECOVERY_DRAG one; the normal force CNa (the CP's weight), CN,
///   Cm, Cside, Cyaw and the pitch and yaw damping moments times the NORMAL_FORCE multiplier. A
///   value that is not finite stays as it is;
/// - the thrust: max(0, thrust times the THRUST multiplier);
/// - the events: an IGNITION is moved by IGNITION_DELAY and a RECOVERY_DEVICE_DEPLOYMENT by
///   DEPLOYMENT_DELAY, s: the event is dropped and a copy of it (the same type, source and data)
///   is queued at max(now + kMinEventDelay, its time + the offset), so that an event is never
///   moved before the step that triggered it (a negative deployment delay at apogee is
///   truncated). The copy passes through this listener unchanged (a guard against the
///   re-entrant addEvent()).
/// A hook whose multiplier is 1 (and an offset of 0) changes nothing ("no change": nullopt, NaN),
/// so the nominal sample leaves the flight as it is.
///
/// OpenRocket bug 158, fixed: Java moves an IGNITION only once the rocket has lifted off
/// (MonteCarloVariationListener.java:120-123), to leave the pad ignition, whose shift would only
/// translate the flight in time. But the engine queues a launch-triggered ignition, the usual air
/// start ("Automatic (launch or ejection charge)" or "Launch" plus a delay), while it handles the
/// LAUNCH event, before lift-off (BasicEventSimulationEngine.java:400-413), so "Ignition timing",
/// whose help says it shifts air-started and upper-stage ignitions, never moved one (the
/// scouting's IgnitionProbe: every simulation of "Airstart timing.ork" has the same ignition
/// times with an offset of +0.5 s). Here an IGNITION is also moved when it is queued for a later
/// time than now (an ignition with a delay); the pad ignition at the launch time stays. This
/// changes the trajectories of designs with a delayed ignition when IGNITION_DELAY varies. The
/// rule moves every motor whose ignition is set to a delay after the launch, also one that
/// ignites first or alone (a booster motor of "Launch" plus a delay, with no motor ignited at
/// the launch time): then the lift-off itself moves by the offset, and with it TIME_TO_APOGEE and
/// FLIGHT_TIME, which count from the launch: the shift in time that Java's rule meant to leave
/// out for the pad ignition.
///
/// Threads: the listener is made on the thread that draws the samples and holds copies of the
/// values it needs; a fresh one belongs to each trajectory (each job), whose worker runs it and
/// its clones (CloneableSimulationListener: each clone has its own guard flag, as each of Java's
/// clones has its own field).
///
/// Deviations from OpenRocket: the computation hooks return a changed copy where Java changes the
/// object it is given and returns it (SimulationComputationListener); the listener is public
/// (Java: package-private).
class MonteCarloVariationListener final
  : public CloneableSimulationListener<MonteCarloVariationListener>
{
public:
    /// The least multiplier of a relative parameter (MIN_MULTIPLIER).
    static constexpr double kMinMultiplier = 0.01;
    /// How long after now a moved event happens at the earliest, s (MIN_EVENT_DELAY).
    static constexpr double kMinEventDelay = 0.001;

    /// The listener of a trajectory flown with @p sample.
    explicit MonteCarloVariationListener(const MonteCarloSample& sample) noexcept;

    /// The conditions with the pressure times the AIR_DENSITY multiplier; nullopt when it is 1.
    [[nodiscard]] std::optional<AtmosphericConditions> postAtmosphericModel(
        SimulationStatus& status, const AtmosphericConditions& atmosphericConditions) override;

    /// The mass data with the CG moved and the mass and inertia scaled; nullopt when the
    /// TOTAL_MASS multiplier is 1 and CG_AXIAL is 0.
    [[nodiscard]] std::optional<RigidBody> postMassCalculation(SimulationStatus& status,
                                                               const RigidBody&  massData) override;

    /// The forces with the drag and the normal force scaled (see the class comment); nullopt
    /// when both multipliers are 1.
    [[nodiscard]] std::optional<AerodynamicForces> postAerodynamicCalculation(
        SimulationStatus& status, const AerodynamicForces& forces) override;

    /// max(0, @p thrust times the THRUST multiplier); NaN (no change) when it is 1.
    [[nodiscard]] double postSimpleThrustCalculation(SimulationStatus& status,
                                                     double            thrust) override;

    /// Moves an IGNITION or a RECOVERY_DEVICE_DEPLOYMENT (see the class comment): false (drop
    /// @p event) after queueing the moved copy; true for every other event, for one whose offset
    /// is 0, for the pad ignition, and for the copy itself.
    /// @throws SimulationException when another listener refuses the copy with one
    [[nodiscard]] bool addFlightEvent(SimulationStatus& status, const FlightEvent& event) override;

    /// Always true.
    [[nodiscard]] bool isSystemListener() const override;

private:
    /// The offset of @p event's time; 0 for an event this listener does not move.
    [[nodiscard]] double offsetOf(const SimulationStatus& status, const FlightEvent& event) const;

    double m_densityMultiplier;
    double m_massMultiplier;
    double m_axialCgOffset;
    double m_dragMultiplier;
    double m_normalForceMultiplier;
    double m_thrustMultiplier;
    double m_ignitionDelayOffset;
    double m_recoveryDragMultiplier;
    double m_deploymentDelayOffset;

    /// Whether the moved copy of an event is being queued (Java: reschedulingEvent).
    bool m_reschedulingEvent{false};
};

}  // namespace QtRocket
