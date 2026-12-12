#include "QtRocket/optimization/GoldenSectionSearchOptimizer.h"

#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationCache.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// Java's p(): the one-dimensional point (v).
[[nodiscard]] OptimizationPoint p(double v)
{
    return OptimizationPoint{v};
}

/// Java's section1(a, b): a + (1 - ALPHA) (b - a).
[[nodiscard]] double section1(double a, double b) noexcept
{
    return a + ((1 - GoldenSectionSearchOptimizer::kAlpha) * (b - a));
}

/// Java's section2(a, b): a + ALPHA (b - a).
[[nodiscard]] double section2(double a, double b) noexcept
{
    return a + (GoldenSectionSearchOptimizer::kAlpha * (b - a));
}

}  // namespace

std::optional<OptimizationPoint> GoldenSectionSearchOptimizer::optimumPoint() const
{
    if (!m_started)
    {
        return std::nullopt;
    }
    return p(m_current);
}

void GoldenSectionSearchOptimizer::begin(const OptimizationPoint& initial)
{
    // GoldenSectionSearchOptimizer.java:58-91.
    if (initial.dim() != 1)
    {
        bug("Only single-dimensional optimization supported, dim=" + std::to_string(initial.dim()));
    }
    m_started       = true;
    m_previous      = 0;
    m_previousValue = std::numeric_limits<double>::quiet_NaN();
    m_current       = m_previous;
    m_currentValue  = std::numeric_limits<double>::quiet_NaN();
    m_hasGuessAC    = false;
    m_hasGuessBD    = false;

    m_a = 0;
    m_d = 1.0;
    m_b = section1(m_a, m_d);
    m_c = section2(m_a, m_d);

    OptimizationCache& cache = mutableCache();
    cache.compute(p(m_a));
    cache.compute(p(m_d));
    cache.compute(p(m_b));
    cache.compute(p(m_c));
    m_phase = Phase::WAIT_AD;
}

FunctionOptimizer::Status GoldenSectionSearchOptimizer::resume(OptimizationController& controller)
{
    // GoldenSectionSearchOptimizer.java:89-190. Each wait for values returns WAITING; the next
    // call goes on at the same wait.
    OptimizationCache& cache = mutableCache();
    while (true)
    {
        switch (m_phase)
        {
            case Phase::WAIT_AD:
                // Java waits for a, then for d; nothing happens in between.
                if (!cache.waitFor(std::array{p(m_a), p(m_d)}))
                {
                    return Status::WAITING;
                }
                m_phase = Phase::STEP_START;
                break;
            case Phase::STEP_START:
                queueGuesses();
                m_phase = Phase::WAIT_BC;
                break;
            case Phase::WAIT_BC:
            {
                if (!cache.waitFor(std::array{p(m_b), p(m_c)}))
                {
                    return Status::WAITING;
                }
                const Status status = completeStep(controller);
                if (status != Status::RUNNING)
                {
                    return status;
                }
                m_phase = Phase::STEP_START;
                break;
            }
        }
    }
}

void GoldenSectionSearchOptimizer::queueGuesses()
{
    // The values at a and d for guessing, then the two possible next points, queued in an order
    // chosen by those values (GoldenSectionSearchOptimizer.java:96-118).
    OptimizationCache& cache = mutableCache();
    m_fa                     = cache.getValue(p(m_a));
    m_fd                     = cache.getValue(p(m_d));
    m_guessAC                = section1(m_a, m_c);
    m_guessBD                = section2(m_b, m_d);
    m_hasGuessAC             = true;
    m_hasGuessBD             = true;
    if (std::isnan(m_fd) || m_fa < m_fd)
    {
        cache.compute(p(m_guessAC));
        cache.compute(p(m_guessBD));
    }
    else
    {
        cache.compute(p(m_guessBD));
        cache.compute(p(m_guessAC));
    }
}

FunctionOptimizer::Status GoldenSectionSearchOptimizer::completeStep(
    OptimizationController& controller)
{
    // GoldenSectionSearchOptimizer.java:123-184, once b and c have their values.
    OptimizationCache& cache = mutableCache();
    const double       fb    = cache.getValue(p(m_b));
    const double       fc    = cache.getValue(p(m_c));
    const double       min   = MathUtil::min(m_fa, fb, fc, m_fd);
    if (std::isnan(min))
    {
        // Java throws it out of optimize(), past the guesses' aborts.
        return failWith(
            QtRocket::fail(ErrorCode::UNKNOWN, "Unable to compute initial function values")
                .error());
    }

    // The previous and current values for the controller.
    m_previousValue = m_currentValue;
    m_currentValue  = min;
    m_previous      = m_current;
    if (min == m_fa)
    {
        m_current = m_a;
    }
    else if (min == fb)
    {
        m_current = m_b;
    }
    else if (min == fc)
    {
        m_current = m_c;
    }
    else
    {
        m_current = m_d;
    }

    // The next positions: one of the guesses, the other aborted.
    if (min == m_fa || min == fb)
    {
        m_d = m_c;
        m_c = m_b;
        m_b = m_guessAC;
        cache.abort(p(m_guessBD));
        m_hasGuessBD = false;
    }
    else
    {
        m_a = m_b;
        m_b = m_c;
        m_c = m_guessBD;
        cache.abort(p(m_guessAC));
        m_hasGuessAC = false;
    }

    if (!takeStep(controller, OptimizationStepData{.oldPoint = p(m_previous),
                                                   .oldValue = m_previousValue,
                                                   .newPoint = p(m_current),
                                                   .newValue = m_currentValue,
                                                   .stepSize = m_c - m_a}))
    {
        abortGuesses();
        return Status::FINISHED;
    }
    return Status::RUNNING;
}

void GoldenSectionSearchOptimizer::stopped()
{
    abortGuesses();
}

void GoldenSectionSearchOptimizer::abortGuesses()
{
    // GoldenSectionSearchOptimizer.java:196-201: the guess kept for the next step is outstanding
    // still (it is b or c now), and so is the other when the run stopped while waiting for b and c.
    if (m_hasGuessAC)
    {
        mutableCache().abort(p(m_guessAC));
        m_hasGuessAC = false;
    }
    if (m_hasGuessBD)
    {
        mutableCache().abort(p(m_guessBD));
        m_hasGuessBD = false;
    }
}

}  // namespace QtRocket
