#pragma once

#include "QtRocket/optimization/OptimizationStepData.h"

namespace QtRocket
{

/// What decides whether an optimization goes on (OpenRocket's
/// optimization/general/OptimizationController): FunctionOptimizer::advance() calls it after every
/// full step the optimizer takes, on the thread that calls advance().
///
/// Deviation from OpenRocket: stepTaken() takes the step as one OptimizationStepData instead of
/// Java's five arguments (oldPoint, oldValue, newPoint, newValue, stepSize), which OpenRocket's
/// OptimizationWorker bundles into an OptimizationStepData anyway.
///
/// Not ported: OptimizationControllerDelegator (no user in OpenRocket).
class OptimizationController
{
public:
    virtual ~OptimizationController() = default;

    OptimizationController& operator=(const OptimizationController&) = delete;
    OptimizationController& operator=(OptimizationController&&)      = delete;

    /// Called after every full step taken by the optimizer.
    /// @return true to continue the optimization, false to stop it
    [[nodiscard]] virtual bool stepTaken(const OptimizationStepData& step) = 0;

protected:
    OptimizationController()                              = default;
    OptimizationController(const OptimizationController&) = default;
    OptimizationController(OptimizationController&&)      = default;
};

}  // namespace QtRocket
