#pragma once

#include "QtRocket/optimization/OptimizationGoal.h"

namespace QtRocket
{

/// The optimization goal that maximizes the parameter (OpenRocket's
/// optimization/rocketoptimization/goals/MaximizationGoal): the value to minimize is the
/// parameter's opposite.
class MaximizationGoal final : public OptimizationGoal
{
public:
    MaximizationGoal() = default;

    /// -@p value.
    [[nodiscard]] double getMinimizationParameter(double value) const override { return -value; }
};

}  // namespace QtRocket
