#pragma once

#include <optional>
#include <vector>

#include "QtRocket/optimization/OptimizationCache.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class OptimizationController;

/// A function optimizer as a resumable state machine (OpenRocket's
/// optimization/general/FunctionOptimizer, implemented by MultidirectionalSearchOptimizer and
/// GoldenSectionSearchOptimizer). Java's optimize() runs the whole optimization on its own thread
/// and blocks in its cache's waitFor() until another thread has evaluated the points it needs.
/// Here the optimizer runs on the caller's thread in slices: advance() goes on until it needs the
/// value of a point that has none (status() WAITING; neededPoints() lists them, in Java's queue
/// order) or until it ends; the caller evaluates those points, however it likes (inline, or as
/// flights on an executor, in parallel), supplies each value (supplyValue()) and calls advance()
/// again. The path is the one Java's optimizer takes, step for step and point for point.
///
/// The run: start() once, then advance() until the status is FINISHED, STOPPED or FAILED:
///   optimizer.start(initial);
///   while (optimizer.advance(controller) == FunctionOptimizer::Status::WAITING)
///       for (const OptimizationPoint& point : optimizer.neededPoints())
///           optimizer.supplyValue(point, value at point);   // or stop(), or fail(error)
/// SynchronousOptimizationDriver does this with an OptimizationFunction. Each optimizer object
/// runs once (OpenRocket's OptimizationWorker makes a new optimizer and cache for every run).
///
/// Lazy and deterministic evaluation (unnumbered fixes by design of two OpenRocket bugs: its
/// evaluation count depends on timing, and every run leaks an idle executor thread that also
/// evaluates queued points after the optimization ended): only the points Java's optimizer waits
/// for are ever needed, in Java's queue order (OptimizationCache); a guess the golden section
/// search aborts and the points the multidirectional search queues after its last step are never
/// evaluated. So OpenRocket's dialog counts 15 or 16 evaluations for the golden section search of
/// a quadratic, as its threads go, where QtRocket always counts the 14 the search waits for.
///
/// Stopping: stop() ends the optimizer where it is (Java: the worker thread is interrupted, which
/// ends optimize() with an InterruptedException caught by the optimizer). The controller may call
/// stop() or fail() from stepTaken() (run 3's dialog worker is the controller): as Java, which
/// checks Thread.interrupted() right after the controller's call, the step is then the run's last,
/// and advance() returns STOPPED or FAILED once stepTaken() has returned. OpenRocket bug 161
/// (its core part): Java's optimizers then log the value at their optimum point through the
/// cache's getValue(), which throws an IllegalStateException when that point was never evaluated
/// (a stop during the first evaluations: "Point[0.0] is not in function cache." for the golden
/// section search), and OpenRocket shows its bug report dialog. Here stopping reads no value, and
/// optimumValue() has none for a point never evaluated.
///
/// Errors: fail() ends the optimizer with the Error that prevents it from going on (Java's
/// OptimizationException out of the function: OpenRocket's dialog shows "The optimization failed
/// to run:" with its message); an optimizer's own failure (the golden section search's "Unable to
/// compute initial function values") ends it the same way. No exception crosses advance() but a
/// BugError (a broken invariant, or the controller's own).
///
/// Deviations from OpenRocket: Java's optimizers take their cache from outside (a constructor
/// argument, getFunctionCache() and setFunctionCache(), which must be a ParallelFunctionCache);
/// here every optimizer owns the OptimizationCache of its run (cache()). Java's
/// getOptimumPoint() and getOptimumValue() throw an IllegalStateException before optimize() (the
/// multidirectional search) or give null and NaN (the golden section search); here both give no
/// value. Java's IllegalArgumentException and IllegalStateException are BugErrors.
///
/// Not thread-safe: one thread drives an optimizer (the GUI thread in the dialog).
class FunctionOptimizer
{
public:
    /// Where an optimizer is in its run.
    enum class Status
    {
        NOT_STARTED,  ///< start() was not called yet
        RUNNING,      ///< started: advance() goes on
        WAITING,      ///< advance() waits for the values of neededPoints()
        FINISHED,     ///< the controller ended the optimization (Java: optimize() returned)
        STOPPED,      ///< stop() ended it (Java: the thread was interrupted)
        FAILED,       ///< ended with error() (Java: optimize() threw an OptimizationException)
    };

    virtual ~FunctionOptimizer() = default;

    FunctionOptimizer(const FunctionOptimizer&)            = delete;
    FunctionOptimizer(FunctionOptimizer&&)                 = delete;
    FunctionOptimizer& operator=(const FunctionOptimizer&) = delete;
    FunctionOptimizer& operator=(FunctionOptimizer&&)      = delete;

    /// Starts the optimization at @p initial (Java's optimize(initial, control) up to its first
    /// step): the status becomes RUNNING, and advance() runs it.
    /// @throws BugError when the optimizer was started (or stopped) already, or when @p initial
    ///         has a dimension the optimizer does not support (Java: IllegalArgumentException)
    void start(const OptimizationPoint& initial);

    /// Runs the optimization on: until it needs values it does not have (WAITING, with
    /// neededPoints()), or until it ends (FINISHED when @p controller says so after a step,
    /// FAILED on the optimizer's own error). @p controller hears every step taken (stepTaken()),
    /// on this thread, during this call. While values are still missing it does nothing and
    /// returns WAITING; once the optimizer has ended it does nothing and returns its status.
    /// @return the status after the call
    /// @throws BugError when the optimizer was not started, or from @p controller
    Status advance(OptimizationController& controller);

    /// Where the run is.
    [[nodiscard]] Status status() const noexcept { return m_status; }

    /// The points whose values the optimizer waits for, in the order OpenRocket's single
    /// evaluation thread evaluates them: what to evaluate before the next advance(). Empty unless
    /// the status is WAITING (and once each has its value).
    [[nodiscard]] std::vector<OptimizationPoint> neededPoints() const;

    /// Supplies the function's @p value at @p point, one of neededPoints() (with exactly its
    /// coordinates). The values may come in any order; OpenRocket's evaluation order is that of
    /// neededPoints(), which cache().evaluations() then records.
    /// @throws BugError when the status is not WAITING or @p point is not needed
    void supplyValue(const OptimizationPoint& point, double value);

    /// Ends the optimization where it is (Java's interrupt): the status becomes STOPPED, no value
    /// is read (OpenRocket bug 161, see the class comment) and no point will be needed. Nothing
    /// happens once the optimizer has ended; before start(), the optimizer can no longer start.
    /// Called from the controller's stepTaken() during advance(), it takes effect when stepTaken()
    /// returns: the step heard is the last, and advance() returns STOPPED (Java: the interrupt
    /// seen right after the controller's call ends the run as the controller's false would).
    void stop();

    /// Ends the optimization with @p error (Java: the function's OptimizationException out of
    /// optimize()): the status becomes FAILED and error() holds it. Called from the controller's
    /// stepTaken() during advance(), it takes effect as stop() does there: advance() returns
    /// FAILED.
    /// @throws BugError unless the status is RUNNING or WAITING, or when stop() or fail() was
    ///         called already during the same controller call
    void fail(Error error);

    /// The error the optimization FAILED with.
    [[nodiscard]] const std::optional<Error>& error() const noexcept { return m_error; }

    /// The optimum point found so far (Java's getOptimumPoint()): the multidirectional search's
    /// best simplex point, the golden section search's current point; none before start().
    [[nodiscard]] virtual std::optional<OptimizationPoint> optimumPoint() const = 0;

    /// The function's value at optimumPoint() (Java's getOptimumValue(), through the cache):
    /// Double.MAX_VALUE for a point outside the unit cube; none before start() or when that point
    /// was never evaluated (Java: IllegalStateException, OpenRocket bug 161).
    [[nodiscard]] std::optional<double> optimumValue() const;

    /// The number of steps taken: the calls of the controller.
    [[nodiscard]] int stepCount() const noexcept { return m_stepCount; }

    /// The last step taken; none before the first.
    [[nodiscard]] const std::optional<OptimizationStepData>& lastStep() const noexcept
    {
        return m_lastStep;
    }

    /// The function values of the run: every evaluation in order (evaluations()), the queued
    /// points never evaluated (queuedPoints()).
    [[nodiscard]] const OptimizationCache& cache() const noexcept { return m_cache; }

protected:
    FunctionOptimizer() = default;

    /// The run's cache, for the algorithm.
    [[nodiscard]] OptimizationCache& mutableCache() noexcept { return m_cache; }

    /// Records @p step and asks @p controller whether to go on: false when the controller says
    /// so, or when it called stop() or fail() during its stepTaken() (the algorithm then ends as
    /// after the controller's false, and advance() applies the stop or the failure).
    [[nodiscard]] bool takeStep(OptimizationController& controller, OptimizationStepData step);

    /// Records @p error for the algorithm's own failure; returns FAILED for resume().
    [[nodiscard]] Status failWith(Error error);

private:
    // The algorithm's part, which only this class calls (the overrides stay private).

    /// Sets the algorithm up at @p initial (start()).
    /// @throws BugError for a dimension the algorithm does not support
    virtual void begin(const OptimizationPoint& initial) = 0;

    /// Runs the algorithm on from where it stopped: returns WAITING when the cache waits for
    /// values (OptimizationCache::waitFor() returned false), FINISHED when @p controller ended
    /// the optimization, or failWith()'s FAILED on the algorithm's own error.
    virtual Status resume(OptimizationController& controller) = 0;

    /// What the algorithm does when stopped (Java's code after its interrupted loop, without the
    /// value it logs: the golden section search aborts its outstanding guesses).
    virtual void stopped() = 0;

    /// Ends the run as stopped (stop()).
    void endStopped();

    /// Ends the run as failed with @p error (fail()).
    void endFailed(Error error);

    OptimizationCache    m_cache;
    Status               m_status = Status::NOT_STARTED;
    std::optional<Error> m_error;
    /// Whether advance() runs: a stop() or fail() then comes from the controller's stepTaken().
    bool m_advancing = false;
    /// A stop() during advance(), applied when it returns.
    bool m_stopRequested = false;
    /// A fail() during advance(), applied when it returns.
    std::optional<Error>                m_requestedError;
    int                                 m_stepCount = 0;
    std::optional<OptimizationStepData> m_lastStep;
};

}  // namespace QtRocket
