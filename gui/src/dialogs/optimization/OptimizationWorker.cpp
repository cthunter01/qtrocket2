#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <exception>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <utility>
#include <vector>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/GoldenSectionSearchOptimizer.h"
#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationGoal.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/RocketOptimizationFunction.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StepSizeLimitController.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the worker's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("Rocket optimization");
}

}  // namespace

OptimizationWorker::OptimizationWorker(
    SimulationExecutor& executor, const QObject* window,
    std::shared_ptr<const OptimizableParameter> parameter,
    std::shared_ptr<const OptimizationGoal> goal, std::shared_ptr<const SimulationDomain> domain,
    std::span<const std::shared_ptr<SimulationModifier>> modifiers, QObject* parent)
  : QObject(parent),
    m_executor(&executor),
    m_window(window),
    m_parameter(std::move(parameter)),
    m_goal(std::move(goal)),
    m_domain(std::move(domain)),
    m_modifiers(modifiers.begin(), modifiers.end())
{
    if (m_modifiers.empty())
    {
        // RocketOptimizationFunction.java:79 (OpenRocket's dialog asks for a parameter first).
        bug("No SimulationModifiers specified");
    }
    if (m_parameter == nullptr || m_goal == nullptr || m_domain == nullptr ||
        std::ranges::any_of(m_modifiers, [](const std::shared_ptr<SimulationModifier>& modifier) {
            return modifier == nullptr;
        }))
    {
        bug("An optimization worker without its parameter, goal, domain or a modifier");
    }
    m_turn.setSingleShot(true);
    m_turn.setInterval(0);
    connect(&m_turn, &QTimer::timeout, this, guarded([this] { turn(); }, context()));
}

OptimizationWorker::~OptimizationWorker()
{
    // No callback of a flight comes after this: they capture the worker.
    dropBatch();
}

void OptimizationWorker::setPurgeInterval(std::chrono::milliseconds interval) noexcept
{
    m_purgeInterval = interval;
}

void OptimizationWorker::start(Simulation& simulation)
{
    if (m_state != State::NOT_STARTED)
    {
        bug("The optimization worker was started already");
    }
    // GeneralOptimizationDialog.startOptimization(): the modifiers initialize the simulation (a
    // BugException when one cannot) before the worker is made.
    for (const std::shared_ptr<SimulationModifier>& modifier : m_modifiers)
    {
        if (const Result<void> initialized = modifier->initialize(simulation);
            !initialized.has_value())
        {
            bug(std::format("Simulation modifier {} failed to initialize the simulation: {}",
                            modifier->getName(), initialized.error().message));
        }
    }
    // OpenRocket bug 163: OpenRocket's evaluations copy the dialog's simulation, into which its
    // event thread writes every step's point meanwhile (a race; a later evaluation can start from
    // a drifted design). Here every evaluation copies this frozen duplicate, which nothing
    // changes during the run; the dialog's simulation is not read again.
    std::unique_ptr<Simulation> base     = simulation.duplicateForIndependentSimulation();
    auto                        function = std::make_unique<RocketOptimizationFunction>(
        *base, m_parameter, m_goal, m_domain,
        std::vector<std::shared_ptr<const SimulationModifier>>(m_modifiers.begin(),
                                                               m_modifiers.end()));
    // OptimizationWorker.java:92-96
    std::unique_ptr<FunctionOptimizer> optimizer;
    if (m_modifiers.size() == 1)
    {
        optimizer = std::make_unique<GoldenSectionSearchOptimizer>();
    }
    else
    {
        optimizer = std::make_unique<MultidirectionalSearchOptimizer>();
    }
    // OptimizationWorker.run(): the initial point, each modifier's current scaled value; an
    // OptimizationException of one ends the run with it (done(exception)).
    std::vector<double> current;
    current.reserve(m_modifiers.size());
    std::optional<Error> startError;
    for (const std::shared_ptr<SimulationModifier>& modifier : m_modifiers)
    {
        Result<double> scaled = modifier->getCurrentScaledValue(*base);
        if (!scaled.has_value())
        {
            startError = std::move(scaled.error());
            break;
        }
        current.push_back(*scaled);
    }
    if (startError.has_value())
    {
        // It never starts.
        optimizer->stop();
    }
    else
    {
        optimizer->start(OptimizationPoint(std::move(current)));
    }
    function->addRocketOptimizationListener(*this);
    m_base       = std::move(base);
    m_function   = std::move(function);
    m_optimizer  = std::move(optimizer);
    m_startError = std::move(startError);
    m_state      = State::RUNNING;
    m_turn.start();
}

void OptimizationWorker::stop()
{
    if (m_state != State::RUNNING)
    {
        return;
    }
    // Java's worker.interrupt(): the optimizer ends where it is (OpenRocket bug 161: it reads no
    // value), and done() comes after, in a turn of its own.
    halt();
    m_turn.start();
}

std::vector<SimulationExecutor::JobId> OptimizationWorker::pendingFlights() const
{
    std::vector<SimulationExecutor::JobId> jobs;
    for (const Evaluation& evaluation : m_batch)
    {
        if (evaluation.job != SimulationExecutor::kNoJob)
        {
            jobs.push_back(evaluation.job);
        }
    }
    return jobs;
}

bool OptimizationWorker::stepTaken(const OptimizationStepData& step)
{
    // OptimizationWorker.java:206-216
    m_stepQueue.push_back(step);
    notePublished();
    return StepSizeLimitController::continuesAfter(step.stepSize, kStepSizeLimit);
}

void OptimizationWorker::evaluated(const FunctionEvaluationData& data)
{
    // OptimizationWorker.java:218-221
    m_evaluationQueue.push_back(data);
    notePublished();
}

void OptimizationWorker::notePublished()
{
    // OptimizationWorker.publish(): a hand-over once PURGE_TIMEOUT has passed since the last one
    // (Java's lastPurge starts at 0: the first is due at once). The hand-over itself comes at the
    // end of the turn, outside the optimizer and the function (Java: SwingUtilities.invokeLater()).
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if (!m_lastPurge.has_value() || *m_lastPurge + m_purgeInterval <= now)
    {
        m_lastPurge   = now;
        m_handOverDue = true;
    }
}

void OptimizationWorker::turn()
{
    if (m_state != State::RUNNING)
    {
        return;
    }
    try
    {
        work();
    }
    catch (...)
    {
        // A defect (a BugError of the core, an exception out of a flight): the run stops, and the
        // exception is reported after done() (Java: the worker thread's uncaught exception, and
        // done(null)).
        if (m_failure == nullptr)
        {
            m_failure = std::current_exception();
        }
        halt();
    }
    conclude();
}

void OptimizationWorker::work()
{
    supplyReady();
    if (hasEnded())
    {
        return;
    }
    if (m_batch.empty())
    {
        if (m_optimizer->advance(*this) != FunctionOptimizer::Status::WAITING)
        {
            return;
        }
        startBatch();
    }
    // One preparation per turn (the expensive part of an evaluation without a flight).
    if (canPrepareNext())
    {
        prepareNext();
        supplyReady();
    }
}

void OptimizationWorker::conclude()
{
    if (m_state != State::RUNNING)
    {
        return;
    }
    if (hasEnded())
    {
        end();
        return;
    }
    if (m_handOverDue)
    {
        if (!handOver())
        {
            // The worker was destroyed by a receiver.
            return;
        }
        if (m_state != State::RUNNING || hasEnded())
        {
            // A receiver stopped the run: stop() asked for the turn of the end.
            return;
        }
    }
    if (m_batch.empty() || canSupplyNext() || canPrepareNext())
    {
        m_turn.start();
    }
    // Otherwise the batch waits for a flight's end (flightFinished()).
}

void OptimizationWorker::startBatch()
{
    const std::vector<OptimizationPoint> needed = m_optimizer->neededPoints();
    if (needed.empty())
    {
        bug("The optimizer waits for no point");
    }
    m_batch.clear();
    m_batch.reserve(needed.size());
    for (const OptimizationPoint& point : needed)
    {
        m_batch.emplace_back(point);
    }
    m_prepared = 0;
    m_supplied = 0;
}

bool OptimizationWorker::canPrepareNext() const
{
    if (m_batch.empty() || m_prepared >= m_batch.size())
    {
        return false;
    }
    if (m_prepared > 0 && m_batch[m_prepared - 1].error.has_value())
    {
        // A point could not be prepared: the run fails there, in the order of the points.
        return false;
    }
    const std::size_t threads = std::max<std::size_t>(m_executor->threadCount(), 1);
    return flightsPending() < threads * kFlightsPerThread;
}

void OptimizationWorker::prepareNext()
{
    const std::size_t                                 index      = m_prepared;
    Evaluation&                                       evaluation = m_batch[index];
    Result<RocketOptimizationFunction::PreparedPoint> prepared =
        m_function->prepare(evaluation.point);
    ++m_prepared;
    if (!prepared.has_value())
    {
        // Java's OptimizationException of this evaluation, which comes after the evaluations of
        // the points before it (supplyReady()).
        evaluation.error = std::move(prepared.error());
        return;
    }
    const RocketOptimizationFunction::PreparedPoint& point =
        evaluation.prepared.emplace(std::move(*prepared));
    if (point.needsFlight())
    {
        submitFlight(index, point.simulation());
    }
}

void OptimizationWorker::submitFlight(std::size_t index, const Simulation& prepared)
{
    Evaluation& evaluation = m_batch[index];
    // RocketOptimizationFunction::evaluate()'s flight, as a job: a SimulationRun of the prepared
    // copy, made here (the GUI thread owns the copy), with fresh listeners of the parameter's.
    evaluation.run = std::make_shared<SimulationRun>(prepared);
    SimulationExecutor::Callbacks callbacks{
        .progressed = nullptr,
        .finished   = [this, index,
                       current = evaluation.run.get()](const std::exception_ptr& exception) {
            flightFinished(index, current, exception);
        }};
    // No callback comes from inside submit(): the job's id is known before.
    evaluation.job =
        m_executor->submit(m_window, evaluation.run, nullptr, m_function->flightListeners(),
                           std::stop_source(), std::move(callbacks));
}

bool OptimizationWorker::canSupplyNext() const
{
    if (m_supplied >= m_batch.size())
    {
        return false;
    }
    const Evaluation& next = m_batch[m_supplied];
    if (next.error.has_value())
    {
        return true;
    }
    return next.prepared.has_value() && (!next.prepared->needsFlight() || next.flown);
}

void OptimizationWorker::supplyReady()
{
    while (!hasEnded() && canSupplyNext())
    {
        Evaluation&          evaluation = m_batch[m_supplied];
        const Result<double> value      = valueOf(evaluation);
        if (!value.has_value())
        {
            if (value.error().code == ErrorCode::CANCELLED)
            {
                // A flight that cancelled itself: Java's InterruptedException ends the
                // optimization as an interrupt does.
                m_optimizer->stop();
            }
            else
            {
                m_optimizer->fail(value.error());
            }
            dropBatch();
            return;
        }
        m_optimizer->supplyValue(evaluation.point, *value);
        // The copies are not needed any more.
        evaluation.prepared.reset();
        evaluation.run.reset();
        ++m_supplied;
    }
    if (!m_batch.empty() && m_supplied == m_batch.size())
    {
        // Every value of the batch is there: the next turn advances.
        m_batch.clear();
        m_prepared = 0;
        m_supplied = 0;
    }
}

Result<double> OptimizationWorker::valueOf(const Evaluation& evaluation) const
{
    if (evaluation.error.has_value())
    {
        return std::unexpected(*evaluation.error);
    }
    if (!evaluation.prepared.has_value())
    {
        bug("A value of the optimization supplied before its point was prepared");
    }
    const RocketOptimizationFunction::PreparedPoint& prepared = *evaluation.prepared;
    if (!prepared.needsFlight())
    {
        return m_function->finish(prepared);
    }
    if (evaluation.exception != nullptr)
    {
        // The flight's defect (SimulationRun's EXCEPTION, or what left run() itself): turn() ends
        // the run and reports it (finish() would rethrow an EXCEPTION run's too).
        std::rethrow_exception(evaluation.exception);
    }
    return m_function->finish(prepared, *evaluation.run);
}

void OptimizationWorker::flightFinished(std::size_t index, const SimulationRun* run,
                                        const std::exception_ptr& exception)
{
    if (index >= m_batch.size() || m_batch[index].run.get() != run)
    {
        // Not a flight of this batch (no executor hands an abandoned job's end over).
        return;
    }
    Evaluation& evaluation = m_batch[index];
    evaluation.job         = SimulationExecutor::kNoJob;
    evaluation.flown       = true;
    evaluation.exception   = exception;
    // Its value is supplied in a turn, in the order of the points: nothing is emitted from inside
    // the executor's callback.
    m_turn.start();
}

std::size_t OptimizationWorker::flightsPending() const
{
    return static_cast<std::size_t>(std::ranges::count_if(
        m_batch,
        [](const Evaluation& evaluation) { return evaluation.job != SimulationExecutor::kNoJob; }));
}

bool OptimizationWorker::hasEnded() const
{
    if (m_startError.has_value() || m_optimizer == nullptr)
    {
        return true;
    }
    switch (m_optimizer->status())
    {
        case FunctionOptimizer::Status::FINISHED:
        case FunctionOptimizer::Status::STOPPED:
        case FunctionOptimizer::Status::FAILED:
            return true;
        case FunctionOptimizer::Status::NOT_STARTED:
        case FunctionOptimizer::Status::RUNNING:
        case FunctionOptimizer::Status::WAITING:
            break;
    }
    return false;
}

void OptimizationWorker::halt()
{
    if (m_optimizer != nullptr)
    {
        m_optimizer->stop();
    }
    dropBatch();
}

void OptimizationWorker::dropBatch()
{
    for (Evaluation& evaluation : m_batch)
    {
        if (evaluation.job != SimulationExecutor::kNoJob)
        {
            // Cancelled, and nothing of it comes back.
            m_executor->abandon(std::exchange(evaluation.job, SimulationExecutor::kNoJob));
        }
    }
    m_batch.clear();
    m_prepared = 0;
    m_supplied = 0;
}

void OptimizationWorker::end()
{
    // OptimizationWorker.run()'s finally block: whatever is queued, then done().
    dropBatch();
    m_turn.stop();
    m_state                            = State::DONE;
    const std::exception_ptr   failure = std::exchange(m_failure, nullptr);
    const std::optional<Error> error =
        m_startError.has_value() ? m_startError : m_optimizer->error();
    if (handOver())
    {
        Q_EMIT done(error);
    }
    if (failure != nullptr)
    {
        // Java: the worker thread's uncaught exception reaches the application's handler (its bug
        // report dialog).
        Guard::report(Guard::failureOf(failure, context()));
    }
}

bool OptimizationWorker::handOver()
{
    // OptimizationWorker.processQueue(): the evaluations, then the steps.
    m_handOverDue = false;
    const QPointer<OptimizationWorker> self(this);
    if (!m_evaluationQueue.empty())
    {
        const std::vector<FunctionEvaluationData> evaluations =
            std::exchange(m_evaluationQueue, {});
        Q_EMIT functionEvaluated(evaluations);
        if (self.isNull())
        {
            return false;
        }
    }
    if (!m_stepQueue.empty())
    {
        const std::vector<OptimizationStepData> steps = std::exchange(m_stepQueue, {});
        Q_EMIT optimizationStepTaken(steps);
        if (self.isNull())
        {
            return false;
        }
    }
    return true;
}

}  // namespace QtRocket::Gui
