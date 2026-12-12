#include "QtRocket/optimization/SynchronousOptimizationDriver.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <stop_token>

#include <gtest/gtest.h>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/GoldenSectionSearchOptimizer.h"
#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/Error.h"
#include "optimization/OptimizerPathTranscript.h"

namespace
{

using QtRocket::FunctionOptimizer;
using QtRocket::GoldenSectionSearchOptimizer;
using QtRocket::MultidirectionalSearchOptimizer;
using QtRocket::OptimizationPoint;
using QtRocket::Result;
using QtRocket::SynchronousOptimizationDriver;
using QtRocket::Test::CallableOptimizationFunction;
using QtRocket::Test::RecordingOptimizationController;
using Status = QtRocket::FunctionOptimizer::Status;

[[nodiscard]] double quadratic03(const OptimizationPoint& point)
{
    return point.sub(OptimizationPoint{0.3}).length2();
}

/// The quadratic with its minimum at 0.3, which requests a stop through @p source during its
/// third evaluation and checks that every evaluation gets @p source's token.
[[nodiscard]] CallableOptimizationFunction stoppingAtTheThirdEvaluation(
    const std::shared_ptr<std::stop_source>& source)
{
    return CallableOptimizationFunction(
        [source, calls = std::size_t{0}](const OptimizationPoint& point,
                                         const std::stop_token&   token) mutable -> Result<double> {
            EXPECT_TRUE(token == source->get_token());
            if (++calls == 3)
            {
                source->request_stop();
            }
            return quadratic03(point);
        });
}

/// The quadratic with its minimum at (0.2, 0.4), which fails at its fourth evaluation.
[[nodiscard]] CallableOptimizationFunction failingAtTheFourthEvaluation()
{
    return CallableOptimizationFunction(
        [calls = std::size_t{0}](const OptimizationPoint& point,
                                 const std::stop_token& /*token*/) mutable -> Result<double> {
            if (++calls == 4)
            {
                return QtRocket::fail(QtRocket::ErrorCode::SIMULATION_ABORTED,
                                      "probe failure at evaluation 4");
            }
            return point.sub(OptimizationPoint{0.2, 0.4}).length2();
        });
}

/// The quadratic with its minimum at (0.2, 0.4), whose fourth evaluation is cancelled without a
/// stop of the caller (a flight that cancels itself).
[[nodiscard]] CallableOptimizationFunction cancelledAtTheFourthEvaluation()
{
    return CallableOptimizationFunction(
        [calls = std::size_t{0}](const OptimizationPoint& point,
                                 const std::stop_token& /*token*/) mutable -> Result<double> {
            if (++calls == 4)
            {
                return QtRocket::fail(QtRocket::ErrorCode::CANCELLED, "cancelled at evaluation 4");
            }
            return point.sub(OptimizationPoint{0.2, 0.4}).length2();
        });
}

}  // namespace

TEST(SynchronousOptimizationDriver, RunsToTheEnd)
{
    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    CallableOptimizationFunction    function =
        CallableOptimizationFunction::quadratic(OptimizationPoint{0.3});
    EXPECT_EQ(
        SynchronousOptimizationDriver::run(optimizer, OptimizationPoint{0.5}, function, controller),
        Status::FINISHED);
    EXPECT_EQ(function.calls(), 14U);
    EXPECT_EQ(optimizer.optimumValue(), 5.37490499855971E-9);
}

// Java's InterruptedException out of an evaluation: here the stop requested during the third
// evaluation, whose result is discarded. As the probe's "interrupted at evaluation 3" (golden
// section search): the search ends at (0.0) with two evaluations.
TEST(SynchronousOptimizationDriver, DiscardsAnEvaluationInterruptedByAStop)
{
    // Held through a pointer: request_stop() is a const member in libstdc++ only.
    const auto                      source   = std::make_shared<std::stop_source>();
    CallableOptimizationFunction    function = stoppingAtTheThirdEvaluation(source);
    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    EXPECT_EQ(SynchronousOptimizationDriver::run(optimizer, OptimizationPoint{0.5}, function,
                                                 controller, source->get_token()),
              Status::STOPPED);
    EXPECT_EQ(function.calls(), 3U);
    EXPECT_EQ(optimizer.cache().evaluations().size(), 2U);
    EXPECT_EQ(optimizer.optimumValue(), 0.09);
    EXPECT_TRUE(controller.steps().empty());
}

TEST(SynchronousOptimizationDriver, EvaluatesNothingOnceStopped)
{
    const auto source = std::make_shared<std::stop_source>();
    source->request_stop();
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    CallableOptimizationFunction    function =
        CallableOptimizationFunction::quadratic(OptimizationPoint{0.2, 0.4});
    EXPECT_EQ(SynchronousOptimizationDriver::run(optimizer, OptimizationPoint{0.5, 0.5}, function,
                                                 controller, source->get_token()),
              Status::STOPPED);
    EXPECT_EQ(function.calls(), 0U);
    EXPECT_EQ(optimizer.optimumValue(), std::nullopt);
}

// Java's OptimizationException out of an evaluation fails the optimization with it.
TEST(SynchronousOptimizationDriver, FailsWithTheFunctionsError)
{
    CallableOptimizationFunction    function = failingAtTheFourthEvaluation();
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    EXPECT_EQ(SynchronousOptimizationDriver::run(optimizer, OptimizationPoint{0.5, 0.5}, function,
                                                 controller),
              Status::FAILED);
    EXPECT_EQ(optimizer.error().value_or(QtRocket::Error{}).message,
              "probe failure at evaluation 4");
    EXPECT_EQ(optimizer.cache().evaluations().size(), 3U);
}

// SimulationBasedParameter.java:273-275: a cancelled flight is Java's InterruptedException, which
// stops the optimization rather than failing it (RocketOptimizationFunction's
// ErrorCode::CANCELLED).
TEST(SynchronousOptimizationDriver, StopsOnACancelledEvaluation)
{
    CallableOptimizationFunction    function = cancelledAtTheFourthEvaluation();
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    EXPECT_EQ(SynchronousOptimizationDriver::run(optimizer, OptimizationPoint{0.5, 0.5}, function,
                                                 controller),
              Status::STOPPED);
    EXPECT_FALSE(optimizer.error().has_value());
    EXPECT_EQ(optimizer.cache().evaluations().size(), 3U);
}
