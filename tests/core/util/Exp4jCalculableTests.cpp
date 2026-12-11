#include "QtRocket/util/Exp4jCalculable.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "util/Exp4jEngineTranscript.h"

// The port of OpenRocket's copy of exp4j (de.congrace.exp4j), its programs: what they calculate
// of variables holding doubles, arrays and placeholders and of variables without a value,
// compared with what Java's Calculable gave for the same texts in the probe
// tools/openrocket-probes/exp4j-engine (Exp4jEngineProbe; every expected transcript below is a
// line of its expected.txt, the probe's label in the comment), then setVariable(), the values
// given to calculate() and several threads calculating one program. Non-ASCII text is written as
// its UTF-8 bytes.

namespace
{

using QtRocket::Exp4jCalculable;
using QtRocket::Exp4jExpressionBuilder;
using QtRocket::Exp4jVariable;
using QtRocket::Result;
using QtRocket::Test::exp4jProbeBuilder;
using QtRocket::Test::exp4jProgramTranscriptOf;
using QtRocket::Test::exp4jTranscriptOf;

/// A text and what the probe printed of it.
struct ProbeCase
{
    std::string_view text;
    std::string_view transcript;
};

// clang-format off
// NOLINTBEGIN(modernize-use-designated-initializers): the probe's transcript, one case per row

/// The probe's group "values": the variables x, y, a, b and p, and x followed by U+0663 ARABIC-INDIC DIGIT THREE = 7,
/// U+03B1 GREEK SMALL LETTER ALPHA = 0.5 and
/// _v$1 = 1.25.
constexpr std::array<ProbeCase, 46> kValueCases{{
    {"x+y", "POSTFIX [x y +]\nRESULT DOUBLE -1.5/bff8000000000000"},  // values.0
    {"x-y*2", "POSTFIX [x y 2 * -]\nRESULT DOUBLE 9.0/4022000000000000"},  // values.1
    {"a", "POSTFIX [a]\nRESULT ARRAY [1.0/3ff0000000000000, 2.0/4000000000000000, 3.0/4008000000000000] start=0.0/0 step=0.5/3fe0000000000000"},  // values.2
    {"b", "POSTFIX [b]\nRESULT ARRAY [10.0/4024000000000000, 20.0/4034000000000000] start=1.0/3ff0000000000000 step=0.25/3fd0000000000000"},  // values.3
    {"p", "POSTFIX [p]\nRESULT PLACEHOLDER p"},  // values.4
    {"a+x", "POSTFIX [a x +]\nRESULT ARRAY [3.0/4008000000000000, 4.0/4010000000000000, 5.0/4014000000000000] start=NaN step=NaN"},  // values.5
    {"x+a", "POSTFIX [x a +]\nRESULT ARRAY [3.0/4008000000000000, 4.0/4010000000000000, 5.0/4014000000000000] start=NaN step=NaN"},  // values.6
    {"a+b", "POSTFIX [a b +]\nRESULT ARRAY [11.0/4026000000000000, 22.0/4036000000000000, 3.0/4008000000000000] start=NaN step=NaN"},  // values.7
    {"b+a", "POSTFIX [b a +]\nRESULT ARRAY [11.0/4026000000000000, 22.0/4036000000000000, 3.0/4008000000000000] start=NaN step=NaN"},  // values.8
    {"a-b", "POSTFIX [a b -]\nRESULT ARRAY [-9.0/c022000000000000, -18.0/c032000000000000, 3.0/4008000000000000] start=NaN step=NaN"},  // values.9
    {"a*b", "POSTFIX [a b *]\nRESULT ARRAY [10.0/4024000000000000, 40.0/4044000000000000, 0.0/0] start=NaN step=NaN"},  // values.10
    {"a/b", "POSTFIX [a b /]\nRESULT ARRAY [0.1/3fb999999999999a, 0.1/3fb999999999999a, Infinity/7ff0000000000000] start=NaN step=NaN"},  // values.11
    {"-a", "POSTFIX [a #]\nRESULT ARRAY [-1.0/bff0000000000000, -2.0/c000000000000000, -3.0/c008000000000000] start=NaN step=NaN"},  // values.12
    {"a^2", "POSTFIX [a 2 ^]\nRESULT ARRAY [1.0/3ff0000000000000, 4.0/4010000000000000, 9.0/4022000000000000] start=NaN step=NaN"},  // values.13
    {"2^a", "POSTFIX [2 a ^]\nRESULT ARRAY [2.0/4000000000000000, 4.0/4010000000000000, 8.0/4020000000000000] start=NaN step=NaN"},  // values.14
    {"a%2", "POSTFIX [a 2 %]\nRESULT ARRAY [1.0/3ff0000000000000, 0.0/0, 1.0/3ff0000000000000] start=NaN step=NaN"},  // values.15
    {"abs(-a)", "POSTFIX [a # abs]\nRESULT ARRAY [1.0/3ff0000000000000, 2.0/4000000000000000, 3.0/4008000000000000] start=NaN step=NaN"},  // values.16
    {"sqrt(a)", "POSTFIX [a sqrt]\nRESULT ARRAY [1.0/3ff0000000000000, 1.4142135623730951/3ff6a09e667f3bcd, 1.7320508075688772/3ffbb67ae8584caa] start=NaN step=NaN"},  // values.17
    {"sqrt(b)+a", "POSTFIX [b sqrt a +]\nRESULT ARRAY [4.16227766016838/4010a62c1d6d2daa, 6.47213595499958/4019e3779b97f4a8, 3.0/4008000000000000] start=NaN step=NaN"},  // values.18
    {"a+p", "POSTFIX [a p +]\nRESULT PLACEHOLDER Invalid"},  // values.19
    {"p+a", "POSTFIX [p a +]\nRESULT PLACEHOLDER Invalid"},  // values.20
    {"x+p", "POSTFIX [x p +]\nRESULT DOUBLE NaN"},  // values.21
    {"p+x", "POSTFIX [p x +]\nRESULT PLACEHOLDER Invalid"},  // values.22
    {"-p", "POSTFIX [p #]\nRESULT PLACEHOLDER Invalid"},  // values.23
    {"sqrt(p)", "POSTFIX [p sqrt]\nRESULT PLACEHOLDER Invalid"},  // values.24
    {"p+p", "POSTFIX [p p +]\nRESULT PLACEHOLDER Invalid"},  // values.25
    {"x\xD9\xA3*2", "POSTFIX [x\\u0663 2 *]\nRESULT DOUBLE 14.0/402c000000000000"},  // values.26
    {"\xCE\xB1*4", "POSTFIX [\\u03B1 4 *]\nRESULT DOUBLE 2.0/4000000000000000"},  // values.27
    {"_v$1*2", "POSTFIX [_v$1 2 *]\nRESULT DOUBLE 2.5/4004000000000000"},  // values.28
    {"SQRT(x)", "POSTFIX [x SQRT]\nRESULT DOUBLE 1.4142135623730951/3ff6a09e667f3bcd"},  // values.29
    {"Sqrt(a)", "POSTFIX [a Sqrt]\nRESULT ARRAY [1.0/3ff0000000000000, 1.4142135623730951/3ff6a09e667f3bcd, 1.7320508075688772/3ffbb67ae8584caa] start=NaN step=NaN"},  // values.30
    {"f(x)=x*10", "POSTFIX [x 10 *]\nRESULT DOUBLE 20.0/4034000000000000"},  // values.31
    {"f(q)=q+1", "POSTFIX [q 1 +]\nCALC NullPointerException"},  // values.32
    {"f(q)=(q)(2)", "POSTFIX [q 2]\nRESULT DOUBLE 2.0/4000000000000000"},  // values.33
    // Java: "POSTFIX [q]\nRESULT null", which every caller of OpenRocket dereferences (a deviation).
    {"f(q)=q", "POSTFIX [q]\nCALC NullPointerException"},  // values.34
    {"f(q)=-q", "POSTFIX [q #]\nCALC NullPointerException"},  // values.35
    {"f(q)=sqrt(q)", "POSTFIX [q sqrt]\nCALC NullPointerException"},  // values.36
    {"f(q)=a+q", "BUILD UnparsableExpressionException"},  // values.37
    {"x y", "BUILD UnparsableExpressionException"},  // values.38
    {"xy", "BUILD UnparsableExpressionException"},  // values.39
    {"x=5", "POSTFIX [5]\nRESULT DOUBLE 5.0/4014000000000000"},  // values.40
    {"(x", "POSTFIX [x (]\nCALC ClassCastException"},  // values.41
    {"x)", "BUILD EmptyStackException"},  // values.42
    {"a(1)", "POSTFIX [a 1]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // values.43
    {"round(x)", "POSTFIX [x round]\nRESULT DOUBLE 2.0/4000000000000000"},  // values.44
    {"a[1]", "POSTFIX [a 1]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // values.45
}};

// NOLINTEND(modernize-use-designated-initializers)
// clang-format on

/// A builder of @p text with the variables of the probe's group "values".
[[nodiscard]] Exp4jExpressionBuilder valuesBuilder(std::string_view text)
{
    Exp4jExpressionBuilder builder = exp4jProbeBuilder(text);
    builder.withVariable(Exp4jVariable{"x\xD9\xA3", 7.0});
    builder.withVariable(Exp4jVariable{"\xCE\xB1", 0.5});
    builder.withVariable(Exp4jVariable{"_v$1", 1.25});
    return builder;
}

/// Every case of kValueCases gives its transcript.
void expectValueTranscripts()
{
    for (const ProbeCase& probeCase : kValueCases)
    {
        EXPECT_EQ(exp4jTranscriptOf(valuesBuilder(probeCase.text)), probeCase.transcript)
            << "'" << probeCase.text << "'";
    }
}

/// The program of @p text with the probe's variables and functions; it must build.
[[nodiscard]] Exp4jCalculable probeProgram(std::string_view text)
{
    Result<Exp4jCalculable> program = exp4jProbeBuilder(text).build();
    EXPECT_TRUE(program.has_value()) << text << ": " << program.error().toString();
    return std::move(program).value();
}

/// The double that the program of @p text calculates with @p values, NaN where it fails.
[[nodiscard]] double doubleOf(const Exp4jCalculable& program, std::span<const Exp4jVariable> values)
{
    const Result<Exp4jVariable> result = program.calculate(values);
    EXPECT_TRUE(result.has_value()) << result.error().toString();
    return result.has_value() ? result->doubleValue() : std::nan("");
}

/// The program of "x*y+z" calculated 200 times with its own x = @p seed + i, y = 2 and z = 1;
/// the sum of the results.
[[nodiscard]] double calculateRepeatedly(const Exp4jCalculable& program, double seed)
{
    double sum = 0;
    for (int i = 0; i < 200; ++i)
    {
        const std::array<Exp4jVariable, 3> values{Exp4jVariable{"x", seed + i},
                                                  Exp4jVariable{"y", 2.0}, Exp4jVariable{"z", 1.0}};
        sum += doubleOf(program, values);
    }
    return sum;
}

/// The program of "x*y+z" calculated by calculateRepeatedly() on four threads at once, thread i
/// with the seed i.
[[nodiscard]] std::array<double, 4> calculateOnFourThreads()
{
    Exp4jExpressionBuilder builder{"x*y+z"};
    builder.withVariable(Exp4jVariable{"x"});
    builder.withVariable(Exp4jVariable{"y"});
    builder.withVariable(Exp4jVariable{"z"});
    const Exp4jCalculable    program = builder.build().value();
    std::array<double, 4>    sums{};
    std::vector<std::thread> threads;
    threads.reserve(sums.size());
    for (std::size_t i = 0; i < sums.size(); ++i)
    {
        threads.emplace_back([&program, &sums, i] {
            sums.at(i) = calculateRepeatedly(program, static_cast<double>(i));
        });
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    return sums;
}

/// The value the program of @p text calculates with v = @p value (an array or a double).
[[nodiscard]] Exp4jVariable valueWith(std::string_view text, const Exp4jVariable& value)
{
    Exp4jExpressionBuilder builder{text};
    builder.withVariable(value);
    const Result<Exp4jVariable> result = builder.build().value().calculate();
    EXPECT_TRUE(result.has_value()) << text << ": " << result.error().toString();
    return result.value_or(Exp4jVariable{"failed"});
}

/// Whether the array @p array holds, index by index, the doubles that @p name gives each value of
/// @p values (as bits; a NaN as any NaN), and no start and step.
[[nodiscard]] testing::AssertionResult appliesElementByElement(std::string_view        name,
                                                               const Exp4jVariable&    array,
                                                               std::span<const double> values)
{
    if (array.primary() != Exp4jVariable::Primary::ARRAY ||
        array.arrayValue().size() != values.size())
    {
        return testing::AssertionFailure() << name << ": not an array of " << values.size();
    }
    if (!std::isnan(array.start()) || !std::isnan(array.step()))
    {
        return testing::AssertionFailure() << name << ": a start or step";
    }
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const std::string text   = std::string(name) + "(v)";
        const double      scalar = valueWith(text, Exp4jVariable{"v", values[i]}).doubleValue();
        const double      actual = array.arrayValue()[i];
        if (std::bit_cast<std::uint64_t>(actual) != std::bit_cast<std::uint64_t>(scalar) &&
            !(std::isnan(actual) && std::isnan(scalar)))
        {
            return testing::AssertionFailure()
                   << name << "[" << i << "]: " << actual << " != " << scalar;
        }
    }
    return testing::AssertionSuccess();
}

/// Every built-in function but random applied to an array element by element.
void expectEveryFunctionElementByElement()
{
    const std::vector<double> values{-1.5, -0.0, 0.25, 0.5, 2.0, 1e10};
    const Exp4jVariable       array = Exp4jVariable::array("v", values, 0.0, 0.5);
    for (const std::string_view name : Exp4jCalculable::kFunctionNames)
    {
        if (name == "RANDOM")
        {
            continue;
        }
        const Exp4jVariable result = valueWith(std::string(name) + "(v)", array);
        EXPECT_TRUE(appliesElementByElement(name, result, values));
    }
}

// ----------------------------------------------------------------------------------------------
// Java's behaviour

// Operators and built-in functions element by element over doubles, arrays (padded with 0.0,
// their start and step dropped) and placeholders, names beyond ASCII, variables without a value
// (the probe's group "values").
TEST(Exp4jCalculable, CalculatesAsOpenRocketsExp4j)
{
    expectValueTranscripts();
}

// Each of the twenty built-in functions but random (whose draws are not pinned) gives an array
// the array of what it gives each value, without the array's start and step (FunctionToken's
// applyFunction(Variable)); a function's name is in any case.
TEST(Exp4jCalculable, AppliesEveryBuiltInFunctionElementByElement)
{
    expectEveryFunctionElementByElement();
}

// setVariable() gives a name its value from now on, also a name the builder gave no value and a
// double where the builder's was an array and the other way round (the probe's cases values.set.0
// to 3).
TEST(Exp4jCalculable, TakesTheValuesOfSetVariable)
{
    Exp4jExpressionBuilder placeholder{"x*2"};
    placeholder.withVariable(Exp4jVariable{"x"});
    Exp4jCalculable program = placeholder.build().value();
    program.setVariable(Exp4jVariable{"x", 3.0});
    EXPECT_EQ(exp4jProgramTranscriptOf(program),
              "POSTFIX [x 2 *]\nRESULT DOUBLE 6.0/4018000000000000");

    program = probeProgram("f(q)=q+1");
    program.setVariable(Exp4jVariable{"q", 1.0});
    EXPECT_EQ(exp4jProgramTranscriptOf(program),
              "POSTFIX [q 1 +]\nRESULT DOUBLE 2.0/4000000000000000");

    program = probeProgram("a+1");
    program.setVariable(Exp4jVariable{"a", 5.0});
    EXPECT_EQ(exp4jProgramTranscriptOf(program),
              "POSTFIX [a 1 +]\nRESULT DOUBLE 6.0/4018000000000000");

    program = probeProgram("x+1");
    program.setVariable(Exp4jVariable::array("x", {1.0, 2.0}, 0.0, 1.0));
    EXPECT_EQ(exp4jProgramTranscriptOf(program),
              "POSTFIX [x 1 +]\nRESULT ARRAY [2.0/4000000000000000, 3.0/4008000000000000] "
              "start=NaN step=NaN");
}

// ----------------------------------------------------------------------------------------------
// Values given to calculate() and threads

// calculate(values) is setVariable() of each value on a copy: the program keeps its own values
// (here the builder's x = 2 and no q), the last value of a name wins, and a name the expression
// does not read changes nothing.
TEST(Exp4jCalculable, CalculatesWithGivenValuesWithoutChangingTheProgram)
{
    const Exp4jCalculable sum = probeProgram("f(q,x)=q+x");
    EXPECT_EQ(exp4jProgramTranscriptOf(sum), "POSTFIX [q x +]\nCALC NullPointerException");
    const std::array<Exp4jVariable, 4> values{Exp4jVariable{"q", 1.0}, Exp4jVariable{"x", 10.0},
                                              Exp4jVariable{"q", 2.0}, Exp4jVariable{"w", 5.0}};
    EXPECT_EQ(exp4jProgramTranscriptOf(sum, values),
              "POSTFIX [q x +]\nRESULT DOUBLE 12.0/4028000000000000");
    EXPECT_EQ(exp4jProgramTranscriptOf(sum, std::span(values).first(1)),
              "POSTFIX [q x +]\nRESULT DOUBLE 3.0/4008000000000000");
    EXPECT_EQ(exp4jProgramTranscriptOf(sum), "POSTFIX [q x +]\nCALC NullPointerException");
}

// A copy of a program is a program of its own.
TEST(Exp4jCalculable, CopiesAreIndependent)
{
    const Exp4jCalculable original = probeProgram("x*10");
    Exp4jCalculable       copy     = original;
    copy.setVariable(Exp4jVariable{"x", 3.0});
    EXPECT_EQ(exp4jProgramTranscriptOf(copy),
              "POSTFIX [x 10 *]\nRESULT DOUBLE 30.0/403e000000000000");
    EXPECT_EQ(exp4jProgramTranscriptOf(original),
              "POSTFIX [x 10 *]\nRESULT DOUBLE 20.0/4034000000000000");
}

// variableNames() lists the names the expression reads, each once, in postfix order.
TEST(Exp4jCalculable, ListsTheNamesItReads)
{
    EXPECT_EQ(probeProgram("y*x+x-a").variableNames(), (std::vector<std::string>{"y", "x", "a"}));
    EXPECT_EQ(probeProgram("f(q,r)=r+q").variableNames(), (std::vector<std::string>{"r", "q"}));
    EXPECT_TRUE(probeProgram("1+2").variableNames().empty());
}

// One program calculates on several threads at once, each with values of its own.
TEST(Exp4jCalculable, CalculatesOnSeveralThreadsAtOnce)
{
    // Sum over n < 200 of 2 (seed + n) + 1 = 400 seed + 39800 + 200.
    EXPECT_EQ(calculateOnFourThreads(),
              (std::array<double, 4>{40000.0, 40400.0, 40800.0, 41200.0}));
}

// random(x) is a random number from [0, 1) times x, element by element on an array (QtRocket's
// own generator: not pinned); of a placeholder it is Invalid.
TEST(Exp4jCalculable, DrawsRandomNumbersElementByElement)
{
    const Result<Exp4jVariable> draws = probeProgram("random(a)").calculate();
    ASSERT_TRUE(draws.has_value());
    ASSERT_EQ(draws->primary(), Exp4jVariable::Primary::ARRAY);
    const std::span<const double> values = draws->arrayValue();
    ASSERT_EQ(values.size(), 3U);
    EXPECT_GE(values[0], 0.0);
    EXPECT_LT(values[0], 1.0);
    EXPECT_GE(values[2], 0.0);
    EXPECT_LT(values[2], 3.0);
    EXPECT_EQ(exp4jProgramTranscriptOf(probeProgram("random(p)")),
              "POSTFIX [p random]\nRESULT PLACEHOLDER Invalid");
    EXPECT_EQ(exp4jProgramTranscriptOf(probeProgram("random(0)")),
              "POSTFIX [0 random]\nRESULT DOUBLE 0.0/0");
}

/// What @p text with the probe's variables gives under Options::arraysKeepStartAndStep, a
/// placeholder after a failure of the test where it does not build or calculate.
[[nodiscard]] Exp4jVariable keepingStartAndStep(std::string_view text)
{
    const Result<Exp4jCalculable> program =
        exp4jProbeBuilder(text, {.arraysKeepStartAndStep = true}).build();
    if (!program)
    {
        ADD_FAILURE() << text << ": " << program.error().toString();
        return Exp4jVariable{"failed"};
    }
    Result<Exp4jVariable> value = program->calculate();
    if (!value)
    {
        ADD_FAILURE() << text << ": " << value.error().toString();
        return Exp4jVariable{"failed"};
    }
    return std::move(*value);
}

/// Whether @p variable is an array of @p values with the start @p start and the step @p step.
[[nodiscard]] testing::AssertionResult isArray(const Exp4jVariable&    variable,
                                               std::span<const double> values, double start,
                                               double step)
{
    if (variable.primary() != Exp4jVariable::Primary::ARRAY ||
        !std::ranges::equal(variable.arrayValue(), values) || variable.start() != start ||
        variable.step() != step)
    {
        return testing::AssertionFailure()
               << "start " << variable.start() << " step " << variable.step();
    }
    return testing::AssertionSuccess();
}

// OpenRocket bug 156, the option Options::arraysKeepStartAndStep: Java's operators and functions
// make an array without a start and a step ("a+x" above: start=NaN step=NaN), so trapz() and
// tnear() of a transformed range are NaN; under the option the result has the start and the step
// of its first operand that is an array, or of the function's argument. The values are Java's.
TEST(Exp4jCalculable, ArraysKeepTheirStartAndStepUnderTheOption)
{
    // a = {1, 2, 3} from 0 by 0.5, b = {10, 20} from 1 by 0.25, x = 2.
    EXPECT_TRUE(isArray(keepingStartAndStep("a+x"), std::array{3.0, 4.0, 5.0}, 0.0, 0.5));
    EXPECT_TRUE(isArray(keepingStartAndStep("x*b"), std::array{20.0, 40.0}, 1.0, 0.25));
    EXPECT_TRUE(isArray(keepingStartAndStep("b+a"), std::array{11.0, 22.0, 3.0}, 1.0, 0.25));
    EXPECT_TRUE(isArray(keepingStartAndStep("a+b"), std::array{11.0, 22.0, 3.0}, 0.0, 0.5));
    EXPECT_TRUE(isArray(keepingStartAndStep("-b"), std::array{-10.0, -20.0}, 1.0, 0.25));
    EXPECT_TRUE(isArray(keepingStartAndStep("abs(-a)"), std::array{1.0, 2.0, 3.0}, 0.0, 0.5));
    // A double stays a double, and a placeholder Invalid.
    EXPECT_EQ(keepingStartAndStep("x*2").primary(), Exp4jVariable::Primary::DOUBLE);
    EXPECT_EQ(keepingStartAndStep("a+p").name(), "Invalid");
    // Without the option, Java's: no start and step.
    EXPECT_EQ(exp4jProgramTranscriptOf(probeProgram("-b")),
              "POSTFIX [b #]\nRESULT ARRAY [-10.0/c024000000000000, -20.0/c034000000000000] "
              "start=NaN step=NaN");
}

}  // namespace
