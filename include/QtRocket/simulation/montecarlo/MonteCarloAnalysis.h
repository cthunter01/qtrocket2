#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class MonteCarloVariationListener;
class Simulation;
class SimulationListener;
class SimulationRun;
class SimulationRunner;

/// One landing-dispersion (Monte Carlo) analysis of a simulation: what OpenRocket's
/// simulation/montecarlo/MonteCarloSimulationRunner.run() does (MonteCarloSimulationRunner.java:
/// 45-137), as a driver without a thread of its own, which hands out the trajectories as jobs and
/// takes back what came of them, so that they run on the threads of whoever drives it: the GUI's
/// util/SimulationExecutor, or the core's SimulationRunner through runOn(). The trajectories are
/// "the nominal run" (index 0: no variation, the master seed as its simulation seed,
/// MonteCarloSample::nominal()) and the dispersed runs 1 to the settings' run count (index n: the
/// run n), getRunCount() + 1 in all (trajectoryCount(), Java's totalTrajectories).
///
/// Made by create(), on the thread that owns the simulation and its rocket (the owning thread),
/// which does all at once what Java does before its first trajectory:
/// - refuses a simulation with an extension that is not safe for an analysis
///   (MonteCarloTrajectory::validateExtensions(): Java's validateExtensions(), whose
///   UnsafeSimulationExtensionException is here the failure INVALID_ARGUMENT with its text);
///   nothing is made then and no extension runs;
/// - takes ONE duplicate of the simulation (Simulation::duplicateForIndependentSimulation()),
///   the template every trajectory is a SimulationRun of, so that the analysis flies the
///   simulation as it was when the analysis was made: the simulation, its rocket and its
///   document may change afterwards (the user's undo, another window) without reaching it;
/// - draws every sample (MonteCarloSampler::drawSamples(), QtRocket's own generator: decision
///   U-M7-2), or takes the GIVEN samples (create() with samples: the golden replays Java's
///   recorded samples through the very same code; only the samples differ).
/// From then on the analysis owns everything it reads: the template, the samples, the results.
///
/// The work, on the owning thread:
/// - nextJob() hands out the next trajectory, the nominal run first and then the runs in order,
///   as a Job: its index, its sample, a SimulationRun of the template whose duplicate's options
///   have the sample applied (MonteCarloTrajectory::applySampledOptions()), and a fresh
///   MonteCarloVariationListener of the sample, its one extra listener (Job::extraListeners()).
///   The driver runs the run (on any thread) with those listeners and never adopts it: the
///   simulation the analysis was made from never sees its trajectories.
/// - complete() takes back a job whose run has ended: it keeps the trajectory's result
///   (MonteCarloTrajectory::extractRunResult() of the run's flight data, with its failure,
///   MonteCarloTrajectory::failureMessageOf()) and nothing else of the run, whose flight data go
///   with it when the driver drops it. A trajectory may complete in any order; the results are
///   kept by index.
/// - cancel() ends the analysis (Java: the worker's cancel, "Landing-dispersion analysis was
///   cancelled").
///
/// The endings (getState(): RUNNING until one of these):
/// - SUCCEEDED: every trajectory completed (a trajectory that FAILED among them, see below):
///   result() gives the MonteCarloResult, the runs in run order whatever the completion order
///   (or takeResult(), which moves it out instead of copying it).
/// - CANCELLED: cancel(), or a trajectory that ended CANCELLED (its stop requested by someone
///   else: a window that closes, a runner destroyed; or a listener's or an extension's
///   SimulationCancelledException): Java's CancellationException, which cancels the whole
///   analysis. getCancellation() is the Error (CANCELLED) with Java's text: "Landing-dispersion
///   analysis was cancelled" for cancel(), the run's own for a trajectory.
/// - FAILED: a trajectory that ended EXCEPTION (a BugError of the program, of an extension or a
///   listener: Java's RuntimeException, which leaves the runner and fails the whole analysis), or
///   whose job reported an exception that left SimulationRun::run() itself: getException() holds
///   it, for the driver to rethrow or report (the GUI through Guard::failureOf()). As in Java the
///   first one wins: once the analysis has ended, complete() drops what the other jobs bring.
/// A trajectory that FAILED (any Error of its run: Java's SimulationException, and QtRocket's
/// own refusals of an input that is not finite or out of its range, or of launch conditions the
/// atmosphere refuses) is that trajectory's failure only, as Java's: its result has the failure
/// (and whatever its partial flight data give), the analysis goes on. Deviation: an atmosphere
/// that refuses the launch conditions throws an IllegalArgumentException in Java, which fails
/// the whole analysis there (decision D-MC-8).
/// Once the analysis has ended, nextJob() hands out nothing; the jobs still out are the driver's
/// to cancel (they are of no use any more), and their complete() (if the driver waits for them)
/// only counts them back. jobsInFlight() counts the jobs handed out and not completed.
///
/// THE DRIVER (decisions O-M7-2 and O-M7-22): a thin loop on the owning thread that keeps at
/// most maxJobsInFlight(threads) jobs out (a few times as many as run at once: a cancel then has
/// little to drop, and the jobs of others wait behind few) and hands out the next as one
/// completes. runOn() is that loop on the core's SimulationRunner, synchronous, for the core's
/// tests and goldens. The GUI's (run 4), with util/SimulationExecutor, whose callbacks come on
/// the GUI thread:
///     void submitMore() {
///         const std::size_t cap = MonteCarloAnalysis::maxJobsInFlight(executor.threadCount());
///         while (analysis.jobsInFlight() < cap) {
///             std::optional<MonteCarloAnalysis::Job> job = analysis.nextJob();
///             if (!job) { break; }
///             jobIds.push_back(executor.submit(window, job->run, nullptr, job->extraListeners(),
///                 std::stop_source(), {.progressed = {}, .finished =
///                     [this, index = job->index, run = job->run](const std::exception_ptr& e) {
///                         const bool wasRunning = !analysis.isFinished();
///                         analysis.complete(index, *run, e);
///                         // progress: completedTrajectories() of trajectoryCount()
///                         if (!analysis.isFinished()) { submitMore(); return; }
///                         if (!wasRunning) { return; }  // a job after the end: counted back
///                         // The end, once: SUCCEEDED: takeResult(elapsed); CANCELLED: close;
///                         // FAILED: cancel the other jobs and report getException() through
///                         // Guard::failureOf()
///                     }}));
///         }
///     }
/// with cancel() and a cancel (or an abandon) of the jobs still out for the dialog's Cancel. The
/// end is handled where it happens, once: in the callback whose complete() ended the analysis
/// (wasRunning), or by the caller of cancel(); every job still out comes back later through its
/// finished() (cancelled) and is only counted back, jobsInFlight() reaching 0 with the last one
/// (Java's shutdownNow() drops them silently). The runs are never adopted, and run outside
/// UserPrompts::runSimulations().
///
/// Threads: the analysis belongs to the owning thread: every member function is called there.
/// A job's run and listener are the driver's to run on a worker from nextJob() to complete();
/// the analysis does not touch them in between (it keeps only the run's address, to check
/// complete()'s argument), and they share nothing with the analysis but the immutable sample
/// they hold copies of. The template shares the preference store with the simulation it was
/// made from (see Simulation::duplicateForIndependentSimulation()): the store must outlive the
/// analysis and every run it handed out.
///
/// Deviations from OpenRocket:
/// - Java's run() is a blocking call that runs the nominal trajectory on the calling thread
///   first, then the others on a pool of the settings' thread count; here the nominal run is a
///   job like the others (handed out first), and the threads are the driver's (the settings
///   have no thread count: MonteCarloSettings). Java draws the same samples on any number of
///   threads (its test allows 0.5 m between the landing points of a turbulent descent); here
///   the trajectories are the same to the last bit on any number of threads
///   (MonteCarloAnalysisThreading.ResultsAreIndependentOfThreadCount).
/// - Java duplicates the live simulation for each trajectory (on the worker threads, while its
///   modal dialog keeps the user from changing it); here one template is taken when the
///   analysis is made.
/// - Java throws (UnsafeSimulationExtensionException, CancellationException, the
///   RuntimeException of a trajectory); here create() and runOn() return the refusal and the
///   cancellation as failures, and runOn() rethrows the exception of a FAILED analysis.
/// - The progress (completedTrajectories() of trajectoryCount()) counts the trajectories in the
///   order they complete; Java reports 1 after its nominal run and then one more per run.
///
/// Movable, not copyable.
class MonteCarloAnalysis
{
public:
    /// How the analysis stands (see the class comment).
    enum class State
    {
        RUNNING,    ///< handing out and taking back trajectories
        SUCCEEDED,  ///< every trajectory completed: result()
        CANCELLED,  ///< cancelled: getCancellation()
        FAILED,     ///< an exception ended it: getException()
    };

    /// One trajectory handed out by nextJob(): what the driver runs.
    struct Job
    {
        /// Which trajectory: 0 for the nominal run, n for the run n. complete() takes it back.
        int index{0};
        /// The trajectory's sample (MonteCarloSample::nominal() of the master seed for index 0).
        MonteCarloSample sample;
        /// The run of a duplicate of the template, the sample's options applied: run it once,
        /// with extraListeners(), and never adopt it.
        std::shared_ptr<SimulationRun> run;
        /// The trajectory's fresh variation listener (one job's only).
        std::shared_ptr<MonteCarloVariationListener> listener;

        /// The extra listeners to run the run with: the variation listener alone (Java:
        /// simulate(new MonteCarloVariationListener(sample), InterruptListener.INSTANCE); the
        /// SimulationRun adds the InterruptListener of its stop after them).
        [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> extraListeners() const;
    };

    /// Receives the progress after each trajectory that completed and counts
    /// (completedTrajectories() of trajectoryCount()), on the owning thread (Java's
    /// MonteCarloProgressListener). It may call cancel().
    using ProgressCallback = std::function<void(int completedTrajectories, int totalTrajectories)>;

    /// How many jobs a driver keeps out per thread at most (decision O-M7-22).
    static constexpr std::size_t kJobsPerThread = 8;

    /// The text of getCancellation() after cancel() (Java's CancellationException).
    static constexpr std::string_view kCancelledMessage =
        "Landing-dispersion analysis was cancelled";

    /// An analysis of @p simulation with @p settings, its samples drawn
    /// (MonteCarloSampler::drawSamples()); on the owning thread. The failure INVALID_ARGUMENT
    /// (MonteCarloTrajectory::validateExtensions()'s text) when an extension of @p simulation is
    /// not safe for an analysis.
    [[nodiscard]] static Result<MonteCarloAnalysis> create(const Simulation&         simulation,
                                                           const MonteCarloSettings& settings);

    /// An analysis of @p simulation with @p settings that flies the runs of @p samples (run n at
    /// index n - 1): the given samples in place of drawn ones. The same refusal as create().
    /// @throws BugError when @p samples are not getRunCount() samples numbered 1 to
    ///         getRunCount() in order
    [[nodiscard]] static Result<MonteCarloAnalysis> create(const Simulation&             simulation,
                                                           const MonteCarloSettings&     settings,
                                                           std::vector<MonteCarloSample> samples);

    MonteCarloAnalysis(const MonteCarloAnalysis&)            = delete;
    MonteCarloAnalysis& operator=(const MonteCarloAnalysis&) = delete;
    MonteCarloAnalysis(MonteCarloAnalysis&&) noexcept;
    MonteCarloAnalysis& operator=(MonteCarloAnalysis&&) noexcept;
    ~MonteCarloAnalysis();

    /// The most jobs a driver whose executor runs @p threadCount at once keeps out:
    /// @p threadCount * kJobsPerThread, at least kJobsPerThread.
    [[nodiscard]] static std::size_t maxJobsInFlight(std::size_t threadCount) noexcept;

    /// The settings the analysis runs with.
    [[nodiscard]] const MonteCarloSettings& getSettings() const noexcept { return m_settings; }

    /// The samples of the dispersed runs, run n at index n - 1 (drawn or given).
    [[nodiscard]] const std::vector<MonteCarloSample>& getSamples() const noexcept
    {
        return m_samples;
    }

    /// How many trajectories the analysis flies: the nominal run and getRunCount() runs.
    [[nodiscard]] int trajectoryCount() const noexcept;

    /// How many trajectories have completed and count (a FAILED one included); a CANCELLED or
    /// EXCEPTION run, and every completion after the end, do not count.
    [[nodiscard]] int completedTrajectories() const noexcept { return m_completed; }

    /// How many jobs nextJob() handed out that complete() has not taken back.
    [[nodiscard]] std::size_t jobsInFlight() const noexcept { return m_jobsInFlight; }

    /// Whether nextJob() would hand out a job: the analysis runs and has a trajectory left.
    [[nodiscard]] bool hasNextJob() const noexcept;

    /// How the analysis stands.
    [[nodiscard]] State getState() const noexcept { return m_state; }

    /// Whether the analysis has ended (any state but RUNNING).
    [[nodiscard]] bool isFinished() const noexcept { return m_state != State::RUNNING; }

    /// Why the analysis was CANCELLED (ErrorCode::CANCELLED and Java's text); nullopt otherwise.
    [[nodiscard]] const std::optional<Error>& getCancellation() const noexcept
    {
        return m_cancellation;
    }

    /// The exception that ended a FAILED analysis; null otherwise.
    [[nodiscard]] const std::exception_ptr& getException() const noexcept { return m_exception; }

    /// The next trajectory as a job (see the class comment); nullopt when the analysis has ended
    /// or has handed out every trajectory. Makes the job's run (a duplicate of the template) on
    /// the owning thread.
    [[nodiscard]] std::optional<Job> nextJob();

    /// Takes back the job @p index, whose run @p run has ended (the run of the job nextJob()
    /// handed out with that index, on the owning thread once the driver has it back), with
    /// @p jobException, the exception the driver's executor reported for the job (the core
    /// runner's news, the GUI executor's finished(); null for none). While the analysis runs:
    /// - SUCCEEDED or FAILED: the trajectory's result is kept (see the class comment); the
    ///   analysis SUCCEEDED with the last trajectory;
    /// - CANCELLED: the analysis is CANCELLED with the run's Error;
    /// - EXCEPTION: the analysis FAILED with the run's exception;
    /// - NOT_RUN with @p jobException (an exception that left SimulationRun::run() itself): the
    ///   analysis FAILED with it.
    /// After the end the job is only counted back.
    /// @throws BugError when @p index is not a job in flight, when @p run is not its run, or when
    ///         @p run has not run and there is no @p jobException
    void complete(int index, const SimulationRun& run,
                  const std::exception_ptr& jobException = nullptr);

    /// Cancels the analysis: CANCELLED with kCancelledMessage, unless it has ended already. The
    /// jobs still out are the driver's to cancel.
    void cancel();

    /// The analysis' result, which took @p elapsedMillis ms (the driver measures it, Java from
    /// before its nominal run to the end): the settings, the nominal run's result and the runs'
    /// in run order.
    /// @throws BugError when the analysis has not SUCCEEDED, or its result was taken
    [[nodiscard]] MonteCarloResult result(std::int64_t elapsedMillis) const;

    /// result(), with the trajectories' results moved out of the analysis instead of copied
    /// (Java's List.copyOf() copies only references; a copy would hold up to
    /// MonteCarloSettings::kMaxRunCount runs twice): afterwards the analysis holds no result,
    /// and result() and takeResult() throw. runOn() returns it; the GUI's driver takes it so too.
    /// @throws BugError when the analysis has not SUCCEEDED, or its result was taken
    [[nodiscard]] MonteCarloResult takeResult(std::int64_t elapsedMillis);

    /// Runs the whole analysis on @p runner, on the owning thread (the runner's), and returns
    /// when it has ended and every job it submitted has ended: the driver of the class comment,
    /// with at most maxJobsInFlight(runner.getThreadCount()) jobs submitted, the runner polled
    /// in a loop (with a pause of a millisecond after a poll that brings no ended job), and
    /// @p progress called after each trajectory that counts (Java's run(simulation, settings,
    /// progressListener)). When the analysis is cancelled (by @p progress) or fails, its jobs
    /// on the runner are cancelled and waited for. Returns the result (takeResult(), its elapsed
    /// time measured from the call), or the cancellation (getCancellation()); rethrows the
    /// exception of a FAILED analysis (Java: the RuntimeException of a trajectory). An exception of
    /// @p progress cancels the analysis and its jobs, which are waited for, and passes on.
    /// The runner must have no other job (runOn() reads every news of the runner).
    /// @throws BugError when the analysis has handed out a job before, or @p runner has a job
    [[nodiscard]] Result<MonteCarloResult> runOn(SimulationRunner&       runner,
                                                 const ProgressCallback& progress = {});

private:
    /// Where a trajectory is.
    enum class TrajectoryState : std::uint8_t
    {
        WAITING,    ///< not handed out yet
        IN_FLIGHT,  ///< handed out by nextJob(), not taken back
        DONE,       ///< taken back by complete()
    };

    MonteCarloAnalysis(MonteCarloSettings settings, std::unique_ptr<Simulation> source,
                       std::vector<MonteCarloSample> samples);

    /// The sample of the trajectory @p index.
    [[nodiscard]] const MonteCarloSample& sampleOf(int index) const;

    /// The result of the trajectory @p slot (its index), which has completed and counted.
    [[nodiscard]] const MonteCarloRunResult& resultOf(std::size_t slot) const;

    /// @throws BugError unless the analysis SUCCEEDED and its result was not taken
    void checkResultAvailable() const;

    /// Keeps @p result as the trajectory @p index's; SUCCEEDED with the last one.
    void record(int index, MonteCarloRunResult result);

    MonteCarloSettings m_settings;
    /// The template: the duplicate of the simulation every trajectory's run duplicates.
    std::unique_ptr<Simulation>   m_source;
    MonteCarloSample              m_nominal;
    std::vector<MonteCarloSample> m_samples;
    /// By index: where each trajectory is, the address of its run while it is in flight (only
    /// compared, never followed), and its result once it completed and counted.
    std::vector<TrajectoryState>                    m_trajectories;
    std::vector<const SimulationRun*>               m_runs;
    std::vector<std::optional<MonteCarloRunResult>> m_results;
    int                                             m_nextIndex{0};
    int                                             m_completed{0};
    std::size_t                                     m_jobsInFlight{0};
    State                                           m_state{State::RUNNING};
    std::optional<Error>                            m_cancellation;
    std::exception_ptr                              m_exception;
    /// Whether takeResult() has moved the results out.
    bool m_resultTaken{false};
};

/// The constant's name, e.g. "CANCELLED".
[[nodiscard]] std::string_view name(MonteCarloAnalysis::State state) noexcept;

}  // namespace QtRocket
