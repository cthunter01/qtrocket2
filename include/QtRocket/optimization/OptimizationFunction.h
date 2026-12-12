#pragma once

#include <stop_token>

#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// A function to optimize (OpenRocket's optimization/general/Function): a value for each point of
/// the unit cube, the smaller the better. SynchronousOptimizationDriver evaluates one on the
/// calling thread at every point an optimizer needs; the GUI's driver evaluates the rocket
/// optimization's function its own way (stability inline, flights on the executor).
///
/// Deviations from OpenRocket:
/// - Java's evaluate() throws an OptimizationException to stop the optimization with an error;
///   here it returns that Error (FunctionOptimizer::fail()).
/// - Java's evaluate() throws an InterruptedException when its thread is interrupted; here the
///   caller interrupts through @p stopToken (an evaluation that runs a simulation passes it on),
///   and a driver that requested the stop discards what the evaluation returns and stops the
///   optimizer (FunctionOptimizer::stop()).
class OptimizationFunction
{
public:
    virtual ~OptimizationFunction() = default;

    OptimizationFunction& operator=(const OptimizationFunction&) = delete;
    OptimizationFunction& operator=(OptimizationFunction&&)      = delete;

    /// The function's value at @p point, or the Error that prevents the optimization from going
    /// on (Java's OptimizationException). @p stopToken is the caller's: once a stop is requested,
    /// the evaluation may end early and return anything.
    [[nodiscard]] virtual Result<double> evaluate(const OptimizationPoint& point,
                                                  const std::stop_token&   stopToken) = 0;

protected:
    OptimizationFunction()                            = default;
    OptimizationFunction(const OptimizationFunction&) = default;
    OptimizationFunction(OptimizationFunction&&)      = default;
};

}  // namespace QtRocket
