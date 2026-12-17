// OptimizationWorker (dialogs/optimization/: OpenRocket's OptimizationWorker, the driver of the
// Rocket optimization dialog) on the GUI thread:
// - OptimizationWorkerGolden: stability cases of the optimizer goldens (GoldenOptimizer.h,
//   tools/openrocket-analysis' family optimizer), set up as the dialog sets them up
//   (setUpGoldenOptimizerCase()) and run through the worker, give OpenRocket's path (the steps the
//   dialog hears, the lazy evaluation list, what the function's listener heard, the optimum:
//   goldenOptimizerDifferences() empty), also when the dialog's simulation changes during the run
//   (OpenRocket bug 163) and when everything waits for a long purge interval;
// - OptimizationWorkerTest: stops (OpenRocket bug 161: before and during the first evaluations,
//   in the middle, during a batch of flights), the flights of a flight goal on the tests'
//   executor (jobs of the window, at most kFlightsPerThread a thread, a failure, a calculation
//   error, a defect, the values supplied in the order of the points whatever order the flights end
//   in), the initial point that cannot be read, the destruction;
// - OptimizationWorkerThreadsTest (QTROCKET_GUI_THREADED_SUITES): a flight goal on the
//   application's executor, its flights on worker threads, takes the path of the core's
//   synchronous run.
// The flight goals fly copies of "A simple model rocket" #1 that end at their first step (the
// tests' parameter "Launch mass", the largest mass of the flight: deterministic and cheap); their
// values are compared only with QtRocket's own synchronous run of the same function (the core's
// SynchronousOptimizationDriver), never pinned (the chaotic-flight rule).

#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QObject>
#include <QString>
#include <QTest>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/IdentitySimulationDomain.h"
#include "QtRocket/optimization/MinimizationGoal.h"
#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationCache.h"
#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationGoal.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/RocketOptimizationFunction.h"
#include "QtRocket/optimization/RocketOptimizationListener.h"
#include "QtRocket/optimization/SimulationBasedParameter.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/SimulationModifierDefinitions.h"
#include "QtRocket/optimization/SynchronousOptimizationDriver.h"
#include "QtRocket/plot/OptimizationPlotModel.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/simulation/EventQueue.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"
#include "QtRocket/simulation/listeners/RunSampleListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "RecordingGuardHook.h"
#include "SimulationRunTestSupport.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenOptimizer.h"
#include "optimization/OptimizerPathTranscript.h"

namespace QtRocket::Gui
{

namespace
{

using OptimizationWorkerGolden      = Gui::Test::GuiTest;
using OptimizationWorkerTest        = Gui::Test::GuiTest;
using OptimizationWorkerThreadsTest = Gui::Test::GuiTest;
using Gui::Test::ManualSimulationExecutor;
using Gui::Test::RunFailure;
using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::GoldenOptimizerRun;
using QtRocket::Test::GoldenOptimizerSetup;
using Mode      = ManualSimulationExecutor::Mode;
using Status    = FunctionOptimizer::Status;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// The golden cases the worker runs: the golden section search and the multidirectional search
/// of fin heights ('A simple model rocket', stability goals: no flight).
constexpr std::string_view kGoldenSectionCase    = "seek-2-cal-fin-height";
constexpr std::string_view kMultidirectionalCase = "seek-2-cal-fin-height-nose-length";

/// The most turns of the event loop a test waits for something (a failure, never a hang).
constexpr int kMaxTurns = 100000;

/// The safety net of the waits for real threads: it fails the test instead of hanging it.
constexpr int kThreadsSafetyNetMilliseconds = 120000;

/// The most flights a worker submits at a time on an executor of one thread.
constexpr std::size_t kOneThreadsFlights = OptimizationWorker::kFlightsPerThread;

// ============================================================================== the hand-overs

/// What a worker tells (listen()), in order.
struct WorkerRecord
{
    std::vector<FunctionEvaluationData> heard;
    std::vector<OptimizationStepData>   steps;
    /// The sizes of the hand-overs of evaluations and of steps.
    std::vector<std::size_t> evaluationHandOvers;
    std::vector<std::size_t> stepHandOvers;
    /// The steps whose new point (inside the unit cube) was not heard as an evaluation before the
    /// step (the dialog's best value reads it there).
    int                  stepsAheadOfTheirPoint{0};
    int                  doneCount{0};
    std::optional<Error> error;
    /// Whether the worker said it was running when it emitted done().
    bool runningAtDone{false};
    /// What the test does after each hand-over of evaluations, and of steps.
    std::function<void()> afterEvaluations;
    std::function<void()> afterSteps;
};

/// Records what @p worker tells into @p record, which outlives the worker.
void listen(OptimizationWorker& worker, WorkerRecord& record)
{
    QObject::connect(&worker, &OptimizationWorker::functionEvaluated, &worker,
                     [&record](const std::vector<FunctionEvaluationData>& data) {
                         record.evaluationHandOvers.push_back(data.size());
                         record.heard.insert(record.heard.end(), data.begin(), data.end());
                         if (record.afterEvaluations)
                         {
                             record.afterEvaluations();
                         }
                     });
    QObject::connect(
        &worker, &OptimizationWorker::optimizationStepTaken, &worker,
        [&record](const std::vector<OptimizationStepData>& data) {
            record.stepHandOvers.push_back(data.size());
            for (const OptimizationStepData& step : data)
            {
                if (!OptimizationCache::isOutsideRange(step.newPoint) &&
                    OptimizationPlotModel::findEvaluation(record.heard, step.newPoint) == nullptr)
                {
                    ++record.stepsAheadOfTheirPoint;
                }
                record.steps.push_back(step);
            }
            if (record.afterSteps)
            {
                record.afterSteps();
            }
        });
    QObject::connect(&worker, &OptimizationWorker::done, &worker,
                     [&record, &worker](const std::optional<Error>& error) {
                         ++record.doneCount;
                         record.error         = error;
                         record.runningAtDone = worker.isRunning();
                     });
}

/// Turns of the event loop, the waiting jobs of @p executor run after each, until the worker
/// that @p record hears is done (at most kMaxTurns); whether it is.
[[nodiscard]] bool runToTheEnd(const WorkerRecord& record, ManualSimulationExecutor& executor)
{
    for (int turn = 0; turn < kMaxTurns && record.doneCount == 0; ++turn)
    {
        QCoreApplication::processEvents();
        if (executor.mode() != Mode::NEVER)
        {
            static_cast<void>(executor.runAll());
        }
    }
    return record.doneCount > 0;
}

/// Turns of the event loop until @p worker has @p count flights submitted and not ended (at most
/// kMaxTurns); whether it has.
[[nodiscard]] bool turnUntilFlightsPending(const OptimizationWorker& worker, std::size_t count)
{
    for (int turn = 0; turn < kMaxTurns && worker.pendingFlights().size() != count; ++turn)
    {
        QCoreApplication::processEvents();
    }
    return worker.pendingFlights().size() == count;
}

/// Turns of the event loop until @p executor was given @p count jobs (at most kMaxTurns);
/// whether it was.
[[nodiscard]] bool turnUntilSubmitted(const ManualSimulationExecutor& executor, std::size_t count)
{
    for (int turn = 0; turn < kMaxTurns && executor.submittedJobs().size() != count; ++turn)
    {
        QCoreApplication::processEvents();
    }
    return executor.submittedJobs().size() == count;
}

/// @p count turns of the event loop.
void processTurns(int count)
{
    for (int turn = 0; turn < count; ++turn)
    {
        QCoreApplication::processEvents();
    }
}

/// The run @p worker made, as the core's goldens take it: the optimizer's status, evaluations and
/// optimum, and what @p record heard.
[[nodiscard]] GoldenOptimizerRun runOf(const OptimizationWorker& worker, const WorkerRecord& record)
{
    GoldenOptimizerRun run;
    run.error = record.error;
    run.steps = record.steps;
    run.heard = record.heard;
    if (const FunctionOptimizer* const optimizer = worker.optimizer(); optimizer != nullptr)
    {
        run.status       = optimizer->status();
        run.evaluations  = optimizer->cache().evaluations();
        run.optimum      = optimizer->optimumPoint();
        run.optimumValue = optimizer->optimumValue();
    }
    return run;
}

/// At most this many lines of differences are reported.
constexpr std::size_t kMaxReportedLines = 40;

[[nodiscard]] testing::AssertionResult noDifferences(std::string_view                what,
                                                     const std::vector<std::string>& differences)
{
    if (differences.empty())
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    failure << what << " differs from OpenRocket's in " << differences.size() << " ways:";
    for (std::size_t i = 0; i < differences.size() && i < kMaxReportedLines; i++)
    {
        failure << "\n  " << differences[i];
    }
    return failure;
}

// ============================================================================== the golden cases

/// A case of the optimizer goldens set up as the dialog sets it up, on its example loaded and
/// settled as the core's goldens load it. The design is declared first: the copy's simulations
/// share its preference store.
struct GoldenCase
{
    LoadedDocument       loaded;
    GoldenOptimizerCase  golden;
    GoldenOptimizerSetup setup;
};

/// The golden case @p name set up; null, and a test failure, when it cannot be.
[[nodiscard]] std::unique_ptr<GoldenCase> setUpGoldenCase(std::string_view name)
{
    Result<GoldenOptimizerCase> golden = QtRocket::Test::loadGoldenOptimizerCase(name);
    if (!golden.has_value())
    {
        ADD_FAILURE() << "the optimizer golden " << name << ": " << golden.error().message;
        return nullptr;
    }
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(golden->example);
    if (example == nullptr)
    {
        ADD_FAILURE() << "no example " << golden->example;
        return nullptr;
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << golden->example << " did not load: " << loaded.error().message;
        return nullptr;
    }
    const Result<QtRocket::Test::GoldenOptimizerManifest>& manifest =
        QtRocket::Test::goldenOptimizerManifest();
    if (!manifest.has_value())
    {
        ADD_FAILURE() << "the optimizer goldens' manifest: " << manifest.error().message;
        return nullptr;
    }
    Result<GoldenOptimizerSetup> setup =
        QtRocket::Test::setUpGoldenOptimizerCase(*golden, *loaded->document, manifest->mach);
    if (!setup.has_value())
    {
        ADD_FAILURE() << name << " could not be set up: " << setup.error().message;
        return nullptr;
    }
    const std::vector<std::string> differences =
        QtRocket::Test::goldenOptimizerSetupDifferences(*golden, *setup);
    if (!differences.empty())
    {
        ADD_FAILURE() << noDifferences(std::format("{}'s set-up", name), differences).message();
        return nullptr;
    }
    return std::make_unique<GoldenCase>(GoldenCase{
        .loaded = std::move(*loaded), .golden = std::move(*golden), .setup = std::move(*setup)});
}

/// A worker of @p goldenCase's parameter, goal, domain and modifiers on @p executor, its flights
/// jobs of @p window, which hands over at the end of every turn (a purge interval of 0).
[[nodiscard]] std::unique_ptr<OptimizationWorker> goldenWorker(const GoldenCase&   goldenCase,
                                                               SimulationExecutor& executor,
                                                               const QObject*      window)
{
    auto worker = std::make_unique<OptimizationWorker>(
        executor, window, goldenCase.setup.parameter, goldenCase.setup.goal,
        goldenCase.setup.domain, goldenCase.setup.modifiers);
    worker->setPurgeInterval(std::chrono::milliseconds{0});
    return worker;
}

/// Whether the worker of @p goldenCase, heard by @p record and run to its end, took the golden's
/// path: no flight, every step after its point's evaluation, OpenRocket's steps, evaluations and
/// optimum.
[[nodiscard]] testing::AssertionResult tookTheGoldenPath(const GoldenCase&               goldenCase,
                                                         const OptimizationWorker&       worker,
                                                         const WorkerRecord&             record,
                                                         const ManualSimulationExecutor& executor)
{
    if (record.doneCount != 1 || record.runningAtDone || worker.isRunning())
    {
        return testing::AssertionFailure()
               << "done() came " << record.doneCount << " times, or while running";
    }
    if (!executor.submittedJobs().empty())
    {
        return testing::AssertionFailure() << "a stability goal flew";
    }
    if (record.stepsAheadOfTheirPoint != 0)
    {
        return testing::AssertionFailure()
               << record.stepsAheadOfTheirPoint << " steps came before their point's evaluation";
    }
    return noDifferences(
        std::format("{}'s path", goldenCase.golden.name),
        QtRocket::Test::goldenOptimizerDifferences(goldenCase.golden, runOf(worker, record)));
}

/// Whether @p steps are the first steps of @p golden: their points and step sizes exactly.
[[nodiscard]] testing::AssertionResult areTheGoldensFirstSteps(
    const GoldenOptimizerCase& golden, const std::vector<OptimizationStepData>& steps)
{
    if (steps.size() > golden.steps.size())
    {
        return testing::AssertionFailure() << steps.size() << " steps, more than the golden's";
    }
    for (std::size_t i = 0; i < steps.size(); i++)
    {
        const OptimizationStepData& expected = golden.steps[i];
        if (!QtRocket::Test::sameOptimizationPoint(expected.oldPoint, steps[i].oldPoint) ||
            !QtRocket::Test::sameOptimizationPoint(expected.newPoint, steps[i].newPoint) ||
            !QtRocket::Test::sameOptimizerDouble(expected.stepSize, steps[i].stepSize))
        {
            return testing::AssertionFailure()
                   << "step " << i + 1 << " is " << steps[i].newPoint.toString() << ", not "
                   << expected.newPoint.toString();
        }
    }
    return testing::AssertionSuccess();
}

/// What the dialog does with every hand-over of steps (GeneralOptimizationDialog.java:793-803):
/// the newest step's point written into its simulation with the modifiers; and what no dialog
/// does, to show that the evaluations never read that simulation (OpenRocket bug 163): the
/// working copy's nose cone made twice as long as it was, which moves the CP and the CG.
class EditTheDialogsSimulation
{
public:
    EditTheDialogsSimulation(GoldenCase& goldenCase, const WorkerRecord& record)
      : m_case(&goldenCase),
        m_record(&record),
        m_nose(dynamic_cast<SymmetricComponent*>(
            &Gui::Test::componentNamed(*goldenCase.setup.copy, "Nose cone"))),
        m_length(m_nose == nullptr ? 0.0 : m_nose->getLength())
    {
        EXPECT_NE(m_nose, nullptr);
    }

    void operator()() const
    {
        const OptimizationPoint& point = m_record->steps.back().newPoint;
        for (std::size_t i = 0; i < point.dim(); i++)
        {
            EXPECT_TRUE(m_case->setup.modifiers[i]
                            ->modify(*m_case->setup.simulation, point.get(i))
                            .has_value());
        }
        if (m_nose != nullptr)
        {
            m_nose->setLength(2.0 * m_length);
        }
    }

private:
    GoldenCase*         m_case;
    const WorkerRecord* m_record;
    SymmetricComponent* m_nose;
    double              m_length;
};

/// Stops @p worker once @p record has heard at least @p evaluations evaluations and @p steps steps
/// (the dialog's Stop, from one of the worker's hand-overs).
class StopOnceHeard
{
public:
    StopOnceHeard(OptimizationWorker& worker, const WorkerRecord& record, std::size_t evaluations,
                  std::size_t steps)
      : m_worker(&worker), m_record(&record), m_evaluations(evaluations), m_steps(steps)
    {
    }

    void operator()() const
    {
        if (m_record->heard.size() >= m_evaluations && m_record->steps.size() >= m_steps)
        {
            m_worker->stop();
        }
    }

private:
    OptimizationWorker* m_worker;
    const WorkerRecord* m_record;
    std::size_t         m_evaluations;
    std::size_t         m_steps;
};

// ============================================================================== flight goals

/// Ends a flight at its first step: a SIMULATION_END event then (an end listener, as
/// ApogeeEndListener ends a flight at its apogee).
class EndAtFirstStep final : public CloneableSimulationListener<EndAtFirstStep>
{
public:
    void postStep(SimulationStatus& status) override
    {
        status.getEventQueue().add(
            FlightEvent(FlightEvent::Type::SIMULATION_END, status.getSimulationTime()));
    }

    [[nodiscard]] bool isSystemListener() const override { return true; }
};

/// The tests' flight parameter "Launch mass": the largest mass of a flight that ends at its first
/// step (it depends on the design, not on the flight's numerics), with a listener that fails the
/// flight as @p failure says, if any.
class LaunchMassParameter final : public SimulationBasedParameter
{
public:
    explicit LaunchMassParameter(std::optional<RunFailure> failure = std::nullopt)
      : m_failure(failure)
    {
    }

    [[nodiscard]] std::string      getName() const override { return "Launch mass"; }
    [[nodiscard]] std::string_view getNameKey() const override
    {
        return "LaunchMassParameter.name";
    }
    [[nodiscard]] UnitGroupId getUnitGroup() const override { return UnitGroupId::MASS; }

    [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> simulationListeners()
        const override
    {
        std::vector<std::shared_ptr<SimulationListener>> listeners{
            std::make_shared<EndAtFirstStep>()};
        if (m_failure.has_value())
        {
            listeners.push_back(Gui::Test::failingRunListener(*m_failure));
        }
        return listeners;
    }

protected:
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override
    {
        return simulatedData.getBranch(0).getMaximum(
            FlightDataType::builtin(FlightDataTypeId::TYPE_MASS));
    }

private:
    std::optional<RunFailure> m_failure;
};

/// A flight goal of "A simple model rocket" #1, minimized: the launch mass of the design's copy
/// as the dialog makes it, by the lengths of the nose cone and the body tube, without a required
/// stability.
struct FlightCase
{
    Gui::Test::OptimizationExample          example;
    std::shared_ptr<Simulation>             simulation;
    Modifiers                               modifiers;
    std::shared_ptr<const OptimizationGoal> goal{std::make_shared<const MinimizationGoal>()};
    std::shared_ptr<const SimulationDomain> domain{
        std::make_shared<const IdentitySimulationDomain>()};
};

/// The flight case; null, and a test failure, when it cannot be made.
[[nodiscard]] std::unique_ptr<FlightCase> flightCase()
{
    std::optional<Gui::Test::OptimizationExample> example =
        Gui::Test::loadOptimizationExample("A simple model rocket.ork");
    if (!example.has_value() || example->copy->getSimulationCount() == 0)
    {
        ADD_FAILURE() << "A simple model rocket has no simulation";
        return nullptr;
    }
    const std::shared_ptr<SimulationModifier> nose = Gui::Test::optimizationModifierOf(
        example->modifiers, Gui::Test::componentNamed(*example->copy, "Nose cone"), "Length");
    const std::shared_ptr<SimulationModifier> tube = Gui::Test::optimizationModifierOf(
        example->modifiers, Gui::Test::componentNamed(*example->copy, "Body tube"), "Length");
    if (nose == nullptr || tube == nullptr)
    {
        return nullptr;
    }
    auto result        = std::make_unique<FlightCase>(FlightCase{
        .example = std::move(*example), .simulation = nullptr, .modifiers = {nose, tube}});
    result->simulation = result->example.copy->getSimulation(0);
    return result;
}

/// @p flight's first @p count modifiers (of the service's, in its order) whose current scaled value
/// is at most 0.5, so that the multidirectional search's first simplex lies in the unit cube; a
/// test failure when there are not as many.
[[nodiscard]] Modifiers modifiersInsideTheFirstSimplex(const FlightCase& flight, std::size_t count)
{
    Modifiers chosen;
    for (const std::shared_ptr<SimulationModifier>& modifier : flight.example.modifiers)
    {
        const Result<double> scaled = modifier->getCurrentScaledValue(*flight.simulation);
        if (chosen.size() < count && scaled.has_value() && *scaled >= 0.0 && *scaled <= 0.5)
        {
            chosen.push_back(modifier);
        }
    }
    EXPECT_EQ(chosen.size(), count);
    return chosen;
}

/// A worker of @p flight with @p parameter (and @p modifiers, or the flight's) on @p executor, its
/// flights jobs of @p window, which hands over at the end of every turn.
[[nodiscard]] std::unique_ptr<OptimizationWorker> flightWorker(
    const FlightCase& flight, std::shared_ptr<const OptimizableParameter> parameter,
    SimulationExecutor& executor, const QObject* window, const Modifiers& modifiers = {})
{
    auto worker = std::make_unique<OptimizationWorker>(
        executor, window, std::move(parameter), flight.goal, flight.domain,
        modifiers.empty() ? flight.modifiers : modifiers);
    worker->setPurgeInterval(std::chrono::milliseconds{0});
    return worker;
}

/// Records what a RocketOptimizationFunction's listener hears.
class HeardEvaluations final : public RocketOptimizationListener
{
public:
    void evaluated(const FunctionEvaluationData& data) override { m_heard.push_back(data); }

    [[nodiscard]] std::vector<FunctionEvaluationData> take() { return std::move(m_heard); }

private:
    std::vector<FunctionEvaluationData> m_heard;
};

/// The core's synchronous run of the same optimization (SynchronousOptimizationDriver: every
/// evaluation and flight on this thread, in order, with the dialog's step size rule).
struct ReferenceRun
{
    Status                              status{Status::NOT_STARTED};
    std::vector<OptimizationStepData>   steps;
    std::vector<OptimizationEvaluation> evaluations;
    std::vector<FunctionEvaluationData> heard;
};

/// The reference run of @p flight with @p parameter: as the worker runs it, on a frozen base of
/// the flight's simulation, every evaluation on this thread.
[[nodiscard]] ReferenceRun referenceRunOf(
    const FlightCase& flight, const std::shared_ptr<const OptimizableParameter>& parameter)
{
    for (const std::shared_ptr<SimulationModifier>& modifier : flight.modifiers)
    {
        EXPECT_TRUE(modifier->initialize(*flight.simulation).has_value());
    }
    const std::unique_ptr<Simulation> base = flight.simulation->duplicateForIndependentSimulation();
    RocketOptimizationFunction function(*base, parameter, flight.goal, flight.domain,
                                        std::vector<std::shared_ptr<const SimulationModifier>>(
                                            flight.modifiers.begin(), flight.modifiers.end()));
    HeardEvaluations           heard;
    function.addRocketOptimizationListener(heard);
    std::vector<double> initial;
    for (const std::shared_ptr<SimulationModifier>& modifier : flight.modifiers)
    {
        initial.push_back(modifier->getCurrentScaledValue(*base).value_or(
            std::numeric_limits<double>::quiet_NaN()));
    }
    MultidirectionalSearchOptimizer                 optimizer;
    QtRocket::Test::RecordingOptimizationController controller;
    ReferenceRun                                    run;
    run.status = SynchronousOptimizationDriver::run(
        optimizer, OptimizationPoint(std::move(initial)), function, controller);
    function.removeRocketOptimizationListener(heard);
    run.steps       = controller.steps();
    run.evaluations = optimizer.cache().evaluations();
    run.heard       = heard.take();
    return run;
}

/// Whether @p a and @p b are the same step, bit for bit.
[[nodiscard]] bool sameStep(const OptimizationStepData& a, const OptimizationStepData& b)
{
    return QtRocket::Test::sameOptimizationPoint(a.oldPoint, b.oldPoint) &&
           QtRocket::Test::sameOptimizationPoint(a.newPoint, b.newPoint) &&
           QtRocket::Test::sameOptimizerDouble(a.oldValue, b.oldValue) &&
           QtRocket::Test::sameOptimizerDouble(a.newValue, b.newValue) &&
           QtRocket::Test::sameOptimizerDouble(a.stepSize, b.stepSize);
}

/// Whether @p a and @p b are the same evaluation the listener heard, bit for bit.
[[nodiscard]] bool sameHeard(const FunctionEvaluationData& a, const FunctionEvaluationData& b)
{
    return QtRocket::Test::sameOptimizationPoint(a.point, b.point) &&
           QtRocket::Test::sameOptimizerDouble(a.goalValue, b.goalValue) &&
           a.parameterValue.has_value() == b.parameterValue.has_value() &&
           (!a.parameterValue.has_value() ||
            QtRocket::Test::sameOptimizerDouble(a.parameterValue->getValue(),
                                                b.parameterValue->getValue()));
}

/// Whether @p worker, heard by @p record, ran @p reference's optimization: the same end, every
/// step, evaluation and heard evaluation the same, in the same order.
[[nodiscard]] testing::AssertionResult ranTheReference(const ReferenceRun&       reference,
                                                       const OptimizationWorker& worker,
                                                       const WorkerRecord&       record)
{
    const FunctionOptimizer* const optimizer = worker.optimizer();
    if (optimizer == nullptr || record.doneCount != 1 || record.error.has_value() ||
        optimizer->status() != reference.status)
    {
        return testing::AssertionFailure() << "the worker did not end as the reference";
    }
    const std::vector<OptimizationEvaluation>& evaluations = optimizer->cache().evaluations();
    if (record.steps.size() != reference.steps.size() ||
        evaluations.size() != reference.evaluations.size() ||
        record.heard.size() != reference.heard.size())
    {
        return testing::AssertionFailure()
               << record.steps.size() << " steps and " << evaluations.size() << " evaluations, not "
               << reference.steps.size() << " and " << reference.evaluations.size();
    }
    for (std::size_t i = 0; i < record.steps.size(); i++)
    {
        if (!sameStep(reference.steps[i], record.steps[i]))
        {
            return testing::AssertionFailure() << "step " << i + 1 << " differs";
        }
    }
    for (std::size_t i = 0; i < evaluations.size(); i++)
    {
        if (!QtRocket::Test::sameOptimizationPoint(reference.evaluations[i].point,
                                                   evaluations[i].point) ||
            !QtRocket::Test::sameOptimizerDouble(reference.evaluations[i].value,
                                                 evaluations[i].value) ||
            !sameHeard(reference.heard[i], record.heard[i]))
        {
            return testing::AssertionFailure()
                   << "evaluation " << i + 1 << " is of " << evaluations[i].point.toString()
                   << ", not " << reference.evaluations[i].point.toString();
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every evaluation of @p heard is of a flight that failed in a calculation: the parameter
/// NaN, and so the value Double.MAX_VALUE (RocketOptimizationFunction).
[[nodiscard]] testing::AssertionResult areCalculationErrors(
    const std::vector<FunctionEvaluationData>& heard)
{
    for (const FunctionEvaluationData& data : heard)
    {
        if (!data.parameterValue.has_value() || !std::isnan(data.parameterValue->getValue()) ||
            data.goalValue != std::numeric_limits<double>::max())
        {
            return testing::AssertionFailure() << "the evaluation of " << data.point.toString()
                                               << " has the value " << data.goalValue;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every job @p executor was given belongs to @p window.
[[nodiscard]] bool areJobsOf(const ManualSimulationExecutor& executor, const QObject* window)
{
    return std::ranges::all_of(executor.submittedJobs(),
                               [window](const ManualSimulationExecutor::SubmittedJob& job) {
                                   return job.window == window;
                               });
}

/// A SimulationExecutor of the tests whose jobs run when the test says, the newest first
/// (runNewestFirst()): the flights of a batch end in the reverse order of their submission. Each
/// job runs on this thread and is reported as it ends; an abandoned job is dropped unrun.
class NewestFirstExecutor final : public SimulationExecutor
{
public:
    [[nodiscard]] JobId submit(const QObject* /*window*/, std::shared_ptr<SimulationRun> run,
                               std::shared_ptr<RunSampleListener> /*sampler*/,
                               std::vector<std::shared_ptr<SimulationListener>> extraListeners,
                               std::stop_source stopSource, Callbacks callbacks) override
    {
        m_waiting.push_back(Job{.id        = ++m_lastJob,
                                .run       = std::move(run),
                                .listeners = std::move(extraListeners),
                                .stop      = std::move(stopSource),
                                .callbacks = std::move(callbacks)});
        return m_lastJob;
    }

    void cancel(JobId /*job*/) override { ADD_FAILURE() << "the worker cancelled a job"; }

    void cancelAll(const QObject* /*window*/) override
    {
        ADD_FAILURE() << "the worker cancelled a window's jobs";
    }

    void abandon(JobId job) override
    {
        std::erase_if(m_waiting, [job](const Job& waiting) { return waiting.id == job; });
    }

    void abandonAll(const QObject* /*window*/) override { m_waiting.clear(); }

    [[nodiscard]] bool isPending(JobId job) const override
    {
        return std::ranges::any_of(m_waiting,
                                   [job](const Job& waiting) { return waiting.id == job; });
    }

    [[nodiscard]] bool isHandingOver() const override { return false; }

    [[nodiscard]] std::size_t threadCount() const noexcept override { return 1; }

    /// The number of jobs that wait.
    [[nodiscard]] std::size_t waitingCount() const noexcept { return m_waiting.size(); }

    /// Runs every waiting job, the newest first, each reported as it ends; how many ran.
    std::size_t runNewestFirst()
    {
        std::size_t count = 0;
        while (!m_waiting.empty())
        {
            Job job = std::move(m_waiting.back());
            m_waiting.pop_back();
            job.run->run(job.stop.get_token(), job.listeners);
            if (job.callbacks.finished)
            {
                job.callbacks.finished(job.run->getException());
            }
            ++count;
        }
        return count;
    }

private:
    struct Job
    {
        JobId                                            id{kNoJob};
        std::shared_ptr<SimulationRun>                   run;
        std::vector<std::shared_ptr<SimulationListener>> listeners;
        std::stop_source                                 stop;
        Callbacks                                        callbacks;
    };

    std::vector<Job> m_waiting;
    JobId            m_lastJob{kNoJob};
};

/// Runs the worker of @p record on @p executor to its end, the flights of each batch once all of
/// them are submitted (the worker waits for them), the newest first; whether it ended.
[[nodiscard]] bool runNewestFirstToTheEnd(const OptimizationWorker& worker,
                                          const WorkerRecord& record, NewestFirstExecutor& executor)
{
    for (int turn = 0; turn < kMaxTurns && record.doneCount == 0; ++turn)
    {
        const FunctionOptimizer* const optimizer = worker.optimizer();
        if (optimizer != nullptr && executor.waitingCount() > 0 &&
            executor.waitingCount() == optimizer->neededPoints().size())
        {
            static_cast<void>(executor.runNewestFirst());
        }
        QCoreApplication::processEvents();
    }
    return record.doneCount > 0;
}

/// Waits for real threads until the worker of @p record is done (at most the safety net);
/// whether it is.
[[nodiscard]] bool waitForTheEnd(const WorkerRecord& record)
{
    return QTest::qWaitFor([&record] { return record.doneCount > 0; },
                           kThreadsSafetyNetMilliseconds);
}

// ============================================================================== golden paths

TEST_F(OptimizationWorkerGolden, TheGoldenSectionSearchTakesOpenRocketsPath)
{
    // One modifier: OpenRocket's GoldenSectionSearchOptimizer (OptimizationWorker.java:92-94).
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kGoldenSectionCase);
    ASSERT_NE(goldenCase, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    listen(*worker, record);
    worker->start(*goldenCase->setup.simulation);
    EXPECT_TRUE(worker->isRunning());
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_TRUE(tookTheGoldenPath(*goldenCase, *worker, record, executor));
    EXPECT_EQ(worker->optimizer()->stepCount(), static_cast<int>(record.steps.size()));
}

TEST_F(OptimizationWorkerGolden, TheMultidirectionalSearchTakesOpenRocketsPath)
{
    // Two modifiers: OpenRocket's MultidirectionalSearchOptimizer (OptimizationWorker.java:95).
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kMultidirectionalCase);
    ASSERT_NE(goldenCase, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    listen(*worker, record);
    worker->start(*goldenCase->setup.simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_TRUE(tookTheGoldenPath(*goldenCase, *worker, record, executor));
    // One stability evaluation a turn, handed over at the end of its turn (a purge interval of 0).
    EXPECT_EQ(record.evaluationHandOvers, std::vector<std::size_t>(record.heard.size(), 1));
}

TEST_F(OptimizationWorkerGolden, TheEvaluationsCopyAFrozenBaseNotTheDialogsSimulation)
{
    // OpenRocket bug 163: OpenRocket's evaluations copy the dialog's simulation, into which the
    // dialog writes every step's point meanwhile. Here they copy the base frozen at the start: the
    // dialog's simulation changes during the run (each step's point, and a nose cone twice as
    // long from the first hand-over of steps on), and the path is OpenRocket's all the same.
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kGoldenSectionCase);
    ASSERT_NE(goldenCase, nullptr);
    const RocketComponent&   nose = Gui::Test::componentNamed(*goldenCase->setup.copy, "Nose cone");
    const double             length = nose.getLength();
    ManualSimulationExecutor executor;
    const QObject            window;
    WorkerRecord             record;
    record.afterSteps = EditTheDialogsSimulation(*goldenCase, record);
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    listen(*worker, record);
    worker->start(*goldenCase->setup.simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_TRUE(tookTheGoldenPath(*goldenCase, *worker, record, executor));
    EXPECT_EQ(nose.getLength(), 2.0 * length);
    ASSERT_NE(worker->baseSimulation(), nullptr);
    EXPECT_NE(worker->baseSimulation(), goldenCase->setup.simulation.get());
    const RocketComponent* const baseNose =
        worker->baseSimulation()->getRocket().findComponent(nose.getId());
    ASSERT_NE(baseNose, nullptr);
    EXPECT_EQ(baseNose->getLength(), length);
}

TEST_F(OptimizationWorkerGolden, AHandOverWaitsForThePurgeIntervalAndDropsNothing)
{
    // OptimizationWorker.publish(): a hand-over at most every PURGE_TIMEOUT. Longer than the run,
    // the first evaluation is handed over at once (Java's lastPurge starts at 0) and everything
    // else at the end, before done(): every evaluation, then every step, in order.
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kGoldenSectionCase);
    ASSERT_NE(goldenCase, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    EXPECT_EQ(OptimizationWorker::kPurgeInterval, std::chrono::milliseconds{500});
    worker->setPurgeInterval(std::chrono::hours{24});
    EXPECT_EQ(worker->purgeInterval(), std::chrono::hours{24});
    listen(*worker, record);
    worker->start(*goldenCase->setup.simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_TRUE(tookTheGoldenPath(*goldenCase, *worker, record, executor));
    EXPECT_EQ(record.evaluationHandOvers,
              (std::vector<std::size_t>{1, goldenCase->golden.evaluations.size() - 1}));
    EXPECT_EQ(record.stepHandOvers, std::vector<std::size_t>{goldenCase->golden.steps.size()});
}

// ============================================================================== stops

TEST_F(OptimizationWorkerTest, AStopBeforeTheFirstEvaluationEndsQuietly)
{
    // OpenRocket bug 161 (its GUI part): stopped before its first evaluation, OpenRocket's golden
    // section search reads the value of its point (0) ("Point[0.0] is not in function cache"),
    // and the dialog shows OpenRocket's bug report dialog. Here the run ends quietly: done()
    // without an Error, in the next turn (and the test's guard fails a test on any report).
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kGoldenSectionCase);
    ASSERT_NE(goldenCase, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    listen(*worker, record);
    EXPECT_FALSE(worker->hasStarted());
    worker->start(*goldenCase->setup.simulation);
    EXPECT_TRUE(worker->hasStarted());
    worker->stop();
    EXPECT_TRUE(worker->isRunning());
    EXPECT_EQ(record.doneCount, 0);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_FALSE(record.runningAtDone);
    EXPECT_EQ(worker->optimizer()->status(), Status::STOPPED);
    EXPECT_TRUE(record.heard.empty());
    EXPECT_TRUE(record.steps.empty());
    EXPECT_TRUE(worker->optimizer()->cache().evaluations().empty());
    EXPECT_FALSE(worker->optimizer()->optimumValue().has_value());
    // A worker runs once; a stop after the end does nothing.
    EXPECT_THROW(worker->start(*goldenCase->setup.simulation), BugError);
    worker->stop();
    processTurns(3);
    EXPECT_EQ(record.doneCount, 1);
}

TEST_F(OptimizationWorkerTest, AStopBetweenTheEvaluationsOfABatchEndsAtOnce)
{
    // The dialog's Stop while the multidirectional search's first simplex is evaluated, after
    // its first point (the initial point) has its value: the run ends without the rest, quietly
    // (OpenRocket's ends quietly too: the point it then reads has its value).
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kMultidirectionalCase);
    ASSERT_NE(goldenCase, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    record.afterEvaluations                          = StopOnceHeard(*worker, record, 1, 0);
    listen(*worker, record);
    worker->start(*goldenCase->setup.simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(worker->optimizer()->status(), Status::STOPPED);
    ASSERT_EQ(record.heard.size(), 1U);
    EXPECT_EQ(record.heard[0].point.coordinates(), goldenCase->golden.evaluations[0].point);
    EXPECT_TRUE(record.steps.empty());
    EXPECT_EQ(worker->optimizer()->cache().evaluations().size(), 1U);
    EXPECT_EQ(worker->optimizer()->optimumValue(), record.heard[0].goalValue);
}

TEST_F(OptimizationWorkerTest, AStopInTheMiddleEndsAfterOpenRocketsFirstSteps)
{
    // The dialog's Stop after three steps: the run ends after the steps heard (none is dropped),
    // which are OpenRocket's first.
    const std::unique_ptr<GoldenCase> goldenCase = setUpGoldenCase(kMultidirectionalCase);
    ASSERT_NE(goldenCase, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = goldenWorker(*goldenCase, executor, &window);
    record.afterSteps                                = StopOnceHeard(*worker, record, 0, 3);
    listen(*worker, record);
    worker->start(*goldenCase->setup.simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(worker->optimizer()->status(), Status::STOPPED);
    EXPECT_GE(record.steps.size(), 3U);
    EXPECT_LT(record.steps.size(), goldenCase->golden.steps.size());
    EXPECT_TRUE(areTheGoldensFirstSteps(goldenCase->golden, record.steps));
    EXPECT_EQ(worker->optimizer()->stepCount(), static_cast<int>(record.steps.size()));
    EXPECT_EQ(worker->optimizer()->cache().evaluations().size(), record.heard.size());
}

// ============================================================================== flights

TEST_F(OptimizationWorkerTest, AFlightGoalFliesABatchAtOnceAndAStopAbandonsIt)
{
    // The multidirectional search's first simplex (the initial point and a step along each axis):
    // each point prepared in a turn of its own and flown at once, a job of the window; the
    // dialog's Stop abandons the flights (cancelled, and nothing of them comes back). OpenRocket
    // bug 161: the stop comes before the initial point has its value, where OpenRocket's search
    // reads it ("Point[0.333..., 0.333...] is not in function cache") and its dialog shows its
    // bug report dialog; here the run ends quietly.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    ManualSimulationExecutor                  executor(Mode::STEPPED);
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker =
        flightWorker(*flight, std::make_shared<const LaunchMassParameter>(), executor, &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(turnUntilFlightsPending(*worker, 3));
    const std::vector<SimulationExecutor::JobId> pending = worker->pendingFlights();
    EXPECT_EQ(executor.waitingJobs(), pending);
    EXPECT_TRUE(areJobsOf(executor, &window));
    EXPECT_EQ(worker->optimizer()->neededPoints().size(), 3U);
    EXPECT_TRUE(record.heard.empty());
    worker->stop();
    EXPECT_EQ(executor.abandonedJobs(), pending);
    EXPECT_TRUE(worker->pendingFlights().empty());
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(worker->optimizer()->status(), Status::STOPPED);
    EXPECT_FALSE(worker->optimizer()->optimumValue().has_value());
    EXPECT_TRUE(record.heard.empty());
    EXPECT_TRUE(executor.waitingJobs().empty());
}

TEST_F(OptimizationWorkerTest, DestroyingTheWorkerAbandonsItsFlights)
{
    // The dialog closed during a run goes with its worker: no callback of a flight comes after.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    ManualSimulationExecutor            executor(Mode::STEPPED);
    const QObject                       window;
    WorkerRecord                        record;
    std::unique_ptr<OptimizationWorker> worker =
        flightWorker(*flight, std::make_shared<const LaunchMassParameter>(), executor, &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(turnUntilFlightsPending(*worker, 3));
    const std::vector<SimulationExecutor::JobId> pending = worker->pendingFlights();
    worker.reset();
    EXPECT_EQ(executor.abandonedJobs(), pending);
    EXPECT_EQ(executor.runAll(), 0U);
    processTurns(3);
    EXPECT_EQ(record.doneCount, 0);
}

TEST_F(OptimizationWorkerTest, AtMostEightFlightsAThreadAreSubmittedAtATime)
{
    // SimulationExecutor: a caller of many jobs keeps a few times threadCount() submitted. Nine
    // modifiers: a first simplex of ten points, of which eight fly at a time on one thread; the
    // ninth flies once the first has ended.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    const Modifiers nine = modifiersInsideTheFirstSimplex(*flight, kOneThreadsFlights + 1);
    ASSERT_EQ(nine.size(), kOneThreadsFlights + 1);
    ManualSimulationExecutor executor(Mode::STEPPED);
    EXPECT_EQ(executor.threadCount(), 1U);
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = flightWorker(
        *flight, std::make_shared<const LaunchMassParameter>(), executor, &window, nine);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(turnUntilFlightsPending(*worker, kOneThreadsFlights));
    processTurns(5);
    EXPECT_EQ(executor.submittedJobs().size(), kOneThreadsFlights);
    EXPECT_EQ(worker->optimizer()->neededPoints().size(), kOneThreadsFlights + 2);
    ASSERT_TRUE(executor.runNext());
    ASSERT_TRUE(turnUntilSubmitted(executor, kOneThreadsFlights + 1));
    processTurns(5);
    EXPECT_EQ(executor.submittedJobs().size(), kOneThreadsFlights + 1);
    EXPECT_EQ(worker->pendingFlights().size(), kOneThreadsFlights);
    EXPECT_EQ(record.heard.size(), 1U);
    worker->stop();
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_FALSE(record.error.has_value());
}

TEST_F(OptimizationWorkerTest, TheValuesComeInTheOrderOfThePointsWhateverOrderTheFlightsEndIn)
{
    // The flights of a batch end in the reverse order of their submission; the values are
    // supplied, and the evaluations heard, in the order the optimizer needs the points (Java's one
    // evaluation thread's): the core's synchronous run's path, bit for bit.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    const std::shared_ptr<const OptimizableParameter> parameter =
        std::make_shared<const LaunchMassParameter>();
    const ReferenceRun reference = referenceRunOf(*flight, parameter);
    EXPECT_EQ(reference.status, Status::FINISHED);
    NewestFirstExecutor                       executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker =
        flightWorker(*flight, parameter, executor, &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(runNewestFirstToTheEnd(*worker, record, executor));
    EXPECT_TRUE(ranTheReference(reference, *worker, record));
    EXPECT_EQ(record.stepsAheadOfTheirPoint, 0);
}

TEST_F(OptimizationWorkerTest, AFailingFlightFailsTheOptimization)
{
    // A flight that fails otherwise than in a calculation (a SimulationException): Java's
    // OptimizationException out of the function, done(exception) (the dialog's "The optimization
    // failed to run:" with its message); the batch's other flights are abandoned.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = flightWorker(
        *flight, std::make_shared<const LaunchMassParameter>(RunFailure::SIMULATION_EXCEPTION),
        executor, &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    ASSERT_TRUE(record.error.has_value());
    const std::string message = record.error.value_or(Error{}).message;
    EXPECT_NE(message.find("the listener gave up"), std::string::npos) << message;
    EXPECT_EQ(worker->optimizer()->status(), Status::FAILED);
    EXPECT_TRUE(record.heard.empty());
    EXPECT_TRUE(worker->pendingFlights().empty());
    EXPECT_TRUE(executor.waitingJobs().empty());
}

TEST_F(OptimizationWorkerTest, AFlightsCalculationErrorGivesTheValueNaN)
{
    // SimulationBasedParameter: "Calculation errors result in illegal value" (NaN, whose value to
    // minimize is Double.MAX_VALUE); the optimization goes on to its end.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = flightWorker(
        *flight, std::make_shared<const LaunchMassParameter>(RunFailure::CALCULATION_WITH_BRANCH),
        executor, &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(worker->optimizer()->status(), Status::FINISHED);
    EXPECT_FALSE(record.heard.empty());
    EXPECT_TRUE(areCalculationErrors(record.heard));
    EXPECT_EQ(executor.submittedJobs().size(), record.heard.size());
}

TEST_F(OptimizationWorkerTest, AFlightsDefectIsReportedAfterTheEnd)
{
    // An exception out of a flight (SimulationRun's EXCEPTION): Java's RuntimeException leaves its
    // worker thread (the bug report dialog) and the dialog hears done(null). Here the run stops,
    // done() comes without an Error, and the exception is reported through Guard.
    const Gui::Test::RecordingGuardHook hook;
    const std::unique_ptr<FlightCase>   flight = flightCase();
    ASSERT_NE(flight, nullptr);
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = flightWorker(
        *flight, std::make_shared<const LaunchMassParameter>(RunFailure::OTHER_EXCEPTION), executor,
        &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(runToTheEnd(record, executor));
    EXPECT_EQ(record.doneCount, 1);
    EXPECT_FALSE(record.error.has_value());
    EXPECT_EQ(worker->optimizer()->status(), Status::STOPPED);
    EXPECT_TRUE(record.heard.empty());
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_TRUE(hook.failures()[0].message.contains(QStringLiteral("not a simulation exception")));
    EXPECT_EQ(hook.failures()[0].context, QStringLiteral("Rocket optimization"));
}

// ============================================================================== the start

TEST_F(OptimizationWorkerTest, AnInitialValueThatCannotBeReadFailsTheRun)
{
    // OptimizationWorker.run(): a modifier's current value that cannot be read (its component is
    // not in the design) ends the run with its OptimizationException, before any evaluation.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    const Modifiers                           missing{std::make_shared<ComponentModifier>(
        SimulationModifierDefinitions::forKind(ComponentKind::NOSE_CONE).front(), Uuid::nil())};
    ManualSimulationExecutor                  executor;
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker = flightWorker(
        *flight, std::make_shared<const LaunchMassParameter>(), executor, &window, missing);
    listen(*worker, record);
    worker->start(*flight->simulation);
    EXPECT_TRUE(worker->isRunning());
    EXPECT_EQ(record.doneCount, 0);
    ASSERT_TRUE(runToTheEnd(record, executor));
    ASSERT_TRUE(record.error.has_value());
    EXPECT_EQ(record.error.value_or(Error{}).code, ErrorCode::NOT_FOUND);
    EXPECT_TRUE(record.heard.empty());
    EXPECT_TRUE(record.steps.empty());
    EXPECT_TRUE(executor.submittedJobs().empty());
}

TEST_F(OptimizationWorkerTest, RefusesARunWithoutAModifier)
{
    // OpenRocket's dialog asks for a parameter first ("error.selectParams"); a worker without one
    // is a defect (RocketOptimizationFunction.java:79).
    ManualSimulationExecutor executor;
    EXPECT_THROW(static_cast<void>(std::make_unique<OptimizationWorker>(
                     executor, nullptr, std::make_shared<const LaunchMassParameter>(),
                     std::make_shared<const MinimizationGoal>(),
                     std::make_shared<const IdentitySimulationDomain>(), Modifiers{})),
                 BugError);
}

// ============================================================================== real threads

TEST_F(OptimizationWorkerThreadsTest, AFlightGoalOnTheApplicationsExecutorTakesTheSynchronousPath)
{
    // The application's executor (three worker threads, the GUI thread polling their mailboxes):
    // the flights of a batch fly at once and end in any order; the path is the core's synchronous
    // run's, bit for bit.
    const std::unique_ptr<FlightCase> flight = flightCase();
    ASSERT_NE(flight, nullptr);
    const std::shared_ptr<const OptimizableParameter> parameter =
        std::make_shared<const LaunchMassParameter>();
    const ReferenceRun                        reference = referenceRunOf(*flight, parameter);
    PollingSimulationExecutor                 executor(3);
    const QObject                             window;
    WorkerRecord                              record;
    const std::unique_ptr<OptimizationWorker> worker =
        flightWorker(*flight, parameter, executor, &window);
    listen(*worker, record);
    worker->start(*flight->simulation);
    ASSERT_TRUE(waitForTheEnd(record));
    EXPECT_TRUE(ranTheReference(reference, *worker, record));
    EXPECT_FALSE(executor.isPolling());
}

}  // namespace

}  // namespace QtRocket::Gui
