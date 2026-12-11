#include "QtRocket/util/Exp4jCalculable.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <mutex>
#include <optional>
#include <random>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/MathUtil.h"

// The port follows PostfixExpression.calculate() and the tokens' mutateStackForCalculation()
// (NumberToken, VariableToken, OperatorToken with CalculationToken.expandVariables(),
// FunctionToken, CustomFunction) of OpenRocket's copy of exp4j. PostfixExpression tokenizes the
// postfix text that InfixTranslator wrote again before it calculates; that gives the very tokens
// the builder translated (each token's text, separated by spaces, reads back as itself), so the
// program keeps those.

namespace QtRocket
{
namespace
{

using Stack = std::vector<std::optional<Exp4jVariable>>;

/// A failure of the calculation, the name of Java's exception first.
[[nodiscard]] std::unexpected<Error> failure(
    std::string_view exception, std::string_view cause,
    std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::PARSE, std::string(exception) + ": " + std::string(cause), where);
}

/// The placeholder Java's tokens give where they cannot compute: Variable("Invalid").
[[nodiscard]] Exp4jVariable invalidVariable()
{
    return Exp4jVariable{"Invalid"};
}

/// Math.random(): a double from [0, 1) in steps of 2^-53 (the class comment says which generator).
[[nodiscard]] double nextRandom()
{
    static std::mutex      s_mutex;
    static std::mt19937_64 s_engine = [] {
        std::array<std::random_device::result_type, 8> entropy{};
        try
        {
            // std::random_device yields 32 bits per call; a seed sequence spreads several of them
            // over the engine's whole state.
            std::random_device device;
            for (auto& word : entropy)
            {
                word = device();
            }
        }
        catch (const std::exception&)
        {
            // No source of random numbers on this platform (std::random_device may throw then).
            const auto ticks = static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
            entropy[0] = static_cast<std::random_device::result_type>(ticks);
            entropy[1] = static_cast<std::random_device::result_type>(ticks >> 32U);
        }
        std::seed_seq seed(entropy.begin(), entropy.end());
        return std::mt19937_64{seed};
    }();
    std::uint64_t bits = 0;
    {
        const std::scoped_lock lock{s_mutex};
        bits = s_engine();
    }
    return static_cast<double>(bits >> 11U) * 0x1.0p-53;
}

/// FunctionToken.applyFunction(double).
[[nodiscard]] double applyFunction(Exp4jCalculable::Function function, double x)
{
    using Function = Exp4jCalculable::Function;
    switch (function)
    {
        case Function::ABS:
            return std::fabs(x);
        case Function::ACOS:
            return std::acos(x);
        case Function::ASIN:
            return std::asin(x);
        case Function::ATAN:
            return std::atan(x);
        case Function::CBRT:
            return std::cbrt(x);
        case Function::CEIL:
            return std::ceil(x);
        case Function::COS:
            return std::cos(x);
        case Function::COSH:
            return std::cosh(x);
        case Function::EXP:
            return std::exp(x);
        case Function::EXPM1:
            return std::expm1(x);
        case Function::FLOOR:
            return std::floor(x);
        case Function::ROUND:
            // Math.round() is a long, which Java widens to a double here.
            return static_cast<double>(MathUtil::javaRound(x));
        case Function::RANDOM:
            return nextRandom() * x;
        case Function::LOG:
            return std::log(x);
        case Function::SIN:
            return std::sin(x);
        case Function::SINH:
            return std::sinh(x);
        case Function::SQRT:
            return std::sqrt(x);
        case Function::TAN:
            return std::tan(x);
        case Function::TANH:
            return std::tanh(x);
        case Function::LOG10:
            return std::log10(x);
    }
    QTROCKET_UNREACHABLE();
}

/// OperatorToken.applyOperation(double[]): @p values holds one operand for the unary minus, two
/// for the others.
[[nodiscard]] double applyOperation(Exp4jCalculable::Operation operation,
                                    std::span<const double>    values)
{
    using Operation = Exp4jCalculable::Operation;
    switch (operation)
    {
        case Operation::ADDITION:
            return values[0] + values[1];
        case Operation::SUBTRACTION:
            return values[0] - values[1];
        case Operation::MULTIPLICATION:
            return values[0] * values[1];
        case Operation::DIVISION:
            return values[0] / values[1];
        case Operation::MODULO:
            // Java's % of doubles truncates, as fmod does.
            return std::fmod(values[0], values[1]);
        case Operation::EXPONENTIATION:
            return MathUtil::javaPow(values[0], values[1]);
        case Operation::UNARY_MINUS:
            return -values[0];
    }
    QTROCKET_UNREACHABLE();
}

/// The element-wise results of @p operation over @p operands, of which at least one is an array
/// and none a placeholder: each operand as an array of @p length values (a double repeated, an
/// array padded with 0.0), the operation applied at each index.
[[nodiscard]] std::vector<double> applyElementwise(Exp4jCalculable::Operation            operation,
                                                   std::span<const Exp4jVariable* const> operands,
                                                   std::size_t                           length)
{
    std::array<double, 2>   inputs{};
    const std::span<double> in = std::span(inputs).first(operands.size());
    std::vector<double>     results(length);
    for (std::size_t i = 0; i < length; ++i)
    {
        for (std::size_t j = 0; j < operands.size(); ++j)
        {
            const Exp4jVariable& operand = *operands[j];
            if (operand.primary() == Exp4jVariable::Primary::DOUBLE)
            {
                in[j] = operand.doubleValue();
            }
            else
            {
                const std::span<const double> values = operand.arrayValue();
                in[j]                                = i < values.size() ? values[i] : 0.0;
            }
        }
        results[i] = applyOperation(operation, in);
    }
    return results;
}

/// CalculationToken.expandVariables() and OperatorToken.applyOperation(Variable...) of operands
/// that all have a value. When one of them is an array, every operand becomes an array of the
/// longest array's length (a double repeated, an array padded with 0.0), and a placeholder among
/// them makes expandVariables() give the one-element array {Invalid}; then the first operand's
/// primary decides: a double gives a double (a placeholder after it reads as NaN), an array the
/// array of results, a placeholder Invalid. Java's array of results has no start and step; with
/// @p keepStartAndStep (OpenRocket bug 156) it takes those of the first operand that is an array.
[[nodiscard]] Exp4jVariable applyOperation(Exp4jCalculable::Operation            operation,
                                           std::span<const Exp4jVariable* const> operands,
                                           bool                                  keepStartAndStep)
{
    std::size_t          maxLength  = 0;
    const Exp4jVariable* firstArray = nullptr;
    for (const Exp4jVariable* const operand : operands)
    {
        if (operand->primary() == Exp4jVariable::Primary::ARRAY)
        {
            maxLength  = std::max(maxLength, operand->arrayValue().size());
            firstArray = firstArray == nullptr ? operand : firstArray;
        }
    }
    if (maxLength == 0)
    {
        if (operands[0]->primary() != Exp4jVariable::Primary::DOUBLE)
        {
            return invalidVariable();
        }
        std::array<double, 2>   inputs{};
        const std::span<double> in = std::span(inputs).first(operands.size());
        for (std::size_t i = 0; i < operands.size(); ++i)
        {
            in[i] = operands[i]->doubleValue();
        }
        return Exp4jVariable{std::string{}, applyOperation(operation, in)};
    }
    for (const Exp4jVariable* const operand : operands)
    {
        if (operand->primary() == Exp4jVariable::Primary::PLACEHOLDER)
        {
            return invalidVariable();
        }
    }
    std::vector<double> results = applyElementwise(operation, operands, maxLength);
    if (keepStartAndStep && firstArray != nullptr)
    {
        // OpenRocket bug 156: OperatorToken.applyOperation() makes new Variable(name, result),
        // which drops the range's start and step that trapz() and tnear() need.
        return Exp4jVariable::array(std::string{}, std::move(results), firstArray->start(),
                                    firstArray->step());
    }
    return Exp4jVariable::array(std::string{}, std::move(results));
}

/// FunctionToken.applyFunction(Variable): a double gives a double, an array the array of its
/// values (with the argument's start and step when @p keepStartAndStep: OpenRocket bug 156), a
/// placeholder Invalid.
[[nodiscard]] Exp4jVariable applyFunction(Exp4jCalculable::Function function,
                                          const Exp4jVariable& argument, bool keepStartAndStep)
{
    switch (argument.primary())
    {
        case Exp4jVariable::Primary::DOUBLE:
            return Exp4jVariable{std::string{}, applyFunction(function, argument.doubleValue())};
        case Exp4jVariable::Primary::ARRAY:
        {
            const std::span<const double> values = argument.arrayValue();
            std::vector<double>           results(values.size());
            std::ranges::transform(values, results.begin(),
                                   [function](double x) { return applyFunction(function, x); });
            if (keepStartAndStep)
            {
                // OpenRocket bug 156: FunctionToken drops the start and the step as well.
                return Exp4jVariable::array(std::string{}, std::move(results), argument.start(),
                                            argument.step());
            }
            return Exp4jVariable::array(std::string{}, std::move(results));
        }
        case Exp4jVariable::Primary::PLACEHOLDER:
            break;
    }
    return invalidVariable();
}

/// OperatorToken.mutateStackForCalculation(): pops the operands (the second first), then
/// applies the operation; an operand without a value is Java's NullPointerException in
/// expandVariables().
[[nodiscard]] Result<void> calculateOperator(Exp4jCalculable::Operation operation, Stack& stack,
                                             bool keepStartAndStep)
{
    const std::size_t count = operation == Exp4jCalculable::Operation::UNARY_MINUS ? 1 : 2;
    if (stack.size() < count)
    {
        return failure("EmptyStackException", "an operator without its operands");
    }
    const std::span<const std::optional<Exp4jVariable>> taken =
        std::span<const std::optional<Exp4jVariable>>(stack).last(count);
    std::array<const Exp4jVariable*, 2> operands{};
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::optional<Exp4jVariable>& operand = taken[i];
        if (!operand)
        {
            return failure("NullPointerException", "an operand is a variable without a value");
        }
        operands.at(i) = &*operand;
    }
    Exp4jVariable result =
        applyOperation(operation, std::span(operands).first(count), keepStartAndStep);
    stack.resize(stack.size() - count);
    stack.emplace_back(std::move(result));
    return {};
}

/// FunctionToken.mutateStackForCalculation().
[[nodiscard]] Result<void> calculateFunction(Exp4jCalculable::Function function, Stack& stack,
                                             bool keepStartAndStep)
{
    if (stack.empty())
    {
        return failure("EmptyStackException", "a function without its argument");
    }
    std::optional<Exp4jVariable>& argument = stack.back();
    if (!argument)
    {
        return failure("NullPointerException", "the argument is a variable without a value");
    }
    Exp4jVariable result = applyFunction(function, *argument, keepStartAndStep);
    argument             = std::move(result);
    return {};
}

/// CustomFunction.mutateStackForCalculation(): the function's arguments are the values on top of
/// the stack, the last one written on top.
[[nodiscard]] Result<void> calculateCustomFunction(const Exp4jCustomFunction& function,
                                                   Stack&                     stack)
{
    const std::size_t count = function.argumentCount();
    if (stack.size() < count)
    {
        return failure("EmptyStackException",
                       "a custom function with fewer values than it has arguments");
    }
    Exp4jVariable result =
        function.apply(std::span<const std::optional<Exp4jVariable>>(stack).last(count));
    stack.resize(stack.size() - count);
    stack.emplace_back(std::move(result));
    return {};
}

}  // namespace

Exp4jCalculable::Exp4jCalculable(std::vector<Token> postfix, std::vector<std::string> slotNames,
                                 std::vector<std::optional<Exp4jVariable>> slotValues,
                                 std::vector<Exp4jCustomFunction>          customFunctions,
                                 bool                                      arraysKeepStartAndStep)
  : m_postfix(std::move(postfix)),
    m_slotNames(std::move(slotNames)),
    m_slotValues(std::move(slotValues)),
    m_customFunctions(std::move(customFunctions)),
    m_arraysKeepStartAndStep(arraysKeepStartAndStep)
{
    QTROCKET_ASSERT(m_slotNames.size() == m_slotValues.size());
}

void Exp4jCalculable::setVariable(const Exp4jVariable& variable)
{
    const auto slot = std::ranges::find(m_slotNames, variable.name());
    if (slot != m_slotNames.end())
    {
        m_slotValues[static_cast<std::size_t>(slot - m_slotNames.begin())] = variable;
    }
}

Result<Exp4jVariable> Exp4jCalculable::calculate() const
{
    return calculate({});
}

Result<Exp4jVariable> Exp4jCalculable::calculate(std::span<const Exp4jVariable> values) const
{
    std::vector<const Exp4jVariable*> slotValues;
    slotValues.reserve(m_slotValues.size());
    for (std::size_t slot = 0; slot < m_slotNames.size(); ++slot)
    {
        const std::optional<Exp4jVariable>& own   = m_slotValues[slot];
        const Exp4jVariable*                value = own ? &*own : nullptr;
        for (const Exp4jVariable& given : values)
        {
            if (given.name() == m_slotNames[slot])
            {
                value = &given;
            }
        }
        slotValues.push_back(value);
    }
    return evaluate(slotValues);
}

Result<Exp4jVariable> Exp4jCalculable::evaluate(
    std::span<const Exp4jVariable* const> slotValues) const
{
    Stack stack;
    for (const Token& token : m_postfix)
    {
        Result<void> step;
        switch (token.kind)
        {
            case TokenKind::NUMBER:
                stack.emplace_back(Exp4jVariable{std::string{}, token.number});
                break;
            case TokenKind::VARIABLE:
                // VariableToken: the program's value of that name, or null.
                if (const Exp4jVariable* const value = slotValues[token.index])
                {
                    stack.emplace_back(*value);
                }
                else
                {
                    stack.emplace_back(std::nullopt);
                }
                break;
            case TokenKind::OPERATOR:
                step = calculateOperator(token.operation, stack, m_arraysKeepStartAndStep);
                break;
            case TokenKind::FUNCTION:
                step = calculateFunction(token.function, stack, m_arraysKeepStartAndStep);
                break;
            case TokenKind::CUSTOM_FUNCTION:
                step = calculateCustomFunction(m_customFunctions[token.index], stack);
                break;
            case TokenKind::OPEN_BRACKET:
                // PostfixExpression casts every token to a CalculationToken.
                return failure("ClassCastException",
                               "a bracket that is not closed is left in the postfix form");
            case TokenKind::CLOSE_BRACKET:
            case TokenKind::SEPARATOR:
                QTROCKET_UNREACHABLE();
        }
        if (!step)
        {
            return std::unexpected(std::move(step.error()));
        }
    }
    if (stack.empty())
    {
        return failure("EmptyStackException", "no value is left");
    }
    std::optional<Exp4jVariable>& result = stack.back();
    if (!result)
    {
        return failure("NullPointerException", "the result is a variable without a value");
    }
    return std::move(*result);
}

std::string Exp4jCalculable::getExpression() const
{
    std::string text;
    for (const Token& token : m_postfix)
    {
        if (!text.empty())
        {
            text.push_back(' ');
        }
        text += token.text;
    }
    return text;
}

}  // namespace QtRocket
