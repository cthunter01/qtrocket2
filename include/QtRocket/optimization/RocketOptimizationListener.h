#pragma once

#include "QtRocket/optimization/FunctionEvaluationData.h"

namespace QtRocket
{

/// A listener for the progress of a rocket optimization (OpenRocket's
/// optimization/rocketoptimization/RocketOptimizationListener): told of every evaluation of a
/// RocketOptimizationFunction that gave a value, on the thread that evaluates.
///
/// Deviation from OpenRocket: evaluated() takes the evaluation as one FunctionEvaluationData
/// instead of Java's five arguments (point, state, domainReference, parameterValue, goalValue),
/// which OpenRocket's OptimizationWorker bundles into a FunctionEvaluationData anyway.
class RocketOptimizationListener
{
public:
    virtual ~RocketOptimizationListener() = default;

    RocketOptimizationListener& operator=(const RocketOptimizationListener&) = delete;
    RocketOptimizationListener& operator=(RocketOptimizationListener&&)      = delete;

    /// Called after a successful evaluation.
    virtual void evaluated(const FunctionEvaluationData& data) = 0;

protected:
    RocketOptimizationListener()                                  = default;
    RocketOptimizationListener(const RocketOptimizationListener&) = default;
    RocketOptimizationListener(RocketOptimizationListener&&)      = default;
};

}  // namespace QtRocket
