#pragma once

#include <memory>
#include <stop_token>
#include <vector>

#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class FlightData;
class Simulation;
class SimulationListener;
class SimulationRun;

/// An optimizable parameter that flies the simulation and reads its value from the flight data
/// (OpenRocket's optimization/rocketoptimization/parameters/SimulationBasedParameter). A subclass
/// gives the value (getResultValue()) and the listeners of the flight (simulationListeners(), an
/// end listener that stops the flight once the value is known).
///
/// A flight is a SimulationRun of the simulation (so the simulation itself is not simulated: the
/// run flies a duplicate), run with simulationListeners() (and the run's InterruptListener for its
/// stop token, Java's InterruptListener.INSTANCE). computeValue() runs it on the calling thread;
/// a driver that flies on an executor (the GUI's optimization worker) makes the SimulationRun
/// itself, on the thread that owns the simulation, runs it with fresh simulationListeners() on a
/// worker, and reads the value with resultOf() back on the owning thread.
///
/// resultOf() maps how the run ended as Java's computeValue() maps its exceptions:
/// - SUCCEEDED (an aborted flight too): getResultValue() of the duplicate's flight data;
/// - FAILED with a calculation branch (SimulationRun::getCalculationBranchName(): a
///   SimulationCalculationException that names the branch it was computing, Java's
///   SimulationCalculationException): NaN, "calculation errors result in illegal value";
/// - CANCELLED (a stop requested through the token, or a SimulationCancelledException of the run):
///   an Error with ErrorCode::CANCELLED, the run's message (Java: an InterruptedException
///   "Optimization was interrupted", which stops the optimization);
/// - FAILED otherwise: the run's Error (Java: an OptimizationException of the SimulationException,
///   which fails the optimization: "The optimization failed to run:"); also QtRocket's own
///   refusal of an input that is not finite or outside its range (Simulation::validateInputs()),
///   which Java does not have;
/// - EXCEPTION: the exception is rethrown (a BugError: Java's RuntimeException leaves the
///   optimizer and reaches the application's exception handler).
///
/// Deviations from OpenRocket: Java simulates the simulation it is given; here a SimulationRun
/// flies a duplicate, so that a flight can run on a worker thread (CLAUDE.md, Threads), and the
/// given simulation keeps no flight data. Java's protected getSimulationListeners() is the public
/// simulationListeners(), which makes fresh objects at each call (a listener belongs to one live
/// run). SimulationCalculationExceptions that QtRocket throws without a branch (where Java throws
/// a BugException: the NaN checks of AbstractSimulationStepper, decision D3) are not calculation
/// failures here but the run's Error, which fails the optimization (run 3's dialog: "The
/// optimization failed to run:" with its message). Java's BugException, a RuntimeException,
/// escapes the optimizer (ParallelExecutorCache.java:145-146) and OptimizationWorker.run(), which
/// catches only OptimizationExceptions (OptimizationWorker.java:112-120): OpenRocket's dialog then
/// ends as if the run had finished, and its bug report dialog shows the exception.
class SimulationBasedParameter : public OptimizableParameter
{
public:
    /// Flies @p simulation: a SimulationRun of it, run on this thread with simulationListeners()
    /// and @p stopToken; then resultOf() the run.
    [[nodiscard]] Result<double> computeValue(const Simulation&      simulation,
                                              const std::stop_token& stopToken) const override;

    /// The listeners of one flight, new objects at each call (Java: getSimulationListeners();
    /// none by default). The run adds its InterruptListener itself.
    [[nodiscard]] virtual std::vector<std::shared_ptr<SimulationListener>> simulationListeners()
        const;

    /// The parameter's value from @p run, a SimulationRun of the simulation that has run with
    /// simulationListeners() (see the class comment).
    /// @throws BugError when @p run has not run, or succeeded without flight data or without a
    ///         branch
    /// @throws anything an EXCEPTION run holds (rethrown)
    [[nodiscard]] Result<double> resultOf(const SimulationRun& run) const;

protected:
    SimulationBasedParameter() = default;

    /// The parameter's value from the data of a flight (Java: getResultValue()).
    [[nodiscard]] virtual double getResultValue(const FlightData& simulatedData) const = 0;
};

}  // namespace QtRocket
