#pragma once

#include "QtRocket/optimization/OptimizationPoint.h"

namespace QtRocket
{

/// One step of an optimizer (OpenRocket's swing OptimizationStepData, the value object
/// OptimizationWorker makes of the arguments of OptimizationController.stepTaken(); here the
/// argument itself, see OptimizationController): where the step started and ended, the function's
/// value at both points, and the step size the optimizer searches with.
///
/// The values are those of the optimizer's cache (OptimizationCache::getValue()): Double.MAX_VALUE
/// for a point outside the unit cube. The golden section search's first step starts at (0) with
/// the value NaN (GoldenSectionSearchOptimizer).
struct OptimizationStepData
{
    OptimizationPoint oldPoint;        ///< the position before the step
    double            oldValue = 0.0;  ///< the function's value at oldPoint
    OptimizationPoint newPoint;        ///< the position after the step (the optimizer's best point)
    double            newValue = 0.0;  ///< the function's value at newPoint
    /// The step length the optimizer searches with now (the multidirectional search's step, the
    /// golden section search's interval c - a), or NaN where it has none.
    double stepSize = 0.0;
};

}  // namespace QtRocket
