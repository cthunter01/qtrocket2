#include "QtRocket/optimization/FunctionOptimizer.h"

#include <cstddef>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/GoldenSectionSearchOptimizer.h"
#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "optimization/OptimizerPathTranscript.h"

// The state machine every optimizer shares (start(), advance(), the needed points, the values,
// stop() and fail()), on the multidirectional search of a quadratic from (0.5, 0.5).

namespace
{

using QtRocket::FunctionOptimizer;
using QtRocket::GoldenSectionSearchOptimizer;
using QtRocket::MultidirectionalSearchOptimizer;
using QtRocket::OptimizationPoint;
using QtRocket::Test::OptimizerPathRecord;
using QtRocket::Test::RecordingOptimizationController;
using QtRocket::Test::recordOf;
using QtRocket::Test::sameOptimizationPoint;
using QtRocket::Test::sameOptimizerPath;
using Status = QtRocket::FunctionOptimizer::Status;

/// The optimum of the quadratic.
[[nodiscard]] OptimizationPoint optimum()
{
    return OptimizationPoint{0.2, 0.4};
}

/// The initial point.
[[nodiscard]] OptimizationPoint initial()
{
    return OptimizationPoint{0.5, 0.5};
}

[[nodiscard]] double quadratic(const OptimizationPoint& point)
{
    return point.sub(optimum()).length2();
}

/// The step size of @p optimizer's last step.
[[nodiscard]] double lastStepSize(const FunctionOptimizer& optimizer)
{
    const std::optional<QtRocket::OptimizationStepData>& step = optimizer.lastStep();
    if (!step.has_value())
    {
        ADD_FAILURE() << "no step taken";
        return 0.0;
    }
    return step->stepSize;
}

/// Runs @p optimizer to its end, supplying each batch of needed points in reverse order.
void runSupplyingInReverse(FunctionOptimizer&               optimizer,
                           RecordingOptimizationController& controller)
{
    optimizer.start(initial());
    while (optimizer.advance(controller) == Status::WAITING)
    {
        const std::vector<OptimizationPoint> needed = optimizer.neededPoints();
        for (std::size_t i = needed.size(); i > 0; --i)
        {
            optimizer.supplyValue(needed[i - 1], quadratic(needed[i - 1]));
        }
    }
}

/// Runs a started @p optimizer to its end, supplying the needed points in order.
void supplyUntilTheEnd(FunctionOptimizer& optimizer, RecordingOptimizationController& controller)
{
    while (optimizer.advance(controller) == Status::WAITING)
    {
        for (const OptimizationPoint& point : optimizer.neededPoints())
        {
            optimizer.supplyValue(point, quadratic(point));
        }
    }
}

/// Runs @p optimizer to its end, supplying the needed points in order.
void runSupplyingInOrder(FunctionOptimizer& optimizer, RecordingOptimizationController& controller)
{
    optimizer.start(initial());
    supplyUntilTheEnd(optimizer, controller);
}

}  // namespace

TEST(FunctionOptimizer, RunsFromStartToTheEnd)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    EXPECT_EQ(optimizer.status(), Status::NOT_STARTED);
    EXPECT_EQ(optimizer.optimumPoint(), std::nullopt);
    EXPECT_EQ(optimizer.optimumValue(), std::nullopt);
    EXPECT_EQ(optimizer.lastStep(), std::nullopt);

    optimizer.start(initial());
    EXPECT_EQ(optimizer.status(), Status::RUNNING);
    EXPECT_TRUE(optimizer.neededPoints().empty());
    EXPECT_TRUE(sameOptimizationPoint(initial(),
                                      optimizer.optimumPoint().value_or(OptimizationPoint{0.0})));

    supplyUntilTheEnd(optimizer, controller);
    EXPECT_EQ(optimizer.status(), Status::FINISHED);
    EXPECT_EQ(optimizer.stepCount(), 11);
    EXPECT_EQ(controller.steps().size(), 11U);
    EXPECT_EQ(optimizer.optimumValue(), 1.220703125E-5);
    EXPECT_EQ(lastStepSize(optimizer), 0.00390625);
    EXPECT_FALSE(optimizer.error().has_value());

    // Once ended, nothing happens.
    EXPECT_EQ(optimizer.advance(controller), Status::FINISHED);
    optimizer.stop();
    EXPECT_EQ(optimizer.status(), Status::FINISHED);
}

TEST(FunctionOptimizer, WaitsUntilEveryNeededValueIsSupplied)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    optimizer.start(initial());
    ASSERT_EQ(optimizer.advance(controller), Status::WAITING);
    const std::vector<OptimizationPoint> needed = optimizer.neededPoints();
    ASSERT_EQ(needed.size(), 3U);

    optimizer.supplyValue(needed[1], quadratic(needed[1]));
    EXPECT_EQ(optimizer.advance(controller), Status::WAITING);
    const std::vector<OptimizationPoint> rest = optimizer.neededPoints();
    ASSERT_EQ(rest.size(), 2U);
    EXPECT_TRUE(sameOptimizationPoint(needed[0], rest[0]));
    EXPECT_TRUE(sameOptimizationPoint(needed[2], rest[1]));
    EXPECT_EQ(optimizer.stepCount(), 0);
}

// The values of a batch may come in any order (the GUI's flights finish as they do): the path is
// the same, and the evaluations are recorded in the order supplied.
TEST(FunctionOptimizer, TakesTheSamePathWhateverTheOrderOfTheValues)
{
    MultidirectionalSearchOptimizer inOrder;
    RecordingOptimizationController inOrderController;
    runSupplyingInOrder(inOrder, inOrderController);
    MultidirectionalSearchOptimizer reversed;
    RecordingOptimizationController reversedController;
    runSupplyingInReverse(reversed, reversedController);

    OptimizerPathRecord expected = recordOf(inOrderController, inOrder);
    OptimizerPathRecord actual   = recordOf(reversedController, reversed);
    EXPECT_EQ(expected.evaluations.size(), actual.evaluations.size());
    EXPECT_FALSE(sameOptimizerPath(expected, actual));
    expected.evaluations.clear();
    actual.evaluations.clear();
    EXPECT_TRUE(sameOptimizerPath(expected, actual));
}

TEST(FunctionOptimizer, RefusesMisuse)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    EXPECT_THROW(static_cast<void>(optimizer.advance(controller)), QtRocket::BugError);
    EXPECT_THROW(optimizer.supplyValue(initial(), 0.0), QtRocket::BugError);
    EXPECT_THROW(optimizer.fail(QtRocket::fail(QtRocket::ErrorCode::UNKNOWN, "x").error()),
                 QtRocket::BugError);

    optimizer.start(initial());
    EXPECT_THROW(optimizer.start(initial()), QtRocket::BugError);
    // Running, not waiting yet.
    EXPECT_THROW(optimizer.supplyValue(initial(), 0.0), QtRocket::BugError);
    ASSERT_EQ(optimizer.advance(controller), Status::WAITING);
    // Not a needed point.
    EXPECT_THROW(optimizer.supplyValue(OptimizationPoint{0.25, 0.5}, 0.0), QtRocket::BugError);

    optimizer.stop();
    EXPECT_THROW(optimizer.supplyValue(initial(), 0.0), QtRocket::BugError);
    EXPECT_THROW(optimizer.fail(QtRocket::fail(QtRocket::ErrorCode::UNKNOWN, "x").error()),
                 QtRocket::BugError);
}

TEST(FunctionOptimizer, StopsBeforeTheStart)
{
    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    optimizer.stop();
    EXPECT_EQ(optimizer.status(), Status::STOPPED);
    EXPECT_EQ(optimizer.advance(controller), Status::STOPPED);
    EXPECT_THROW(optimizer.start(OptimizationPoint{0.5}), QtRocket::BugError);
    EXPECT_EQ(optimizer.optimumPoint(), std::nullopt);
}

TEST(FunctionOptimizer, StopsRightAfterTheStart)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    optimizer.start(initial());
    optimizer.stop();
    EXPECT_EQ(optimizer.status(), Status::STOPPED);
    EXPECT_EQ(optimizer.advance(controller), Status::STOPPED);
    EXPECT_TRUE(optimizer.neededPoints().empty());
    EXPECT_TRUE(optimizer.cache().evaluations().empty());
    EXPECT_EQ(optimizer.optimumValue(), std::nullopt);
}

TEST(FunctionOptimizer, FailsWithTheErrorGiven)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    optimizer.start(initial());
    ASSERT_EQ(optimizer.advance(controller), Status::WAITING);
    optimizer.fail(
        QtRocket::fail(QtRocket::ErrorCode::SIMULATION_ABORTED, "the flight failed").error());

    EXPECT_EQ(optimizer.status(), Status::FAILED);
    ASSERT_TRUE(optimizer.error().has_value());
    EXPECT_EQ(optimizer.error().value_or(QtRocket::Error{}).message, "the flight failed");
    EXPECT_EQ(optimizer.error().value_or(QtRocket::Error{}).code,
              QtRocket::ErrorCode::SIMULATION_ABORTED);
    EXPECT_TRUE(optimizer.neededPoints().empty());
    EXPECT_EQ(optimizer.advance(controller), Status::FAILED);
}

// The controller ends the run after any step it likes.
TEST(FunctionOptimizer, EndsWhenTheControllerSaysSo)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller(
        [](const QtRocket::OptimizationStepData&) { return false; });
    runSupplyingInOrder(optimizer, controller);
    EXPECT_EQ(optimizer.status(), Status::FINISHED);
    EXPECT_EQ(optimizer.stepCount(), 1);
    EXPECT_EQ(optimizer.cache().evaluations().size(), 5U);
}
