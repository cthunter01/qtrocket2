#include "QtRocket/optimization/StepSizeLimitController.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"

namespace
{

using QtRocket::OptimizationPoint;
using QtRocket::OptimizationStepData;
using QtRocket::StepSizeLimitController;

[[nodiscard]] OptimizationStepData stepOf(double stepSize)
{
    return OptimizationStepData{.oldPoint = OptimizationPoint{0.5},
                                .oldValue = 1.0,
                                .newPoint = OptimizationPoint{0.25},
                                .newValue = 0.5,
                                .stepSize = stepSize};
}

}  // namespace

// OptimizationWorker.stepTaken(): false once the step size is below STEP_SIZE_LIMIT, 0.005.
TEST(StepSizeLimitController, StopsBelowTheDialogsLimit)
{
    StepSizeLimitController controller;
    EXPECT_EQ(controller.limit(), 0.005);
    EXPECT_TRUE(controller.stepTaken(stepOf(0.5)));
    EXPECT_TRUE(controller.stepTaken(stepOf(0.005)));
    EXPECT_FALSE(controller.stepTaken(stepOf(0.0049)));
    EXPECT_FALSE(controller.stepTaken(stepOf(0.00390625)));
    EXPECT_FALSE(controller.stepTaken(stepOf(-1.0)));
}

// Java's `stepSize < STEP_SIZE_LIMIT` is false for NaN: the optimization goes on.
TEST(StepSizeLimitController, GoesOnAfterANaNStep)
{
    EXPECT_TRUE(StepSizeLimitController::continuesAfter(std::numeric_limits<double>::quiet_NaN()));
}

TEST(StepSizeLimitController, TakesAnotherLimit)
{
    StepSizeLimitController controller(0.1);
    EXPECT_TRUE(controller.stepTaken(stepOf(0.1)));
    EXPECT_FALSE(controller.stepTaken(stepOf(0.0625)));
    EXPECT_FALSE(StepSizeLimitController::continuesAfter(0.0625, 0.1));
}
