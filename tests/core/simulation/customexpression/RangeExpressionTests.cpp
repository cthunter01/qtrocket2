#include "QtRocket/simulation/customexpression/RangeExpression.h"

// Tests of a range expression ("h[0:t]"): the port of OpenRocket's RangeExpressionTest, and the
// rules of RangeExpression.evaluate() (its bounds, clamps, samples, "Unknown" and the failures
// it lets through, which make the expression NaN: OpenRocket bug 152).

#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

namespace
{

using QtRocket::CustomExpressionFlight;
using QtRocket::CustomExpressionFunctions;
using QtRocket::Exp4jVariable;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::RangeExpression;
using QtRocket::Result;
using QtRocket::Test::CustomExpressionTestStatus;
using QtRocket::Test::newDocumentFlightDataTypes;
using QtRocket::Test::syntheticFlightBranch;

/// RangeExpressionTest.statusWithTimeData(): a status of the Estes Alpha III, its simulation's
/// time step option 0.05 s, with a branch of 21 rows of time i * 0.05 and altitude i.
struct StatusWithTimeData
{
    CustomExpressionTestStatus test{0.05};

    StatusWithTimeData()
    {
        const auto branch = std::make_shared<FlightDataBranch>(
            "test", std::initializer_list<std::reference_wrapper<const FlightDataType>>{
                        FlightDataType::builtin(FlightDataTypeId::TYPE_TIME)});
        for (int i = 0; i <= 20; i++)
        {
            branch->addPoint();
            branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_TIME), i * 0.05);
            branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE), i);
        }
        test.status().setFlightDataBranch(branch);
    }
};

// Port of RangeExpressionTest.reversedRangeIsUnknown: a range whose start lies after its end
// selects no data, so it is unknown (not the single sample at its end); the right way round it
// has samples.
TEST(RangeExpression, ReversedRangeIsUnknown)
{
    const std::unique_ptr<OpenRocketDocument> doc = OpenRocketDocumentFactory::createNewRocket();
    StatusWithTimeData                        data;
    const CustomExpressionFlight              status(data.test.status());

    // Start after the end: this selects no data, so it must not quietly come back
    // as the single sample at the end of the range
    const RangeExpression       reversed("$0", "h", "0.8", "0.4", doc->getFlightDataTypes());
    const Result<Exp4jVariable> result = reversed.evaluate(status);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->name(), "Unknown");

    // A range the right way round still resolves
    const RangeExpression       forward("$0", "h", "0.4", "0.8", doc->getFlightDataTypes());
    const Result<Exp4jVariable> resolved = forward.evaluate(status);
    ASSERT_TRUE(resolved.has_value());
    EXPECT_GT(resolved->arrayValue().size(), 1U);
}

/// The evaluation of h[@p start:@p end] on the synthetic flight at 0.05 s.
[[nodiscard]] Result<Exp4jVariable> rangeOf(const std::string& start, const std::string& end,
                                            const std::string& symbol = "h")
{
    const std::vector<const FlightDataType*> types  = newDocumentFlightDataTypes();
    const std::shared_ptr<FlightDataBranch>  branch = syntheticFlightBranch();
    const RangeExpression                    range("$0", symbol, start, end, types);
    return range.evaluate(CustomExpressionFlight(*branch, 0.05));
}

/// The name of the value of h[@p start:@p end], "" where it fails.
[[nodiscard]] std::string nameOf(const std::string& start, const std::string& end)
{
    const Result<Exp4jVariable> value = rangeOf(start, end);
    return value ? value->name() : std::string{};
}

/// The failure of @p symbol[@p start:@p end], "" for a value.
[[nodiscard]] std::string failureOf(const std::string& start, const std::string& end,
                                    const std::string& symbol = "h")
{
    const Result<Exp4jVariable> value = rangeOf(start, end, symbol);
    return value ? std::string{} : value.error().message;
}

TEST(RangeExpression, TheSamplesAreAnArrayWithItsStartAndStep)
{
    const Result<Exp4jVariable> range = rangeOf("0.5", "1");
    ASSERT_TRUE(range.has_value());
    EXPECT_EQ(range->name(), "$0");
    EXPECT_EQ(range->primary(), Exp4jVariable::Primary::ARRAY);
    EXPECT_EQ(range->start(), 0.5);
    EXPECT_EQ(range->step(), 0.05);
    // 0.5, 0.55, ... 1.0 (floor((1 - 0.5) / 0.05) + 1 samples).
    ASSERT_EQ(range->arrayValue().size(), 11U);
    EXPECT_EQ(range->arrayValue().front(), 55.0);
}

// The start is clamped to [0, MAX_VALUE], the end to [0, the flight's last time]; empty texts
// are 0 and t.
TEST(RangeExpression, TheBoundsAreClamped)
{
    const Result<Exp4jVariable> clamped = rangeOf("-1", "5");
    ASSERT_TRUE(clamped.has_value());
    EXPECT_EQ(clamped->start(), 0.0);
    EXPECT_EQ(clamped->arrayValue().size(), 21U);
    const Result<Exp4jVariable> empty = rangeOf("", "");
    ASSERT_TRUE(empty.has_value());
    EXPECT_EQ(empty->arrayValue().size(), 21U);
    EXPECT_EQ(nameOf("1", "0"), CustomExpressionFunctions::kUnknownName);
    EXPECT_EQ(nameOf("t", "0"), CustomExpressionFunctions::kUnknownName);
    // A range of one sample is no reversed range.
    EXPECT_EQ(nameOf("0", "0"), "$0");
}

// The bounds are built with the document's symbols but the range's own, and without the custom
// functions (RangeExpression.setExpressions()): they do not parse, and the range is unknown.
TEST(RangeExpression, TheBoundsKnowNeitherTheOwnSymbolNorTheCustomFunctions)
{
    EXPECT_EQ(nameOf("0", "h/10"), CustomExpressionFunctions::kUnknownName);
    EXPECT_EQ(nameOf("0", "mean(1)"), CustomExpressionFunctions::kUnknownName);
    EXPECT_EQ(nameOf("0", "t/2"), "$0");
    EXPECT_EQ(nameOf("0", "abs(t)"), "$0");
    // A bound that runs out of values (EmptyStackException) is unknown too.
    EXPECT_EQ(nameOf("0", "t+"), CustomExpressionFunctions::kUnknownName);
}

// No column of the symbol, or a flight without rows: unknown (Java tests data == null).
TEST(RangeExpression, AFlightWithoutTheColumnIsUnknown)
{
    const Result<Exp4jVariable> missing = rangeOf("0", "t", "Cd");
    ASSERT_TRUE(missing.has_value());
    EXPECT_EQ(missing->name(), CustomExpressionFunctions::kUnknownName);

    const std::vector<const FlightDataType*> types  = newDocumentFlightDataTypes();
    const std::shared_ptr<FlightDataBranch>  noRows = QtRocket::Test::newBranch();
    const RangeExpression                    range("$0", "t", "0", "t", types);
    const Result<Exp4jVariable> empty = range.evaluate(CustomExpressionFlight(*noRows, 0.05));
    ASSERT_TRUE(empty.has_value());
    EXPECT_EQ(empty->name(), CustomExpressionFunctions::kUnknownName);
}

// What Java's evaluate() lets through: no type of the symbol, no simulation (and so no time
// step), a bracket left open, an interpolation that throws.
TEST(RangeExpression, TheFailuresOpenRocketLetsThrough)
{
    EXPECT_TRUE(failureOf("0", "t", "qtrCxNoSuchSymbol").starts_with("IllegalArgumentException:"));
    EXPECT_TRUE(failureOf("(0", "t").starts_with("ClassCastException:"));
    EXPECT_TRUE(failureOf("0)", "t").starts_with("EmptyStackException:"));
    // A start of -0.0 stays -0.0 in the clamp; the interpolation then meets Java's subMap().
    EXPECT_TRUE(failureOf("-0", "t").starts_with("IllegalArgumentException:"));

    const std::vector<const FlightDataType*> types  = newDocumentFlightDataTypes();
    const std::shared_ptr<FlightDataBranch>  branch = syntheticFlightBranch();
    const RangeExpression                    range("$0", "h", "0", "t", types);
    const Result<Exp4jVariable>              value =
        range.evaluate(CustomExpressionFlight(*branch, std::nullopt));
    ASSERT_FALSE(value.has_value());
    EXPECT_TRUE(value.error().message.starts_with("NullPointerException:"));
}

}  // namespace
