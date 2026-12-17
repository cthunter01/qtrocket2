#pragma once

#include <chrono>
#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QObject>
#include <QTimer>

#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/RocketOptimizationFunction.h"
#include "QtRocket/optimization/RocketOptimizationListener.h"
#include "QtRocket/optimization/StepSizeLimitController.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class FunctionOptimizer;
class OptimizableParameter;
class OptimizationGoal;
class Simulation;
class SimulationDomain;
class SimulationModifier;
class SimulationRun;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The driver of a rocket optimization (OpenRocket's swing
/// gui/dialogs/optimization/OptimizationWorker, the background worker of the Rocket optimization
/// dialog): it runs one optimization of a design's copy from start() to done(), and tells the
/// dialog of every evaluation and every step on the GUI thread.
///
/// OpenRocket's worker is a thread of its own that runs the optimizer (optimize(), which blocks
/// until the evaluations it waits for are done) over a ParallelExecutorCache of one more thread,
/// which evaluates every point, flights included; the event thread hears of the evaluations and
/// steps in batches. Here the optimizer is one of the core's resumable state machines
/// (FunctionOptimizer: GoldenSectionSearchOptimizer for one modifier, else
/// MultidirectionalSearchOptimizer, OptimizationWorker.java:92-96), driven on the GUI thread in
/// turns of the event loop (a zero-time QTimer of the worker's own):
/// - advance() runs the optimizer until it waits for the values of some points (neededPoints(),
///   in the order OpenRocket's single evaluation thread evaluates them) or until it ends; the
///   worker is its controller (OptimizationController): every step is queued for the dialog,
///   and the optimization goes on while the step size is not below kStepSizeLimit
///   (OptimizationWorker.java:206-216, StepSizeLimitController::continuesAfter());
/// - the needed points are evaluated by RocketOptimizationFunction, split as its prepare() and
///   finish() allow: each turn prepares one point (a copy of the frozen base, modified; the
///   domain's distance; the stability for a parameter that needs no flight: a few milliseconds),
///   so that the GUI stays responsive; a point whose parameter needs a flight (a
///   SimulationBasedParameter inside the domain) is flown as a SimulationRun of the prepared copy
///   (made on the GUI thread) with fresh RocketOptimizationFunction::flightListeners(), a job of
///   the window on the SimulationExecutor, as soon as it is prepared, so that the flights of one
///   batch fly at once on the executor's threads (at most kFlightsPerThread times its
///   threadCount() submitted at a time, as SimulationExecutor asks of a caller of many jobs);
/// - the values are supplied to the optimizer in neededPoints() order, whatever order the flights
///   end in (finish() on the GUI thread, which the listener of the evaluations hears: the
///   evaluations and cache().evaluations() follow OpenRocket's order); once every needed point has
///   its value, the next turn advances again.
/// The optimizer never waits for a point it does not need, and needs the same points in the same
/// order whatever the timing: the run is deterministic, and its evaluation count is that of the
/// points the search waited for (the unnumbered fix by design of OpenRocket's timing-dependent
/// count and of its leaked idle executor thread, which went on evaluating queued points after the
/// end; FunctionOptimizer, "Lazy and deterministic evaluation").
///
/// The flights are SimulationRuns submitted to the executor directly, outside
/// UserPrompts::runSimulations(), and never adopted: their duplicates are read back by finish()
/// and dropped (the optimizer's flights are no simulations of the document: OpenRocket's
/// evaluations simulate copies too). A flight's end only records its outcome; the next turn
/// supplies it, so no signal of the worker comes from inside an executor callback.
///
/// The working simulation and the frozen base (OpenRocket bug 163): start() takes the dialog's
/// simulation (of its working copy, OpenRocketDocument::copy()), lets each modifier initialize()
/// it (OpenRocket's dialog does it before it makes its worker) and freezes a
/// Simulation::duplicateForIndependentSimulation() of it, the base: the initial point (each
/// modifier's getCurrentScaledValue(), OptimizationWorker.java:104-108) and every evaluation
/// (RocketOptimizationFunction's copies) read the base, never the dialog's simulation again.
/// OpenRocket's evaluations copy the dialog's very simulation on the evaluation thread while its
/// event thread writes each step's point into it (GeneralOptimizationDialog.java:793-803), a race:
/// with clamping or derived setters a later evaluation can start from a drifted design. Here the
/// dialog writes the steps into its own simulation as OpenRocket's does (for its figure, its
/// "Current" column and Apply), and nothing of the run reads it.
///
/// What the dialog hears, on the GUI thread (OpenRocket's publish() and processQueue(),
/// OptimizationWorker.java:151-196): each evaluation (FunctionEvaluationData: what
/// RocketOptimizationFunction's listener hears) and each step (OptimizationStepData) is queued;
/// when it is queued at least purgeInterval() (kPurgeInterval, Java's PURGE_TIMEOUT: 500 ms; 0 in
/// the tests) after the last hand-over, or first, a hand-over is due, which comes at the end of the
/// turn: functionEvaluated() with every evaluation queued, then optimizationStepTaken() with every
/// step queued (none is dropped, nor merged: each list in order); at the end, whatever is still
/// queued, then done() with the end's Error (OptimizationWorker.java:114-118). A step's new point
/// has been heard as an evaluation before the step (the optimizer takes the step once the point
/// has its value), unless it lies outside the unit cube (never evaluated: Double.MAX_VALUE); the
/// golden section search's first step comes from (0) with the value NaN.
///
/// How a run ends (done()):
/// - the optimizer finished: the step size went below kStepSizeLimit; no Error;
/// - stop() (the dialog's Stop, or the dialog closed: OpenRocket bug 160 is the dialog's): the
///   optimizer stops where it is, the flights still pending are abandoned (SimulationExecutor::
///   abandon(): cancelled, and nothing of them is heard again), and done() comes in the next turn
///   with no Error. OpenRocket bug 161 (its GUI part): Java's optimizers read the value of their
///   optimum point when interrupted, which throws an IllegalStateException when the stop comes
///   during the first evaluations, and OpenRocket's dialog then shows its bug report dialog; here
///   the run ends quietly (the core reads no value, FunctionOptimizer::stop()). A cancelled flight
///   (a SimulationCancelledException of the flight itself, ErrorCode::CANCELLED) stops the run the
///   same way (Java's InterruptedException out of the function);
/// - an evaluation failed (Java's OptimizationException out of the function: a modifier that
///   cannot modify the copy, a flight that failed otherwise than in a calculation, which gives NaN)
///   or the initial point cannot be read (OptimizationWorker.java:104-112): done() with that Error
///   (the dialog shows "The optimization failed to run:" with its message);
/// - a defect: an exception out of a flight (an EXCEPTION run: a BugError) or out of the core's
///   calls in a turn. OpenRocket's RuntimeException leaves its worker thread uncaught (the
///   application's bug report dialog) and the dialog hears done(null); here the run stops as with
///   stop() (the flights abandoned), done() comes with no Error, and the exception is reported
///   through Guard after it.
///
/// Threads: everything on the GUI thread; only the flights run where the executor runs them
/// (CLAUDE.md, Threads: a duplicate the run owns, fresh listeners per job, the run read back once
/// its finished() has come). The worker's destructor abandons its pending flights, so that no
/// callback of the executor comes after it; nothing is emitted then. The executor and the
/// preference store of the simulation outlive the worker (the application's); the dialog's
/// simulation need only live through start().
///
/// Deviations from OpenRocket:
/// - A QObject driven on the GUI thread, no thread of its own (decision O-M7-2, plan 14.2): the
///   evaluations of a stability parameter run inline, one per turn of the event loop, and a
///   flight goal's batch of flights runs in parallel on the application's executor, where Java
///   evaluates one point at a time on one thread (ParallelExecutorCache(1)); the path is the same.
/// - The callbacks are signals (Java: the abstract done(), functionEvaluated() and
///   optimizationStepTaken() of an anonymous subclass), and start() takes the dialog's
///   simulation: the modifiers initialize it there (Java's dialog does it before it makes the
///   worker; a modifier that cannot initialize the simulation is a BugError in both).
/// - done() never comes from inside start() or stop(), but in a later turn of the event loop
///   (Java: always through SwingUtilities.invokeLater()), and the hand-overs at the end of a turn
///   (Java: through invokeLater() from the worker thread, after publish()).
/// - A defect ends the run (see above), where Java's worker thread dies and its run ends as done.
class OptimizationWorker final : public QObject,
                                 private OptimizationController,
                                 private RocketOptimizationListener
{
    Q_OBJECT

public:
    /// The least time between two hand-overs of a run (Java's PURGE_TIMEOUT: "Notify listeners
    /// every this many milliseconds"): what is queued sooner waits for an evaluation or a step
    /// queued this long after the last hand-over, or for the end.
    static constexpr std::chrono::milliseconds kPurgeInterval{500};
    /// The optimization ends when a step size is below this (Java's STEP_SIZE_LIMIT).
    static constexpr double kStepSizeLimit = StepSizeLimitController::kDefaultLimit;
    /// The most flights submitted to the executor at a time, per thread it runs.
    static constexpr std::size_t kFlightsPerThread = 8;

    /// A worker that optimizes @p parameter towards @p goal within @p domain by changing what
    /// @p modifiers change (in order: coordinate i of a point is modifier i's scaled value), its
    /// flights jobs of @p window on @p executor (@p window is only compared, never used; null for
    /// none). Nothing runs before start(). @p executor must outlive the worker.
    /// @throws BugError when there is no modifier (OpenRocket's dialog refuses to start without
    ///         one: "error.selectParams") or the parameter, the goal, the domain or a modifier is
    ///         null
    OptimizationWorker(SimulationExecutor& executor, const QObject* window,
                       std::shared_ptr<const OptimizableParameter>          parameter,
                       std::shared_ptr<const OptimizationGoal>              goal,
                       std::shared_ptr<const SimulationDomain>              domain,
                       std::span<const std::shared_ptr<SimulationModifier>> modifiers,
                       QObject*                                             parent = nullptr);
    /// Abandons the pending flights; emits nothing (see the class comment).
    ~OptimizationWorker() override;

    OptimizationWorker(const OptimizationWorker&)            = delete;
    OptimizationWorker& operator=(const OptimizationWorker&) = delete;
    OptimizationWorker(OptimizationWorker&&)                 = delete;
    OptimizationWorker& operator=(OptimizationWorker&&)      = delete;

    /// The least time between two hand-overs (kPurgeInterval by default; 0 in the tests: a
    /// hand-over at the end of every turn that queued something).
    void setPurgeInterval(std::chrono::milliseconds interval) noexcept;
    [[nodiscard]] std::chrono::milliseconds purgeInterval() const noexcept
    {
        return m_purgeInterval;
    }

    /// Starts the optimization (Java's run(), with the dialog's initialize() of the modifiers):
    /// each modifier initializes @p simulation, the base is frozen (a
    /// duplicateForIndependentSimulation() of @p simulation; see the class comment), the optimizer
    /// starts at the modifiers' current scaled values in the base, and the first turn comes in the
    /// event loop. A current value that cannot be read ends the run at once: done() with its
    /// Error, in the next turn. @p simulation is not used after start() returns.
    /// @throws BugError when the worker was started already, or a modifier cannot initialize
    ///         @p simulation (OpenRocket: a BugException of its dialog); nothing is started then
    void start(Simulation& simulation);

    /// Stops the optimization (Java: the worker thread interrupted): the optimizer stops where it
    /// is, the pending flights are abandoned, and done() comes in the next turn of the event loop
    /// (with the Error of a run that had failed already, else none). Nothing when the worker does
    /// not run. As the hand-overs come at the end of a turn, never inside the optimizer's
    /// advance(), a receiver's stop() always comes between two advance() calls (the core also
    /// takes a stop from inside the controller's stepTaken(), which the worker does not need).
    void stop();

    /// Whether the optimization runs: from start() until done() is emitted.
    [[nodiscard]] bool isRunning() const noexcept { return m_state == State::RUNNING; }

    /// Whether start() was called.
    [[nodiscard]] bool hasStarted() const noexcept { return m_state != State::NOT_STARTED; }

    /// The optimizer of the run (its status, steps, evaluations, optimum); null before start().
    [[nodiscard]] const FunctionOptimizer* optimizer() const noexcept { return m_optimizer.get(); }

    /// The frozen base every evaluation copies; null before start().
    [[nodiscard]] const Simulation* baseSimulation() const noexcept { return m_base.get(); }

    /// The modifiers, in the order of the coordinates.
    [[nodiscard]] const std::vector<std::shared_ptr<SimulationModifier>>& modifiers() const noexcept
    {
        return m_modifiers;
    }

    /// The jobs of the flights submitted and not ended, in the order of the points.
    [[nodiscard]] std::vector<SimulationExecutor::JobId> pendingFlights() const;

Q_SIGNALS:
    /// The evaluations since the last hand-over, in order (Java: functionEvaluated(), with a
    /// List<FunctionEvaluationData>): never empty.
    void functionEvaluated(const std::vector<QtRocket::FunctionEvaluationData>& data);
    /// The steps since the last hand-over, in order (Java: optimizationStepTaken()): never
    /// empty; after the evaluations of the same hand-over.
    void optimizationStepTaken(const std::vector<QtRocket::OptimizationStepData>& data);
    /// The optimization has ended, every evaluation and step handed over: with the Error that
    /// failed it, or none for an end, a stop or a defect (Java: done(OptimizationException)).
    /// Emitted once, after which isRunning() is false.
    void done(const std::optional<QtRocket::Error>& error);

private:
    /// Where the worker is.
    enum class State
    {
        NOT_STARTED,  ///< before start()
        RUNNING,      ///< from start() until done()
        DONE,         ///< done() was emitted (or is being emitted)
    };

    /// A point the optimizer waits for, and its evaluation.
    struct Evaluation
    {
        explicit Evaluation(OptimizationPoint at) : point(std::move(at)) { }

        OptimizationPoint point;
        /// prepare()'s copy, once prepared.
        std::optional<RocketOptimizationFunction::PreparedPoint> prepared;
        /// prepare()'s Error, when the point could not be prepared.
        std::optional<Error> error;
        /// The flight of a point that needs one, once submitted.
        std::shared_ptr<SimulationRun> run;
        /// The flight's job, until its finished() came.
        SimulationExecutor::JobId job{SimulationExecutor::kNoJob};
        /// Whether the flight's finished() came.
        bool flown{false};
        /// The exception that ended the flight (SimulationExecutor::Callbacks::finished).
        std::exception_ptr exception;
    };

    /// OptimizationController: queues @p step; whether to go on (the step size limit).
    [[nodiscard]] bool stepTaken(const OptimizationStepData& step) override;
    /// RocketOptimizationListener: queues @p data.
    void evaluated(const FunctionEvaluationData& data) override;

    /// A hand-over is due when the last one is purgeInterval() ago, or there was none (Java's
    /// publish()).
    void notePublished();
    /// A turn of the event loop: work(), then conclude().
    void turn();
    /// The turn's work: the values that can be supplied in order, the next advance() once a batch
    /// is supplied, the next preparation.
    void work();
    /// After the work of a turn (or a flight's end): the end, a hand-over that is due, the next
    /// turn when there is something to do now.
    void conclude();
    /// Makes the batch of the optimizer's needed points.
    void startBatch();
    /// Prepares the batch's next point, and submits its flight when it needs one (nothing while
    /// kFlightsPerThread times the executor's threads are submitted).
    void prepareNext();
    /// Submits the flight of the batch's evaluation @p index, whose prepared copy is @p prepared.
    void submitFlight(std::size_t index, const Simulation& prepared);
    /// Supplies the values of the batch's evaluations, in order, as far as they are known; ends
    /// the optimizer on an Error (stop() for a cancel, fail() otherwise).
    void supplyReady();
    /// The value of @p evaluation, which can be supplied (canSupplyNext()): prepare()'s Error,
    /// finish() of the prepared point, or of its flight.
    /// @throws the exception that ended the flight (a defect)
    [[nodiscard]] Result<double> valueOf(const Evaluation& evaluation) const;
    /// The executor's finished() of the flight @p run of the batch's evaluation @p index.
    void flightFinished(std::size_t index, const SimulationRun* run,
                        const std::exception_ptr& exception);
    /// Whether the batch's next evaluation to supply can be supplied now.
    [[nodiscard]] bool canSupplyNext() const;
    /// Whether the batch's next point can be prepared now.
    [[nodiscard]] bool canPrepareNext() const;
    /// The number of flights submitted and not ended.
    [[nodiscard]] std::size_t flightsPending() const;
    /// Whether the run has ended (the optimizer, or the start's error).
    [[nodiscard]] bool hasEnded() const;
    /// Stops the optimizer and abandons the pending flights (stop(), a defect).
    void halt();
    /// Abandons the pending flights and forgets the batch.
    void dropBatch();
    /// The end: the hand-over of what is queued, done(), the defect reported.
    void end();
    /// Emits what is queued (functionEvaluated(), then optimizationStepTaken()). False when the
    /// worker was destroyed meanwhile.
    [[nodiscard]] bool handOver();

    SimulationExecutor*                              m_executor;
    const QObject*                                   m_window;
    std::shared_ptr<const OptimizableParameter>      m_parameter;
    std::shared_ptr<const OptimizationGoal>          m_goal;
    std::shared_ptr<const SimulationDomain>          m_domain;
    std::vector<std::shared_ptr<SimulationModifier>> m_modifiers;

    State m_state{State::NOT_STARTED};
    /// The frozen base (start()); the function refers to it.
    std::unique_ptr<Simulation>                 m_base;
    std::unique_ptr<RocketOptimizationFunction> m_function;
    std::unique_ptr<FunctionOptimizer>          m_optimizer;
    /// The current initial point's Error, which ends the run.
    std::optional<Error> m_startError;
    /// A defect that ended the run, reported after done().
    std::exception_ptr m_failure;

    /// The points the optimizer waits for, in its order; empty between batches.
    std::vector<Evaluation> m_batch;
    /// How many of the batch are prepared, and how many supplied.
    std::size_t m_prepared{0};
    std::size_t m_supplied{0};

    /// The queues of the hand-over.
    std::vector<FunctionEvaluationData> m_evaluationQueue;
    std::vector<OptimizationStepData>   m_stepQueue;
    std::chrono::milliseconds           m_purgeInterval{kPurgeInterval};
    /// The time of the last hand-over that was made due; none before the first.
    std::optional<std::chrono::steady_clock::time_point> m_lastPurge;
    bool                                                 m_handOverDue{false};

    /// The turns (a zero-time single-shot timer; declared last: it goes first).
    QTimer m_turn;
};

}  // namespace QtRocket::Gui
