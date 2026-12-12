#pragma once

#include <stop_token>

#include "QtRocket/optimization/FunctionOptimizer.h"

namespace QtRocket
{

class OptimizationController;
class OptimizationFunction;
class OptimizationPoint;

/// Runs a FunctionOptimizer to its end on the calling thread, evaluating an OptimizationFunction
/// at every point the optimizer needs, one after the other in the optimizer's order (as
/// OpenRocket's dialog arranges it: one evaluation thread). It serves the core's tests and
/// goldens; the GUI drives the optimizer its own way (dialogs/optimization/OptimizationWorker:
/// stability evaluations inline, flights on the executor).
class SynchronousOptimizationDriver
{
public:
    /// Starts @p optimizer at @p initial and runs it with @p controller until it ends: each
    /// needed point is evaluated with @p function and its value supplied. An Error of the function
    /// fails the optimizer with it (FAILED), except an Error with ErrorCode::CANCELLED, which
    /// stops it (STOPPED: Java's InterruptedException out of the function, which a flight of
    /// RocketOptimizationFunction that cancels itself gives); a stop requested through
    /// @p stopToken stops it before the next evaluation, and after an evaluation, whose result is
    /// then discarded (STOPPED; the function gets the token to end early).
    /// @return the optimizer's final status: FINISHED, STOPPED or FAILED
    /// @throws BugError from the optimizer (started already, a dimension it does not support) or
    ///         from @p function or @p controller
    static FunctionOptimizer::Status run(FunctionOptimizer&       optimizer,
                                         const OptimizationPoint& initial,
                                         OptimizationFunction&    function,
                                         OptimizationController&  controller,
                                         const std::stop_token&   stopToken = {});
};

}  // namespace QtRocket
