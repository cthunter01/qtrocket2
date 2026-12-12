#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationCache.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/SearchPattern.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

std::optional<OptimizationPoint> MultidirectionalSearchOptimizer::optimumPoint() const
{
    if (m_simplex.empty())
    {
        return std::nullopt;
    }
    return m_simplex.front();
}

void MultidirectionalSearchOptimizer::begin(const OptimizationPoint& initial)
{
    // MultidirectionalSearchOptimizer.java:59-72.
    m_step            = 0.5;
    m_simplexComputed = false;
    m_simplex.clear();
    m_simplex.push_back(initial);
    for (const OptimizationPoint& direction : SearchPattern::square(initial.dim()))
    {
        m_simplex.push_back(initial.add(direction.mul(m_step)));
    }
    m_phase = Phase::STEP_START;
}

FunctionOptimizer::Status MultidirectionalSearchOptimizer::resume(
    OptimizationController& controller)
{
    // MultidirectionalSearchOptimizer.java:81-215, with useExpansion and useCoordinateSearch
    // false. Each wait for values returns WAITING; the next call goes on at the same wait.
    OptimizationCache& cache = mutableCache();
    while (true)
    {
        switch (m_phase)
        {
            case Phase::STEP_START:
                if (m_simplexComputed)
                {
                    m_phase = Phase::REFLECT;
                }
                else
                {
                    cache.compute(m_simplex);
                    m_phase = Phase::WAIT_SIMPLEX;
                }
                break;
            case Phase::WAIT_SIMPLEX:
                if (!cache.waitFor(m_simplex))
                {
                    return Status::WAITING;
                }
                sortSimplex();
                m_simplexComputed = true;
                m_phase           = Phase::REFLECT;
                break;
            case Phase::REFLECT:
                m_current      = m_simplex.front();
                m_currentValue = cache.getValue(m_current);
                createReflection();
                cache.compute(m_reflection);
                m_phase = Phase::WAIT_REFLECTION;
                break;
            case Phase::WAIT_REFLECTION:
            {
                if (!cache.waitFor(m_reflection))
                {
                    return Status::WAITING;
                }
                if (acceptsReflection(m_currentValue))
                {
                    m_simplex.clear();
                    m_simplex.push_back(m_current);
                    m_simplex.insert(m_simplex.end(), m_reflection.begin(), m_reflection.end());
                    sortSimplex();
                }
                else
                {
                    halveStep();
                    cache.compute(m_simplex);
                    m_step /= 2;
                    m_simplexComputed = false;
                }
                m_phase                       = Phase::STEP_START;
                const OptimizationPoint& best = m_simplex.front();
                if (!takeStep(controller, OptimizationStepData{.oldPoint = m_current,
                                                               .oldValue = m_currentValue,
                                                               .newPoint = best,
                                                               .newValue = cache.getValue(best),
                                                               .stepSize = m_step}))
                {
                    return Status::FINISHED;
                }
                break;
            }
        }
    }
}

void MultidirectionalSearchOptimizer::sortSimplex()
{
    // Java's List.sort() with FunctionCacheComparator: a stable sort by Double.compare() of the
    // cached values.
    const OptimizationCache& values = cache();
    std::ranges::stable_sort(
        m_simplex, [&values](const OptimizationPoint& a, const OptimizationPoint& b) {
            return MathUtil::javaDoubleCompare(values.getValue(a), values.getValue(b)) < 0;
        });
}

void MultidirectionalSearchOptimizer::createReflection()
{
    // new = - (old - current) + current = 2 * current - old
    const OptimizationPoint& current = m_simplex.front();
    m_reflection.clear();
    for (std::size_t i = 1; i < m_simplex.size(); ++i)
    {
        m_reflection.push_back(current.mul(2).sub(m_simplex[i]));
    }
}

bool MultidirectionalSearchOptimizer::acceptsReflection(double currentValue) const
{
    const OptimizationCache& values = cache();
    return std::ranges::any_of(m_reflection,
                               [&values, currentValue](const OptimizationPoint& point) {
                                   return values.getValue(point) < currentValue;
                               });
}

void MultidirectionalSearchOptimizer::halveStep()
{
    // new = (old - current) * 0.5 + current = (old + current) * 0.5
    const OptimizationPoint current = m_simplex.front();
    for (std::size_t i = 1; i < m_simplex.size(); ++i)
    {
        m_simplex[i] = m_simplex[i].add(current).mul(0.5);
    }
}

}  // namespace QtRocket
