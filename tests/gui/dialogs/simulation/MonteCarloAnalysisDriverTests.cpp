#include "QtRocket/gui/dialogs/simulation/MonteCarloAnalysisDriver.h"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "RecordingGuardHook.h"
#include "SimulationRunTestSupport.h"
#include "dialogs/simulation/EndingExtension.h"
#include "dialogs/simulation/FaultyExecutor.h"

// The driver of a landing-dispersion analysis, which the Monte Carlo setup dialog and the Monte
// Carlo report's run dialog share: its jobs, what it tells and in which order, its four ends, what
// it does with a defect between two trajectories, and its owner's cancel() and destruction at
// every moment. The analyses fly 'A simple model rocket'
// #1 at its stored options, a few runs each, on the tests' executor, which runs a job when the
// test says; nothing of a flight's values is checked (the chaotic-flight rule). On the
// application's executor it runs in LandingDispersionDialogThreadsTest and
// MonteCarloReportRunDialogThreadsTest.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloAnalysisDriverTest = Gui::Test::GuiTest;
using Executor                     = Gui::Test::ManualSimulationExecutor;
using EndKind                      = MonteCarloAnalysisDriver::End::Kind;
using Gui::Test::Ending;
using Gui::Test::EndingExtension;
using Gui::Test::FaultyExecutor;
using Progress = std::vector<std::pair<int, int>>;

/// Settings of @p runs runs with a spread of the axial drag.
[[nodiscard]] MonteCarloSettings driverSettings(int runs)
{
    constexpr std::int32_t kSeed = 4711;
    auto                   built =
        MonteCarloSettings::builder(kSeed)
            .runCount(runs)
            .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, 0.05)
            .build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(kSeed).build().value();
    }
    return *built;
}

/// An owner of a driver: the design (declared first: its preference store outlives every
/// trajectory), the tests' executor, stepped, what the driver told, and the driver.
struct DriverOwner
{
    explicit DriverOwner(const std::string& example = Gui::Test::ExampleDesign::kSimpleModelRocket,
                         std::size_t        index   = 0)
      : design(example), simulation(design.simulation(index))
    {
        executor.setMode(Executor::Mode::STEPPED);
    }

    /// Makes the driver of an analysis of @p runs runs (not started).
    void make(int runs)
    {
        Result<std::unique_ptr<MonteCarloAnalysisDriver>> made = MonteCarloAnalysisDriver::create(
            faulty.has_value() ? static_cast<SimulationExecutor&>(*faulty) : executor, &window,
            *simulation, driverSettings(runs),
            {.progressed = [this](int completed, int total) { progressed(completed, total); },
             .ended      = [this](const MonteCarloAnalysisDriver::End& end) { ended(end); }});
        ASSERT_TRUE(made.has_value()) << made.error().toString();
        driver = std::move(*made);
    }

    /// Makes the driver of an analysis of @p runs runs and starts it.
    void start(int runs)
    {
        make(runs);
        ASSERT_NE(driver, nullptr);
        driver->start();
    }

    /// An analysis whose trajectory number @p call (1: the nominal one) ends as @p ending says.
    void startWithAnEnding(int runs, int call, Ending ending, const std::string& message)
    {
        simulation->getSimulationExtensions().push_back(
            std::make_shared<EndingExtension>(call, ending, message));
        simulation->notifyExtensionsChanged();
        start(runs);
    }

    void progressed(int completed, int total)
    {
        progress.emplace_back(completed, total);
        if (duringProgress)
        {
            duringProgress();
        }
    }

    void ended(const MonteCarloAnalysisDriver::End& end)
    {
        ends.push_back(end);
        jobsAtTheEnd = driver != nullptr ? driver->jobsInFlight() : 0;
        if (duringEnd)
        {
            duringEnd();
        }
    }

    /// Has the driver made next run on an executor whose @p call-th submission (1: the nominal
    /// trajectory's) goes wrong as @p fault says.
    void breakTheExecutor(FaultyExecutor::Fault fault, std::size_t call)
    {
        faulty.emplace(executor, fault, call);
    }

    /// Whether the driver told one end, of the kind @p kind, with no job out.
    [[nodiscard]] testing::AssertionResult endedOnce(EndKind kind) const
    {
        if (ends.size() != 1)
        {
            return testing::AssertionFailure() << ends.size() << " ends";
        }
        if (ends.front().kind != kind)
        {
            return testing::AssertionFailure()
                   << "the kind " << static_cast<int>(ends.front().kind);
        }
        if (jobsAtTheEnd != 0)
        {
            return testing::AssertionFailure() << jobsAtTheEnd << " jobs out at the end";
        }
        return testing::AssertionSuccess();
    }

    /// Runs whatever waits and every turn of the event loop: nothing more may be told after it.
    void settle()
    {
        executor.runAll();
        QCoreApplication::processEvents();
    }

    Gui::Test::ExampleDesign                   design;
    std::shared_ptr<Simulation>                simulation;
    Executor                                   executor;
    std::optional<FaultyExecutor>              faulty;
    QWidget                                    window;
    Progress                                   progress;
    std::vector<MonteCarloAnalysisDriver::End> ends;
    std::size_t                                jobsAtTheEnd{0};
    std::function<void()>                      duringProgress;
    std::function<void()>                      duringEnd;
    std::unique_ptr<MonteCarloAnalysisDriver>  driver;
};

/// The message of the BugError @p exception holds; empty for anything else.
[[nodiscard]] std::string bugMessageOf(const std::exception_ptr& exception)
{
    if (exception == nullptr)
    {
        return {};
    }
    try
    {
        std::rethrow_exception(exception);
    }
    catch (const BugError& error)
    {
        return error.what();
    }
    catch (...)
    {
        return {};
    }
}

// --------------------------------------------------------------------------------- the jobs

TEST_F(MonteCarloAnalysisDriverTest, NothingIsSubmittedBeforeStart)
{
    DriverOwner owner;
    owner.make(2);
    ASSERT_NE(owner.driver, nullptr);
    EXPECT_TRUE(owner.executor.submittedJobs().empty());
    EXPECT_EQ(owner.driver->jobsInFlight(), 0U);
    EXPECT_EQ(owner.driver->completedTrajectories(), 0);
    // The nominal trajectory and the two dispersed ones.
    EXPECT_EQ(owner.driver->trajectoryCount(), 3);
    EXPECT_FALSE(owner.driver->isCancelling());
    owner.driver->start();
    EXPECT_EQ(owner.executor.submittedJobs().size(), 3U);
    EXPECT_EQ(owner.driver->jobsInFlight(), 3U);
    // Each a job of the window.
    for (const Executor::SubmittedJob& job : owner.executor.submittedJobs())
    {
        EXPECT_EQ(job.window, &owner.window);
    }
    // Nothing is told from inside start().
    EXPECT_TRUE(owner.progress.empty());
    EXPECT_TRUE(owner.ends.empty());
    EXPECT_THROW(owner.driver->start(), BugError);
}

TEST_F(MonteCarloAnalysisDriverTest, AtMostEightJobsPerThreadAreOut)
{
    for (const std::size_t threads : {1U, 2U})
    {
        DriverOwner owner;
        owner.executor.setThreadCount(threads);
        owner.start(100);
        EXPECT_EQ(owner.executor.submittedJobs().size(), 8U * threads);
        EXPECT_EQ(owner.driver->jobsInFlight(), 8U * threads);
    }
}

TEST_F(MonteCarloAnalysisDriverTest, EachJobThatComesBackIsReplaced)
{
    DriverOwner owner;
    owner.start(9);
    EXPECT_EQ(owner.executor.submittedJobs().size(), 8U);
    ASSERT_TRUE(owner.executor.runNext());
    EXPECT_EQ(owner.executor.submittedJobs().size(), 9U);
    EXPECT_EQ(owner.driver->jobsInFlight(), 8U);
    ASSERT_TRUE(owner.executor.runNext());
    EXPECT_EQ(owner.executor.submittedJobs().size(), 10U);
    EXPECT_EQ(owner.driver->jobsInFlight(), 8U);
    // No trajectory is left to submit: ten in all.
    ASSERT_TRUE(owner.executor.runNext());
    EXPECT_EQ(owner.executor.submittedJobs().size(), 10U);
    EXPECT_EQ(owner.driver->jobsInFlight(), 7U);
    EXPECT_EQ(owner.driver->completedTrajectories(), 3);
    EXPECT_EQ(owner.progress, (Progress{{1, 10}, {2, 10}, {3, 10}}));
}

// --------------------------------------------------------------------------------- the ends

TEST_F(MonteCarloAnalysisDriverTest, TheResultComesAfterTheLastTrajectory)
{
    DriverOwner owner;
    owner.start(2);
    EXPECT_EQ(owner.executor.runAll(), 3U);
    EXPECT_EQ(owner.progress, (Progress{{1, 3}, {2, 3}, {3, 3}}));
    ASSERT_TRUE(owner.endedOnce(EndKind::SUCCEEDED));
    const MonteCarloAnalysisDriver::End& end = owner.ends.front();
    ASSERT_NE(end.result, nullptr);
    const MonteCarloResult& result = *end.result;
    EXPECT_TRUE(end.message.empty());
    EXPECT_EQ(end.exception, nullptr);
    EXPECT_EQ(result.getSettings(), driverSettings(2));
    ASSERT_EQ(result.getRunResults().size(), 2U);
    EXPECT_EQ(result.getRunResults().front().sample().getRunNumber(), 1);
    EXPECT_EQ(result.getRunResults().back().sample().getRunNumber(), 2);
    EXPECT_EQ(result.getNominalResult().sample().getRunNumber(), 0);
    EXPECT_GE(result.getElapsedMillis(), 0);
    // An analysis that has ended is not cancelled any more.
    owner.driver->cancel();
    owner.settle();
    EXPECT_FALSE(owner.driver->isCancelling());
    EXPECT_EQ(owner.ends.size(), 1U);
    EXPECT_EQ(owner.progress.size(), 3U);
}

TEST_F(MonteCarloAnalysisDriverTest, CancelWaitsForEveryJob)
{
    DriverOwner owner;
    owner.start(5);
    owner.driver->cancel();
    EXPECT_TRUE(owner.driver->isCancelling());
    EXPECT_EQ(owner.executor.cancelledJobs().size(), 6U);
    EXPECT_EQ(owner.driver->jobsInFlight(), 6U);
    EXPECT_TRUE(owner.ends.empty());
    // A second Cancel changes nothing.
    owner.driver->cancel();
    EXPECT_EQ(owner.executor.cancelledJobs().size(), 6U);
    // The jobs come back one by one; the end comes with the last.
    for (int job = 0; job < 5; ++job)
    {
        ASSERT_TRUE(owner.executor.runNext());
        EXPECT_TRUE(owner.ends.empty());
    }
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.endedOnce(EndKind::CANCELLED));
    EXPECT_EQ(owner.ends.front().result, nullptr);
    EXPECT_TRUE(owner.progress.empty());
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
    EXPECT_TRUE(owner.executor.abandonedJobs().empty());
}

TEST_F(MonteCarloAnalysisDriverTest, NoProgressIsToldAfterCancel)
{
    DriverOwner owner;
    owner.start(20);
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.executor.runNext());
    owner.driver->cancel();
    owner.settle();
    EXPECT_TRUE(owner.endedOnce(EndKind::CANCELLED));
    EXPECT_EQ(owner.progress, (Progress{{1, 21}, {2, 21}}));
    // Nothing more was submitted: the eight of the start and the two that replaced those that
    // came back.
    EXPECT_EQ(owner.executor.submittedJobs().size(), 10U);
}

TEST_F(MonteCarloAnalysisDriverTest, CancelWithoutAJobOutEndsAtOnce)
{
    DriverOwner owner;
    owner.make(2);
    owner.driver->cancel();
    EXPECT_TRUE(owner.endedOnce(EndKind::CANCELLED));
    // It can still be started, and nothing runs.
    owner.driver->start();
    EXPECT_TRUE(owner.executor.submittedJobs().empty());
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
}

TEST_F(MonteCarloAnalysisDriverTest, ATrajectoryThatCancelsItselfFailsTheAnalysis)
{
    DriverOwner owner;
    owner.startWithAnEnding(4, 2, Ending::CANCEL, "stopped by the extension");
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.endedOnce(EndKind::FAILED));
    EXPECT_EQ(owner.ends.front().message, "stopped by the extension");
    EXPECT_EQ(owner.ends.front().result, nullptr);
    EXPECT_EQ(owner.ends.front().exception, nullptr);
    // The three others were abandoned before the end was told, and none runs.
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 3U);
    EXPECT_EQ(owner.executor.runAll(), 0U);
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
    EXPECT_EQ(owner.progress, (Progress{{1, 5}}));
}

TEST_F(MonteCarloAnalysisDriverTest, ABlankCancellationHasJavasClassName)
{
    DriverOwner owner;
    owner.startWithAnEnding(2, 1, Ending::CANCEL, " \t");
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.endedOnce(EndKind::FAILED));
    EXPECT_EQ(owner.ends.front().message, "CancellationException");
}

TEST_F(MonteCarloAnalysisDriverTest, AnExceptionThatLeavesATrajectoryIsHandedOver)
{
    DriverOwner owner;
    owner.startWithAnEnding(4, 1, Ending::BUG, "the extension broke");
    ASSERT_TRUE(owner.executor.runNext());
    // Not reported by the driver (GuiTest fails for a report nobody expects).
    ASSERT_TRUE(owner.endedOnce(EndKind::EXCEPTION));
    EXPECT_NE(bugMessageOf(owner.ends.front().exception).find("the extension broke"),
              std::string::npos);
    EXPECT_TRUE(owner.ends.front().message.empty());
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 4U);
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
    EXPECT_TRUE(owner.progress.empty());
}

TEST_F(MonteCarloAnalysisDriverTest, AnUnsafeExtensionIsRefusedBeforeAnythingIsSubmitted)
{
    // "Simulation extensions" #2 flies with Roll Control.
    const Gui::Test::ExampleDesign    design("Simulation extensions.ork");
    const std::shared_ptr<Simulation> simulation = design.simulation(1);
    Executor                          executor;
    const QWidget                     window;
    const auto                        made =
        MonteCarloAnalysisDriver::create(executor, &window, *simulation, driverSettings(2), {});
    ASSERT_FALSE(made.has_value());
    EXPECT_EQ(made.error().message,
              "Landing-dispersion analysis cannot run extensions with possible external side "
              "effects: Roll Control. Disable them before starting the analysis.");
    EXPECT_TRUE(executor.submittedJobs().empty());
}

TEST_F(MonteCarloAnalysisDriverTest, AnOwnerMayHearNothing)
{
    const Gui::Test::ExampleDesign    design(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const std::shared_ptr<Simulation> simulation = design.simulation(0);
    Executor                          executor(Executor::Mode::STEPPED);
    const auto                        made =
        MonteCarloAnalysisDriver::create(executor, nullptr, *simulation, driverSettings(2), {});
    ASSERT_TRUE(made.has_value());
    (*made)->start();
    EXPECT_EQ(executor.runAll(), 3U);
    EXPECT_EQ((*made)->completedTrajectories(), 3);
    EXPECT_EQ((*made)->jobsInFlight(), 0U);
}

// ----------------------------------------------------------- a defect between two trajectories

TEST_F(MonteCarloAnalysisDriverTest, ASubmissionThatFailsEndsTheAnalysis)
{
    // Eight of twelve trajectories are out, and the first one that comes back makes room for the
    // ninth, which the executor refuses: without an end, the owner would wait for good.
    DriverOwner owner;
    owner.breakTheExecutor(FaultyExecutor::Fault::REFUSES, 9);
    owner.start(11);
    ASSERT_TRUE(owner.executor.runNext());
    // Handed over, not reported by the driver.
    ASSERT_TRUE(owner.endedOnce(EndKind::EXCEPTION));
    EXPECT_THROW(std::rethrow_exception(owner.ends.front().exception), FaultyExecutor::Refusal);
    EXPECT_EQ(owner.ends.front().result, nullptr);
    EXPECT_TRUE(owner.ends.front().message.empty());
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 7U);
    EXPECT_TRUE(owner.executor.waitingJobs().empty());
    EXPECT_EQ(owner.progress, (Progress{{1, 12}}));
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
}

TEST_F(MonteCarloAnalysisDriverTest, ATrajectoryThatIsNotTakenBackEndsTheAnalysis)
{
    // MonteCarloAnalysis::complete() refuses the second report of the nominal trajectory.
    DriverOwner owner;
    owner.breakTheExecutor(FaultyExecutor::Fault::REPORTS_TWICE, 1);
    owner.start(2);
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.endedOnce(EndKind::EXCEPTION));
    EXPECT_NE(bugMessageOf(owner.ends.front().exception).find("a trajectory that is not in flight"),
              std::string::npos);
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 2U);
    EXPECT_EQ(owner.progress, (Progress{{1, 3}}));
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
}

TEST_F(MonteCarloAnalysisDriverTest, AProgressThatThrowsEndsTheAnalysis)
{
    DriverOwner owner;
    owner.duringProgress = [] { bug("the owner broke"); };
    owner.start(4);
    ASSERT_TRUE(owner.executor.runNext());
    ASSERT_TRUE(owner.endedOnce(EndKind::EXCEPTION));
    EXPECT_NE(bugMessageOf(owner.ends.front().exception).find("the owner broke"),
              std::string::npos);
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 4U);
    owner.settle();
    EXPECT_EQ(owner.ends.size(), 1U);
    EXPECT_EQ(owner.progress.size(), 1U);
}

TEST_F(MonteCarloAnalysisDriverTest, ASubmissionThatFailsInStartIsTheCallers)
{
    // Nothing is told from inside start(): the owner drops the driver, and the two trajectories
    // that were submitted go with it.
    DriverOwner owner;
    owner.breakTheExecutor(FaultyExecutor::Fault::REFUSES, 3);
    owner.make(4);
    ASSERT_NE(owner.driver, nullptr);
    EXPECT_THROW(owner.driver->start(), FaultyExecutor::Refusal);
    EXPECT_EQ(owner.driver->jobsInFlight(), 2U);
    owner.driver.reset();
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 2U);
    owner.settle();
    EXPECT_TRUE(owner.progress.empty());
    EXPECT_TRUE(owner.ends.empty());
}

TEST_F(MonteCarloAnalysisDriverTest, WhatAnEndThrowsIsReportedAndNoSecondEndFollows)
{
    const Gui::Test::RecordingGuardHook hook;
    DriverOwner                         owner;
    owner.duringEnd = [] { bug("the owner's end broke"); };
    owner.start(2);
    EXPECT_EQ(owner.executor.runAll(), 3U);
    owner.settle();
    EXPECT_TRUE(owner.endedOnce(EndKind::SUCCEEDED));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_TRUE(hook.failures().front().message.contains(QStringLiteral("the owner's end broke")));
}

TEST_F(MonteCarloAnalysisDriverTest, WhatAProgressThrowsAfterTheDriverWentIsReported)
{
    const Gui::Test::RecordingGuardHook hook;
    DriverOwner                         owner;
    owner.duringProgress = [&owner] {
        owner.driver.reset();
        bug("the owner broke");
    };
    owner.start(4);
    ASSERT_TRUE(owner.executor.runNext());
    owner.settle();
    EXPECT_TRUE(owner.ends.empty());
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 4U);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_TRUE(hook.failures().front().message.contains(QStringLiteral("the owner broke")));
}

// ------------------------------------------------------------------- the owner's interference

TEST_F(MonteCarloAnalysisDriverTest, ADriverDestroyedWhileItRunsAbandonsItsJobs)
{
    DriverOwner owner;
    owner.start(5);
    ASSERT_TRUE(owner.executor.runNext());
    owner.driver.reset();
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 5U);
    owner.settle();
    EXPECT_EQ(owner.progress.size(), 1U);
    EXPECT_TRUE(owner.ends.empty());
    EXPECT_EQ(owner.executor.submittedJobs().size(), 6U);
}

TEST_F(MonteCarloAnalysisDriverTest, ADriverDestroyedWhileItCancelsTellsNoEnd)
{
    DriverOwner owner;
    owner.start(2);
    owner.driver->cancel();
    owner.driver.reset();
    owner.settle();
    EXPECT_TRUE(owner.ends.empty());
}

TEST_F(MonteCarloAnalysisDriverTest, ADriverDestroyedInAProgressSubmitsNothingMore)
{
    DriverOwner owner;
    owner.duringProgress = [&owner] { owner.driver.reset(); };
    owner.start(20);
    ASSERT_TRUE(owner.executor.runNext());
    EXPECT_EQ(owner.driver, nullptr);
    EXPECT_EQ(owner.executor.submittedJobs().size(), 8U);
    EXPECT_EQ(owner.executor.abandonedJobs().size(), 7U);
    owner.settle();
    EXPECT_EQ(owner.progress.size(), 1U);
    EXPECT_TRUE(owner.ends.empty());
}

TEST_F(MonteCarloAnalysisDriverTest, ADriverDestroyedInTheLastProgressTellsNoEnd)
{
    DriverOwner owner;
    owner.duringProgress = [&owner] {
        if (owner.progress.size() == 3)
        {
            owner.driver.reset();
        }
    };
    owner.start(2);
    EXPECT_EQ(owner.executor.runAll(), 3U);
    owner.settle();
    EXPECT_EQ(owner.driver, nullptr);
    EXPECT_TRUE(owner.ends.empty());
}

TEST_F(MonteCarloAnalysisDriverTest, ACancelInAProgressSubmitsNothingMore)
{
    DriverOwner owner;
    owner.duringProgress = [&owner] { owner.driver->cancel(); };
    owner.start(20);
    ASSERT_TRUE(owner.executor.runNext());
    EXPECT_EQ(owner.executor.submittedJobs().size(), 8U);
    EXPECT_EQ(owner.executor.cancelledJobs().size(), 7U);
    EXPECT_TRUE(owner.ends.empty());
    owner.settle();
    EXPECT_TRUE(owner.endedOnce(EndKind::CANCELLED));
    EXPECT_EQ(owner.progress.size(), 1U);
}

TEST_F(MonteCarloAnalysisDriverTest, ACancelInTheLastProgressIsTheEnd)
{
    // The user's Cancel wins over a result nobody has heard of yet: no job is out, so that the end
    // comes from inside cancel(), and no SUCCEEDED follows.
    DriverOwner owner;
    owner.duringProgress = [&owner] {
        if (owner.progress.size() == 3)
        {
            owner.driver->cancel();
        }
    };
    owner.start(2);
    EXPECT_EQ(owner.executor.runAll(), 3U);
    owner.settle();
    EXPECT_TRUE(owner.endedOnce(EndKind::CANCELLED));
}

/// Has @p owner destroy its driver in what it is told of the end, as the two dialogs' owners may.
void destroyInItsEnd(DriverOwner& owner)
{
    owner.duringEnd = [&owner] { owner.driver.reset(); };
}

/// Whether @p owner was told one end, of the kind @p kind, and has no driver since.
[[nodiscard]] testing::AssertionResult wentInItsEnd(DriverOwner& owner, EndKind kind)
{
    owner.settle();
    if (owner.driver != nullptr)
    {
        return testing::AssertionFailure() << "the driver is still there";
    }
    return owner.endedOnce(kind);
}

TEST_F(MonteCarloAnalysisDriverTest, ADriverMayBeDestroyedInItsEnd)
{
    DriverOwner succeeded;
    destroyInItsEnd(succeeded);
    succeeded.start(2);
    EXPECT_TRUE(wentInItsEnd(succeeded, EndKind::SUCCEEDED));

    DriverOwner cancelled;
    destroyInItsEnd(cancelled);
    cancelled.start(2);
    cancelled.driver->cancel();
    EXPECT_TRUE(wentInItsEnd(cancelled, EndKind::CANCELLED));

    // From inside cancel().
    DriverOwner cancelledAtOnce;
    destroyInItsEnd(cancelledAtOnce);
    cancelledAtOnce.make(2);
    cancelledAtOnce.driver->cancel();
    EXPECT_EQ(cancelledAtOnce.driver, nullptr);
    EXPECT_TRUE(wentInItsEnd(cancelledAtOnce, EndKind::CANCELLED));

    DriverOwner failed;
    destroyInItsEnd(failed);
    failed.startWithAnEnding(2, 1, Ending::CANCEL, "stopped");
    EXPECT_TRUE(wentInItsEnd(failed, EndKind::FAILED));

    DriverOwner broken;
    destroyInItsEnd(broken);
    broken.startWithAnEnding(2, 1, Ending::BUG, "broke");
    EXPECT_TRUE(wentInItsEnd(broken, EndKind::EXCEPTION));
}

}  // namespace

}  // namespace QtRocket::Gui
