// The three optimization goals (OpenRocket's optimization/rocketoptimization/goals): the value an
// optimizer minimizes for a parameter's value.

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/optimization/MaximizationGoal.h"
#include "QtRocket/optimization/MinimizationGoal.h"
#include "QtRocket/optimization/ValueSeekGoal.h"

namespace
{

using QtRocket::MaximizationGoal;
using QtRocket::MinimizationGoal;
using QtRocket::ValueSeekGoal;

// MaximizationGoal.java:17-19: the opposite of the value.
TEST(OptimizationGoals, MaximizationMinimizesTheOpposite)
{
    const MaximizationGoal goal;
    EXPECT_EQ(goal.getMinimizationParameter(58.23), -58.23);
    EXPECT_EQ(goal.getMinimizationParameter(-2.0), 2.0);
    EXPECT_TRUE(std::signbit(goal.getMinimizationParameter(0.0)));
    EXPECT_TRUE(std::isnan(goal.getMinimizationParameter(std::nan(""))));
}

// MinimizationGoal.java:17-19: the value itself.
TEST(OptimizationGoals, MinimizationMinimizesTheValue)
{
    const MinimizationGoal goal;
    EXPECT_EQ(goal.getMinimizationParameter(58.23), 58.23);
    EXPECT_EQ(goal.getMinimizationParameter(-2.0), -2.0);
    EXPECT_TRUE(std::isnan(goal.getMinimizationParameter(std::nan(""))));
}

// ValueSeekGoal.java:24-26: the distance from the goal (Math.abs).
TEST(OptimizationGoals, ValueSeekMinimizesTheDistanceFromTheGoal)
{
    const ValueSeekGoal goal(2.0);
    EXPECT_EQ(goal.getGoal(), 2.0);
    EXPECT_EQ(goal.getMinimizationParameter(2.0000164759578443), 2.0000164759578443 - 2.0);
    EXPECT_EQ(goal.getMinimizationParameter(1.5), 0.5);
    EXPECT_EQ(goal.getMinimizationParameter(2.0), 0.0);
    EXPECT_EQ(goal.getMinimizationParameter(std::numeric_limits<double>::infinity()),
              std::numeric_limits<double>::infinity());
    EXPECT_TRUE(std::isnan(goal.getMinimizationParameter(std::nan(""))));
}

}  // namespace
