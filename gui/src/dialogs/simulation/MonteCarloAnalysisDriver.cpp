#include "QtRocket/gui/dialogs/simulation/MonteCarloAnalysisDriver.h"

#include <chrono>
#include <cstddef>
#include <exception>
#include <expected>
#include <map>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>

#include <QPointer>
#include <QWidget>

#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

struct MonteCarloAnalysisDriver::State
{
    State(SimulationExecutor& runsOn, const QWidget* jobsWindow, MonteCarloAnalysis made,
          std::chrono::steady_clock::time_point begun, Callbacks tells)
      : executor(&runsOn),
        window(jobsWindow),
        analysis(std::move(made)),
        begin(begun),
        callbacks(std::move(tells))
    {
    }

    SimulationExecutor*                   executor;
    QPointer<const QWidget>               window;
    MonteCarloAnalysis                    analysis;
    std::chrono::steady_clock::time_point begin;
    Callbacks                             callbacks;
    /// The jobs out, by trajectory index: those the executor was given. (The analysis counts
    /// those it handed out, also one the executor refused.)
    std::map<int, SimulationExecutor::JobId> jobs;
    bool                                     started{false};
    /// The owner's cancel(): the end comes once every job has come back.
    bool cancelling{false};
    /// ended() was told, or the driver destroyed: nothing is told any more.
    bool over{false};
};

Result<std::unique_ptr<MonteCarloAnalysisDriver>> MonteCarloAnalysisDriver::create(
    SimulationExecutor& executor, const QWidget* window, const Simulation& simulation,
    const MonteCarloSettings& settings, Callbacks callbacks)
{
    // Java's elapsed time runs from before its nominal run: here from before the template and the
    // samples are made.
    const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(simulation, settings);
    if (!analysis.has_value())
    {
        return std::unexpected(std::move(analysis.error()));
    }
    return std::make_unique<MonteCarloAnalysisDriver>(
        Token{}, std::make_shared<State>(executor, window, std::move(*analysis), begin,
                                         std::move(callbacks)));
}

MonteCarloAnalysisDriver::MonteCarloAnalysisDriver(Token /*token*/,
                                                   std::shared_ptr<State> state) noexcept
  : m_state(std::move(state))
{
}

MonteCarloAnalysisDriver::~MonteCarloAnalysisDriver()
{
    m_state->over = true;
    abandonJobs(*m_state);
}

void MonteCarloAnalysisDriver::start()
{
    // A copy, as in cancel() and in the jobs' callbacks: the state must outlive what is called
    // here, whatever becomes of the driver.
    const std::shared_ptr<State> state = m_state;
    if (state->started)
    {
        bug("MonteCarloAnalysisDriver::start() of an analysis that was started");
    }
    state->started = true;
    submitMore(state);
}

void MonteCarloAnalysisDriver::cancel()
{
    const std::shared_ptr<State> state = m_state;
    if (state->over || state->cancelling)
    {
        return;
    }
    state->cancelling = true;
    state->analysis.cancel();
    // Every job still out comes back through its finished() (cancelled).
    for (const auto& [index, job] : state->jobs)
    {
        state->executor->cancel(job);
    }
    if (state->jobs.empty())
    {
        end(*state,
            {.kind = End::Kind::CANCELLED, .result = nullptr, .message = {}, .exception = nullptr});
    }
}

bool MonteCarloAnalysisDriver::isCancelling() const noexcept
{
    return m_state->cancelling;
}

std::size_t MonteCarloAnalysisDriver::jobsInFlight() const noexcept
{
    return m_state->jobs.size();
}

int MonteCarloAnalysisDriver::completedTrajectories() const noexcept
{
    return m_state->analysis.completedTrajectories();
}

int MonteCarloAnalysisDriver::trajectoryCount() const noexcept
{
    return m_state->analysis.trajectoryCount();
}

void MonteCarloAnalysisDriver::submitMore(const std::shared_ptr<State>& state)
{
    // MonteCarloAnalysis' class comment, THE DRIVER.
    SimulationExecutor& executor = *state->executor;
    const std::size_t   cap      = MonteCarloAnalysis::maxJobsInFlight(executor.threadCount());
    while (state->jobs.size() < cap)
    {
        std::optional<MonteCarloAnalysis::Job> job = state->analysis.nextJob();
        if (!job.has_value())
        {
            break;
        }
        const int                            index = job->index;
        const std::shared_ptr<SimulationRun> run   = job->run;
        const SimulationExecutor::JobId      id    = executor.submit(
            state->window.data(), run, nullptr, job->extraListeners(), std::stop_source(),
            {.progressed = {},
             .finished   = [state, index, run](const std::exception_ptr& exception) {
                 // The owner may destroy the driver, and so this callback, in what it is told.
                 // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): see above
                 const std::shared_ptr<State> kept = state;
                 trajectoryEnded(kept, index, *run, exception);
             }});
        state->jobs.emplace(index, id);
    }
}

void MonteCarloAnalysisDriver::trajectoryEnded(const std::shared_ptr<State>& state, int index,
                                               const SimulationRun&      run,
                                               const std::exception_ptr& exception)
{
    try
    {
        takeBack(state, index, run, exception);
    }
    catch (...)
    {
        if (state->over)
        {
            // The owner's: out of ended(), or after it destroyed the driver.
            throw;
        }
        // Nothing else would end the analysis: a trajectory that was not taken in, or that the
        // executor refused, never completes.
        const std::exception_ptr defect = std::current_exception();
        abandonJobs(*state);
        end(*state,
            {.kind = End::Kind::EXCEPTION, .result = nullptr, .message = {}, .exception = defect});
    }
}

void MonteCarloAnalysisDriver::takeBack(const std::shared_ptr<State>& state, int index,
                                        const SimulationRun&      run,
                                        const std::exception_ptr& exception)
{
    state->jobs.erase(index);
    const bool wasRunning = !state->analysis.isFinished();
    state->analysis.complete(index, run, exception);
    if (!wasRunning)
    {
        // A job that came back after cancel(). (After any other end none does: they are
        // abandoned.)
        if (state->jobs.empty())
        {
            end(*state, {.kind      = End::Kind::CANCELLED,
                         .result    = nullptr,
                         .message   = {},
                         .exception = nullptr});
        }
        return;
    }
    switch (state->analysis.getState())
    {
        case MonteCarloAnalysis::State::RUNNING:
            tellProgress(*state);
            // The owner may have destroyed the driver, or cancelled, in what it was told.
            if (!state->over && !state->cancelling)
            {
                submitMore(state);
            }
            return;
        case MonteCarloAnalysis::State::SUCCEEDED:
            tellProgress(*state);
            if (!state->over && !state->cancelling)
            {
                succeed(*state);
            }
            return;
        case MonteCarloAnalysis::State::CANCELLED:
        case MonteCarloAnalysis::State::FAILED:
            fail(*state);
            return;
    }
    QTROCKET_UNREACHABLE();
}

void MonteCarloAnalysisDriver::tellProgress(const State& state)
{
    if (state.callbacks.progressed)
    {
        state.callbacks.progressed(state.analysis.completedTrajectories(),
                                   state.analysis.trajectoryCount());
    }
}

void MonteCarloAnalysisDriver::end(State& state, const End& end)
{
    state.over = true;
    if (state.callbacks.ended)
    {
        state.callbacks.ended(end);
    }
}

void MonteCarloAnalysisDriver::succeed(State& state)
{
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - state.begin);
    auto result =
        std::make_shared<const MonteCarloResult>(state.analysis.takeResult(elapsed.count()));
    end(state, {.kind      = End::Kind::SUCCEEDED,
                .result    = std::move(result),
                .message   = {},
                .exception = nullptr});
}

void MonteCarloAnalysisDriver::fail(State& state)
{
    // The other trajectories are of no use any more, and what they would bring would be told to
    // nobody.
    abandonJobs(state);
    if (state.analysis.getState() == MonteCarloAnalysis::State::FAILED)
    {
        end(state, {.kind      = End::Kind::EXCEPTION,
                    .result    = nullptr,
                    .message   = {},
                    .exception = state.analysis.getException()});
        return;
    }
    // Java: the ExecutionException of a trajectory's CancellationException, whose message (or its
    // class's simple name when the message is blank) it shows.
    const std::optional<Error>& cancellation = state.analysis.getCancellation();
    std::string message = cancellation.has_value() ? cancellation->message : std::string();
    if (Strings::javaIsBlank(message))
    {
        message = "CancellationException";
    }
    end(state, {.kind      = End::Kind::FAILED,
                .result    = nullptr,
                .message   = std::move(message),
                .exception = nullptr});
}

void MonteCarloAnalysisDriver::abandonJobs(State& state)
{
    const std::map<int, SimulationExecutor::JobId> jobs = std::exchange(state.jobs, {});
    for (const auto& [index, job] : jobs)
    {
        state.executor->abandon(job);
    }
}

}  // namespace QtRocket::Gui
