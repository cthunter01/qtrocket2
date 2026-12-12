#pragma once

#include "QtRocket/optimization/OptimizationGoal.h"

namespace QtRocket
{

/// The optimization goal that minimizes the parameter (OpenRocket's
/// optimization/rocketoptimization/goals/MinimizationGoal): the value to minimize is the
/// parameter's value itself.
class MinimizationGoal final : public OptimizationGoal
{
public:
    MinimizationGoal() = default;

    /// @p value.
    [[nodiscard]] double getMinimizationParameter(double value) const override { return value; }
};

}  // namespace QtRocket
