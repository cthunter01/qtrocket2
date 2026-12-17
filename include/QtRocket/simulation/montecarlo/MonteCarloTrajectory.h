#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class FlightData;
class FlightDataBranch;
class MonteCarloSample;
class Simulation;
class SimulationOptions;
class SimulationRun;

/// What one trajectory of a landing-dispersion (Monte Carlo) analysis does before and after its
/// flight: the per-trajectory part of OpenRocket's simulation/montecarlo/
/// MonteCarloSimulationRunner (MonteCarloSimulationRunner.java:156-356), whose driver (the
/// nominal run first, the samples, the jobs and their results) is MonteCarloAnalysis. A
/// trajectory is a duplicate of the simulation (Simulation::duplicateForIndependentSimulation(),
/// a SimulationRun's), whose options get applySampledOptions() on the owning thread before it
/// flies, with a fresh MonteCarloVariationListener as its extra listener; its result is
/// extractRunResult() of its flight data, which is not kept.
///
/// Static helpers only. They read and change nothing but what they are given; the extractions
/// read a finished flight (its branches' columns, events and source ids).
///
/// Deviations from OpenRocket:
/// - Java's validateExtensions() throws an UnsafeSimulationExtensionException (an
///   IllegalArgumentException); here validateExtensions() returns that failure as a Result
///   (unsafeExtensionNames() are the names Java's exception carries).
/// - The extractions take a pointer to the flight data, null for none (Java: null).
/// - A branch's source component is compared with an event's source by the id the event keeps
///   of it (FlightEvent::getSourceId(), the id of the very component when the event was made).
class MonteCarloTrajectory
{
public:
    MonteCarloTrajectory() = delete;

    /// The names of the extensions of @p simulation that are not safe for an analysis
    /// (SimulationExtension::isMonteCarloSafe() false: they may have external side effects),
    /// each its getName(), or its getId() when the name is empty or blank (white space only,
    /// Java's String.isBlank(): Strings::javaIsBlank()), in the order of the simulation's
    /// extensions.
    [[nodiscard]] static std::vector<std::string> unsafeExtensionNames(
        const Simulation& simulation);

    /// Java's refusal (UnsafeSimulationExtensionException's message): "Landing-dispersion
    /// analysis cannot run extensions with possible external side effects: " then @p names joined
    /// by ", ", then ". Disable them before starting the analysis.".
    [[nodiscard]] static std::string unsafeExtensionMessage(std::span<const std::string> names);

    /// Java's validateExtensions(): nothing when every extension of @p simulation is safe, else
    /// the failure INVALID_ARGUMENT with unsafeExtensionMessage() of unsafeExtensionNames(). The
    /// analysis refuses to start then, before any trajectory runs.
    [[nodiscard]] static Result<void> validateExtensions(const Simulation& simulation);

    /// Java's applySampledOptions(): prepares the options of a trajectory's duplicate for
    /// @p sample, in this order:
    /// - the random seed fixed and set to the sample's simulation seed;
    /// - the launch rod angle plus LAUNCH_GUIDE_ANGLE (SimulationOptions::setLaunchRodAngle()
    ///   clamps it as Java's setter does);
    /// - the wind varied (applyWindVariation());
    /// - "launch into the wind" resolved against the varied wind (getLaunchRodDirection()), then
    ///   turned off, and the rod direction set to that direction plus LAUNCH_GUIDE_DIRECTION (the
    ///   launcher's alignment error around the intended direction).
    static void applySampledOptions(SimulationOptions& options, const MonteCarloSample& sample);

    /// Java's applyWindVariation(): with the average wind model, its average set to
    /// max(0, average + WIND_SPEED) through setAveragePreservingStandardDeviation() (the
    /// turbulence's standard deviation stays) and its direction plus WIND_DIRECTION; with the
    /// multi-level model, the same for every level (setSpeedPreservingStandardDeviation()).
    static void applyWindVariation(SimulationOptions& options, const MonteCarloSample& sample);

    /// Java's extractLandingPoints(): a point for every branch of @p data that has a GROUND_HIT
    /// event and either descends under a recovery device (descendsUnderRecoveryDevice()) or is
    /// a separated body (isSeparatedBody()): its body id (bodyId()), its index, its name, and
    /// its last POSITION_X (east) and POSITION_Y (north), when both are finite. Empty without
    /// flight data (@p data null).
    [[nodiscard]] static std::vector<LandingPoint> extractLandingPoints(const FlightData* data);

    /// Java's extractBodyFailures(): a failure for every branch of @p data with a SIM_ABORT
    /// event, described by the text of its first one: its SimulationAbort's toString() (the
    /// cause's text), or "Simulation aborted" for an event without one (Java: null data). Empty
    /// without flight data.
    [[nodiscard]] static std::vector<LandingBodyFailure> extractBodyFailures(
        const FlightData* data);

    /// Java's extractBranchResults(): a result for every branch of @p data, with the metrics
    /// that are finite:
    /// - APOGEE_ALTITUDE, MAXIMUM_VELOCITY, MAXIMUM_MACH, MAXIMUM_ACCELERATION: the largest
    ///   ALTITUDE, VELOCITY_TOTAL, MACH_NUMBER and ACCELERATION_TOTAL (DataBranch::getMaximum());
    /// - TIME_TO_APOGEE: the time of the first APOGEE event, when there is one;
    /// - FLIGHT_TIME: the last TIME;
    /// - LANDING_VELOCITY: the last VELOCITY_TOTAL, when the branch has a GROUND_HIT event;
    /// and the text of its first SIM_ABORT event as its failure. Empty without flight data.
    [[nodiscard]] static std::vector<MonteCarloBranchResult> extractBranchResults(
        const FlightData* data);

    /// The result of the trajectory flown with @p sample whose flight data are @p data (null:
    /// none) and whose simulation failed with @p failureMessage (nullopt: it succeeded): the
    /// three extractions, and the flight's maximum altitude and flight time (NaN without flight
    /// data). Java's runTrajectory() after the simulation; MonteCarloAnalysis gives the
    /// failure's text, failureMessageOf() its run (Java: the SimulationException's localized
    /// message, or its class's simple name when that is blank).
    [[nodiscard]] static MonteCarloRunResult extractRunResult(
        const MonteCarloSample& sample, const FlightData* data,
        std::optional<std::string> failureMessage);

    /// The failure of the trajectory whose SimulationRun is @p run, as Java's runTrajectory()
    /// words it (MonteCarloSimulationRunner.java:170-175): for a FAILED run (a
    /// SimulationException, Java's; or one of QtRocket's own refusals: an input that is not
    /// finite or out of its range, an atmosphere that refuses the launch conditions) the message
    /// of its Error, or the name of Java's exception class when the message is empty or blank
    /// (white space only, Strings::javaIsBlank()): "SimulationCalculationException" when the run
    /// names the branch whose calculation went wrong (SimulationRun::getCalculationBranchName()),
    /// else "SimulationException". nullopt for any other outcome: a run that SUCCEEDED (an
    /// aborted flight included) did not fail, and a CANCELLED or EXCEPTION run (or one NOT_RUN)
    /// is not a failure of its trajectory but ends the whole analysis
    /// (MonteCarloAnalysis::complete()).
    /// Deviation: the run does not keep the exception's class, so two of Java's names are not
    /// given: a SimulationCalculationException that names no branch, and a
    /// SimulationListenerException (a listener's or an extension's failure), whose message is
    /// blank, are called "SimulationException" here.
    [[nodiscard]] static std::optional<std::string> failureMessageOf(const SimulationRun& run);

    /// Java's bodyId(): the id of @p branch's source component (Uuid::toString()), or
    /// LandingBody::legacyBodyId(@p branchIndex) when it has none.
    [[nodiscard]] static std::string bodyId(const FlightDataBranch& branch, int branchIndex);

    /// Java's descendsUnderRecoveryDevice(): whether @p branch has a RECOVERY_DEVICE_DEPLOYMENT
    /// and a GROUND_HIT event and the first deployment came before the first ground hit.
    [[nodiscard]] static bool descendsUnderRecoveryDevice(const FlightDataBranch& branch);

    /// Java's isSeparatedBody(): whether @p branch has a source component and a
    /// STAGE_SEPARATION event whose source is that component (the branch of a separated stage).
    /// The sustainer's branch records the separations too, of other sources, so the event type
    /// alone would take the sustainer for a separated body.
    [[nodiscard]] static bool isSeparatedBody(const FlightDataBranch& branch);
};

}  // namespace QtRocket
