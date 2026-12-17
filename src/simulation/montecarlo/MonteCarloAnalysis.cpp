#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSampler.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"
#include "QtRocket/simulation/montecarlo/MonteCarloVariationListener.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// How long runOn() waits after a poll that brings no ended job (the GUI's executor polls every
/// 20 ms): the runner has no wait of its own, and a loop without a pause would take a CPU from
/// the workers.
constexpr std::chrono::milliseconds kPollPause{1};

/// A job runOn() has submitted to its runner: the trajectory and its run, and once it has
/// ended the exception the runner reported with it (null for none).
struct SubmittedJob
{
    int                            index{0};
    std::shared_ptr<SimulationRun> run;
    std::exception_ptr             exception;
};

/// The jobs runOn() has submitted and not seen end, by the runner's id.
using SubmittedJobs = std::map<SimulationRunner::JobId, SubmittedJob>;

/// The result @p slot holds (a trajectory that completed and counted), moved out of it.
[[nodiscard]] MonteCarloRunResult takeFrom(std::optional<MonteCarloRunResult>& slot)
{
    if (!slot.has_value())
    {
        bug("A trajectory of a landing-dispersion analysis has no result");
    }
    return std::move(*slot);
}

/// The error of a cancelled analysis whose message is @p message.
[[nodiscard]] Error cancellationOf(std::string message)
{
    return fail(ErrorCode::CANCELLED, std::move(message)).error();
}

/// Throws a BugError unless @p samples are the runs 1 to @p settings' run count in order.
void checkGivenSamples(const MonteCarloSettings&            settings,
                       const std::vector<MonteCarloSample>& samples)
{
    if (std::cmp_not_equal(samples.size(), settings.getRunCount()))
    {
        bug("The given samples of a landing-dispersion analysis are one per run");
    }
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        if (std::cmp_not_equal(samples[i].getRunNumber(), i + 1))
        {
            bug("The given samples of a landing-dispersion analysis are the runs in order");
        }
    }
}

/// Submits jobs of @p analysis to @p runner in @p group while it hands them out and fewer than
/// @p cap are out.
void submitJobs(MonteCarloAnalysis& analysis, SimulationRunner& runner,
                SimulationRunner::GroupId group, std::size_t cap, SubmittedJobs& submitted)
{
    while (analysis.jobsInFlight() < cap)
    {
        std::optional<MonteCarloAnalysis::Job> job = analysis.nextJob();
        if (!job.has_value())
        {
            return;
        }
        const SimulationRunner::JobId id =
            runner.submit(job->run, group, nullptr, job->extraListeners());
        submitted.emplace(
            id,
            SubmittedJob{.index = job->index, .run = std::move(job->run), .exception = nullptr});
    }
}

/// The jobs of @p news that ended, taken out of @p submitted, in the order of the news, each
/// with the exception the news reports. All of them are taken out before anything else is done
/// with them: the runner reports a job ended only once, and a job left in @p submitted would be
/// waited for in vain.
/// @throws BugError when a news is of a job that is not in @p submitted (after the others are
///         taken out)
[[nodiscard]] std::vector<SubmittedJob> takeEndedJobs(std::vector<SimulationRunner::News>& news,
                                                      SubmittedJobs& submitted)
{
    std::vector<SubmittedJob> ended;
    bool                      foreign = false;
    for (SimulationRunner::News& item : news)
    {
        if (item.state != SimulationRunner::JobState::ENDED)
        {
            continue;
        }
        const auto job = submitted.find(item.job);
        if (job == submitted.end())
        {
            foreign = true;
            continue;
        }
        job->second.exception = std::move(item.exception);
        ended.push_back(std::move(job->second));
        submitted.erase(job);
    }
    if (foreign)
    {
        bug("MonteCarloAnalysis::runOn() got the news of a job that is not its own");
    }
    return ended;
}

/// Hands the jobs @p ended back to @p analysis in order, calling @p progress after each that
/// counts. When @p progress throws, the analysis is cancelled and the jobs after it are handed
/// back (only counted back then) before the exception goes on.
void handBack(MonteCarloAnalysis& analysis, const std::vector<SubmittedJob>& ended,
              const MonteCarloAnalysis::ProgressCallback& progress)
{
    for (std::size_t i = 0; i < ended.size(); ++i)
    {
        const SubmittedJob& job             = ended[i];
        const int           completedBefore = analysis.completedTrajectories();
        analysis.complete(job.index, *job.run, job.exception);
        if (!progress || analysis.completedTrajectories() == completedBefore)
        {
            continue;
        }
        try
        {
            progress(analysis.completedTrajectories(), analysis.trajectoryCount());
        }
        catch (...)
        {
            analysis.cancel();
            for (std::size_t rest = i + 1; rest < ended.size(); ++rest)
            {
                analysis.complete(ended[rest].index, *ended[rest].run, ended[rest].exception);
            }
            throw;
        }
    }
}

/// Polls @p runner until every job of @p submitted has ended, handing each back to
/// @p analysis (and @p progress), and cancels @p group once the analysis has ended without
/// success; submits further jobs (at most @p cap out) while the analysis hands them out.
void driveOn(MonteCarloAnalysis& analysis, SimulationRunner& runner,
             SimulationRunner::GroupId group, std::size_t cap, SubmittedJobs& submitted,
             const MonteCarloAnalysis::ProgressCallback& progress)
{
    bool cancelledJobs = false;
    while (true)
    {
        submitJobs(analysis, runner, group, cap, submitted);
        if (submitted.empty())
        {
            return;
        }
        std::vector<SimulationRunner::News> news  = runner.poll();
        const std::vector<SubmittedJob>     ended = takeEndedJobs(news, submitted);
        handBack(analysis, ended, progress);
        if (analysis.isFinished() && analysis.getState() != MonteCarloAnalysis::State::SUCCEEDED &&
            !cancelledJobs)
        {
            // Java: executor.shutdownNow(), which interrupts the trajectories still running.
            runner.cancelGroup(group);
            cancelledJobs = true;
        }
        if (ended.empty())
        {
            std::this_thread::sleep_for(kPollPause);
        }
    }
}

}  // namespace

std::vector<std::shared_ptr<SimulationListener>> MonteCarloAnalysis::Job::extraListeners() const
{
    return {listener};
}

Result<MonteCarloAnalysis> MonteCarloAnalysis::create(const Simulation&         simulation,
                                                      const MonteCarloSettings& settings)
{
    // Java: validateExtensions() first (MonteCarloSimulationRunner.java:62); every sample is drawn
    // before any trajectory runs but the nominal one (:71-75).
    if (Result<void> valid = MonteCarloTrajectory::validateExtensions(simulation);
        !valid.has_value())
    {
        return std::unexpected(std::move(valid.error()));
    }
    return MonteCarloAnalysis(settings, simulation.duplicateForIndependentSimulation(),
                              MonteCarloSampler::drawSamples(settings));
}

Result<MonteCarloAnalysis> MonteCarloAnalysis::create(const Simulation&             simulation,
                                                      const MonteCarloSettings&     settings,
                                                      std::vector<MonteCarloSample> samples)
{
    checkGivenSamples(settings, samples);
    if (Result<void> valid = MonteCarloTrajectory::validateExtensions(simulation);
        !valid.has_value())
    {
        return std::unexpected(std::move(valid.error()));
    }
    return MonteCarloAnalysis(settings, simulation.duplicateForIndependentSimulation(),
                              std::move(samples));
}

MonteCarloAnalysis::MonteCarloAnalysis(MonteCarloSettings            settings,
                                       std::unique_ptr<Simulation>   source,
                                       std::vector<MonteCarloSample> samples)
  : m_settings(std::move(settings)),
    m_source(std::move(source)),
    // Java: MonteCarloSample.nominal(settings.getSeed()) (MonteCarloSimulationRunner.java:67).
    m_nominal(MonteCarloSample::nominal(m_settings.getSeed())),
    m_samples(std::move(samples)),
    m_trajectories(m_samples.size() + 1, TrajectoryState::WAITING),
    m_runs(m_samples.size() + 1, nullptr),
    m_results(m_samples.size() + 1)
{
}

MonteCarloAnalysis::MonteCarloAnalysis(MonteCarloAnalysis&&) noexcept            = default;
MonteCarloAnalysis& MonteCarloAnalysis::operator=(MonteCarloAnalysis&&) noexcept = default;
MonteCarloAnalysis::~MonteCarloAnalysis()                                        = default;

std::size_t MonteCarloAnalysis::maxJobsInFlight(std::size_t threadCount) noexcept
{
    return (threadCount == 0 ? 1 : threadCount) * kJobsPerThread;
}

int MonteCarloAnalysis::trajectoryCount() const noexcept
{
    return static_cast<int>(m_trajectories.size());
}

bool MonteCarloAnalysis::hasNextJob() const noexcept
{
    return m_state == State::RUNNING && m_nextIndex < trajectoryCount();
}

std::optional<MonteCarloAnalysis::Job> MonteCarloAnalysis::nextJob()
{
    if (!hasNextJob())
    {
        return std::nullopt;
    }
    const int               index  = m_nextIndex++;
    const auto              slot   = static_cast<std::size_t>(index);
    const MonteCarloSample& sample = sampleOf(index);

    // Java's runTrajectory(): a duplicate whose options get the sample (:159-161), simulated
    // with a fresh variation listener (:165).
    auto run = std::make_shared<SimulationRun>(*m_source);
    MonteCarloTrajectory::applySampledOptions(run->getDuplicate().getOptions(), sample);
    m_trajectories.at(slot) = TrajectoryState::IN_FLIGHT;
    m_runs.at(slot)         = run.get();
    ++m_jobsInFlight;
    return Job{.index    = index,
               .sample   = sample,
               .run      = std::move(run),
               .listener = std::make_shared<MonteCarloVariationListener>(sample)};
}

void MonteCarloAnalysis::complete(int index, const SimulationRun& run,
                                  const std::exception_ptr& jobException)
{
    if (index < 0 || index >= trajectoryCount() ||
        m_trajectories.at(static_cast<std::size_t>(index)) != TrajectoryState::IN_FLIGHT)
    {
        bug("MonteCarloAnalysis::complete() of a trajectory that is not in flight");
    }
    const auto slot = static_cast<std::size_t>(index);
    if (m_runs.at(slot) != &run)
    {
        bug("MonteCarloAnalysis::complete() of another run than the trajectory's");
    }
    const SimulationRun::Outcome outcome = run.getOutcome();
    // The exception that fails the analysis: an EXCEPTION run's, or the job's for a run that an
    // exception left before it ran.
    const bool failing =
        outcome == SimulationRun::Outcome::EXCEPTION || outcome == SimulationRun::Outcome::NOT_RUN;
    const std::exception_ptr exception =
        run.getException() != nullptr ? run.getException() : jobException;
    if (failing && exception == nullptr)
    {
        bug("MonteCarloAnalysis::complete() of a trajectory that has not run");
    }
    m_trajectories.at(slot) = TrajectoryState::DONE;
    m_runs.at(slot)         = nullptr;
    --m_jobsInFlight;
    if (m_state != State::RUNNING)
    {
        // Java: once the analysis has ended, what the other workers bring is dropped.
        return;
    }

    switch (outcome)
    {
        case SimulationRun::Outcome::SUCCEEDED:
        case SimulationRun::Outcome::FAILED:
            // Java: a SimulationException is the trajectory's failure; the data are extracted from
            // what the run got to (Simulation.simulate() records them in its finally block).
            record(index, MonteCarloTrajectory::extractRunResult(
                              sampleOf(index), run.getDuplicate().getSimulatedData().get(),
                              MonteCarloTrajectory::failureMessageOf(run)));
            return;
        case SimulationRun::Outcome::CANCELLED:
            // Java: a SimulationCancelledException becomes a CancellationException with its
            // message, which cancels the whole analysis (:166-169).
            {
                const std::optional<Error>& error = run.getError();
                m_state                           = State::CANCELLED;
                m_cancellation =
                    error.has_value() ? *error : cancellationOf(std::string(kCancelledMessage));
                return;
            }
        case SimulationRun::Outcome::EXCEPTION:
        case SimulationRun::Outcome::NOT_RUN:
            // Java: a RuntimeException of a worker leaves run() (:132-134).
            m_state     = State::FAILED;
            m_exception = exception;
            return;
    }
    QTROCKET_UNREACHABLE();
}

void MonteCarloAnalysis::cancel()
{
    if (m_state == State::RUNNING)
    {
        m_state        = State::CANCELLED;
        m_cancellation = cancellationOf(std::string(kCancelledMessage));
    }
}

MonteCarloResult MonteCarloAnalysis::result(std::int64_t elapsedMillis) const
{
    checkResultAvailable();
    std::vector<MonteCarloRunResult> runResults;
    runResults.reserve(m_samples.size());
    for (std::size_t slot = 1; slot < m_results.size(); ++slot)
    {
        runResults.push_back(resultOf(slot));
    }
    return {m_settings, resultOf(0), std::move(runResults), elapsedMillis};
}

MonteCarloResult MonteCarloAnalysis::takeResult(std::int64_t elapsedMillis)
{
    checkResultAvailable();
    std::vector<MonteCarloRunResult> runResults;
    runResults.reserve(m_samples.size());
    for (std::size_t slot = 1; slot < m_results.size(); ++slot)
    {
        runResults.push_back(takeFrom(m_results.at(slot)));
    }
    MonteCarloRunResult nominal = takeFrom(m_results.at(0));
    m_results.clear();
    m_resultTaken = true;
    return {m_settings, std::move(nominal), std::move(runResults), elapsedMillis};
}

void MonteCarloAnalysis::checkResultAvailable() const
{
    if (m_state != State::SUCCEEDED)
    {
        bug("The result of a landing-dispersion analysis that has not succeeded");
    }
    if (m_resultTaken)
    {
        bug("The result of a landing-dispersion analysis was taken");
    }
}

Result<MonteCarloResult> MonteCarloAnalysis::runOn(SimulationRunner&       runner,
                                                   const ProgressCallback& progress)
{
    if (m_nextIndex != 0)
    {
        bug("MonteCarloAnalysis::runOn() of an analysis that has handed out a job");
    }
    if (runner.isBusy())
    {
        bug("MonteCarloAnalysis::runOn() needs a runner without jobs");
    }
    const auto                      start = std::chrono::steady_clock::now();
    const SimulationRunner::GroupId group = runner.newGroup();
    const std::size_t               cap   = maxJobsInFlight(runner.getThreadCount());
    SubmittedJobs                   submitted;
    try
    {
        driveOn(*this, runner, group, cap, submitted, progress);
    }
    catch (...)
    {
        // An exception of the progress callback (or a defect): the analysis is cancelled and its
        // jobs end before the exception goes on, so that the runner is left without them.
        cancel();
        runner.cancelGroup(group);
        driveOn(*this, runner, group, cap, submitted, nullptr);
        throw;
    }

    switch (m_state)
    {
        case State::SUCCEEDED:
            return takeResult(std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - start)
                                  .count());
        case State::CANCELLED:
            return std::unexpected(m_cancellation.has_value()
                                       ? *m_cancellation
                                       : cancellationOf(std::string(kCancelledMessage)));
        case State::FAILED:
            std::rethrow_exception(m_exception);
        case State::RUNNING:
            break;
    }
    QTROCKET_UNREACHABLE();
}

const MonteCarloSample& MonteCarloAnalysis::sampleOf(int index) const
{
    return index == 0 ? m_nominal : m_samples.at(static_cast<std::size_t>(index) - 1);
}

const MonteCarloRunResult& MonteCarloAnalysis::resultOf(std::size_t slot) const
{
    const std::optional<MonteCarloRunResult>& result = m_results.at(slot);
    if (!result.has_value())
    {
        bug("A trajectory of a landing-dispersion analysis has no result");
    }
    return *result;
}

void MonteCarloAnalysis::record(int index, MonteCarloRunResult result)
{
    m_results.at(static_cast<std::size_t>(index)) = std::move(result);
    ++m_completed;
    if (m_completed == trajectoryCount())
    {
        m_state = State::SUCCEEDED;
    }
}

std::string_view name(MonteCarloAnalysis::State state) noexcept
{
    switch (state)
    {
        case MonteCarloAnalysis::State::RUNNING:
            return "RUNNING";
        case MonteCarloAnalysis::State::SUCCEEDED:
            return "SUCCEEDED";
        case MonteCarloAnalysis::State::CANCELLED:
            return "CANCELLED";
        case MonteCarloAnalysis::State::FAILED:
            return "FAILED";
    }
    return "?";
}

}  // namespace QtRocket
