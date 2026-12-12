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
    m_status = resume(controller);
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
    // OpenRocket bug 161: Java's optimizers end an interrupted run by logging the value at their
    // optimum point, which throws an IllegalStateException when that point was never evaluated
    // (MultidirectionalSearchOptimizer.java:221-222, GoldenSectionSearchOptimizer.java:203). Here
    // the run just ends: no value is read.
    m_cache.stopWaiting();
    stopped();
    m_status = Status::STOPPED;
}

void FunctionOptimizer::fail(Error error)
{
    if (m_status != Status::RUNNING && m_status != Status::WAITING)
    {
        bug("fail() of an optimizer that does not run");
    }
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
    return controller.stepTaken(recorded);
}

FunctionOptimizer::Status FunctionOptimizer::failWith(Error error)
{
    m_cache.stopWaiting();
    m_error = std::move(error);
    return Status::FAILED;
}

}  // namespace QtRocket
