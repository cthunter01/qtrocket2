#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"

// Tests of the compiled custom expressions: how the index and range sub-expressions are found
// and named (literally, OpenRocket bug 147; $0, $1, ... where Java names them hash()), what an
// evaluation gives for each kind of failure (OpenRocket bug 152), the fixes of the engine's
// options (OpenRocket bugs 142, 143 and 156) and where a range's time step comes from. The
// comparison with every case of OpenRocket's parity table is in
// custom_expression_evaluation_golden_tests.cpp; these tests use its synthetic flight.

#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/IndexExpression.h"
#include "QtRocket/simulation/customexpression/RangeExpression.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

namespace
{

using QtRocket::CompiledCustomExpression;
using QtRocket::CustomExpression;
using QtRocket::CustomExpressionFlight;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::Result;
using QtRocket::UnitGroupId;
using QtRocket::Test::CustomExpressionTestStatus;
using QtRocket::Test::newDocumentFlightDataTypes;
using QtRocket::Test::syntheticFlightBranch;

/// @p text compiled as an expression of the symbol "zz" of a new document.
[[nodiscard]] CompiledCustomExpression compiled(
    const std::string&                        text,
    const std::vector<const FlightDataType*>& types = newDocumentFlightDataTypes())
{
    return CompiledCustomExpression::compile(CustomExpression("Probe", "zz", "", text), types);
}

/// The value of @p text on the synthetic flight, ranges sampled at 0.05 s.
[[nodiscard]] double valueOf(const std::string& text)
{
    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    return compiled(text).evaluateDouble(CustomExpressionFlight(*branch, 0.05));
}

/// The failure an evaluation of @p text on the synthetic flight gives, or "" for a value.
[[nodiscard]] std::string failureOf(const std::string& text)
{
    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    const Result<double>                    value =
        compiled(text).evaluateValue(CustomExpressionFlight(*branch, 0.05));
    return value ? std::string{} : value.error().message;
}

TEST(CompiledCustomExpression, IndexesAreFoundFirstThenRangesEachNamedOnce)
{
    const CompiledCustomExpression expression = compiled("mean(h[0:t])+h[0.5]*mean(h[0:t])-Vz[1]");
    EXPECT_EQ(expression.substitutedExpression(), "mean($2)+$0*mean($2)-$1");
    ASSERT_EQ(expression.indexExpressions().size(), 2U);
    EXPECT_EQ(expression.indexExpressions().at(0).name(), "$0");
    EXPECT_EQ(expression.indexExpressions().at(0).symbol(), "h");
    EXPECT_EQ(expression.indexExpressions().at(0).indexText(), "0.5");
    EXPECT_EQ(expression.indexExpressions().at(1).symbol(), "Vz");
    ASSERT_EQ(expression.rangeExpressions().size(), 1U);
    EXPECT_EQ(expression.rangeExpressions().at(0).name(), "$2");
    EXPECT_EQ(expression.rangeExpressions().at(0).startText(), "0");
    EXPECT_EQ(expression.rangeExpressions().at(0).endText(), "t");
    EXPECT_TRUE(expression.program().has_value());
}

// The patterns of OpenRocket's regular expressions: no word boundary, no space before '[', a
// range split at its first ':', no line terminator after its last ':'.
TEST(CompiledCustomExpression, SubExpressionsAreFoundAsOpenRocketsPatternsFindThem)
{
    EXPECT_EQ(compiled("h [0.5]").substitutedExpression(), "h [0.5]");
    EXPECT_EQ(compiled("hh[0.5]").substitutedExpression(), "h$0");
    EXPECT_EQ(compiled("h[[1]]").substitutedExpression(), "$0]");
    EXPECT_EQ(compiled("mean(h[0:t:1])").substitutedExpression(), "mean($0)");
    EXPECT_EQ(compiled("mean(h[0:t:1])").rangeExpressions().at(0).endText(), "t:1");
    EXPECT_EQ(compiled("mean(h[0\n:1])").substitutedExpression(), "mean($0)");
    EXPECT_EQ(compiled("mean(h[0:\n1])").substitutedExpression(), "mean(h[0:\n1])");
    EXPECT_EQ(compiled("mean(h[0:1\xE2\x80\xA8])").substitutedExpression(),
              "mean(h[0:1\xE2\x80\xA8])");
    // String.replace(): the replacement of "t[1]" reaches into "Vt[1]".
    EXPECT_EQ(compiled("t[1]+Vt[1]").substitutedExpression(), "$0+V$0");
    EXPECT_TRUE(std::isnan(valueOf("t[1]+Vt[1]")));
    // An empty start is 0, an empty end t.
    EXPECT_EQ(compiled("h[:]").rangeExpressions().at(0).startText(), "0");
    EXPECT_EQ(compiled("h[:]").rangeExpressions().at(0).endText(), "t");
    // The own symbol is no variable, and no sub-expression either.
    EXPECT_EQ(compiled("zz[0.5]").substitutedExpression(), "zz[0.5]");
}

// OpenRocket bug 147: the symbols are matched literally. Java joins them, unquoted, into a
// regular expression: a symbol such as "qtrCx(" of another expression of the document makes
// Pattern.compile() throw for every later expression (PatternSyntaxException), and the design's
// file cannot be opened again.
TEST(CompiledCustomExpression, SymbolsAreMatchedLiterally)
{
    std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    const FlightDataType&              paren =
        FlightDataType::getType("QtRocket test paren", "qtrCx(", UnitGroupId::NONE);
    const FlightDataType& plus =
        FlightDataType::getType("QtRocket test plus", "qtrCxA+", UnitGroupId::NONE);
    types.push_back(&paren);
    types.push_back(&plus);

    const CompiledCustomExpression expression = compiled("h[0.5]+qtrCxAA[1]", types);
    EXPECT_EQ(expression.substitutedExpression(), "$0+qtrCxAA[1]");
    // "qtrCxA+" is a symbol of its own, not "qtrCx" followed by one 'A' or more.
    EXPECT_EQ(compiled("qtrCxA+[1]", types).substitutedExpression(), "$0");
    EXPECT_EQ(compiled("qtrCx([1]", types).substitutedExpression(), "$0");
    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    EXPECT_EQ(compiled("h[0.5]*2", types).evaluateDouble(CustomExpressionFlight(*branch, 0.05)),
              110.0);
}

// The names of the sub-expressions never meet a name of the text or of the document.
TEST(CompiledCustomExpression, TheNamesAvoidTheTextsAndTheDocumentsDollars)
{
    // The text's own "$0" is no variable (as Java's, whose names are hash()es).
    EXPECT_EQ(compiled("h[0.5]+$0").substitutedExpression(), "$$0+$0");
    EXPECT_TRUE(std::isnan(valueOf("h[0.5]+$0")));
    EXPECT_EQ(compiled("h[0.5]+$$1+$0").substitutedExpression(), "$$$0+$$1+$0");

    std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    types.push_back(&FlightDataType::getType("QtRocket test dollar", "$1", UnitGroupId::NONE));
    EXPECT_EQ(compiled("h[0.5]+h[0.25]", types).substitutedExpression(), "$$0+$$1");

    // Ten brackets or more: names of two digits, so that "$1" and a digit of the text are not
    // "$10".
    std::string ten;
    for (int i = 0; i < 10; ++i)
    {
        ten += "+h[0." + std::to_string(i) + "]";
    }
    EXPECT_EQ(compiled("0" + ten).substitutedExpression(), "0+$0+$1+$2+$3+$4+$5+$6+$7+$8+$9");
    EXPECT_EQ(compiled("1" + ten + "+h[1]").substitutedExpression(),
              "1+$00+$01+$02+$03+$04+$05+$06+$07+$08+$09+$10");
    EXPECT_TRUE(
        std::isnan(valueOf("h[0.5]1+h[0.25]+h[0.3]+h[0.4]+h[0.6]+h[0.7]+h[0.8]+h[0.9]+"
                           "h[0.1]+h[0.2]+h[1]")));
}

// OpenRocket bug 152: every failure gives NaN. Java's evaluate() lets these through to the
// simulation, which ends with an internal error; evaluateValue() names Java's exception.
TEST(CompiledCustomExpression, EveryFailureGivesNaN)
{
    EXPECT_TRUE(failureOf("h)").starts_with("EmptyStackException:"));
    EXPECT_TRUE(failureOf("1,2").starts_with("EmptyStackException:"));
    EXPECT_TRUE(failureOf("(h").starts_with("ClassCastException:"));
    EXPECT_TRUE(failureOf("1.5.2").starts_with("NumberFormatException:"));
    EXPECT_TRUE(failureOf("Cd[0.5]").starts_with("NullPointerException:"));
    for (const std::string_view text : {"h)", "1,2", "(h", "1.5.2", "Cd[0.5]"})
    {
        EXPECT_TRUE(std::isnan(valueOf(std::string(text)))) << text;
    }
    // What Java catches is a NaN value, no failure.
    EXPECT_EQ(failureOf("foo(1)"), "");
    EXPECT_EQ(failureOf("lclip(1)"), "");
    EXPECT_EQ(failureOf("Ax"), "");
    EXPECT_EQ(failureOf("mean(Cd[0:t])"), "");
    EXPECT_TRUE(std::isnan(valueOf("foo(1)")));
}

// A symbol named like a function fails the build of every expression that has it as a variable
// (Java: IllegalArgumentException from the Tokenizer, which then fails every run of the
// document; OpenRocket bug 146 refuses such a symbol in the dialog, and 152 makes it NaN here).
TEST(CompiledCustomExpression, ASymbolNamedLikeAFunctionMakesEveryExpressionNaN)
{
    std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    types.push_back(
        &FlightDataType::getType("QtRocket test hyperbolic tangent", "Tanh", UnitGroupId::NONE));
    const std::shared_ptr<FlightDataBranch> branch     = syntheticFlightBranch();
    const CompiledCustomExpression          expression = compiled("h*2", types);
    ASSERT_FALSE(expression.program().has_value());
    EXPECT_TRUE(expression.program().error().message.starts_with("IllegalArgumentException:"));
    EXPECT_TRUE(std::isnan(expression.evaluateDouble(CustomExpressionFlight(*branch, 0.05))));
}

TEST(CompiledCustomExpression, AnInfinityIsNaN)
{
    const std::shared_ptr<FlightDataBranch> branch     = syntheticFlightBranch();
    const CompiledCustomExpression          expression = compiled("1/0");
    const Result<double> value = expression.evaluateValue(CustomExpressionFlight(*branch, 0.05));
    ASSERT_TRUE(value.has_value());
    EXPECT_TRUE(std::isinf(*value));
    EXPECT_TRUE(std::isnan(expression.evaluateDouble(CustomExpressionFlight(*branch, 0.05))));
}

// The fixes of the engine's options, each with the value OpenRocket gives for it: 142 (an
// operator after a custom function: Java's "stdev(h[0:1])^2" is stdev(h^2), 7649.89), 143 (a
// sign after ',': Java's "lclip(Vz,-1)" is NaN) and 156 (a range keeps its start and step
// through an operator or a function: Java's "trapz(h[0:1]*2)" is NaN).
TEST(CompiledCustomExpression, TheEngineFixesOpenRocketBugs142And143And156)
{
    EXPECT_EQ(valueOf("max(h[0:1])*(0-1)"), -160.0);
    EXPECT_EQ(valueOf("lclip(Vz,0)+1"), 16.0);
    EXPECT_NEAR(valueOf("stdev(h[0:1])^2"), 2413.430555555556, 1e-9);
    EXPECT_EQ(valueOf("lclip(Vz,-1)"), 15.0);
    EXPECT_EQ(valueOf("uclip(Vz,-1)"), -1.0);
    EXPECT_EQ(valueOf("trapz(h[0:1]*2)"), 2 * valueOf("trapz(h[0:1])"));
    EXPECT_EQ(valueOf("trapz(abs(Vz[0:t]))"), 6.25);
    EXPECT_EQ(valueOf("tnear(h[0.5:1]*2,200)"), 0.75);
}

// A range samples at the time step OPTION of the status's simulation (RangeExpression.java:115),
// not at the step the simulation takes; without a simulation it fails (Java: a
// NullPointerException), while an index needs none.
TEST(CompiledCustomExpression, ARangeSamplesAtTheSimulationsTimeStepOption)
{
    CustomExpressionTestStatus coarse(0.05);
    coarse.status().setFlightDataBranch(syntheticFlightBranch());
    CustomExpressionTestStatus fine(0.01);
    fine.status().setFlightDataBranch(syntheticFlightBranch());
    // The sample of t[0:1] nearest to 0.02: the third at 0.01 s, the first at 0.05 s.
    const CompiledCustomExpression nearest = compiled("tnear(t[0:1],0.02)");
    EXPECT_EQ(nearest.evaluateDouble(fine.status()), 2 * 0.01);
    EXPECT_EQ(nearest.evaluateDouble(coarse.status()), 0.0);

    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    const CustomExpressionFlight            noSimulation(*branch, std::nullopt);
    const Result<double> range = compiled("mean(h[0:t])").evaluateValue(noSimulation);
    ASSERT_FALSE(range.has_value());
    EXPECT_TRUE(range.error().message.starts_with("NullPointerException:"));
    EXPECT_EQ(compiled("h[0.5]").evaluateDouble(noSimulation), 55.0);
}

// OpenRocket bug 150 (its core part): expressions and their compiled programs are values. Java's
// clone() of an expression is shallow and shares the list of sub-expressions, which the
// original's setExpression() clears: after Cancel in the expression builder dialog the restored
// expression with an index or a range evaluates NaN until the design is opened again.
TEST(CompiledCustomExpression, ACopyIsAValue)
{
    const std::vector<const FlightDataType*> types  = newDocumentFlightDataTypes();
    const std::shared_ptr<FlightDataBranch>  branch = syntheticFlightBranch();
    const CustomExpressionFlight             flight(*branch, 0.05);
    CustomExpression                         original("Probe", "zz", "", "h[0.5]+mean(h[0:1])");
    const CompiledCustomExpression before = CompiledCustomExpression::compile(original, types);
    const double                   value  = before.evaluateDouble(flight);
    EXPECT_FALSE(std::isnan(value));

    // The dialog edits a copy, and the original is edited and restored.
    const CustomExpression kept = original;
    original.setExpression("h[0.25]");
    const CompiledCustomExpression edited = CompiledCustomExpression::compile(original, types);
    original                              = kept;
    EXPECT_EQ(before.evaluateDouble(flight), value);
    EXPECT_EQ(CompiledCustomExpression::compile(original, types).evaluateDouble(flight), value);
    EXPECT_EQ(edited.evaluateDouble(flight), 76.25 - 55.0);

    // A compiled expression assigned another evaluates as that one.
    CompiledCustomExpression copy = edited;
    copy                          = before;
    EXPECT_EQ(copy.evaluateDouble(flight), value);
}

}  // namespace
