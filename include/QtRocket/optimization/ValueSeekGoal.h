#pragma once

#include <cmath>

#include "QtRocket/optimization/OptimizationGoal.h"

namespace QtRocket
{

/// The optimization goal that seeks a value of the parameter (OpenRocket's
/// optimization/rocketoptimization/goals/ValueSeekGoal): the value to minimize is the distance of
/// the parameter's value from the goal.
class ValueSeekGoal final : public OptimizationGoal
{
public:
    /// The goal of seeking @p goal (in the parameter's SI unit).
    explicit ValueSeekGoal(double goal) noexcept : m_goal(goal) { }

    /// The value sought.
    [[nodiscard]] double getGoal() const noexcept { return m_goal; }

    /// |@p value - the goal| (Java: Math.abs).
    [[nodiscard]] double getMinimizationParameter(double value) const override
    {
        return std::abs(value - m_goal);
    }

private:
    double m_goal;
};

}  // namespace QtRocket
