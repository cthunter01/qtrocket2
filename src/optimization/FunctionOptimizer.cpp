#include "QtRocket/optimization/FunctionOptimizer.h"

#include <optional>
#include <utility>
#include <vector>

#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

void FunctionOptimizer::start(const OptimizationPoint& initial)
{
    if (m_status != Status::NOT_STARTED)
    {
        bug("the optimizer was started already");
    }
    begin(initial);
    m_status = Status::RUNNING;
}

FunctionOptimizer::Status FunctionOptimizer::advance(OptimizationController& controller)
{
    switch (m_status)
    {
        case Status::NOT_STARTED:
            bug("advance() before start()");
        case Status::FINISHED:
        case Status::STOPPED:
        case Status::FAILED:
            return m_status;
        case Status::RUNNING:
        case Status::WAITING:
            break;
    }
    if (m_cache.isWaiting())
    {
        // Some needed point has no value yet.
        m_status = Status::WAITING;
        return m_status;
    }
    m_advancing = true;
    Status status{};
    try
    {
        status = resume(controller);
    }
    catch (...)
    {
        // A BugError (the algorithm's, or the controller's own): the run stays where it was.
        m_advancing     = false;
        m_stopRequested = false;
        m_requestedError.reset();
        throw;
    }
    m_advancing = false;
    if (m_requestedError.has_value())
    {
        // The controller failed the run during its stepTaken(); takeStep() ended the algorithm.
        QTROCKET_ASSERT(status == Status::FINISHED);
        Error error = std::move(*m_requestedError);
        m_requestedError.reset();
        endFailed(std::move(error));
        return m_status;
    }
    if (m_stopRequested)
    {
        // The controller stopped the run during its stepTaken(): Java's interrupt, seen right
        // after the controller's call (GoldenSectionSearchOptimizer.java:186-188,
        // MultidirectionalSearchOptimizer.java:211-213). takeStep() ended the algorithm, as after
        // the controller's false (the golden section search aborted its outstanding guess).
        QTROCKET_ASSERT(status == Status::FINISHED);
        m_stopRequested = false;
        endStopped();
        return m_status;
    }
    m_status = status;
    QTROCKET_ASSERT(m_status != Status::WAITING || m_cache.isWaiting());
    return m_status;
}

std::vector<OptimizationPoint> FunctionOptimizer::neededPoints() const
{
    return m_cache.neededPoints();
}

void FunctionOptimizer::supplyValue(const OptimizationPoint& point, double value)
{
    if (m_status != Status::WAITING)
    {
        bug("a value supplied to an optimizer that waits for none");
    }
    m_cache.setValue(point, value);
}

void FunctionOptimizer::stop()
{
    switch (m_status)
    {
        case Status::NOT_STARTED:
            m_status = Status::STOPPED;
            return;
        case Status::FINISHED:
        case Status::STOPPED:
        case Status::FAILED:
            return;
        case Status::RUNNING:
        case Status::WAITING:
            break;
    }
    if (m_advancing)
    {
        // From the controller's stepTaken(): advance() applies it once the call has returned (a
        // stop after a requested failure changes nothing, as a stop of a FAILED run).
        if (!m_requestedError.has_value())
        {
            m_stopRequested = true;
        }
        return;
    }
    endStopped();
}

void FunctionOptimizer::fail(Error error)
{
    if (m_status != Status::RUNNING && m_status != Status::WAITING)
    {
        bug("fail() of an optimizer that does not run");
    }
    if (m_advancing)
    {
        // From the controller's stepTaken(): advance() applies it once the call has returned.
        if (m_stopRequested || m_requestedError.has_value())
        {
            bug("fail() of an optimizer that does not run");
        }
        m_requestedError = std::move(error);
        return;
    }
    endFailed(std::move(error));
}

void FunctionOptimizer::endStopped()
{
    // OpenRocket bug 161: Java's optimizers end an interrupted run by logging the value at their
    // optimum point, which throws an IllegalStateException when that point was never evaluated
    // (MultidirectionalSearchOptimizer.java:221-222, GoldenSectionSearchOptimizer.java:203). Here
    // the run just ends: no value is read.
    m_cache.stopWaiting();
    stopped();
    m_status = Status::STOPPED;
}

void FunctionOptimizer::endFailed(Error error)
{
    m_cache.stopWaiting();
    m_error  = std::move(error);
    m_status = Status::FAILED;
}

std::optional<double> FunctionOptimizer::optimumValue() const
{
    const std::optional<OptimizationPoint> point = optimumPoint();
    if (!point.has_value())
    {
        return std::nullopt;
    }
    // OpenRocket bug 161: no value for a point never evaluated, where Java throws.
    return m_cache.findValue(*point);
}

bool FunctionOptimizer::takeStep(OptimizationController& controller, OptimizationStepData step)
{
    ++m_stepCount;
    const OptimizationStepData& recorded = m_lastStep.emplace(std::move(step));
    const bool                  goOn     = controller.stepTaken(recorded);
    // Java checks Thread.interrupted() right after the controller's call: a stop() or fail() of
    // the controller's ends the run here, as the controller's false does.
    return goOn && !m_stopRequested && !m_requestedError.has_value();
}

FunctionOptimizer::Status FunctionOptimizer::failWith(Error error)
{
    m_cache.stopWaiting();
    m_error = std::move(error);
    return Status::FAILED;
}

}  // namespace QtRocket
