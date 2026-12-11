#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"

// Tests of the custom expressions' functions and operator table (OpenRocket's Functions): the
// eleven functions with their argument counts and values (ArrayUtils computes them, as in
// Java), the placeholder "Invalid" for an argument without a value, the 37 operators in the
// order of Java's TreeMap with their messages.properties keys, and the engine's options.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/Strings.h"

namespace
{

using QtRocket::CustomExpressionFunctions;
using QtRocket::Exp4jCustomFunction;
using QtRocket::Exp4jVariable;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The function named @p name.
[[nodiscard]] Exp4jCustomFunction functionNamed(std::string_view name)
{
    for (Exp4jCustomFunction& function : CustomExpressionFunctions::functions())
    {
        if (function.name() == name)
        {
            return function;
        }
    }
    ADD_FAILURE() << "no function " << name;
    return CustomExpressionFunctions::functions().front();
}

/// @p name applied to @p arguments.
[[nodiscard]] Exp4jVariable apply(std::string_view                                 name,
                                  const std::vector<std::optional<Exp4jVariable>>& arguments)
{
    return functionNamed(name).apply(arguments);
}

/// An array of @p values sampled from @p start by @p step.
[[nodiscard]] std::optional<Exp4jVariable> range(std::vector<double> values, double start,
                                                 double step)
{
    return Exp4jVariable::array("range", std::move(values), start, step);
}

[[nodiscard]] std::optional<Exp4jVariable> number(double value)
{
    return Exp4jVariable{"number", value};
}

TEST(CustomExpressionFunctions, TheElevenFunctionsInJavasOrder)
{
    const std::vector<Exp4jCustomFunction> functions = CustomExpressionFunctions::functions();
    ASSERT_EQ(functions.size(), CustomExpressionFunctions::kFunctionNames.size());
    const std::vector<std::size_t> argumentCounts{1, 1, 1, 1, 1, 1, 2, 2, 3, 1, 2};
    for (std::size_t i = 0; i < functions.size(); ++i)
    {
        EXPECT_EQ(functions[i].name(), CustomExpressionFunctions::kFunctionNames.at(i));
        EXPECT_EQ(functions[i].argumentCount(), argumentCounts[i]) << functions[i].name();
    }
}

TEST(CustomExpressionFunctions, TheStatisticsOfARange)
{
    const std::optional<Exp4jVariable> values = range({1.0, 2.0, 3.0, 6.0}, 0.0, 0.5);
    EXPECT_EQ(apply("mean", {values}).doubleValue(), 3.0);
    EXPECT_EQ(apply("min", {values}).doubleValue(), 1.0);
    EXPECT_EQ(apply("max", {values}).doubleValue(), 6.0);
    EXPECT_EQ(apply("var", {values}).doubleValue(), 3.5);
    EXPECT_EQ(apply("stdev", {values}).doubleValue(), std::sqrt(3.5));
    // sqrt(mean^2 + stdev^2), as ArrayUtils.rms() computes it.
    const double stdev = std::sqrt(3.5);
    EXPECT_EQ(apply("rms", {values}).doubleValue(), std::sqrt((3.0 * 3.0) + (stdev * stdev)));
    // A double is the array of its one value.
    EXPECT_EQ(apply("mean", {number(5.0)}).doubleValue(), 5.0);
    // mean and var skip NaN, max gives it.
    const std::optional<Exp4jVariable> withNaN = range({1.0, kNaN, 3.0}, 0.0, 1.0);
    EXPECT_EQ(apply("mean", {withNaN}).doubleValue(), 2.0);
    EXPECT_TRUE(std::isnan(apply("max", {withNaN}).doubleValue()));
}

TEST(CustomExpressionFunctions, TheClipsBinAndTimeFunctions)
{
    EXPECT_EQ(apply("lclip", {number(-3.0), number(0.0)}).doubleValue(), 0.0);
    EXPECT_EQ(apply("lclip", {number(3.0), number(0.0)}).doubleValue(), 3.0);
    EXPECT_EQ(apply("uclip", {number(3.0), number(1.0)}).doubleValue(), 1.0);
    EXPECT_EQ(apply("uclip", {number(-3.0), number(1.0)}).doubleValue(), -3.0);
    // A NaN value is no less and no more than the clip, and Java compares (no Math.max()): a
    // clip equal to the value, a zero of the other sign, or NaN keeps the value.
    EXPECT_TRUE(std::isnan(apply("lclip", {number(kNaN), number(0.0)}).doubleValue()));
    EXPECT_TRUE(std::isnan(apply("uclip", {number(kNaN), number(0.0)}).doubleValue()));
    EXPECT_EQ(apply("lclip", {number(1.0), number(kNaN)}).doubleValue(), 1.0);
    EXPECT_EQ(apply("uclip", {number(1.0), number(kNaN)}).doubleValue(), 1.0);
    EXPECT_TRUE(std::signbit(apply("lclip", {number(-0.0), number(0.0)}).doubleValue()));
    EXPECT_FALSE(std::signbit(apply("uclip", {number(0.0), number(-0.0)}).doubleValue()));
    // The fraction strictly between the bounds.
    EXPECT_EQ(apply("binf", {range({1.0, 2.0, 3.0, 4.0}, 0.0, 1.0), number(1.0), number(4.0)})
                  .doubleValue(),
              0.5);
    // Over the range's step: (1 + 3) / 2 * 0.5 + (3 + 5) / 2 * 0.5.
    EXPECT_EQ(apply("trapz", {range({1.0, 3.0, 5.0}, 2.0, 0.5)}).doubleValue(), 3.0);
    // The time of the value nearest 4: the start plus the step times its index.
    EXPECT_EQ(apply("tnear", {range({1.0, 3.0, 5.0}, 2.0, 0.5), number(4.1)}).doubleValue(), 3.0);
    // A range without a start and a step (one an operator made, in Java: OpenRocket bug 156)
    // integrates and finds nothing.
    EXPECT_TRUE(
        std::isnan(apply("trapz", {Exp4jVariable::array("a", {1.0, 3.0, 5.0})}).doubleValue()));
}

// Java's functions catch every exception while they read their arguments: a variable without a
// value (null) gives the placeholder "Invalid".
TEST(CustomExpressionFunctions, AnArgumentWithoutAValueGivesInvalid)
{
    for (const Exp4jCustomFunction& function : CustomExpressionFunctions::functions())
    {
        std::vector<std::optional<Exp4jVariable>> arguments(function.argumentCount(), number(1.0));
        arguments.back()           = std::nullopt;
        const Exp4jVariable result = function.apply(arguments);
        EXPECT_EQ(result.name(), CustomExpressionFunctions::kInvalidName) << function.name();
        EXPECT_EQ(result.primary(), Exp4jVariable::Primary::PLACEHOLDER) << function.name();
    }
}

/// Whether every text of @p operators comes after the one before it in String.compareTo order.
[[nodiscard]] ::testing::AssertionResult areInJavasOrder(
    std::span<const CustomExpressionFunctions::Operator> operators)
{
    for (std::size_t i = 1; i < operators.size(); ++i)
    {
        if (QtRocket::Strings::javaCompareTo(operators[i - 1].text, operators[i].text) >= 0)
        {
            return ::testing::AssertionFailure() << operators[i].text;
        }
    }
    return ::testing::AssertionSuccess();
}

// Functions.AVAILABLE_OPERATORS: a TreeMap of its texts, so in String.compareTo order.
TEST(CustomExpressionFunctions, TheOperatorsAreJavasTreeMap)
{
    const auto& operators = CustomExpressionFunctions::availableOperators();
    ASSERT_EQ(operators.size(), 37U);
    EXPECT_TRUE(areInJavasOrder(operators));
    EXPECT_EQ(operators.front().text, "%");
    EXPECT_EQ(operators.front().descriptionKey, "Operator.mod");
    EXPECT_EQ(operators.at(13).text, "cos()");
    EXPECT_EQ(operators.at(14).text, "cosh()");
    EXPECT_EQ(operators.at(14).descriptionKey, "Operator.hcos");
    EXPECT_EQ(operators.at(19).descriptionKey, "Operator.ln");
    EXPECT_EQ(operators.back().text, "var([:])");
    EXPECT_EQ(operators.back().descriptionKey, "Operator.var");
    // Every function, built in or custom, has its entry, and every entry a key of Operator.
    EXPECT_EQ(std::ranges::count_if(operators,
                                    [](const CustomExpressionFunctions::Operator& op) {
                                        return op.text.contains('(');
                                    }),
              20 + std::ssize(CustomExpressionFunctions::kFunctionNames));
    EXPECT_TRUE(std::ranges::all_of(operators, [](const CustomExpressionFunctions::Operator& op) {
        return op.descriptionKey.starts_with("Operator.");
    }));
}

TEST(CustomExpressionFunctions, TheEngineOptionsFixOpenRocketBugs142And143And156)
{
    const QtRocket::Exp4jExpressionBuilder::Options options =
        CustomExpressionFunctions::engineOptions();
    EXPECT_TRUE(options.operatorsMoveCustomFunctions);
    EXPECT_TRUE(options.signAfterSeparator);
    EXPECT_TRUE(options.arraysKeepStartAndStep);
    EXPECT_EQ(options.maxBracketDepth, QtRocket::Exp4jExpressionBuilder::Options{}.maxBracketDepth);
}

}  // namespace
