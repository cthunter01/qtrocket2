#include "QtRocket/simulation/customexpression/IndexExpression.h"

// Tests of an index expression ("h[t-0.5]") on the synthetic flight of the parity tables: its
// value, "Unknown" where OpenRocket's IndexExpression.evaluate() gives it, and the failures it
// lets through (which make the expression NaN: OpenRocket bug 152).

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

namespace
{

using QtRocket::CustomExpressionFlight;
using QtRocket::CustomExpressionFunctions;
using QtRocket::Exp4jVariable;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::IndexExpression;
using QtRocket::Result;
using QtRocket::Test::newDocumentFlightDataTypes;
using QtRocket::Test::syntheticFlightBranch;

/// The evaluation of @p symbol[@p index] on the synthetic flight.
[[nodiscard]] Result<Exp4jVariable> indexed(const std::string& symbol, const std::string& index)
{
    const std::vector<const FlightDataType*> types  = newDocumentFlightDataTypes();
    const std::shared_ptr<FlightDataBranch>  branch = syntheticFlightBranch();
    const IndexExpression                    expression("$0", symbol, index, types);
    return expression.evaluate(CustomExpressionFlight(*branch, 0.05));
}

/// The value of @p symbol[@p index] on the synthetic flight: its double, NaN after a failure of
/// the test where it fails.
[[nodiscard]] double valueOf(const std::string& symbol, const std::string& index)
{
    const Result<Exp4jVariable> value = indexed(symbol, index);
    if (!value)
    {
        ADD_FAILURE() << value.error().message;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return value->doubleValue();
}

/// The name of the value of @p symbol[@p index] on the synthetic flight, "" where it fails.
[[nodiscard]] std::string nameOf(const std::string& symbol, const std::string& index)
{
    const Result<Exp4jVariable> value = indexed(symbol, index);
    return value ? value->name() : std::string{};
}

/// The failure of @p symbol[@p index] on the synthetic flight, "" for a value.
[[nodiscard]] std::string failureOf(const std::string& symbol, const std::string& index)
{
    const Result<Exp4jVariable> value = indexed(symbol, index);
    return value ? std::string{} : value.error().message;
}

TEST(IndexExpression, TheColumnInterpolatedAtTheIndex)
{
    const Result<Exp4jVariable> half = indexed("h", "0.5");
    ASSERT_TRUE(half.has_value());
    EXPECT_EQ(half->name(), "$0");
    EXPECT_EQ(half->primary(), Exp4jVariable::Primary::DOUBLE);
    EXPECT_EQ(half->doubleValue(), 55.0);
    // Between two rows, before the first and after the last, of a formula of the last values.
    EXPECT_EQ(valueOf("h", "0.525"), 59.125);
    EXPECT_EQ(valueOf("h", "-1"), 0.0);
    EXPECT_EQ(valueOf("h", "2"), 160.0);
    EXPECT_EQ(valueOf("h", "t-0.5"), 55.0);
    EXPECT_EQ(valueOf("Vz", "1"), 15.0);
    // The custom functions are there (Java's IndexExpression is built by setExpression()).
    EXPECT_EQ(valueOf("h", "mean(0.5)"), 55.0);
}

// Java's evaluate() gives Variable("Unknown") where buildExpression() fails to parse and where
// the calculation runs out of values.
TEST(IndexExpression, UnknownWhereOpenRocketsIsUnknown)
{
    EXPECT_EQ(nameOf("h", "foo(1)"), CustomExpressionFunctions::kUnknownName);
    EXPECT_EQ(nameOf("h", "x"), CustomExpressionFunctions::kUnknownName);
    EXPECT_EQ(nameOf("h", "1+"), CustomExpressionFunctions::kUnknownName);
    EXPECT_TRUE(std::isnan(valueOf("h", "1+")));
}

// What Java's evaluate() lets through: no column of the symbol in the flight (a
// NullPointerException in new LinearInterpolator(time, null)), no type of the symbol, and the
// other failures of the build and the calculation.
TEST(IndexExpression, TheFailuresOpenRocketLetsThrough)
{
    EXPECT_TRUE(failureOf("Cd", "0.5").starts_with("NullPointerException:"));
    EXPECT_TRUE(failureOf("qtrCxNoSuchSymbol", "0.5").starts_with("IllegalArgumentException:"));
    EXPECT_TRUE(failureOf("h", "(1").starts_with("ClassCastException:"));
    EXPECT_TRUE(failureOf("h", "1)").starts_with("EmptyStackException:"));
    EXPECT_TRUE(failureOf("h", "1.5.2").starts_with("NumberFormatException:"));
    // -0.0 before the first time, 0.0 (TreeMap.subMap(0.0, -0.0)).
    EXPECT_TRUE(failureOf("h", "-0").starts_with("IllegalArgumentException:"));
}

TEST(IndexExpression, TheTypeIsLookedUpWhenCompiled)
{
    const std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    const IndexExpression                    expression("$0", "h", "0.5", types);
    EXPECT_EQ(expression.type(), FlightDataType::findBySymbol("h"));
    EXPECT_EQ(expression.symbol(), "h");
    EXPECT_EQ(expression.indexText(), "0.5");
    EXPECT_TRUE(expression.program().has_value());
}

}  // namespace
