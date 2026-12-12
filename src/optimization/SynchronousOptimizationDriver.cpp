#include "QtRocket/optimization/SynchronousOptimizationDriver.h"

#include <stop_token>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationFunction.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

FunctionOptimizer::Status SynchronousOptimizationDriver::run(FunctionOptimizer&       optimizer,
                                                             const OptimizationPoint& initial,
                                                             OptimizationFunction&    function,
                                                             OptimizationController&  controller,
                                                             const std::stop_token&   stopToken)
{
    optimizer.start(initial);
    while (optimizer.advance(controller) == FunctionOptimizer::Status::WAITING)
    {
        for (const OptimizationPoint& point : optimizer.neededPoints())
        {
            if (stopToken.stop_requested())
            {
                optimizer.stop();
                return optimizer.status();
            }
            const Result<double> value = function.evaluate(point, stopToken);
            if (stopToken.stop_requested())
            {
                // Java's InterruptedException: whatever the evaluation gave is not used.
                optimizer.stop();
                return optimizer.status();
            }
            if (!value.has_value() && value.error().code == ErrorCode::CANCELLED)
            {
                // A flight that cancelled itself (Java: SimulationBasedParameter's
                // InterruptedException, which ends the optimization as an interrupt does).
                optimizer.stop();
                return optimizer.status();
            }
            if (!value.has_value())
            {
                optimizer.fail(value.error());
                return optimizer.status();
            }
            optimizer.supplyValue(point, *value);
        }
    }
    return optimizer.status();
}

}  // namespace QtRocket
