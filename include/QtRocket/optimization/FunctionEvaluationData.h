#pragma once

#include <optional>
#include <vector>

#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/unit/Value.h"

namespace QtRocket
{

/// One evaluation of a rocket optimization function (OpenRocket's swing
/// gui/dialogs/optimization/FunctionEvaluationData, the value object its OptimizationWorker makes
/// of the arguments of RocketOptimizationListener.evaluated(); here the argument itself, see
/// RocketOptimizationListener): what the optimization dialog keeps of every evaluation, for its
/// plots and its "Save path".
struct FunctionEvaluationData
{
    /// The point of the evaluation (each coordinate a modifier's scaled value).
    OptimizationPoint point;
    /// The modifiers' values after the modification, in the order of the point: each one's
    /// getCurrentSIValue() in the default unit of its unit group (a value outside the modifier's
    /// range shows where a setter clamped it).
    std::vector<Value> state;
    /// What the domain measured (the stability), or none (Java: null).
    std::optional<Value> domainReference;
    /// The parameter's value in the default unit of its unit group, or none when the point lies
    /// outside the domain (Java: null).
    std::optional<Value> parameterValue;
    /// The value the function gave (the goal's value to minimize; see RocketOptimizationFunction).
    double goalValue{0.0};
};

}  // namespace QtRocket
