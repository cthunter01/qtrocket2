#include "QtRocket/util/Exp4jExpressionBuilder.h"

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "util/Exp4jEngineTranscript.h"

// The port of OpenRocket's copy of exp4j (de.congrace.exp4j), its builder: what it makes of a text,
// compared with what Java's ExpressionBuilder made of the same texts in the probe
// tools/openrocket-probes/exp4j-engine (Exp4jEngineProbe; every expected transcript below is a
// line of its expected.txt, the probe's label in the comment, an exception's message left out
// where the test of the messages pins it), then the fixes of OpenRocket bugs 142 and 143 (each
// fails on Java's behaviour: the transcripts with the options off are Java's), the checks of the
// variables' names, the deviations and QtRocket's limit. Non-ASCII text is written as its UTF-8
// bytes; a string literal is split where a hexadecimal escape would otherwise swallow the char
// after it.

namespace
{

using QtRocket::ErrorCode;
using QtRocket::Exp4jCalculable;
using QtRocket::Exp4jCustomFunction;
using QtRocket::Exp4jExpressionBuilder;
using QtRocket::Exp4jVariable;
using QtRocket::Result;
using QtRocket::Test::exp4jProbeBuilder;
using QtRocket::Test::exp4jProbeFunctions;
using QtRocket::Test::exp4jTranscriptOf;

/// A text and what the probe printed of it.
struct ProbeCase
{
    std::string_view text;
    std::string_view transcript;
};

// clang-format off
// NOLINTBEGIN(modernize-use-designated-initializers): the probe's transcript, one case per row

/// The probe's group "plain": no variables and no custom functions (ExpressionParser's path,
/// without its modify()).
constexpr std::array<ProbeCase, 66> kPlainCases{{
    {"1+2*3", "POSTFIX [1 2 3 * +]\nRESULT DOUBLE 7.0/401c000000000000"},  // plain.0
    {"2^3^2", "POSTFIX [2 3 2 ^ ^]\nRESULT DOUBLE 512.0/4080000000000000"},  // plain.1
    {"-2^2", "POSTFIX [2 # 2 ^]\nRESULT DOUBLE 4.0/4010000000000000"},  // plain.2
    {"2*-3", "POSTFIX [2 3 # *]\nRESULT DOUBLE -6.0/c018000000000000"},  // plain.3
    {"2--3", "POSTFIX [2 3 # -]\nRESULT DOUBLE 5.0/4014000000000000"},  // plain.4
    {"+5", "POSTFIX [5]\nRESULT DOUBLE 5.0/4014000000000000"},  // plain.5
    {"5%3", "POSTFIX [5 3 %]\nRESULT DOUBLE 2.0/4000000000000000"},  // plain.6
    {"-5%3", "POSTFIX [5 # 3 %]\nRESULT DOUBLE -2.0/c000000000000000"},  // plain.7
    {"1/0", "POSTFIX [1 0 /]\nRESULT DOUBLE Infinity/7ff0000000000000"},  // plain.8
    {"0/0", "POSTFIX [0 0 /]\nRESULT DOUBLE NaN"},  // plain.9
    {"2(3)", "POSTFIX [2 3]\nRESULT DOUBLE 3.0/4008000000000000"},  // plain.10
    {"(2)(3)", "POSTFIX [2 3]\nRESULT DOUBLE 3.0/4008000000000000"},  // plain.11
    {"1 2", "POSTFIX [12]\nRESULT DOUBLE 12.0/4028000000000000"},  // plain.12
    {"1\t2", "POSTFIX [12]\nRESULT DOUBLE 12.0/4028000000000000"},  // plain.13
    {" -5", "POSTFIX [5 -]\nCALC EmptyStackException"},  // plain.14
    {"[2}", "POSTFIX [2]\nRESULT DOUBLE 2.0/4000000000000000"},  // plain.15
    {"#3", "POSTFIX [3 #]\nRESULT DOUBLE -3.0/c008000000000000"},  // plain.16
    {"2#3", "POSTFIX [2 3 #]\nRESULT DOUBLE -3.0/c008000000000000"},  // plain.17
    {"", "POSTFIX []\nCALC EmptyStackException"},  // plain.18
    {" ", "POSTFIX []\nCALC EmptyStackException"},  // plain.19
    {"1,2", "BUILD EmptyStackException"},  // plain.20
    {"(1,2)", "POSTFIX [1 2]\nRESULT DOUBLE 2.0/4000000000000000"},  // plain.21
    {"(1,2,3)", "POSTFIX [1 2 3]\nRESULT DOUBLE 3.0/4008000000000000"},  // plain.22
    {"sqrt(1,2)", "POSTFIX [1 2 sqrt]\nRESULT DOUBLE 1.4142135623730951/3ff6a09e667f3bcd"},  // plain.23
    {"sqrt()", "POSTFIX [sqrt]\nCALC EmptyStackException"},  // plain.24
    {"sqrt(16)(4)", "POSTFIX [16 4 sqrt]\nRESULT DOUBLE 2.0/4000000000000000"},  // plain.25
    {"1.5.2", "BUILD NumberFormatException"},  // plain.26
    {".", "BUILD NumberFormatException"},  // plain.27
    {"1.", "POSTFIX [1.]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // plain.28
    {".5", "POSTFIX [.5]\nRESULT DOUBLE 0.5/3fe0000000000000"},  // plain.29
    {"007", "POSTFIX [007]\nRESULT DOUBLE 7.0/401c000000000000"},  // plain.30
    {"\xD9\xA3", "BUILD NumberFormatException"},  // plain.31
    {"\xD9\xA3\xD9\xA4", "BUILD NumberFormatException"},  // plain.32
    {"1\xD9\xA3", "BUILD NumberFormatException"},  // plain.33
    {"x", "BUILD UnparsableExpressionException"},  // plain.34
    {"f(x)=x+1", "POSTFIX [x 1 +]\nCALC NullPointerException"},  // plain.35
    {"f(x)=(x)(2)", "POSTFIX [x 2]\nRESULT DOUBLE 2.0/4000000000000000"},  // plain.36
    {"x=5", "POSTFIX [5]\nRESULT DOUBLE 5.0/4014000000000000"},  // plain.37
    {"=5", "BUILD UnparsableExpressionException"},  // plain.38
    {"f)(=1", "BUILD StringIndexOutOfBoundsException"},  // plain.39
    {"f()=5", "POSTFIX [5]\nRESULT DOUBLE 5.0/4014000000000000"},  // plain.40
    {"f(sin)=1", "BUILD IllegalArgumentException"},  // plain.41
    {"f(SIN)=1", "BUILD IllegalArgumentException"},  // plain.42
    {"f(round)=round(2.5)", "POSTFIX [round 2.5]\nRESULT DOUBLE 2.5/4004000000000000"},  // plain.43
    {"f(a,sin)=1", "BUILD IllegalArgumentException"},  // plain.44
    {"f(a,b)=(a)(b)(7)", "POSTFIX [a b 7]\nRESULT DOUBLE 7.0/401c000000000000"},  // plain.45
    {"f(a,b,)=7", "POSTFIX [7]\nRESULT DOUBLE 7.0/401c000000000000"},  // plain.46
    {"(1", "POSTFIX [1 (]\nCALC ClassCastException"},  // plain.47
    {"1)", "BUILD EmptyStackException"},  // plain.48
    {"1)(", "BUILD EmptyStackException"},  // plain.49
    {"((1)", "POSTFIX [1 (]\nCALC ClassCastException"},  // plain.50
    {"SQRT(16)", "POSTFIX [16 SQRT]\nRESULT DOUBLE 4.0/4010000000000000"},  // plain.51
    {"Sqrt(16)", "POSTFIX [16 Sqrt]\nRESULT DOUBLE 4.0/4010000000000000"},  // plain.52
    {"\xC5\xBFqrt(16)", "POSTFIX [16 \\u017Fqrt]\nRESULT DOUBLE 4.0/4010000000000000"},  // plain.53
    {"round(2.5)", "POSTFIX [2.5 round]\nRESULT DOUBLE 3.0/4008000000000000"},  // plain.54
    {"round(-2.5)", "POSTFIX [2.5 # round]\nRESULT DOUBLE -2.0/c000000000000000"},  // plain.55
    {"abs(-3)", "POSTFIX [3 # abs]\nRESULT DOUBLE 3.0/4008000000000000"},  // plain.56
    {"foo(1)", "BUILD UnparsableExpressionException"},  // plain.57
    {"1e3", "BUILD UnparsableExpressionException"},  // plain.58
    {"$", "BUILD UnparsableExpressionException"},  // plain.59
    {"1=2", "POSTFIX [2]\nRESULT DOUBLE 2.0/4000000000000000"},  // plain.60
    {"1:2", "BUILD UnparsableExpressionException"},  // plain.61
    {"1?2", "BUILD UnparsableExpressionException"},  // plain.62
    {"(-2)", "POSTFIX [2 #]\nRESULT DOUBLE -2.0/c000000000000000"},  // plain.63
    {"[-2]", "POSTFIX [2 -]\nCALC EmptyStackException"},  // plain.64
    {"{-2}", "POSTFIX [2 -]\nCALC EmptyStackException"},  // plain.65
}};

/// The probe's group "functions": its custom functions and the variables x, y, a, b and p, with
/// Java's two bugs (QtRocket's options off).
constexpr std::array<ProbeCase, 64> kFunctionCases{{
    {"sum2(x,y)", "POSTFIX [x y sum2]\nRESULT DOUBLE -1.5/bff8000000000000"},  // functions.0
    {"sum2(x,-1)", "POSTFIX [x 1 - sum2]\nCALC EmptyStackException"},  // functions.1
    {"sum2(x,(-1))", "POSTFIX [x 1 # sum2]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // functions.2
    {"sum2(x,0-1)", "POSTFIX [x 0 1 - sum2]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // functions.3
    {"sum2(x,+1)", "POSTFIX [x 1 + sum2]\nCALC EmptyStackException"},  // functions.4
    {"sum2(x,y)*2", "POSTFIX [x y 2 * sum2]\nRESULT DOUBLE -5.0/c014000000000000"},  // functions.5
    {"(sum2(x,y))*2", "POSTFIX [x y sum2 2 *]\nRESULT DOUBLE -3.0/c008000000000000"},  // functions.6
    {"sum2(x,y)^2", "POSTFIX [x y 2 ^ sum2]\nRESULT DOUBLE 14.25/402c800000000000"},  // functions.7
    {"1+sum2(x,y)", "POSTFIX [1 x y sum2 +]\nRESULT DOUBLE -0.5/bfe0000000000000"},  // functions.8
    {"sum2(x,y)+sum2(1,2)", "POSTFIX [x y 1 2 sum2 + sum2]\nRESULT DOUBLE 1.5/3ff8000000000000"},  // functions.9
    {"sum2(x,y)-1", "POSTFIX [x y 1 - sum2]\nRESULT DOUBLE -2.5/c004000000000000"},  // functions.10
    {"-sum2(x,y)", "POSTFIX [x y sum2 #]\nRESULT DOUBLE 1.5/3ff8000000000000"},  // functions.11
    {"sqrt(16)*2", "POSTFIX [16 sqrt 2 *]\nRESULT DOUBLE 8.0/4020000000000000"},  // functions.12
    {"three(1,2,3)", "POSTFIX [1 2 3 three]\nRESULT DOUBLE 123.0/405ec00000000000"},  // functions.13
    {"three(1,2)", "POSTFIX [1 2 three]\nCALC EmptyStackException"},  // functions.14
    {"three(1,2,3,4)", "POSTFIX [1 2 3 4 three]\nRESULT DOUBLE 234.0/406d400000000000"},  // functions.15
    {"three(1,2,three(4,5,6))", "POSTFIX [1 2 4 5 6 three three]\nRESULT DOUBLE 576.0/4082000000000000"},  // functions.16
    {"three(1,-2,-3)", "POSTFIX [1 2 - 3 - three]\nCALC EmptyStackException"},  // functions.17
    {"zero()", "POSTFIX [zero]\nRESULT DOUBLE 42.0/4045000000000000"},  // functions.18
    {"zero()+1", "POSTFIX [1 + zero]\nCALC EmptyStackException"},  // functions.19
    {"(zero())+1", "POSTFIX [zero 1 +]\nRESULT DOUBLE 43.0/4045800000000000"},  // functions.20
    {"zero", "POSTFIX [zero]\nRESULT DOUBLE 42.0/4045000000000000"},  // functions.21
    {"1+zero()", "POSTFIX [1 zero +]\nRESULT DOUBLE 43.0/4045800000000000"},  // functions.22
    {"len(a)", "POSTFIX [a len]\nRESULT DOUBLE 3.0/4008000000000000"},  // functions.23
    {"len(b)", "POSTFIX [b len]\nRESULT DOUBLE 2.0/4000000000000000"},  // functions.24
    {"len(x)", "POSTFIX [x len]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // functions.25
    {"len(p)", "POSTFIX [p len]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // functions.26
    {"len(a+x)", "POSTFIX [a x + len]\nRESULT DOUBLE 3.0/4008000000000000"},  // functions.27
    {"len(a+b)", "POSTFIX [a b + len]\nRESULT DOUBLE 3.0/4008000000000000"},  // functions.28
    {"stepof(a)", "POSTFIX [a stepof]\nRESULT DOUBLE 0.5/3fe0000000000000"},  // functions.29
    {"startof(a)", "POSTFIX [a startof]\nRESULT DOUBLE 0.0/0"},  // functions.30
    {"stepof(a*1)", "POSTFIX [a 1 * stepof]\nRESULT DOUBLE NaN"},  // functions.31
    {"stepof(-a)", "POSTFIX [a # stepof]\nRESULT DOUBLE NaN"},  // functions.32
    {"stepof(abs(a))", "POSTFIX [a abs stepof]\nRESULT DOUBLE NaN"},  // functions.33
    {"stepof(x)", "POSTFIX [x stepof]\nRESULT DOUBLE NaN"},  // functions.34
    {"pair(x)", "POSTFIX [x pair]\nRESULT ARRAY [2.0/4000000000000000, 4.0/4010000000000000] start=5.0/4014000000000000 step=0.5/3fe0000000000000"},  // functions.35
    {"pair(x)+1", "POSTFIX [x 1 + pair]\nRESULT ARRAY [3.0/4008000000000000, 6.0/4018000000000000] start=5.0/4014000000000000 step=0.5/3fe0000000000000"},  // functions.36
    {"(pair(x))+1", "POSTFIX [x pair 1 +]\nRESULT ARRAY [3.0/4008000000000000, 5.0/4014000000000000] start=NaN step=NaN"},  // functions.37
    {"stepof(pair(x))", "POSTFIX [x pair stepof]\nRESULT DOUBLE 0.5/3fe0000000000000"},  // functions.38
    {"kind(x)", "POSTFIX [x kind]\nRESULT DOUBLE 0.0/0"},  // functions.39
    {"kind(a)", "POSTFIX [a kind]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // functions.40
    {"kind(p)", "POSTFIX [p kind]\nRESULT DOUBLE 2.0/4000000000000000"},  // functions.41
    {"kind(a+p)", "POSTFIX [a p + kind]\nRESULT DOUBLE 2.0/4000000000000000"},  // functions.42
    {"kind(p+x)", "POSTFIX [p x + kind]\nRESULT DOUBLE 2.0/4000000000000000"},  // functions.43
    {"kind(x+p)", "POSTFIX [x p + kind]\nRESULT DOUBLE 0.0/0"},  // functions.44
    {"f(q)=kind(q)", "POSTFIX [q kind]\nRESULT DOUBLE -1.0/bff0000000000000"},  // functions.45
    {"f(q)=sum2(q,1)", "POSTFIX [q 1 sum2]\nRESULT PLACEHOLDER Invalid"},  // functions.46
    {"sum2(x,y),3", "BUILD EmptyStackException"},  // functions.47
    {"SUM2(x,y)", "BUILD UnparsableExpressionException"},  // functions.48
    {"sum2 (x , y)", "POSTFIX [x y sum2]\nRESULT DOUBLE -1.5/bff8000000000000"},  // functions.49
    {"sum2(x y)", "BUILD UnparsableExpressionException"},  // functions.50
    {"kind(1,2)", "POSTFIX [1 2 kind]\nRESULT DOUBLE 0.0/0"},  // functions.51
    {"sum2(len(a),stepof(b))", "POSTFIX [a len b stepof sum2]\nRESULT DOUBLE 3.25/400a000000000000"},  // functions.52
    {"sum2(x,y)*sum2(1,2)", "POSTFIX [x y 1 2 sum2 * sum2]\nRESULT DOUBLE -8.5/c021000000000000"},  // functions.53
    {"sum2(x,y)%3", "POSTFIX [x y 3 % sum2]\nRESULT DOUBLE 1.5/3ff8000000000000"},  // functions.54
    {"sum2[x,y}*2", "POSTFIX [x y 2 * sum2]\nRESULT DOUBLE -5.0/c014000000000000"},  // functions.55
    {"(sum2(x,y))^2", "POSTFIX [x y sum2 2 ^]\nRESULT DOUBLE 2.25/4002000000000000"},  // functions.56
    {"(sum2(x,y))+sum2(1,2)", "POSTFIX [x y sum2 1 2 sum2 +]\nRESULT DOUBLE 1.5/3ff8000000000000"},  // functions.57
    {"(sum2(x,y))-1", "POSTFIX [x y sum2 1 -]\nRESULT DOUBLE -2.5/c004000000000000"},  // functions.58
    {"(sum2(x,y))*sum2(1,2)", "POSTFIX [x y sum2 1 2 sum2 *]\nRESULT DOUBLE -4.5/c012000000000000"},  // functions.59
    {"(sum2(x,y))%3", "POSTFIX [x y sum2 3 %]\nRESULT DOUBLE -1.5/bff8000000000000"},  // functions.60
    {"(sum2[x,y})*2", "POSTFIX [x y sum2 2 *]\nRESULT DOUBLE -3.0/c008000000000000"},  // functions.61
    {"sum2(x,(+1))", "POSTFIX [x 1 sum2]\nRESULT DOUBLE 3.0/4008000000000000"},  // functions.62
    {"three(1,(-2),(-3))", "POSTFIX [1 2 # 3 # three]\nRESULT DOUBLE 77.0/4053400000000000"},  // functions.63
}};

/// The texts of kFunctionCases that the fixes of OpenRocket bugs 142 and 143 change, with what
/// they make of them: Java's transcript of the text written so that Java reads it as the fixes
/// do (the call or the sign in brackets: the probe's "(sum2(x,y))*2" for "sum2(x,y)*2").
constexpr std::array<ProbeCase, 12> kFixedFunctionCases{{
    // Bug 143: a sign after ','.
    {"sum2(x,-1)", "POSTFIX [x 1 # sum2]\nRESULT DOUBLE 1.0/3ff0000000000000"},  // functions.2
    {"sum2(x,+1)", "POSTFIX [x 1 sum2]\nRESULT DOUBLE 3.0/4008000000000000"},  // functions.62
    {"three(1,-2,-3)", "POSTFIX [1 2 # 3 # three]\nRESULT DOUBLE 77.0/4053400000000000"},  // functions.63
    // Bug 142: a custom function followed by an operator.
    {"sum2(x,y)*2", "POSTFIX [x y sum2 2 *]\nRESULT DOUBLE -3.0/c008000000000000"},  // functions.6
    {"sum2(x,y)^2", "POSTFIX [x y sum2 2 ^]\nRESULT DOUBLE 2.25/4002000000000000"},  // functions.56
    {"sum2(x,y)+sum2(1,2)", "POSTFIX [x y sum2 1 2 sum2 +]\nRESULT DOUBLE 1.5/3ff8000000000000"},  // functions.57
    {"sum2(x,y)-1", "POSTFIX [x y sum2 1 -]\nRESULT DOUBLE -2.5/c004000000000000"},  // functions.58
    {"zero()+1", "POSTFIX [zero 1 +]\nRESULT DOUBLE 43.0/4045800000000000"},  // functions.20
    {"pair(x)+1", "POSTFIX [x pair 1 +]\nRESULT ARRAY [3.0/4008000000000000, 5.0/4014000000000000] start=NaN step=NaN"},  // functions.37
    {"sum2(x,y)*sum2(1,2)", "POSTFIX [x y sum2 1 2 sum2 *]\nRESULT DOUBLE -4.5/c012000000000000"},  // functions.59
    {"sum2(x,y)%3", "POSTFIX [x y sum2 3 %]\nRESULT DOUBLE -1.5/bff8000000000000"},  // functions.60
    {"sum2[x,y}*2", "POSTFIX [x y sum2 2 *]\nRESULT DOUBLE -3.0/c008000000000000"},  // functions.61
}};

// NOLINTEND(modernize-use-designated-initializers)
// clang-format on

/// Both fixes on.
constexpr Exp4jExpressionBuilder::Options kBothFixes{.operatorsMoveCustomFunctions = true,
                                                     .signAfterSeparator           = true};

/// A builder of @p text alone, as the probe's group "plain" has it.
[[nodiscard]] Exp4jExpressionBuilder plainBuilder(std::string_view                       text,
                                                  const Exp4jExpressionBuilder::Options& options)
{
    Exp4jExpressionBuilder builder{text};
    builder.withOptions(options);
    return builder;
}

/// Every case of @p cases gives its transcript with the options @p options.
void expectPlainTranscripts(std::span<const ProbeCase>             cases,
                            const Exp4jExpressionBuilder::Options& options)
{
    for (const ProbeCase& probeCase : cases)
    {
        EXPECT_EQ(exp4jTranscriptOf(plainBuilder(probeCase.text, options)), probeCase.transcript)
            << "'" << probeCase.text << "'";
    }
}

/// What the fixes make of @p text: its row of kFixedFunctionCases, or Java's @p javaTranscript.
[[nodiscard]] std::string_view fixedTranscriptOf(std::string_view text,
                                                 std::string_view javaTranscript)
{
    for (const ProbeCase& fixed : kFixedFunctionCases)
    {
        if (fixed.text == text)
        {
            return fixed.transcript;
        }
    }
    return javaTranscript;
}

/// Every case of kFunctionCases with the probe's variables and functions and @p options: Java's
/// transcript, or with @p fixed the one of kFixedFunctionCases where it lists the text.
void expectFunctionTranscripts(const Exp4jExpressionBuilder::Options& options, bool fixed)
{
    for (const ProbeCase& probeCase : kFunctionCases)
    {
        const std::string_view expected =
            fixed ? fixedTranscriptOf(probeCase.text, probeCase.transcript) : probeCase.transcript;
        EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder(probeCase.text, options)), expected)
            << "'" << probeCase.text << "'";
    }
}

/// The message of the failure of build() of @p builder, or "" when it builds.
[[nodiscard]] std::string buildFailureOf(const Exp4jExpressionBuilder& builder)
{
    const Result<Exp4jCalculable> program = builder.build();
    if (program)
    {
        return {};
    }
    EXPECT_EQ(program.error().code, ErrorCode::PARSE);
    return program.error().message;
}

/// The probe's group "names": a builder of "round(2.5)" with the probe's custom functions and
/// one variable, @p name = 9.
[[nodiscard]] Exp4jExpressionBuilder namedVariableBuilder(std::string_view name)
{
    Exp4jExpressionBuilder builder{"round(2.5)"};
    builder.withVariable(Exp4jVariable{std::string(name), 9.0});
    builder.withCustomFunctions(exp4jProbeFunctions());
    return builder;
}

/// A builder of @p text with one variable, @p name = @p value.
[[nodiscard]] Exp4jExpressionBuilder oneVariableBuilder(std::string_view text,
                                                        std::string_view name, double value)
{
    Exp4jExpressionBuilder builder{text};
    builder.withVariable(Exp4jVariable{std::string(name), value});
    return builder;
}

/// A custom function "dup" of one argument that gives @p value.
[[nodiscard]] Exp4jCustomFunction constantFunction(double value)
{
    return Exp4jCustomFunction::create(
               "dup", 1,
               [value](Exp4jCustomFunction::Arguments) { return Exp4jVariable{"dup", value}; })
        .value();
}

/// "(" @p depth times, "1", ")" @p depth times.
[[nodiscard]] std::string nestedOne(std::size_t depth)
{
    return std::string(depth, '(') + "1" + std::string(depth, ')');
}

// ----------------------------------------------------------------------------------------------
// Java's behaviour

// Numbers, operators, brackets, built-in functions, ',' and the '=' rule without variables and
// custom functions, as Java's exp4j has them (the probe's group "plain").
TEST(Exp4jExpressionBuilder, TranslatesTextsAsOpenRocketsExp4j)
{
    expectPlainTranscripts(kPlainCases, {});
}

// Custom functions of 0 to 3 arguments, ',' between them, element-wise arrays, placeholders and
// variables without a value, with Java's bugs 142 and 143 (the probe's group "functions").
TEST(Exp4jExpressionBuilder, TranslatesCustomFunctionsAsOpenRocketsExp4j)
{
    expectFunctionTranscripts({}, false);
}

// The builder's variables replace each other by name (VariableSet.add(); the probe's case
// "values.twice").
TEST(Exp4jExpressionBuilder, ReplacesAVariableOfTheSameName)
{
    Exp4jExpressionBuilder builder{"x"};
    builder.withVariable(Exp4jVariable{"x", 1.0});
    builder.withVariable(Exp4jVariable{"x", 5.0});
    EXPECT_EQ(exp4jTranscriptOf(builder), "POSTFIX [x]\nRESULT DOUBLE 5.0/4014000000000000");
}

// The messages of Java's exceptions (the probe's cases plain.34, plain.38, plain.41, plain.58,
// plain.59 and functions.50), which name the first char of a name that does not parse and its
// position once whitespace is removed.
TEST(Exp4jExpressionBuilder, SaysWhyATextDoesNotParseAsJavaDoes)
{
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{"x"}),
              "UnparsableExpressionException: Unable to parse character at position 0: 'x'");
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{"=5"}),
              "UnparsableExpressionException: Unable to parse character at position 0: '='");
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{"1e3"}),
              "UnparsableExpressionException: Unable to parse character at position 1: 'e'");
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{"$"}),
              "UnparsableExpressionException: Unable to parse character at position 0: '$'");
    EXPECT_EQ(buildFailureOf(exp4jProbeBuilder("sum2(x y)")),
              "UnparsableExpressionException: Unable to parse character at position 5: 'x'");
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{"f(sin)=1"}),
              "IllegalArgumentException: Variable 'sin' can not have the same name as a function");
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{"\xD9\xA3"}),
              "NumberFormatException: For input string: \"\xD9\xA3\"");
}

// A variable named like one of the Tokenizer's seventeen functions in lower case fails the
// build, round, random and log10 do not (a variable "round" is read before the function), and
// so does a variable named like a custom function ignoring case (the probe's cases
// names.variable.0 to 11). Java's message prints the variable as "sum2 is double : {9.0}", here
// its name.
TEST(Exp4jExpressionBuilder, ChecksTheNamesOfTheVariablesAsJavaDoes)
{
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("sin")), "BUILD IllegalArgumentException");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("SIN")), "BUILD IllegalArgumentException");
    EXPECT_EQ(buildFailureOf(namedVariableBuilder("Sin")),
              "IllegalArgumentException: Variable 'Sin' can not have the same name as a function");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("\xC5\xBFin")),
              "POSTFIX [2.5 round]\nRESULT DOUBLE 3.0/4008000000000000");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("round")),
              "POSTFIX [round 2.5]\nRESULT DOUBLE 2.5/4004000000000000");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("random")),
              "POSTFIX [2.5 round]\nRESULT DOUBLE 3.0/4008000000000000");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("log10")),
              "POSTFIX [2.5 round]\nRESULT DOUBLE 3.0/4008000000000000");
    EXPECT_EQ(buildFailureOf(namedVariableBuilder("sum2")),
              "UnparsableExpressionException: variable 'sum2' cannot have the same name as a "
              "custom function sum2");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("Sum2")),
              "BUILD UnparsableExpressionException");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("\xC5\xBFum2")),
              "BUILD UnparsableExpressionException");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("SUM\xD9\xA2")),
              "POSTFIX [2.5 round]\nRESULT DOUBLE 3.0/4008000000000000");
    EXPECT_EQ(exp4jTranscriptOf(namedVariableBuilder("mean")),
              "POSTFIX [2.5 round]\nRESULT DOUBLE 3.0/4008000000000000");
}

// A text with '=' names its own variables, whatever the builder's (the probe's cases
// names.prefix.3 and 4, values.37: only q is a variable of "f(q)=a+q").
TEST(Exp4jExpressionBuilder, TakesTheVariablesOfATextWithAnEqualsSign)
{
    EXPECT_EQ(exp4jTranscriptOf(oneVariableBuilder("x=5", "x", 1.0)),
              "POSTFIX [5]\nRESULT DOUBLE 5.0/4014000000000000");
    EXPECT_EQ(exp4jTranscriptOf(oneVariableBuilder("f(x)=x*10", "x", 2.0)),
              "POSTFIX [x 10 *]\nRESULT DOUBLE 20.0/4034000000000000");
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("f(q)=a+q")),
              "BUILD UnparsableExpressionException");
}

// Custom function names are case-sensitive, built-in ones are not (the probe's cases
// functions.48, plain.51 to 53).
TEST(Exp4jExpressionBuilder, MatchesCustomFunctionsExactlyAndBuiltInOnesInAnyCase)
{
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("SUM2(x,y)")),
              "BUILD UnparsableExpressionException");
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("Sqrt(16)")),
              "POSTFIX [16 Sqrt]\nRESULT DOUBLE 4.0/4010000000000000");
}

// ----------------------------------------------------------------------------------------------
// The fixes of OpenRocket bugs 142 and 143

// With both fixes, a custom function followed by an operator is applied first (bug 142) and a
// sign after ',' is a sign (bug 143): each changed text gives what Java gives for it written with
// brackets; every other text of the group stays as Java has it.
TEST(Exp4jExpressionBuilder, FixesOpenRocketBugs142And143)
{
    expectFunctionTranscripts(kBothFixes, true);
}

// OpenRocket bug 142 alone: an operator moves a custom function to the output as it moves a
// built-in one; a sign after ',' stays binary.
TEST(Exp4jExpressionBuilder, FixesOpenRocketBug142Alone)
{
    const Exp4jExpressionBuilder::Options options{.operatorsMoveCustomFunctions = true};
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("sum2(x,y)*2", options)),
              "POSTFIX [x y sum2 2 *]\nRESULT DOUBLE -3.0/c008000000000000");
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("zero()+1", options)),
              "POSTFIX [zero 1 +]\nRESULT DOUBLE 43.0/4045800000000000");
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("sum2(x,-1)", options)),
              "POSTFIX [x 1 - sum2]\nCALC EmptyStackException");
}

// OpenRocket bug 143 alone: a '-' or '+' after ',' is a sign; a custom function still takes the
// operator's result after it.
TEST(Exp4jExpressionBuilder, FixesOpenRocketBug143Alone)
{
    const Exp4jExpressionBuilder::Options options{.signAfterSeparator = true};
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("sum2(x,-1)", options)),
              "POSTFIX [x 1 # sum2]\nRESULT DOUBLE 1.0/3ff0000000000000");
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("sum2(x,+1)", options)),
              "POSTFIX [x 1 sum2]\nRESULT DOUBLE 3.0/4008000000000000");
    EXPECT_EQ(exp4jTranscriptOf(exp4jProbeBuilder("sum2(x,y)*2", options)),
              "POSTFIX [x y 2 * sum2]\nRESULT DOUBLE -5.0/c014000000000000");
}

// The fixes change nothing in a text without ',' and custom functions, nor in ',' between
// brackets without a sign after it: ExpressionParser's texts read the same with or without them.
TEST(Exp4jExpressionBuilder, FixesChangeNothingWithoutCustomFunctionsAndSignsAfterSeparators)
{
    expectPlainTranscripts(kPlainCases, kBothFixes);
}

// ----------------------------------------------------------------------------------------------
// Deviations and QtRocket's limit

// Java writes the builder's variables in front of a text without '=' as "f(names)=", so a name
// with ',', '(', ')' or '=' in it changes what the text says; here the names are a list. Java (the
// probe's cases names.prefix.0 to 2): "c+1" with a variable "c,d" calculates c without a value
// (NullPointerException), "2*3" with a variable "e=f" does not parse, "g+1" with a variable "g)"
// calculates g without a value. Here "c" and "g" are no variables, and "2*3" is 6.
TEST(Exp4jExpressionBuilder, PassesTheVariablesAsAListNotAsText)
{
    EXPECT_EQ(exp4jTranscriptOf(oneVariableBuilder("c+1", "c,d", 1.0)),
              "BUILD UnparsableExpressionException");
    EXPECT_EQ(exp4jTranscriptOf(oneVariableBuilder("2*3", "e=f", 1.0)),
              "POSTFIX [2 3 *]\nRESULT DOUBLE 6.0/4018000000000000");
    EXPECT_EQ(exp4jTranscriptOf(oneVariableBuilder("g+1", "g)", 1.0)),
              "BUILD UnparsableExpressionException");
}

// Java's build() keeps the text it wrote, so a second build() reads only the variables of the
// first (the probe's REBUILD lines: "z+1" fails twice, z added in between); here build() reads the
// builder's variables as they are and changes nothing.
TEST(Exp4jExpressionBuilder, ReadsTheVariablesAsTheyAreAtEveryBuild)
{
    Exp4jExpressionBuilder builder = oneVariableBuilder("z+1", "x", 2.0);
    EXPECT_EQ(exp4jTranscriptOf(builder), "BUILD UnparsableExpressionException");
    builder.withVariable(Exp4jVariable{"z", 3.0});
    EXPECT_EQ(exp4jTranscriptOf(builder), "POSTFIX [z 1 +]\nRESULT DOUBLE 4.0/4010000000000000");
}

// Of two custom functions of one name, the first one given is called (Java: the one its HashSet
// gives first).
TEST(Exp4jExpressionBuilder, CallsTheFirstCustomFunctionOfAName)
{
    Exp4jExpressionBuilder builder{"dup(0)"};
    builder.withCustomFunction(constantFunction(1.0));
    builder.withCustomFunction(constantFunction(2.0));
    EXPECT_EQ(exp4jTranscriptOf(builder), "POSTFIX [0 dup]\nRESULT DOUBLE 1.0/3ff0000000000000");
}

// Options::maxBracketDepth bounds the brackets open at once; brackets that close are no deeper.
// Without it there is no limit.
TEST(Exp4jExpressionBuilder, LimitsTheDepthOfBracketsOnRequest)
{
    const Exp4jExpressionBuilder::Options options{.maxBracketDepth = 3};
    EXPECT_EQ(exp4jTranscriptOf(plainBuilder(nestedOne(3), options)),
              "POSTFIX [1]\nRESULT DOUBLE 1.0/3ff0000000000000");
    EXPECT_EQ(buildFailureOf(plainBuilder(nestedOne(4), options)),
              "BracketDepthLimit: more than 3 brackets open at once");
    EXPECT_EQ(exp4jTranscriptOf(plainBuilder("(1)(1)(1)(1)(2)", options)),
              "POSTFIX [1 1 1 1 2]\nRESULT DOUBLE 2.0/4000000000000000");
    EXPECT_EQ(exp4jTranscriptOf(Exp4jExpressionBuilder{nestedOne(5000)}),
              "POSTFIX [1]\nRESULT DOUBLE 1.0/3ff0000000000000");
}

// Java's chars may be given as they are; a lone surrogate is no letter. UTF-8 that is not
// well-formed reads as U+FFFD, which no token takes.
TEST(Exp4jExpressionBuilder, TakesJavasCharsOrUtf8)
{
    Exp4jExpressionBuilder builder{std::u16string{u'x', char16_t{0x0663}, u'*', u'2'}};
    builder.withVariable(Exp4jVariable{"x\xD9\xA3", 7.0});
    EXPECT_EQ(exp4jTranscriptOf(builder),
              "POSTFIX [x\\u0663 2 *]\nRESULT DOUBLE 14.0/402c000000000000");
    EXPECT_EQ(buildFailureOf(Exp4jExpressionBuilder{std::u16string{u'1', u'+', char16_t{0xD800}}}),
              "UnparsableExpressionException: Unable to parse character at position 2: "
              "'\xEF\xBF\xBD'");
    EXPECT_EQ(exp4jTranscriptOf(Exp4jExpressionBuilder{"1+\xFF"}),
              "BUILD UnparsableExpressionException");
}

// isName(): what the Tokenizer reads whole as one name, which the custom expressions require of
// a symbol (OpenRocket bug 147).
TEST(Exp4jExpressionBuilder, IsNameIsTheTokenizersName)
{
    for (const std::string_view name :
         {"h", "Vz", "_x", "$a", "a$1_b", "x\xD9\xA3", "\xCE\xB1", "Cdm_aero"})
    {
        EXPECT_TRUE(Exp4jExpressionBuilder::isName(name)) << name;
    }
    for (const std::string_view text :
         {"", "1x", "\xD9\xA3x", "a b", "a\tb", "a+", "a-b", "?", "a.b", "a(b", " x", "x "})
    {
        EXPECT_FALSE(Exp4jExpressionBuilder::isName(text)) << text;
    }
}

}  // namespace
