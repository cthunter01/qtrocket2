#pragma once

namespace QtRocket
{

/// The goal of a rocket optimization: maximizing, minimizing or seeking a value of the optimized
/// parameter (OpenRocket's optimization/rocketoptimization/OptimizationGoal), as the value the
/// optimizer minimizes. MaximizationGoal, MinimizationGoal and ValueSeekGoal are OpenRocket's
/// three.
///
/// A goal has no state: getMinimizationParameter() is const.
class OptimizationGoal
{
public:
    virtual ~OptimizationGoal() = default;

    OptimizationGoal& operator=(const OptimizationGoal&) = delete;
    OptimizationGoal& operator=(OptimizationGoal&&)      = delete;

    /// The value which, when minimized, reaches the goal for the parameter's value @p value.
    [[nodiscard]] virtual double getMinimizationParameter(double value) const = 0;

protected:
    OptimizationGoal()                        = default;
    OptimizationGoal(const OptimizationGoal&) = default;
    OptimizationGoal(OptimizationGoal&&)      = default;
};

}  // namespace QtRocket
