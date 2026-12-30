#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>

#include "QtRocket/util/Error.h"

class QWidget;

namespace QtRocket
{
class MonteCarloResult;
class MonteCarloSettings;
class Simulation;
class SimulationRun;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SimulationExecutor;

/// One landing-dispersion (Monte Carlo) analysis run on the services' SimulationExecutor: what
/// OpenRocket's two dialogs that run one do with a SwingWorker each (swing
/// gui/simulation/LandingDispersionDialog.java's AnalysisWorker and
/// gui/dialogs/MonteCarloReportRunDialog.java's). It is the driver that the core's
/// simulation/montecarlo/MonteCarloAnalysis asks for, shared by QtRocket's two
/// (dialogs/simulation/LandingDispersionDialog, dialogs/print/MonteCarloReportRunDialog). It shows
/// nothing and knows no text of the user's language: its owner is told how the analysis goes
/// (Callbacks) and does the rest.
///
/// create() makes the analysis (MonteCarloAnalysis::create(): one template duplicate of the
/// simulation, every sample drawn), and start() runs it: at most
/// MonteCarloAnalysis::maxJobsInFlight(threadCount()) trajectories are submitted at a time
/// (decision O-M7-22), each its job's SimulationRun with a stop source and the listeners of its own
/// (MonteCarloAnalysis::Job::extraListeners()), as a job of the window, never adopted, outside
/// UserPrompts::runSimulations(), and the next one is submitted as one comes back. Every job that
/// comes back is handed to MonteCarloAnalysis::complete(), after the end of the analysis too.
///
/// The owner hears:
/// - progressed(), after each trajectory that counts, the last one included; none after cancel();
/// - ended(), once, as the last thing the driver does, unless it was destroyed before:
///   - SUCCEEDED: with the result (MonteCarloAnalysis::takeResult(), its elapsed time measured from
///     create()), right after the last progressed();
///   - CANCELLED: the owner's cancel(), once every job out has come back;
///   - FAILED: a trajectory that cancelled itself (a listener's or an extension's
///     SimulationCancelledException), with its message, or "CancellationException" for a blank one:
///     what Java shows of the ExecutionException of a CancellationException;
///   - EXCEPTION: an exception that left a trajectory (a defect of the program, an extension or a
///     listener), or one thrown while a trajectory that came back was dealt with (by the analysis
///     that takes it in or gives the result, by the executor that is given the next one, by
///     progressed()), for Guard. What ended() throws, and what progressed() throws after it
///     destroyed the driver, goes to the executor, which reports it: there is no second end.
///   Before a FAILED and an EXCEPTION the driver has abandoned the jobs still out, so that at every
///   ended() none is out (jobsInFlight() is 0).
/// Both come from a callback of the executor, but for a CANCELLED with no job out, which comes from
/// inside cancel(). None comes from inside start(), which throws instead. In a callback of the
/// executor nothing may wait for a run (SimulationExecutor's class comment): no other run dialog is
/// opened there.
///
/// The owner may destroy the driver at any time, in either callback too: the jobs still out are
/// abandoned, and no callback comes any more. So it may capture itself in the callbacks when the
/// driver goes with it.
///
/// Threads: everything on the GUI thread. The trajectories run on the executor's threads, each on a
/// duplicate its job owns: the simulation is read by create() alone, on the GUI thread.
class MonteCarloAnalysisDriver final
{
    /// Lets create() alone make drivers.
    struct Token
    {
        explicit Token() = default;
    };
    /// The analysis, its jobs and the callbacks: shared with the jobs' callbacks, so that it
    /// outlives a driver destroyed in one of its own.
    struct State;

public:
    /// How the analysis ended (see the class comment).
    struct End
    {
        enum class Kind : std::uint8_t
        {
            SUCCEEDED,  ///< every trajectory completed: `result`
            CANCELLED,  ///< cancel()
            FAILED,     ///< a trajectory cancelled itself: `message`
            EXCEPTION,  ///< a defect, of a trajectory or of what is done with one: `exception`
        };

        Kind kind{Kind::CANCELLED};
        /// The result of a SUCCEEDED; null otherwise.
        std::shared_ptr<const MonteCarloResult> result;
        /// Why it FAILED (UTF-8, never blank); empty otherwise.
        std::string message;
        /// The exception of an EXCEPTION; null otherwise.
        std::exception_ptr exception;
    };

    /// What the owner is told (see the class comment). Either may be empty.
    struct Callbacks
    {
        /// So many of the analysis' trajectories (trajectoryCount()) have completed.
        std::function<void(int completed, int total)> progressed;
        std::function<void(const End& end)>           ended;
    };

    /// The analysis of @p simulation with @p settings on @p executor (which outlives the driver),
    /// its trajectories jobs of @p window (the design's; only compared). Nothing is submitted yet.
    /// The failure of MonteCarloAnalysis::create(), unchanged, for a simulation with an extension
    /// that is not safe for an analysis.
    [[nodiscard]] static Result<std::unique_ptr<MonteCarloAnalysisDriver>> create(
        SimulationExecutor& executor, const QWidget* window, const Simulation& simulation,
        const MonteCarloSettings& settings, Callbacks callbacks);

    /// Only for create().
    MonteCarloAnalysisDriver(Token /*token*/, std::shared_ptr<State> state) noexcept;
    /// Abandons the jobs still out; no callback comes any more.
    ~MonteCarloAnalysisDriver();
    MonteCarloAnalysisDriver(const MonteCarloAnalysisDriver&)            = delete;
    MonteCarloAnalysisDriver& operator=(const MonteCarloAnalysisDriver&) = delete;
    MonteCarloAnalysisDriver(MonteCarloAnalysisDriver&&)                 = delete;
    MonteCarloAnalysisDriver& operator=(MonteCarloAnalysisDriver&&)      = delete;

    /// Submits the first trajectories. Nothing for an analysis that was cancelled before. What a
    /// submission throws passes through: the analysis can then never end by itself, and its owner
    /// destroys the driver (the trajectories submitted before are abandoned with it).
    /// @throws BugError when it was started before
    void start();

    /// The user's Cancel: no further trajectory is submitted, and every job out is cancelled
    /// (SimulationExecutor::cancel(): its flight ends after its current step). ended(CANCELLED)
    /// comes once they have all come back, at once when none is out. Nothing for an analysis that
    /// has ended or is being cancelled.
    void cancel();

    /// Whether cancel() was called while the analysis ran.
    [[nodiscard]] bool isCancelling() const noexcept;
    /// How many trajectories are out (submitted and not come back).
    [[nodiscard]] std::size_t jobsInFlight() const noexcept;
    /// How many trajectories have completed and count, of trajectoryCount(): the nominal one and
    /// the settings' run count.
    [[nodiscard]] int completedTrajectories() const noexcept;
    [[nodiscard]] int trajectoryCount() const noexcept;

private:
    /// Submits the next jobs up to the cap.
    static void submitMore(const std::shared_ptr<State>& state);
    /// The job @p index came back with @p run and @p exception: takeBack(), and the end of an
    /// analysis whose trajectory could not be taken back.
    static void trajectoryEnded(const std::shared_ptr<State>& state, int index,
                                const SimulationRun& run, const std::exception_ptr& exception);
    /// Hands the job @p index to the analysis, and tells and does what follows.
    static void takeBack(const std::shared_ptr<State>& state, int index, const SimulationRun& run,
                         const std::exception_ptr& exception);
    /// Tells progressed().
    static void tellProgress(const State& state);
    /// Tells @p end to ended(), once.
    static void end(State& state, const End& end);
    /// The end of an analysis that SUCCEEDED.
    static void succeed(State& state);
    /// The end of an analysis that a trajectory ended.
    static void fail(State& state);
    /// Abandons every job still out.
    static void abandonJobs(State& state);

    std::shared_ptr<State> m_state;
};

}  // namespace QtRocket::Gui
