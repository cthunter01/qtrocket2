#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationFunction.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// One optimization as the probe tools/openrocket-probes/optimizer-paths (OptimizerPathsProbe)
/// prints it: the steps the controller heard (its STEP lines), the lazy evaluation list (its EVAL
/// lines: the points the optimizer waited for, in order, with their values), and the end (its
/// RESULT line: the optimum point and value; or its THROWS line: what Java threw and the optimum
/// point).
struct OptimizerPathRecord
{
    std::vector<OptimizationStepData>   steps;
    std::vector<OptimizationEvaluation> evaluations;
    std::optional<OptimizationPoint>    optimum;
    std::optional<double>               optimumValue;  ///< none for a THROWS line
    std::string                         thrown;        ///< a THROWS line's exception and message
};

/// Parses the lines of one case of the probe's transcript, copied from its expected.txt without
/// the case's header: STEP, EVAL, then RESULT or THROWS. A double is read as Java's
/// Double.parseDouble() reads it (Strings::javaParseDouble(): the transcript's Double.toString
/// text gives back the very same double). A malformed line or a step or evaluation count that
/// differs from the RESULT or THROWS line's fails the test (ADD_FAILURE).
[[nodiscard]] OptimizerPathRecord parseOptimizerPath(std::string_view transcript);

/// A controller that records every step and decides as @p decide does: by default the dialog's
/// step-size rule (StepSizeLimitController).
class RecordingOptimizationController final : public OptimizationController
{
public:
    using Decision = std::function<bool(const OptimizationStepData&)>;

    RecordingOptimizationController();
    explicit RecordingOptimizationController(Decision decide);

    [[nodiscard]] bool stepTaken(const OptimizationStepData& step) override;

    /// Every step heard, in order.
    [[nodiscard]] const std::vector<OptimizationStepData>& steps() const noexcept
    {
        return m_steps;
    }

private:
    Decision                          m_decide;
    std::vector<OptimizationStepData> m_steps;
};

/// An OptimizationFunction of a callable, which counts its calls.
class CallableOptimizationFunction final : public OptimizationFunction
{
public:
    using Callable =
        std::function<Result<double>(const OptimizationPoint&, const std::stop_token&)>;

    explicit CallableOptimizationFunction(Callable callable);

    /// A function of a plain value: @p value at each point.
    [[nodiscard]] static CallableOptimizationFunction ofValues(
        std::function<double(const OptimizationPoint&)> value);

    /// The probe's quadratic: point.sub(optimum).length2(), the squared distance from @p optimum.
    [[nodiscard]] static CallableOptimizationFunction quadratic(const OptimizationPoint& optimum);

    [[nodiscard]] Result<double> evaluate(const OptimizationPoint& point,
                                          const std::stop_token&   stopToken) override;

    /// The number of evaluate() calls.
    [[nodiscard]] std::size_t calls() const noexcept { return m_calls; }

private:
    Callable    m_callable;
    std::size_t m_calls = 0;
};

/// The record of a run: the steps @p controller heard, @p optimizer's evaluations, optimum point
/// and value.
[[nodiscard]] OptimizerPathRecord recordOf(const RecordingOptimizationController& controller,
                                           const FunctionOptimizer&               optimizer);

/// Runs @p optimizer from @p initial with @p function through SynchronousOptimizationDriver and
/// @p controller, and returns the record of the run.
[[nodiscard]] OptimizerPathRecord runOptimizerPath(FunctionOptimizer&               optimizer,
                                                   const OptimizationPoint&         initial,
                                                   OptimizationFunction&            function,
                                                   RecordingOptimizationController& controller);

/// The same with the dialog's step-size rule.
[[nodiscard]] OptimizerPathRecord runOptimizerPath(FunctionOptimizer&       optimizer,
                                                   const OptimizationPoint& initial,
                                                   OptimizationFunction&    function);

/// Whether @p actual is @p expected exactly: the same steps and evaluations in the same order,
/// every coordinate and value the same double (bit for bit; NaN equals NaN), the same optimum
/// point, and the same optimum value when @p expected has one.
[[nodiscard]] testing::AssertionResult sameOptimizerPath(const OptimizerPathRecord& expected,
                                                         const OptimizerPathRecord& actual);

/// Whether @p a and @p b are the same double: the same bits, or both NaN.
[[nodiscard]] bool sameOptimizerDouble(double a, double b) noexcept;

/// Whether @p actual has exactly @p expected's coordinates (sameOptimizerDouble() each).
[[nodiscard]] testing::AssertionResult sameOptimizationPoint(const OptimizationPoint& expected,
                                                             const OptimizationPoint& actual);

}  // namespace QtRocket::Test
