#include "optimization/OptimizerPathTranscript.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationFunction.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/StepSizeLimitController.h"
#include "QtRocket/optimization/SynchronousOptimizationDriver.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Test
{

namespace
{

/// Reads one line of the transcript from left to right; the first failure sticks.
class LineReader
{
public:
    explicit LineReader(std::string_view line) : m_rest(line) { }

    [[nodiscard]] bool ok() const noexcept { return m_ok; }

    /// Whether the rest is empty (after spaces).
    [[nodiscard]] bool atEnd()
    {
        skipSpaces();
        return m_rest.empty();
    }

    /// Expects @p word next (after spaces).
    void expect(std::string_view word)
    {
        skipSpaces();
        if (!m_rest.starts_with(word))
        {
            m_ok = false;
            return;
        }
        m_rest.remove_prefix(word.size());
    }

    /// The next word (up to a space or the end), parsed as Java's Double.parseDouble() does.
    [[nodiscard]] double number()
    {
        const std::optional<double> value = Strings::javaParseDouble(word());
        if (!value.has_value())
        {
            m_ok = false;
            return 0.0;
        }
        return *value;
    }

    /// The next word as a non-negative count.
    [[nodiscard]] std::size_t count()
    {
        const std::optional<int> value = Strings::parseInt(word());
        if (!value.has_value() || *value < 0)
        {
            m_ok = false;
            return 0;
        }
        return static_cast<std::size_t>(*value);
    }

    /// A point: "(" coordinates separated by ", " ")".
    [[nodiscard]] OptimizationPoint point()
    {
        expect("(");
        const std::size_t end = m_rest.find(')');
        if (!m_ok || end == std::string_view::npos)
        {
            m_ok = false;
            return OptimizationPoint{0.0};
        }
        std::string_view    inside = m_rest.substr(0, end);
        std::vector<double> coordinates;
        while (true)
        {
            const std::size_t           comma = inside.find(", ");
            const std::optional<double> value = Strings::javaParseDouble(inside.substr(0, comma));
            if (!value.has_value())
            {
                m_ok = false;
                return OptimizationPoint{0.0};
            }
            coordinates.push_back(*value);
            if (comma == std::string_view::npos)
            {
                break;
            }
            inside.remove_prefix(comma + 2);
        }
        m_rest.remove_prefix(end + 1);
        return OptimizationPoint(std::move(coordinates));
    }

    /// Everything up to @p marker (excluded), which is consumed too.
    [[nodiscard]] std::string textUpTo(std::string_view marker)
    {
        skipSpaces();
        const std::size_t at = m_rest.find(marker);
        if (at == std::string_view::npos)
        {
            m_ok = false;
            return {};
        }
        std::string text(m_rest.substr(0, at));
        m_rest.remove_prefix(at + marker.size());
        return text;
    }

private:
    void skipSpaces()
    {
        while (m_rest.starts_with(' '))
        {
            m_rest.remove_prefix(1);
        }
    }

    [[nodiscard]] std::string_view word()
    {
        skipSpaces();
        const std::size_t      end  = m_rest.find(' ');
        const std::string_view text = m_rest.substr(0, end);
        m_rest.remove_prefix(end == std::string_view::npos ? m_rest.size() : end);
        return text;
    }

    std::string_view m_rest;
    bool             m_ok = true;
};

/// The step and evaluation counts of a RESULT or THROWS line, checked against the record.
void checkCounts(LineReader& reader, const OptimizerPathRecord& record, std::string_view line)
{
    reader.expect("steps=");
    const std::size_t steps = reader.count();
    reader.expect("evaluations=");
    const std::size_t evaluations = reader.count();
    if (reader.ok() && (steps != record.steps.size() || evaluations != record.evaluations.size()))
    {
        ADD_FAILURE() << "the counts of '" << line << "' differ from the " << record.steps.size()
                      << " STEP and " << record.evaluations.size() << " EVAL lines";
    }
}

/// Reads one line into @p record; false for a malformed one.
[[nodiscard]] bool readLine(std::string_view line, OptimizerPathRecord& record)
{
    LineReader reader(line);
    if (line.starts_with("STEP "))
    {
        reader.expect("STEP");
        static_cast<void>(reader.count());
        OptimizationPoint oldPoint = reader.point();
        const double      oldValue = reader.number();
        reader.expect("->");
        OptimizationPoint newPoint = reader.point();
        const double      newValue = reader.number();
        reader.expect("step=");
        const double stepSize = reader.number();
        record.steps.push_back(OptimizationStepData{.oldPoint = std::move(oldPoint),
                                                    .oldValue = oldValue,
                                                    .newPoint = std::move(newPoint),
                                                    .newValue = newValue,
                                                    .stepSize = stepSize});
    }
    else if (line.starts_with("EVAL "))
    {
        reader.expect("EVAL");
        static_cast<void>(reader.count());
        OptimizationPoint point = reader.point();
        reader.expect("=");
        const double value = reader.number();
        record.evaluations.push_back(
            OptimizationEvaluation{.point = std::move(point), .value = value});
    }
    else if (line.starts_with("RESULT "))
    {
        reader.expect("RESULT");
        record.optimum = reader.point();
        reader.expect("=");
        record.optimumValue = reader.number();
        checkCounts(reader, record, line);
    }
    else if (line.starts_with("THROWS "))
    {
        reader.expect("THROWS");
        record.thrown  = reader.textUpTo(" optimum=");
        record.optimum = reader.point();
        checkCounts(reader, record, line);
    }
    else
    {
        return false;
    }
    return reader.ok() && reader.atEnd();
}

[[nodiscard]] std::string describe(const OptimizationStepData& step)
{
    return step.oldPoint.toString() + " " + Strings::javaDoubleToString(step.oldValue) + " -> " +
           step.newPoint.toString() + " " + Strings::javaDoubleToString(step.newValue) +
           " step=" + Strings::javaDoubleToString(step.stepSize);
}

[[nodiscard]] std::string describe(const OptimizationEvaluation& evaluation)
{
    return evaluation.point.toString() + " = " + Strings::javaDoubleToString(evaluation.value);
}

[[nodiscard]] bool samePoint(const OptimizationPoint& a, const OptimizationPoint& b) noexcept
{
    if (a.dim() != b.dim())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.dim(); ++i)
    {
        if (!sameOptimizerDouble(a.get(i), b.get(i)))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool sameStep(const OptimizationStepData& a, const OptimizationStepData& b) noexcept
{
    return samePoint(a.oldPoint, b.oldPoint) && sameOptimizerDouble(a.oldValue, b.oldValue) &&
           samePoint(a.newPoint, b.newPoint) && sameOptimizerDouble(a.newValue, b.newValue) &&
           sameOptimizerDouble(a.stepSize, b.stepSize);
}

[[nodiscard]] bool sameEvaluation(const OptimizationEvaluation& a,
                                  const OptimizationEvaluation& b) noexcept
{
    return samePoint(a.point, b.point) && sameOptimizerDouble(a.value, b.value);
}

/// The first difference of two lists, or nothing.
template <class T, class Same>
[[nodiscard]] std::optional<std::string> firstDifference(std::string_view      what,
                                                         const std::vector<T>& expected,
                                                         const std::vector<T>& actual, Same same)
{
    for (std::size_t i = 0; i < expected.size() && i < actual.size(); ++i)
    {
        if (!same(expected[i], actual[i]))
        {
            return std::string(what) + " " + std::to_string(i + 1) + ": expected " +
                   describe(expected[i]) + ", got " + describe(actual[i]);
        }
    }
    if (expected.size() != actual.size())
    {
        return std::string(what) + " count: expected " + std::to_string(expected.size()) +
               ", got " + std::to_string(actual.size());
    }
    return std::nullopt;
}

}  // namespace

OptimizerPathRecord parseOptimizerPath(std::string_view transcript)
{
    OptimizerPathRecord record;
    while (!transcript.empty())
    {
        const std::size_t      end  = transcript.find('\n');
        const std::string_view line = transcript.substr(0, end);
        transcript.remove_prefix(end == std::string_view::npos ? transcript.size() : end + 1);
        if (line.empty())
        {
            continue;
        }
        if (!readLine(line, record))
        {
            ADD_FAILURE() << "a malformed line of the optimizer-paths transcript: '" << line << "'";
        }
    }
    return record;
}

RecordingOptimizationController::RecordingOptimizationController()
  : RecordingOptimizationController([](const OptimizationStepData& step) {
        return StepSizeLimitController::continuesAfter(step.stepSize);
    })
{
}

RecordingOptimizationController::RecordingOptimizationController(Decision decide)
  : m_decide(std::move(decide))
{
}

bool RecordingOptimizationController::stepTaken(const OptimizationStepData& step)
{
    m_steps.push_back(step);
    return m_decide(step);
}

CallableOptimizationFunction::CallableOptimizationFunction(Callable callable)
  : m_callable(std::move(callable))
{
}

CallableOptimizationFunction CallableOptimizationFunction::ofValues(
    std::function<double(const OptimizationPoint&)> value)
{
    return CallableOptimizationFunction(
        [value = std::move(value)](const OptimizationPoint& point,
                                   const std::stop_token& /*stopToken*/) -> Result<double> {
            return value(point);
        });
}

CallableOptimizationFunction CallableOptimizationFunction::quadratic(
    const OptimizationPoint& optimum)
{
    return ofValues(
        [optimum](const OptimizationPoint& point) { return point.sub(optimum).length2(); });
}

Result<double> CallableOptimizationFunction::evaluate(const OptimizationPoint& point,
                                                      const std::stop_token&   stopToken)
{
    ++m_calls;
    return m_callable(point, stopToken);
}

OptimizerPathRecord recordOf(const RecordingOptimizationController& controller,
                             const FunctionOptimizer&               optimizer)
{
    OptimizerPathRecord record;
    record.steps        = controller.steps();
    record.evaluations  = optimizer.cache().evaluations();
    record.optimum      = optimizer.optimumPoint();
    record.optimumValue = optimizer.optimumValue();
    if (optimizer.error().has_value())
    {
        record.thrown = optimizer.error()->message;
    }
    return record;
}

OptimizerPathRecord runOptimizerPath(FunctionOptimizer& optimizer, const OptimizationPoint& initial,
                                     OptimizationFunction&            function,
                                     RecordingOptimizationController& controller)
{
    static_cast<void>(SynchronousOptimizationDriver::run(optimizer, initial, function, controller));
    return recordOf(controller, optimizer);
}

OptimizerPathRecord runOptimizerPath(FunctionOptimizer& optimizer, const OptimizationPoint& initial,
                                     OptimizationFunction& function)
{
    RecordingOptimizationController controller;
    return runOptimizerPath(optimizer, initial, function, controller);
}

testing::AssertionResult sameOptimizerPath(const OptimizerPathRecord& expected,
                                           const OptimizerPathRecord& actual)
{
    const std::optional<std::string> stepDifference =
        firstDifference("step", expected.steps, actual.steps, sameStep);
    if (stepDifference.has_value())
    {
        return testing::AssertionFailure() << *stepDifference;
    }
    const std::optional<std::string> evaluationDifference =
        firstDifference("evaluation", expected.evaluations, actual.evaluations, sameEvaluation);
    if (evaluationDifference.has_value())
    {
        return testing::AssertionFailure() << *evaluationDifference;
    }
    if (expected.optimum.has_value() != actual.optimum.has_value() ||
        (expected.optimum.has_value() && actual.optimum.has_value() &&
         !samePoint(*expected.optimum, *actual.optimum)))
    {
        return testing::AssertionFailure()
               << "optimum: expected "
               << (expected.optimum.has_value() ? expected.optimum->toString() : "none") << ", got "
               << (actual.optimum.has_value() ? actual.optimum->toString() : "none");
    }
    if (expected.optimumValue.has_value() &&
        (!actual.optimumValue.has_value() ||
         !sameOptimizerDouble(*expected.optimumValue, *actual.optimumValue)))
    {
        return testing::AssertionFailure()
               << "optimum value: expected " << Strings::javaDoubleToString(*expected.optimumValue)
               << ", got "
               << (actual.optimumValue.has_value()
                       ? Strings::javaDoubleToString(*actual.optimumValue)
                       : "none");
    }
    return testing::AssertionSuccess();
}

bool sameOptimizerDouble(double a, double b) noexcept
{
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b) ||
           (std::isnan(a) && std::isnan(b));
}

testing::AssertionResult sameOptimizationPoint(const OptimizationPoint& expected,
                                               const OptimizationPoint& actual)
{
    if (samePoint(expected, actual))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << "expected " << expected.toString() << ", got " << actual.toString();
}

}  // namespace QtRocket::Test
