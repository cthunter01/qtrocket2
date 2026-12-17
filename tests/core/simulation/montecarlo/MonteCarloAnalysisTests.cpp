// MonteCarloAnalysis, the driver of a landing-dispersion (Monte Carlo) analysis (OpenRocket's
// core simulation/montecarlo/MonteCarloSimulationRunner.java:45-137 and 187-198).
//
// MonteCarloAnalysisThreading runs whole analyses on a SimulationRunner through runOn(): the
// ports of the eight tests of MonteCarloSimulationRunnerTest that run whole analyses (each names
// its original; the other three are MonteCarloTrajectoryTests'), with Java's own fixtures
// (TestRockets' Estes Alpha III, with and without turbulence, and its multi-stage event rocket),
// which compare QtRocket with itself or check structure: QtRocket's turbulence is deterministic,
// so they compare exactly where Java has a tolerance. Then QtRocket's own checks of runOn(): the
// cap of the jobs out, a cancel, an exception of the progress. A suite of threads (ctest TIMEOUT,
// QTROCKET_THREADED_SUITES); at most 10 trajectories per test.
//
// MonteCarloAnalysis drives the jobs by hand on the test's thread, as the GUI's executor hands
// them back (no runner): the order of the jobs, the template, the given samples, the endings and
// complete()'s checks. Its flights fly 'A simple model rocket' #1 at the stable step (0.01 s, no
// turbulence); most of its tests fly nothing.

#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <initializer_list>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/exception/SimulationCancelledException.h"
#include "QtRocket/simulation/exception/SimulationException.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/CSVSave.h"
#include "QtRocket/simulation/extension/example/DampingMoment.h"
#include "QtRocket/simulation/extension/example/PrintSimulation.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSampler.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "rocket/TestRockets.h"
#include "simulation/SimulationRunnerSupport.h"
#include "simulation/montecarlo/MonteCarloTestSupport.h"

namespace
{

using QtRocket::BugError;
using QtRocket::ErrorCode;
using QtRocket::MonteCarloAnalysis;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::MonteCarloTrajectory;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::SimulationRun;
using QtRocket::SimulationRunner;
using Job      = MonteCarloAnalysis::Job;
using State    = MonteCarloAnalysis::State;
using Progress = std::vector<std::pair<int, int>>;

// ----------------------------------------------------------------------------------- fixtures

/// MonteCarloSimulationRunnerTest's source(windStandardDeviation): TestRockets' Estes Alpha III
/// in a simulation of TEST_FCID_0 with a launch rod of 3 m and an average wind of 3 m/s of the
/// standard deviation given (turbulence above 0), at the default time step (0.05 s).
class AlphaSource
{
public:
    explicit AlphaSource(double windStandardDeviation) : m_simulation(*m_alpha.rocket)
    {
        m_simulation.setFlightConfigurationId(QtRocket::Test::testFcid(0));
        QtRocket::SimulationOptions& options = m_simulation.getOptions();
        options.setLaunchRodLength(3.0);
        options.getAverageWindModel().setAverage(3.0);
        options.getAverageWindModel().setStandardDeviation(windStandardDeviation);
    }

    [[nodiscard]] Simulation& simulation() noexcept { return m_simulation; }

    [[nodiscard]] QtRocket::Rocket& rocket() const noexcept { return *m_alpha.rocket; }

    /// The id of the rocket's stage (Java: rocket.getStage(0).getID()).
    [[nodiscard]] std::string stageId() const { return m_alpha.stage->getId().toString(); }

private:
    QtRocket::Test::TestEstesAlphaIII m_alpha;
    Simulation                        m_simulation;
};

/// The settings @p builder builds; a failure is a failed test (and the default settings).
[[nodiscard]] MonteCarloSettings builtSettings(const MonteCarloSettings::Builder& builder)
{
    auto built = builder.build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// Settings of the seed @p seed with @p runCount runs and no uncertainty.
[[nodiscard]] MonteCarloSettings plainSettings(std::int32_t seed, int runCount)
{
    return builtSettings(MonteCarloSettings::builder(seed).runCount(runCount));
}

/// runOn() of a new analysis of @p source with @p settings on a runner of @p threadCount
/// threads, with @p progress; the refusal of the analysis when it is refused.
[[nodiscard]] Result<MonteCarloResult> runAnalysis(
    const Simulation& source, const MonteCarloSettings& settings, std::size_t threadCount,
    const MonteCarloAnalysis::ProgressCallback& progress = {})
{
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(source, settings);
    if (!analysis.has_value())
    {
        return std::unexpected(analysis.error());
    }
    SimulationRunner runner(threadCount);
    return analysis->runOn(runner, progress);
}

/// The extension of MonteCarloSimulationRunnerTest (CountingExtension, :362-387): safe for an
/// analysis or not, it counts its initializations, and with failAfterNominal every one after the
/// first throws (Java: an IllegalStateException, a defect of the extension; here a BugError).
/// Its clones share the count, as Java's clone() (Object.clone(), shallow) shares the
/// AtomicInteger; its name is Java's default, its class's simple name.
class CountingExtension final : public QtRocket::AbstractSimulationExtension
{
public:
    CountingExtension(bool monteCarloSafe, bool failAfterNominal)
      : AbstractSimulationExtension(
            "info.openrocket.core.simulation.montecarlo.MonteCarloSimulationRunnerTest."
            "CountingExtension"),
        m_monteCarloSafe(monteCarloSafe),
        m_failAfterNominal(failAfterNominal)
    {
    }

    [[nodiscard]] bool isMonteCarloSafe() const override { return m_monteCarloSafe; }

    void initialize(QtRocket::SimulationConditions& /*conditions*/) override
    {
        if (m_initializationCount->fetch_add(1) + 1 > 1 && m_failAfterNominal)
        {
            QtRocket::bug("Extension implementation bug");
        }
    }

    [[nodiscard]] std::unique_ptr<QtRocket::SimulationExtension> clone() const override
    {
        return std::make_unique<CountingExtension>(*this);
    }

    [[nodiscard]] int getInitializationCount() const noexcept
    {
        return m_initializationCount->load();
    }

private:
    std::shared_ptr<std::atomic<int>> m_initializationCount = std::make_shared<std::atomic<int>>(0);
    bool                              m_monteCarloSafe;
    bool                              m_failAfterNominal;
};

/// How a TrajectoryEndingExtension ends a trajectory.
enum class Ending
{
    FAILURE,  ///< a SimulationException: the trajectory's failure
    CANCEL,   ///< a SimulationCancelledException of its own (no stop requested)
    BUG,      ///< a BugError: a defect of the extension
};

/// An extension of the tests, safe for an analysis, that ends in initialize() each trajectory
/// whose random seed (its sample's simulation seed) it has an ending for, with the text given.
/// The other trajectories fly as they are.
class TrajectoryEndingExtension final : public QtRocket::AbstractSimulationExtension
{
public:
    /// An ending and its text.
    struct End
    {
        Ending      ending{Ending::FAILURE};
        std::string message;
    };

    explicit TrajectoryEndingExtension(std::map<int, End> endings)
      : AbstractSimulationExtension("test.TrajectoryEnding", "Trajectory ending"),
        m_endings(std::move(endings))
    {
    }

    [[nodiscard]] bool isMonteCarloSafe() const override { return true; }

    void initialize(QtRocket::SimulationConditions& conditions) override
    {
        const auto end = m_endings.find(conditions.getRandomSeed());
        if (end == m_endings.end())
        {
            return;
        }
        switch (end->second.ending)
        {
            case Ending::FAILURE:
                throw QtRocket::SimulationException(end->second.message);
            case Ending::CANCEL:
                throw QtRocket::SimulationCancelledException(end->second.message);
            case Ending::BUG:
                QtRocket::bug(end->second.message);
        }
    }

    [[nodiscard]] std::unique_ptr<QtRocket::SimulationExtension> clone() const override
    {
        return std::make_unique<TrajectoryEndingExtension>(*this);
    }

private:
    std::map<int, End> m_endings;
};

/// Samples of the runs numbered @p seeds.size() in order, run n with the simulation seed
/// seeds[n - 1] and no variation.
[[nodiscard]] std::vector<MonteCarloSample> samplesWithSeeds(std::initializer_list<int> seeds)
{
    std::vector<MonteCarloSample> samples;
    for (const int seed : seeds)
    {
        samples.emplace_back(static_cast<int>(samples.size()) + 1, seed,
                             std::map<MonteCarloParameter, double>{});
    }
    return samples;
}

// ------------------------------------------------------------------------- the jobs by hand

/// Every job @p analysis hands out, in order.
[[nodiscard]] std::vector<Job> handOutAll(MonteCarloAnalysis& analysis)
{
    std::vector<Job> jobs;
    while (std::optional<Job> job = analysis.nextJob())
    {
        jobs.push_back(std::move(*job));
    }
    return jobs;
}

/// The next @p count jobs @p analysis hands out (fewer when it hands out fewer).
[[nodiscard]] std::vector<Job> handOut(MonteCarloAnalysis& analysis, std::size_t count)
{
    std::vector<Job> jobs;
    while (jobs.size() < count)
    {
        std::optional<Job> job = analysis.nextJob();
        if (!job.has_value())
        {
            break;
        }
        jobs.push_back(std::move(*job));
    }
    return jobs;
}

/// Runs the run of @p job on the test's thread with its extra listeners, a stop requested
/// before when @p stopped (nothing runs then: CANCELLED).
void runOnThisThread(const Job& job, bool stopped = false)
{
    // Held through a pointer: request_stop() is a const member in libstdc++ only.
    const auto stop = std::make_shared<std::stop_source>();
    if (stopped)
    {
        stop->request_stop();
    }
    const std::vector<std::shared_ptr<QtRocket::SimulationListener>> listeners =
        job.extraListeners();
    job.run->run(stop->get_token(), listeners);
}

/// Runs each of @p jobs with a stop requested and hands it back to @p analysis.
void completeStopped(MonteCarloAnalysis& analysis, const std::vector<Job>& jobs)
{
    for (const Job& job : jobs)
    {
        runOnThisThread(job, true);
        analysis.complete(job.index, *job.run);
    }
}

/// Whether @p a and @p b are the same sample: run number, simulation seed and variations.
[[nodiscard]] bool sameSample(const MonteCarloSample& a, const MonteCarloSample& b)
{
    return a.getRunNumber() == b.getRunNumber() && a.getSimulationSeed() == b.getSimulationSeed() &&
           a.getVariations() == b.getVariations();
}

/// "" when @p actual are the samples @p expected, else what differs.
[[nodiscard]] std::string sampleDifferences(const std::vector<MonteCarloSample>& actual,
                                            const std::vector<MonteCarloSample>& expected)
{
    if (actual.size() != expected.size())
    {
        return "another number of samples";
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (!sameSample(actual[i], expected[i]))
        {
            return "sample " + std::to_string(i) + " differs";
        }
    }
    return {};
}

/// What is wrong with @p job, handed out as the trajectory @p index of @p sample, whose
/// template's average wind is @p windAverage: its index, its sample, its run (not run yet, its
/// duplicate's options with the sample applied) and its fresh listener; "" when nothing.
[[nodiscard]] std::string_view jobDifference(const Job& job, int index,
                                             const MonteCarloSample& sample, double windAverage)
{
    if (job.index != index || !sameSample(job.sample, sample))
    {
        return "another trajectory";
    }
    if (job.run == nullptr || job.listener == nullptr || job.extraListeners().size() != 1U ||
        job.extraListeners().front() != job.listener)
    {
        return "no run or no listener";
    }
    if (job.run->getOutcome() != SimulationRun::Outcome::NOT_RUN)
    {
        return "the run has run";
    }
    const QtRocket::SimulationOptions& options = job.run->getDuplicate().getOptions();
    if (!options.isRandomSeedFixed() || options.getRandomSeed() != sample.getSimulationSeed() ||
        options.getLaunchIntoWind() ||
        options.getAverageWindModel().getAverage() !=
            windAverage + sample.getVariation(MonteCarloParameter::WIND_SPEED))
    {
        return "the sample is not applied";
    }
    return {};
}

/// What is wrong with @p jobs as the jobs of the trajectories of @p samples (the nominal one's
/// first) whose template's average wind is @p windAverage, one line per job, and whether the
/// runs and listeners are distinct.
[[nodiscard]] std::vector<std::string> jobDifferences(const std::vector<Job>&              jobs,
                                                      const std::vector<MonteCarloSample>& samples,
                                                      double windAverage)
{
    std::vector<std::string> differences;
    if (jobs.size() != samples.size())
    {
        differences.emplace_back("another number of jobs");
        return differences;
    }
    for (std::size_t i = 0; i < jobs.size(); ++i)
    {
        differences.emplace_back(
            jobDifference(jobs[i], static_cast<int>(i), samples[i], windAverage));
        for (std::size_t j = 0; j < i; ++j)
        {
            if (jobs[i].run == jobs[j].run || jobs[i].listener == jobs[j].listener)
            {
                differences.back() += " (shared)";
            }
        }
    }
    return differences;
}

/// The nominal sample of @p settings followed by @p samples.
[[nodiscard]] std::vector<MonteCarloSample> withNominal(
    const MonteCarloSettings& settings, const std::vector<MonteCarloSample>& samples)
{
    std::vector<MonteCarloSample> all{MonteCarloSample::nominal(settings.getSeed())};
    all.insert(all.end(), samples.begin(), samples.end());
    return all;
}

/// Hands out every job of @p analysis, runs each on the test's thread and hands them back in
/// the reverse order, noting the progress (completedTrajectories() of trajectoryCount()) after
/// each in @p progress. "" when every run ran (SUCCEEDED or FAILED), else what went wrong.
[[nodiscard]] std::string flyInReverseOrder(MonteCarloAnalysis& analysis, Progress& progress)
{
    std::vector<Job> jobs = handOutAll(analysis);
    for (const Job& job : jobs)
    {
        runOnThisThread(job);
        if (job.run->getOutcome() != SimulationRun::Outcome::SUCCEEDED &&
            job.run->getOutcome() != SimulationRun::Outcome::FAILED)
        {
            return "a trajectory ended " + std::string(QtRocket::name(job.run->getOutcome()));
        }
    }
    std::ranges::reverse(jobs);
    for (const Job& job : jobs)
    {
        analysis.complete(job.index, *job.run);
        progress.emplace_back(analysis.completedTrajectories(), analysis.trajectoryCount());
    }
    return {};
}

/// The cancellation of @p analysis as "<code>: <message>"; "" without one.
[[nodiscard]] std::string cancellationText(const MonteCarloAnalysis& analysis)
{
    const std::optional<QtRocket::Error>& cancellation = analysis.getCancellation();
    if (!cancellation.has_value())
    {
        return {};
    }
    return std::string(QtRocket::toString(cancellation->code)) + ": " + cancellation->message;
}

/// What the exception of @p analysis says (std::exception::what()); "" without one.
[[nodiscard]] std::string exceptionText(const MonteCarloAnalysis& analysis)
{
    if (analysis.getException() == nullptr)
    {
        return {};
    }
    try
    {
        std::rethrow_exception(analysis.getException());
    }
    catch (const std::exception& exception)
    {
        return exception.what();
    }
}

/// Whether @p text contains @p part.
[[nodiscard]] bool contains(const std::string& text, const std::string& part)
{
    return text.contains(part);
}

// --------------------------------------------------------------------- the results compared

/// Whether @p a and @p b are the same double, NaN as NaN.
[[nodiscard]] bool sameDouble(double a, double b)
{
    return a == b || (std::isnan(a) && std::isnan(b));
}

/// "" when the run results @p a and @p b are the same to the last bit (the sample, the landing
/// points, the failures, the branch results, the maximum altitude, the flight time and the
/// failure), else what differs.
[[nodiscard]] std::string_view runDifference(const MonteCarloRunResult& a,
                                             const MonteCarloRunResult& b)
{
    if (!sameSample(a.sample(), b.sample()))
    {
        return "the samples differ";
    }
    if (a.landingPoints() != b.landingPoints() || a.bodyFailures() != b.bodyFailures())
    {
        return "the landing points differ";
    }
    if (a.branchResults() != b.branchResults())
    {
        return "the branch results differ";
    }
    if (!sameDouble(a.maximumAltitude(), b.maximumAltitude()) ||
        !sameDouble(a.flightTime(), b.flightTime()) || a.failureMessage() != b.failureMessage())
    {
        return "the summaries differ";
    }
    return {};
}

/// "" when the results @p a and @p b are the same to the last bit (runDifference() of the
/// nominal run and of every run), else what differs.
[[nodiscard]] std::string resultDifference(const MonteCarloResult& a, const MonteCarloResult& b)
{
    if (!(a.getSettings() == b.getSettings()) ||
        a.getRunResults().size() != b.getRunResults().size())
    {
        return "the settings differ";
    }
    if (const std::string_view nominal = runDifference(a.getNominalResult(), b.getNominalResult());
        !nominal.empty())
    {
        return std::string("nominal: ").append(nominal);
    }
    for (std::size_t i = 0; i < a.getRunResults().size(); ++i)
    {
        const std::string_view run = runDifference(a.getRunResults()[i], b.getRunResults()[i]);
        if (!run.empty())
        {
            return "run " + std::to_string(i + 1) + ": " + std::string(run);
        }
    }
    return {};
}

/// The id of the first landing body of @p result; "" without one.
[[nodiscard]] std::string firstBodyId(const MonteCarloResult& result)
{
    const std::vector<QtRocket::LandingBody> bodies = result.getLandingBodies();
    return bodies.empty() ? std::string() : bodies.front().bodyId();
}

/// How many runs of @p result have no landing point of its first landing body (Java's
/// assertNotNull of each run's point); -1 without a body.
[[nodiscard]] int runsWithoutTheFirstBody(const MonteCarloResult& result)
{
    const std::string bodyId = firstBodyId(result);
    if (bodyId.empty())
    {
        return -1;
    }
    return static_cast<int>(
        std::ranges::count_if(result.getRunResults(), [&bodyId](const MonteCarloRunResult& run) {
            return run.getLandingPoint(bodyId) == nullptr;
        }));
}

/// The ranges from the pad of the landing points of the first landing body of @p result.
[[nodiscard]] std::vector<double> rangesOfTheFirstBody(const MonteCarloResult& result)
{
    std::vector<double> ranges;
    for (const QtRocket::LandingPoint& point : result.getLandingPoints(firstBodyId(result)))
    {
        ranges.push_back(point.rangeFromPad());
    }
    return ranges;
}

/// The largest of @p values less the least; 0 without values.
[[nodiscard]] double spreadOf(const std::vector<double>& values)
{
    if (values.empty())
    {
        return 0.0;
    }
    const auto [least, largest] = std::ranges::minmax(values);
    return largest - least;
}

/// The branch names of the landing bodies of @p result.
[[nodiscard]] std::vector<std::string> landingBodyNames(const MonteCarloResult& result)
{
    std::vector<std::string> names;
    for (const QtRocket::LandingBody& body : result.getLandingBodies())
    {
        names.push_back(body.branchName());
    }
    return names;
}

/// Whether @p names has @p name.
[[nodiscard]] bool hasName(const std::vector<std::string>& names, const std::string& name)
{
    return std::ranges::find(names, name) != names.end();
}

/// How many values of APOGEE_ALTITUDE the first flight branch of @p result has; -1 without a
/// branch.
[[nodiscard]] int apogeesOfTheFirstBranch(const MonteCarloResult& result)
{
    const std::vector<QtRocket::MonteCarloFlightBranch> branches = result.getFlightBranches();
    if (branches.empty())
    {
        return -1;
    }
    return static_cast<int>(result
                                .getMetricValues(branches.front().branchId(),
                                                 QtRocket::MonteCarloMetric::APOGEE_ALTITUDE)
                                .size());
}

/// The failures of the runs of @p result, in run order.
[[nodiscard]] std::vector<std::optional<std::string>> runFailures(const MonteCarloResult& result)
{
    std::vector<std::optional<std::string>> failures;
    for (const MonteCarloRunResult& run : result.getRunResults())
    {
        failures.push_back(run.failureMessage());
    }
    return failures;
}

/// Java's UnsafeSimulationExtensionException message for the one extension @p name.
[[nodiscard]] std::string refusalNaming(const std::string& name)
{
    return "Landing-dispersion analysis cannot run extensions with possible external side "
           "effects: " +
           name + ". Disable them before starting the analysis.";
}

/// The refusal's message of an analysis of Java's source(0.0) with @p extension as its one
/// extension; "" when the analysis is made.
[[nodiscard]] std::string refusalWith(std::shared_ptr<QtRocket::SimulationExtension> extension)
{
    AlphaSource source(0.0);
    source.simulation().getSimulationExtensions().push_back(std::move(extension));
    const Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(3, 2));
    if (analysis.has_value())
    {
        return {};
    }
    return std::string(QtRocket::toString(analysis.error().code)) + ": " + analysis.error().message;
}

/// The result of @p analysis's trajectories flown one by one on the test's thread as an
/// analysis flies them (MonteCarloTestSupport.h's flyTrajectory()) from @p source, with the
/// elapsed time @p elapsedMillis.
[[nodiscard]] MonteCarloResult serialResult(const Simulation&         source,
                                            const MonteCarloAnalysis& analysis,
                                            std::int64_t              elapsedMillis)
{
    std::vector<MonteCarloRunResult> runs;
    for (const MonteCarloSample& sample : analysis.getSamples())
    {
        runs.push_back(QtRocket::Test::flyTrajectory(source, sample).result());
    }
    const MonteCarloSample nominal = MonteCarloSample::nominal(analysis.getSettings().getSeed());
    return {analysis.getSettings(), QtRocket::Test::flyTrajectory(source, nominal).result(),
            std::move(runs), elapsedMillis};
}

// ======================================================================== MonteCarloAnalysis

// The nominal run first (run 0, the master seed, no variation), then the runs in order with
// the drawn samples (MonteCarloSampler::drawSamples()), each a run of its own of the template
// (the simulation as it was when the analysis was made: a later change does not reach it), the
// sample's options applied, with a fresh listener.
TEST(MonteCarloAnalysis, TheNominalRunComesFirstThenTheRunsInOrder)
{
    AlphaSource              source(0.0);
    const MonteCarloSettings settings =
        builtSettings(MonteCarloSettings::builder(13579).runCount(2).uncertainty(
            MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, 0.1));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(source.simulation(), settings);
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    source.simulation().getOptions().getAverageWindModel().setAverage(9.0);

    EXPECT_EQ(analysis->trajectoryCount(), 3);
    EXPECT_EQ(sampleDifferences(analysis->getSamples(),
                                QtRocket::MonteCarloSampler::drawSamples(settings)),
              "");
    EXPECT_TRUE(analysis->hasNextJob());
    const std::vector<Job> jobs = handOutAll(*analysis);
    EXPECT_EQ(jobDifferences(jobs, withNominal(settings, analysis->getSamples()), 3.0),
              std::vector<std::string>(3));
    EXPECT_EQ(analysis->jobsInFlight(), 3U);
    EXPECT_FALSE(analysis->hasNextJob());
    EXPECT_FALSE(analysis->nextJob().has_value());
    EXPECT_EQ(analysis->getState(), State::RUNNING);
    EXPECT_EQ(analysis->completedTrajectories(), 0);
}

// Each trajectory flies as the same trajectory flown on the test's thread as an analysis flies
// it (MonteCarloTestSupport.h's flyTrajectory()): the template, the sampled options and the
// listener reach the flight. The jobs come back in the reverse order; the progress counts them
// as they come, and the result has the runs in run order with the settings and the elapsed time
// given. 'A simple model rocket' #1 at the stable step: 6 flights.
TEST(MonteCarloAnalysis, TrajectoriesFlyAsTheirSamplesSayInAnyOrder)
{
    const QtRocket::Test::StableExampleSimulation example =
        QtRocket::Test::loadStableExampleSimulation("A simple model rocket.ork", 0);
    ASSERT_NE(example.simulation, nullptr);
    const MonteCarloSettings settings = builtSettings(
        MonteCarloSettings::builder(4242)
            .runCount(2)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::NORMAL, 0.05)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 0.5)
            .uncertainty(MonteCarloParameter::RECOVERY_DRAG, MonteCarloDistribution::UNIFORM,
                         0.15));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(*example.simulation, settings);
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();

    Progress progress;
    EXPECT_EQ(flyInReverseOrder(*analysis, progress), "");
    EXPECT_EQ(progress, (Progress{{1, 3}, {2, 3}, {3, 3}}));
    ASSERT_EQ(analysis->getState(), State::SUCCEEDED);
    EXPECT_EQ(analysis->jobsInFlight(), 0U);

    const MonteCarloResult result = analysis->result(17);
    EXPECT_EQ(result.getElapsedMillis(), 17);
    EXPECT_TRUE(result.getSettings() == settings);
    EXPECT_EQ(resultDifference(result, serialResult(*example.simulation, *analysis, 17)), "");
    EXPECT_EQ(runsWithoutTheFirstBody(result), 0);
}

// The given samples (the golden's recorded ones) are flown in place of drawn ones, the nominal
// run first as ever.
TEST(MonteCarloAnalysis, GivenSamplesAreFlownInPlaceOfDrawnOnes)
{
    AlphaSource                         source(0.0);
    const MonteCarloSettings            settings = plainSettings(9, 2);
    const std::vector<MonteCarloSample> given{
        MonteCarloSample(1, 101, {{MonteCarloParameter::THRUST, 0.02}}),
        MonteCarloSample(2, -202,
                         {{MonteCarloParameter::WIND_SPEED, 1.0},
                          {MonteCarloParameter::LAUNCH_GUIDE_DIRECTION, 0.1}})};
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), settings, given);
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();

    EXPECT_EQ(sampleDifferences(analysis->getSamples(), given), "");
    EXPECT_EQ(jobDifferences(handOutAll(*analysis), withNominal(settings, given), 3.0),
              std::vector<std::string>(3));
}

/// Whether MonteCarloAnalysis::create() of @p source with @p settings and the given @p samples
/// throws a BugError.
[[nodiscard]] bool givenSamplesAreABug(const Simulation& source, const MonteCarloSettings& settings,
                                       std::vector<MonteCarloSample> samples)
{
    try
    {
        [[maybe_unused]] const Result<MonteCarloAnalysis> analysis =
            MonteCarloAnalysis::create(source, settings, std::move(samples));
    }
    catch (const BugError&)
    {
        return true;
    }
    return false;
}

// The given samples are the runs 1 to the run count in order: anything else is a defect of the
// caller.
TEST(MonteCarloAnalysis, GivenSamplesAreOnePerRunInOrder)
{
    AlphaSource              source(0.0);
    const MonteCarloSettings settings = plainSettings(9, 2);
    EXPECT_TRUE(givenSamplesAreABug(source.simulation(), settings, samplesWithSeeds({1})));
    EXPECT_TRUE(givenSamplesAreABug(source.simulation(), settings, samplesWithSeeds({1, 2, 3})));
    std::vector<MonteCarloSample> swapped = samplesWithSeeds({1, 2});
    std::ranges::reverse(swapped);
    EXPECT_TRUE(givenSamplesAreABug(source.simulation(), settings, std::move(swapped)));
    EXPECT_FALSE(givenSamplesAreABug(source.simulation(), settings, samplesWithSeeds({1, 2})));
}

// Port of MonteCarloSimulationRunnerTest.testUnsafeExtensionsAreRejectedBeforeTheyExecute: the
// analysis is refused when it is made (Java: an UnsafeSimulationExtensionException whose names
// are ["CountingExtension"]; here the failure with its message), and no extension ran.
TEST(MonteCarloAnalysis, UnsafeExtensionsAreRejectedBeforeTheyExecute)
{
    AlphaSource source(0.0);
    const auto  extension = std::make_shared<CountingExtension>(false, false);
    source.simulation().getSimulationExtensions().push_back(extension);
    const MonteCarloSettings settings = plainSettings(13579, 2);

    const Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), settings);
    ASSERT_FALSE(analysis.has_value());
    EXPECT_EQ(analysis.error().code, ErrorCode::INVALID_ARGUMENT);
    EXPECT_EQ(MonteCarloTrajectory::unsafeExtensionNames(source.simulation()),
              std::vector<std::string>{"CountingExtension"});
    EXPECT_EQ(analysis.error().message, refusalNaming("CountingExtension"));
    EXPECT_FALSE(MonteCarloAnalysis::create(source.simulation(), settings, samplesWithSeeds({1, 2}))
                     .has_value());
    EXPECT_EQ(extension->getInitializationCount(), 0);
}

// Of OpenRocket's example extensions, those that may have side effects outside the flight
// (CSVSave, PrintSimulation, StopSimulation: they write; RollControl: it keeps Java's default)
// are refused, AirStart and DampingMoment are safe.
TEST(MonteCarloAnalysis, ExtensionsWithPossibleSideEffectsAreRefused)
{
    const QtRocket::SimulationExtensionOutput quiet = QtRocket::SimulationExtensionOutput::quiet();
    EXPECT_EQ(refusalWith(std::make_shared<QtRocket::CSVSave>(quiet)),
              "INVALID_ARGUMENT: " + refusalNaming("CSVSave"));
    EXPECT_EQ(refusalWith(std::make_shared<QtRocket::PrintSimulation>(quiet)),
              "INVALID_ARGUMENT: " + refusalNaming("Print Simulation Values"));
    EXPECT_EQ(refusalWith(std::make_shared<QtRocket::StopSimulation>(quiet)),
              "INVALID_ARGUMENT: " + refusalNaming("Stop Simulation"));
    EXPECT_EQ(refusalWith(std::make_shared<QtRocket::RollControl>()),
              "INVALID_ARGUMENT: " + refusalNaming("Roll Control"));
    EXPECT_EQ(refusalWith(std::make_shared<QtRocket::AirStart>()), "");
    EXPECT_EQ(refusalWith(std::make_shared<QtRocket::DampingMoment>()), "");
}

// A trajectory that FAILED (Java: a SimulationException) is that trajectory's failure only: its
// message, or Java's class name when it is blank (String.isBlank(): Unicode's white space too, a
// line separator and an ideographic space); the analysis goes on and succeeds, and the failed
// runs land nowhere (getFailureCount()). takeResult() moves out what result() copies, once.
// 'A simple model rocket' #1 at the stable step: the nominal run and run 1 fly, runs 2 to 4 fail
// before they fly.
TEST(MonteCarloAnalysis, AFailedTrajectoryIsThatTrajectorysFailureOnly)
{
    const QtRocket::Test::StableExampleSimulation example =
        QtRocket::Test::loadStableExampleSimulation("A simple model rocket.ork", 0);
    ASSERT_NE(example.simulation, nullptr);
    example.simulation->getSimulationExtensions().push_back(
        std::make_shared<TrajectoryEndingExtension>(std::map<int, TrajectoryEndingExtension::End>{
            {202, {.ending = Ending::FAILURE, .message = "the trajectory cannot fly"}},
            {303, {.ending = Ending::FAILURE, .message = " \t"}},
            {404, {.ending = Ending::FAILURE, .message = "\xE2\x80\xA8\xE3\x80\x80"}}}));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(
        *example.simulation, plainSettings(7, 4), samplesWithSeeds({101, 202, 303, 404}));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();

    Progress progress;
    EXPECT_EQ(flyInReverseOrder(*analysis, progress), "");
    EXPECT_EQ(progress, (Progress{{1, 5}, {2, 5}, {3, 5}, {4, 5}, {5, 5}}));
    ASSERT_EQ(analysis->getState(), State::SUCCEEDED);
    const MonteCarloResult result = analysis->result(0);
    EXPECT_EQ(result.getNominalResult().failureMessage(), std::nullopt);
    EXPECT_EQ(runFailures(result), (std::vector<std::optional<std::string>>{
                                       std::nullopt, "the trajectory cannot fly",
                                       "SimulationException", "SimulationException"}));
    EXPECT_EQ(rangesOfTheFirstBody(result).size(), 1U);
    EXPECT_EQ(result.getFailureCount(firstBodyId(result)), 3);

    const MonteCarloResult taken = analysis->takeResult(5);
    EXPECT_EQ(resultDifference(taken, result), "");
    EXPECT_EQ(taken.getElapsedMillis(), 5);
    EXPECT_THROW(static_cast<void>(analysis->result(0)), BugError);
    EXPECT_THROW(static_cast<void>(analysis->takeResult(0)), BugError);
}

/// Hands out the nominal run and run 1 of @p analysis, runs run 1 on the test's thread, which
/// must end @p outcome without a stop, and hands it back; then the analysis must hand out
/// nothing more, and the nominal run comes back cancelled. "" when all went so, else what did
/// not.
[[nodiscard]] std::string endWithRunOne(MonteCarloAnalysis&    analysis,
                                        SimulationRun::Outcome outcome)
{
    std::vector<Job> jobs = handOut(analysis, 2);
    if (jobs.size() != 2U)
    {
        return "the jobs were not handed out";
    }
    const Job runOne = std::move(jobs.back());
    jobs.pop_back();
    runOnThisThread(runOne);
    if (runOne.run->getOutcome() != outcome || runOne.run->wasStopped())
    {
        return "run 1 ended " + std::string(QtRocket::name(runOne.run->getOutcome()));
    }
    analysis.complete(runOne.index, *runOne.run);
    if (analysis.nextJob().has_value())
    {
        return "a job was handed out after the end";
    }
    completeStopped(analysis, jobs);
    return {};
}

// A trajectory that cancels itself (a SimulationCancelledException while no stop was
// requested) cancels the whole analysis with its message (Java: a CancellationException with
// it). Nothing more is handed out; the job still out comes back and only counts back.
TEST(MonteCarloAnalysis, ATrajectoryThatCancelsItselfCancelsTheAnalysis)
{
    AlphaSource source(0.0);
    source.simulation().getSimulationExtensions().push_back(
        std::make_shared<TrajectoryEndingExtension>(std::map<int, TrajectoryEndingExtension::End>{
            {101, {.ending = Ending::CANCEL, .message = "the extension gave up"}}}));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(
        source.simulation(), plainSettings(7, 2), samplesWithSeeds({101, 202}));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();

    EXPECT_EQ(endWithRunOne(*analysis, SimulationRun::Outcome::CANCELLED), "");
    EXPECT_EQ(analysis->getState(), State::CANCELLED);
    EXPECT_EQ(cancellationText(*analysis), "CANCELLED: the extension gave up");
    EXPECT_EQ(analysis->getException(), nullptr);
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
    EXPECT_EQ(analysis->completedTrajectories(), 0);
    EXPECT_THROW(static_cast<void>(analysis->result(0)), BugError);
    EXPECT_THROW(static_cast<void>(analysis->takeResult(0)), BugError);
}

// cancel() ends the analysis with Java's text: nothing more is handed out, the jobs out come
// back (cancelled: their runs never ran) and only count back; a second cancel() changes
// nothing.
TEST(MonteCarloAnalysis, CancelEndsTheAnalysis)
{
    AlphaSource                source(0.0);
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(7, 2));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    const std::vector<Job> jobs = handOut(*analysis, 2);

    analysis->cancel();
    EXPECT_EQ(analysis->getState(), State::CANCELLED);
    EXPECT_TRUE(analysis->isFinished());
    EXPECT_EQ(cancellationText(*analysis), "CANCELLED: Landing-dispersion analysis was cancelled");
    EXPECT_FALSE(analysis->hasNextJob());
    EXPECT_FALSE(analysis->nextJob().has_value());
    EXPECT_EQ(analysis->jobsInFlight(), 2U);

    completeStopped(*analysis, jobs);
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
    EXPECT_EQ(analysis->completedTrajectories(), 0);
    analysis->cancel();
    EXPECT_EQ(analysis->getState(), State::CANCELLED);
    EXPECT_EQ(analysis->getException(), nullptr);
}

// A trajectory that ended EXCEPTION (Java: a RuntimeException of a worker) fails the whole
// analysis with its exception; the job still out only counts back.
TEST(MonteCarloAnalysis, AnExceptionOfATrajectoryFailsTheAnalysis)
{
    AlphaSource source(0.0);
    source.simulation().getSimulationExtensions().push_back(
        std::make_shared<TrajectoryEndingExtension>(std::map<int, TrajectoryEndingExtension::End>{
            {101, {.ending = Ending::BUG, .message = "Extension implementation bug"}}}));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(
        source.simulation(), plainSettings(7, 2), samplesWithSeeds({101, 202}));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();

    EXPECT_EQ(endWithRunOne(*analysis, SimulationRun::Outcome::EXCEPTION), "");
    EXPECT_EQ(analysis->getState(), State::FAILED);
    EXPECT_TRUE(contains(exceptionText(*analysis), "Extension implementation bug"));
    EXPECT_EQ(cancellationText(*analysis), "");
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
    EXPECT_THROW(static_cast<void>(analysis->result(0)), BugError);
}

/// Hands out the nominal run of @p analysis and hands it back before it ran: first without an
/// exception, then with the exception @p exception, as an executor reports an exception that
/// left SimulationRun::run(). For each, "bug" when complete() threw a BugError, else "ok".
[[nodiscard]] std::vector<std::string> handBackUnrun(MonteCarloAnalysis&       analysis,
                                                     const std::exception_ptr& exception)
{
    std::vector<std::string> outcomes;
    std::optional<Job>       job = analysis.nextJob();
    if (!job.has_value())
    {
        return outcomes;
    }
    for (const std::exception_ptr& reported : {std::exception_ptr(), exception})
    {
        try
        {
            analysis.complete(job->index, *job->run, reported);
            outcomes.emplace_back("ok");
        }
        catch (const BugError&)
        {
            outcomes.emplace_back("bug");
        }
    }
    return outcomes;
}

// An exception that left SimulationRun::run() itself (the run did not run; the executor
// reports it with the job) fails the analysis too; a run that has not run without one is a
// defect of the driver.
TEST(MonteCarloAnalysis, AnExceptionThatLeftTheRunFailsTheAnalysis)
{
    AlphaSource                source(0.0);
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(7, 2));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();

    EXPECT_EQ(
        handBackUnrun(*analysis, std::make_exception_ptr(std::runtime_error("it left the run"))),
        (std::vector<std::string>{"bug", "ok"}));
    EXPECT_EQ(analysis->getState(), State::FAILED);
    EXPECT_EQ(exceptionText(*analysis), "it left the run");
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
}

/// Hands two jobs of @p analysis out and tries to hand them back wrongly and rightly: for each
/// try, "bug" when complete() threw a BugError, else "ok". The tries: an index below 0, one
/// beyond the trajectories, one not handed out, the second job's run as the first's, the first
/// job (stopped), the first job again, the second job (stopped).
[[nodiscard]] std::vector<std::string> handBackTries(MonteCarloAnalysis& analysis)
{
    const std::vector<Job> jobs = handOut(analysis, 2);
    if (jobs.size() != 2U)
    {
        return {};
    }
    const Job& first  = jobs.front();
    const Job& second = jobs.back();
    runOnThisThread(first, true);
    runOnThisThread(second, true);
    const std::vector<std::pair<int, const SimulationRun*>> tries{
        {-1, first.run.get()},
        {analysis.trajectoryCount(), first.run.get()},
        {2, first.run.get()},
        {first.index, second.run.get()},
        {first.index, first.run.get()},
        {first.index, first.run.get()},
        {second.index, second.run.get()}};
    std::vector<std::string> outcomes;
    for (const auto& [index, run] : tries)
    {
        try
        {
            analysis.complete(index, *run);
            outcomes.emplace_back("ok");
        }
        catch (const BugError&)
        {
            outcomes.emplace_back("bug");
        }
    }
    return outcomes;
}

// complete() takes back only a job in flight with its own run, once.
TEST(MonteCarloAnalysis, CompleteTakesBackOnlyTheJobsInFlight)
{
    AlphaSource                source(0.0);
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(7, 2));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    EXPECT_EQ(handBackTries(*analysis),
              (std::vector<std::string>{"bug", "bug", "bug", "bug", "ok", "bug", "ok"}));
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
}

// The cap of decision O-M7-22: eight jobs out per thread.
TEST(MonteCarloAnalysis, AtMostEightJobsPerThreadAreOut)
{
    EXPECT_EQ(MonteCarloAnalysis::maxJobsInFlight(0), 8U);
    EXPECT_EQ(MonteCarloAnalysis::maxJobsInFlight(1), 8U);
    EXPECT_EQ(MonteCarloAnalysis::maxJobsInFlight(4), 32U);
    EXPECT_EQ(QtRocket::name(State::RUNNING), "RUNNING");
    EXPECT_EQ(QtRocket::name(State::SUCCEEDED), "SUCCEEDED");
    EXPECT_EQ(QtRocket::name(State::CANCELLED), "CANCELLED");
    EXPECT_EQ(QtRocket::name(State::FAILED), "FAILED");
}

// =============================================================== MonteCarloAnalysisThreading

/// Removes every recovery device of @p rocket (Java: each RecoveryDevice of getAllChildren()
/// removed from its parent).
void removeRecoveryDevices(QtRocket::Rocket& rocket)
{
    for (QtRocket::RocketComponent* component : rocket.getAllChildren())
    {
        QtRocket::RocketComponent* const parent = component->getParent();
        if (dynamic_cast<QtRocket::RecoveryDevice*>(component) != nullptr && parent != nullptr)
        {
            static_cast<void>(parent->removeChild(component));
        }
    }
}

// Port of MonteCarloSimulationRunnerTest.testBallisticFlightStillProvidesMetrics: without a
// recovery device nothing is a landing body, but the flight branches have their metrics.
TEST(MonteCarloAnalysisThreading, BallisticFlightStillProvidesMetrics)
{
    AlphaSource source(0.0);
    removeRecoveryDevices(source.rocket());
    const MonteCarloSettings settings =
        builtSettings(MonteCarloSettings::builder(13579).runCount(2).uncertainty(
            MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, 0.1));

    const Result<MonteCarloResult> result = runAnalysis(source.simulation(), settings, 2);
    ASSERT_TRUE(result.has_value()) << result.error().toString();
    EXPECT_TRUE(result->getLandingBodies().empty());
    EXPECT_FALSE(result->getFlightBranches().empty());
    EXPECT_EQ(apogeesOfTheFirstBranch(*result), 2);
}

/// Whether runOn() of @p analysis on @p runner throws a BugError.
[[nodiscard]] bool runOnIsABug(MonteCarloAnalysis& analysis, SimulationRunner& runner)
{
    try
    {
        [[maybe_unused]] const Result<MonteCarloResult> result = analysis.runOn(runner);
    }
    catch (const BugError&)
    {
        return true;
    }
    return false;
}

/// What the BugError runOn() of an analysis of @p source with @p settings on a runner of two
/// threads throws says, and how the analysis and the runner are left.
struct ThrownBug
{
    std::string message;
    State       state{State::RUNNING};
    bool        runnerBusy{true};
};

/// See ThrownBug.
[[nodiscard]] ThrownBug bugOfTheAnalysis(const Simulation&         source,
                                         const MonteCarloSettings& settings)
{
    ThrownBug                  thrown;
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(source, settings);
    if (!analysis.has_value())
    {
        ADD_FAILURE() << analysis.error().toString();
        return thrown;
    }
    SimulationRunner runner(2);
    try
    {
        [[maybe_unused]] const Result<MonteCarloResult> result = analysis->runOn(runner);
        ADD_FAILURE() << "runOn() threw nothing";
    }
    catch (const BugError& error)
    {
        thrown.message = error.what();
    }
    thrown.state      = analysis->getState();
    thrown.runnerBusy = runner.isBusy();
    return thrown;
}

// Port of MonteCarloSimulationRunnerTest.testUnexpectedRuntimeFailurePropagatesFromWorker: the
// defect of an extension in a trajectory on a worker (Java: an IllegalStateException; here a
// BugError) leaves runOn(), after the other jobs have ended.
TEST(MonteCarloAnalysisThreading, UnexpectedRuntimeFailurePropagatesFromWorker)
{
    AlphaSource source(0.0);
    const auto  extension = std::make_shared<CountingExtension>(true, true);
    source.simulation().getSimulationExtensions().push_back(extension);

    const ThrownBug thrown = bugOfTheAnalysis(source.simulation(), plainSettings(13579, 2));
    EXPECT_TRUE(contains(thrown.message, "Extension implementation bug")) << thrown.message;
    EXPECT_EQ(thrown.state, State::FAILED);
    EXPECT_FALSE(thrown.runnerBusy);
    EXPECT_GT(extension->getInitializationCount(), 1);
}

// Port of MonteCarloSimulationRunnerTest.testSeparatedBoostersAreSelectableLandingBodies: the
// separated boosters of the multi-stage event rocket are landing bodies, the center booster,
// which lands ballistically, too (Java's fixture: every stage, the ISA, 0.05 s, a wind of
// 0.1 m/s; one thread). Structure only.
TEST(MonteCarloAnalysisThreading, SeparatedBoostersAreSelectableLandingBodies)
{
    QtRocket::Test::TestMultiStageEventTestRocket multi;
    multi.rocket->getSelectedConfiguration().setAllStages();
    Simulation simulation(*multi.rocket);
    simulation.setFlightConfigurationId(multi.fcid);
    simulation.getOptions().setIsaAtmosphere(true);
    simulation.getOptions().setTimeStep(0.05);
    simulation.getOptions().getAverageWindModel().setAverage(0.1);

    const Result<MonteCarloResult> result = runAnalysis(simulation, plainSettings(0, 2), 1);
    ASSERT_TRUE(result.has_value()) << result.error().toString();
    const std::vector<std::string> names = landingBodyNames(*result);
    EXPECT_TRUE(hasName(names, "Center Booster"))
        << "a separated booster must remain selectable when it lands ballistically";
    EXPECT_TRUE(hasName(names, "Side boosters"))
        << "a separated booster with recovery must remain selectable";
}

// Port of MonteCarloSimulationRunnerTest.testRecoveryDragDispersesTheLandingPoint: a spread of
// +-50 % of the recovery drag moves the landing point (the variation reaches the landing
// stepper).
TEST(MonteCarloAnalysisThreading, RecoveryDragDispersesTheLandingPoint)
{
    AlphaSource              source(0.0);
    const MonteCarloSettings settings =
        builtSettings(MonteCarloSettings::builder(987654321).runCount(4).uncertainty(
            MonteCarloParameter::RECOVERY_DRAG, MonteCarloDistribution::UNIFORM, 0.5));

    const Result<MonteCarloResult> result = runAnalysis(source.simulation(), settings, 2);
    ASSERT_TRUE(result.has_value()) << result.error().toString();
    const std::vector<double> ranges = rangesOfTheFirstBody(*result);
    EXPECT_EQ(ranges.size(), 4U);
    EXPECT_GT(spreadOf(ranges), 1.0) << "a +/-50% recovery drag spread must move the landing point";
}

// Port of MonteCarloSimulationRunnerTest.testResultsAreIndependentOfThreadCount: the same
// analysis with turbulence on one thread and on four gives the same samples, and here (where
// the turbulence is QtRocket's deterministic generator) the same results to the last bit; Java
// allows 0.5 m.
TEST(MonteCarloAnalysisThreading, ResultsAreIndependentOfThreadCount)
{
    AlphaSource              source(0.2);
    const MonteCarloSettings settings =
        builtSettings(MonteCarloSettings::builder(24680).runCount(4).uncertainty(
            MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, 0.1));

    const Result<MonteCarloResult> serial   = runAnalysis(source.simulation(), settings, 1);
    const Result<MonteCarloResult> parallel = runAnalysis(source.simulation(), settings, 4);
    ASSERT_TRUE(serial.has_value()) << serial.error().toString();
    ASSERT_TRUE(parallel.has_value()) << parallel.error().toString();
    EXPECT_EQ(runsWithoutTheFirstBody(*serial), 0);
    EXPECT_EQ(resultDifference(*serial, *parallel), "");
}

/// runAnalysis() on two threads, noting the progress in @p progress.
[[nodiscard]] Result<MonteCarloResult> runNotingProgress(const Simulation&         source,
                                                         const MonteCarloSettings& settings,
                                                         Progress&                 progress)
{
    return runAnalysis(source, settings, 2, [&progress](int completed, int total) {
        progress.emplace_back(completed, total);
    });
}

// Port of MonteCarloSimulationRunnerTest.testAnalysisRepeatsExactlyWithoutStochasticWind: the
// progress counts every trajectory of four, the stage is the landing body, and a repeat gives
// the same landing points (here to the last bit; Java allows 1e-9 m).
TEST(MonteCarloAnalysisThreading, AnalysisRepeatsExactlyWithoutStochasticWind)
{
    AlphaSource              source(0.0);
    const std::string        expectedBodyId = source.stageId();
    const MonteCarloSettings settings =
        builtSettings(MonteCarloSettings::builder(1122334).runCount(3).uncertainty(
            MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, 0.1));

    Progress                       progress;
    const Result<MonteCarloResult> first =
        runNotingProgress(source.simulation(), settings, progress);
    const Result<MonteCarloResult> repeat = runAnalysis(source.simulation(), settings, 2);
    ASSERT_TRUE(first.has_value()) << first.error().toString();
    ASSERT_TRUE(repeat.has_value()) << repeat.error().toString();
    EXPECT_EQ(progress, (Progress{{1, 4}, {2, 4}, {3, 4}, {4, 4}}));
    EXPECT_EQ(firstBodyId(*first), expectedBodyId);
    EXPECT_EQ(firstBodyId(*repeat), expectedBodyId);
    EXPECT_EQ(runsWithoutTheFirstBody(*repeat), 0);
    EXPECT_EQ(resultDifference(*first, *repeat), "");
}

/// runOn() of an analysis of @p source with @p settings on @p runner; the refusal when refused.
[[nodiscard]] Result<MonteCarloResult> runOnRunner(const Simulation&         source,
                                                   const MonteCarloSettings& settings,
                                                   SimulationRunner&         runner)
{
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(source, settings);
    if (!analysis.has_value())
    {
        return std::unexpected(analysis.error());
    }
    return analysis->runOn(runner);
}

// Port of MonteCarloSimulationRunnerTest.testRunnerIsReproducibleAndDoesNotMutateSourceSimulation:
// two analyses with turbulence on one runner give the same results (here to the last bit; Java
// allows 5e-4 m), and the simulation keeps no data and its status.
TEST(MonteCarloAnalysisThreading, RunnerIsReproducibleAndDoesNotMutateSourceSimulation)
{
    AlphaSource              source(0.2);
    const MonteCarloSettings settings =
        builtSettings(MonteCarloSettings::builder(123456789).runCount(2).uncertainty(
            MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
            5.0 * std::numbers::pi / 180.0));
    SimulationRunner runner(2);

    const Result<MonteCarloResult> first  = runOnRunner(source.simulation(), settings, runner);
    const Result<MonteCarloResult> repeat = runOnRunner(source.simulation(), settings, runner);
    ASSERT_TRUE(first.has_value()) << first.error().toString();
    ASSERT_TRUE(repeat.has_value()) << repeat.error().toString();
    EXPECT_EQ(source.simulation().getSimulatedData(), nullptr)
        << "analysis must not replace the selected simulation's data";
    EXPECT_EQ(source.simulation().getStatus(), Simulation::Status::NOT_SIMULATED);
    EXPECT_EQ(first->getRunResults().size(), 2U);
    EXPECT_FALSE(first->getLandingBodies().empty());
    EXPECT_EQ(runsWithoutTheFirstBody(*first), 0);
    EXPECT_EQ(resultDifference(*first, *repeat), "");
    EXPECT_FALSE(runner.isBusy());
}

/// runOn() of @p analysis on @p runner whose progress cancels the analysis at the first call.
[[nodiscard]] Result<MonteCarloResult> runCancellingAtFirstProgress(MonteCarloAnalysis& analysis,
                                                                    SimulationRunner&   runner)
{
    return analysis.runOn(runner,
                          [&analysis](int /*completed*/, int /*total*/) { analysis.cancel(); });
}

// A cancel from the progress ends runOn() with Java's text after the jobs out have ended (their
// runs cancelled); the runner is left without jobs.
TEST(MonteCarloAnalysisThreading, ACancelFromTheProgressEndsTheAnalysisAndItsJobs)
{
    AlphaSource                source(0.0);
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(31, 4));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    SimulationRunner runner(2);

    const Result<MonteCarloResult> result = runCancellingAtFirstProgress(*analysis, runner);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::CANCELLED);
    EXPECT_EQ(result.error().message, MonteCarloAnalysis::kCancelledMessage);
    EXPECT_EQ(analysis->getState(), State::CANCELLED);
    EXPECT_EQ(analysis->completedTrajectories(), 1);
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
    EXPECT_FALSE(runner.isBusy());
}

/// The most jobs of @p analysis out when its progress came during runOn() on @p runner (each
/// time one has just come back).
[[nodiscard]] std::size_t mostJobsOutAtAProgress(MonteCarloAnalysis& analysis,
                                                 SimulationRunner&   runner)
{
    std::size_t                    most = 0;
    const Result<MonteCarloResult> result =
        analysis.runOn(runner, [&analysis, &most](int /*completed*/, int /*total*/) {
            most = std::max(most, analysis.jobsInFlight());
        });
    if (!result.has_value())
    {
        ADD_FAILURE() << result.error().toString();
    }
    return most;
}

// runOn() keeps at most eight jobs per thread out: on one thread, with nine trajectories, eight
// are submitted, and seven are out when the first comes back.
TEST(MonteCarloAnalysisThreading, RunOnKeepsAtMostEightJobsPerThreadOut)
{
    AlphaSource                source(0.0);
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(77, 8));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    SimulationRunner runner(1);

    EXPECT_EQ(mostJobsOutAtAProgress(*analysis, runner), 7U);
    EXPECT_EQ(analysis->getState(), State::SUCCEEDED);
    EXPECT_EQ(analysis->completedTrajectories(), 9);
    EXPECT_FALSE(runner.isBusy());
}

/// What the exception that the progress of runOn() of @p analysis on @p runner throws at its
/// first call says, when it leaves runOn(); "" when nothing leaves it.
[[nodiscard]] std::string progressExceptionOf(MonteCarloAnalysis& analysis,
                                              SimulationRunner&   runner)
{
    try
    {
        [[maybe_unused]] const Result<MonteCarloResult> result =
            analysis.runOn(runner, [](int /*completed*/, int /*total*/) {
                throw std::runtime_error("the progress failed");
            });
    }
    catch (const std::runtime_error& error)
    {
        return error.what();
    }
    return {};
}

// An exception of the progress cancels the analysis and its jobs, which end before the
// exception leaves runOn(). Every trajectory fails as it starts (on four threads), so that
// several mostly end before a poll: those after the one whose progress threw only count back.
TEST(MonteCarloAnalysisThreading, AnExceptionOfTheProgressCancelsTheJobs)
{
    AlphaSource                                   source(0.0);
    std::map<int, TrajectoryEndingExtension::End> endings;
    for (const int seed : {5, 101, 102, 103, 104})
    {
        endings.emplace(seed, TrajectoryEndingExtension::End{.ending  = Ending::FAILURE,
                                                             .message = "it cannot fly"});
    }
    source.simulation().getSimulationExtensions().push_back(
        std::make_shared<TrajectoryEndingExtension>(std::move(endings)));
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(
        source.simulation(), plainSettings(5, 4), samplesWithSeeds({101, 102, 103, 104}));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    SimulationRunner runner(4);

    EXPECT_EQ(progressExceptionOf(*analysis, runner), "the progress failed");
    EXPECT_EQ(analysis->getState(), State::CANCELLED);
    EXPECT_EQ(analysis->completedTrajectories(), 1);
    EXPECT_EQ(analysis->jobsInFlight(), 0U);
    EXPECT_FALSE(runner.isBusy());
}

/// Whether runOn() of a new analysis of @p source refuses @p runner while it has a job (one of
/// another analysis): a BugError. The job is then cancelled and the runner polled until it has
/// none.
[[nodiscard]] bool refusesABusyRunner(const Simulation& source, SimulationRunner& runner)
{
    Result<MonteCarloAnalysis> other = MonteCarloAnalysis::create(source, plainSettings(5, 2));
    Result<MonteCarloAnalysis> fresh = MonteCarloAnalysis::create(source, plainSettings(5, 2));
    if (!other.has_value() || !fresh.has_value())
    {
        return false;
    }
    std::optional<Job> job = other->nextJob();
    if (!job.has_value())
    {
        return false;
    }
    const SimulationRunner::JobId id = runner.submit(job->run, {}, nullptr, job->extraListeners());
    const bool                    refused = runOnIsABug(*fresh, runner);
    runner.cancel(id);
    QtRocket::Test::RunnerPoller poller(runner);
    return poller.pollUntilIdle() && refused && fresh->jobsInFlight() == 0U;
}

// runOn() runs a new analysis on a runner of its own: an analysis that has handed out a job, or
// a runner with a job, is a defect of the caller.
TEST(MonteCarloAnalysisThreading, RunOnNeedsANewAnalysisAndAnIdleRunner)
{
    AlphaSource                source(0.0);
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(source.simulation(), plainSettings(5, 2));
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    SimulationRunner       runner(1);
    const std::vector<Job> jobs = handOut(*analysis, 1);
    EXPECT_TRUE(runOnIsABug(*analysis, runner));
    completeStopped(*analysis, jobs);
    EXPECT_FALSE(runner.isBusy());

    EXPECT_TRUE(refusesABusyRunner(source.simulation(), runner));
    EXPECT_FALSE(runner.isBusy());
}

}  // namespace
