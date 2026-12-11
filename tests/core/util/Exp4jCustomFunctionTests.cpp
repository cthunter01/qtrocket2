#include "QtRocket/util/Exp4jCustomFunction.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jVariable.h"

// The custom functions of the port of OpenRocket's copy of exp4j
// (de.congrace.exp4j.CustomFunction): the check of a name against the built-in functions, which the
// probe tools/openrocket-probes/exp4j-engine (Exp4jEngineProbe, its FUNCTION lines) pins, and how a
// function gets its arguments. Non-ASCII text is written as its UTF-8 bytes; a string literal is
// split where a hexadecimal escape would otherwise swallow the char after it.

namespace
{

using QtRocket::ErrorCode;
using QtRocket::Exp4jCustomFunction;
using QtRocket::Exp4jVariable;
using QtRocket::Result;

/// The body of a function that gives 1.
[[nodiscard]] Exp4jVariable one(Exp4jCustomFunction::Arguments /*arguments*/)
{
    return Exp4jVariable{"one", 1.0};
}

/// The message of the failure of create() of a function named @p name, or "" when it is made.
[[nodiscard]] std::string creationFailureOf(std::string_view name)
{
    const Result<Exp4jCustomFunction> function =
        Exp4jCustomFunction::create(std::string(name), 1, one);
    if (function)
    {
        return {};
    }
    EXPECT_EQ(function.error().code, ErrorCode::INVALID_ARGUMENT);
    return function.error().message;
}

/// What a function of three arguments saw: 100 a + 10 b + c of their doubles, -1 for an argument
/// without a value.
[[nodiscard]] Exp4jVariable digits(Exp4jCustomFunction::Arguments arguments)
{
    double value = 0;
    for (const std::optional<Exp4jVariable>& argument : arguments)
    {
        value = (10 * value) + (argument ? argument->doubleValue() : -1.0);
    }
    return Exp4jVariable{"digits", value};
}

// A name that equals a built-in function's as String.equalsIgnoreCase compares is refused, a long
// s (U+017F) included; mean, and "Expm" followed by an Arabic-Indic one, are not (the probe's
// FUNCTION lines).
TEST(Exp4jCustomFunction, RefusesTheNamesOfTheBuiltInFunctions)
{
    EXPECT_EQ(creationFailureOf("Sqrt"),
              "InvalidCustomFunctionException: Sqrt is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("\xC5\xBFqrt"),
              "InvalidCustomFunctionException: \xC5\xBFqrt is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("log10"),
              "InvalidCustomFunctionException: log10 is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("LOG10"),
              "InvalidCustomFunctionException: LOG10 is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("random"),
              "InvalidCustomFunctionException: random is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("round"),
              "InvalidCustomFunctionException: round is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("expm1"),
              "InvalidCustomFunctionException: expm1 is already reserved as a function name");
    EXPECT_EQ(creationFailureOf("mean"), "");
    EXPECT_EQ(creationFailureOf("Expm\xD9\xA1"), "");
}

// A function keeps its name and number of arguments and gives its body the arguments in the
// order written, a variable without a value as std::nullopt.
TEST(Exp4jCustomFunction, AppliesItsBodyToItsArguments)
{
    const Exp4jCustomFunction function = Exp4jCustomFunction::create("digits", 3, digits).value();
    EXPECT_EQ(function.name(), "digits");
    EXPECT_EQ(function.argumentCount(), 3U);
    const std::array<std::optional<Exp4jVariable>, 3> arguments{
        Exp4jVariable{"a", 1.0}, std::nullopt, Exp4jVariable::array("c", {3.0, 4.0})};
    const Exp4jVariable result = function.apply(arguments);
    EXPECT_EQ(result.primary(), Exp4jVariable::Primary::DOUBLE);
    EXPECT_EQ(result.doubleValue(), 93.0);
}

// A function may take no arguments.
TEST(Exp4jCustomFunction, MayTakeNoArguments)
{
    const Exp4jCustomFunction function = Exp4jCustomFunction::create("one", 0, one).value();
    EXPECT_EQ(function.argumentCount(), 0U);
    EXPECT_EQ(function.apply({}).doubleValue(), 1.0);
}

}  // namespace
