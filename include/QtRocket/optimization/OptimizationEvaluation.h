#pragma once

#include "QtRocket/optimization/OptimizationPoint.h"

namespace QtRocket
{

/// One evaluation of the function an optimizer optimizes: the point and the value supplied for it
/// (OptimizationCache::evaluations(), in the order they were supplied). It holds what the general
/// optimizers know; the rocket optimization's evaluation data (the modifiers' values, the domain's
/// reference and the parameter's value: Java's swing FunctionEvaluationData) is the rocket layer's.
struct OptimizationEvaluation
{
    OptimizationPoint point;        ///< where the function was evaluated (a point of the unit cube)
    double            value = 0.0;  ///< the value supplied for it
};

}  // namespace QtRocket
