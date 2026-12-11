#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"

// Tests of what a custom expression reads of a flight: the last value of every type of the
// branch by its symbol, in the branch's getTypes() order (as OpenRocket's evaluate() sets them
// one after the other), and the time step option of the status's simulation.

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

namespace
{

using QtRocket::CustomExpressionFlight;
using QtRocket::Exp4jVariable;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::Test::CustomExpressionTestStatus;
using QtRocket::Test::syntheticFlightBranch;
using QtRocket::Test::TestStatus;

/// Whether @p values are the last value of every type of @p branch by its symbol, in the
/// branch's getTypes() order.
[[nodiscard]] ::testing::AssertionResult areTheLastValuesOf(std::span<const Exp4jVariable> values,
                                                            const FlightDataBranch&        branch)
{
    const std::vector<const FlightDataType*> types = branch.getTypes();
    if (values.size() != types.size())
    {
        return ::testing::AssertionFailure() << values.size() << " values";
    }
    for (std::size_t i = 0; i < types.size(); ++i)
    {
        if (values[i].name() != types[i]->getSymbol() ||
            values[i].primary() != Exp4jVariable::Primary::DOUBLE ||
            values[i].doubleValue() != branch.getLast(*types[i]))
        {
            return ::testing::AssertionFailure() << "value " << i << " " << values[i].name();
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(CustomExpressionFlight, TheLastValuesOfTheBranchsTypesBySymbol)
{
    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    const CustomExpressionFlight            flight(*branch, 0.05);
    EXPECT_TRUE(areTheLastValuesOf(flight.lastValues(), *branch));
    EXPECT_EQ(flight.lastValues().size(), 5U);
    EXPECT_EQ(flight.timeStep(), 0.05);
    EXPECT_EQ(&flight.branch(), branch.get());
}

TEST(CustomExpressionFlight, ABranchWithoutRowsHasNoValues)
{
    const std::shared_ptr<FlightDataBranch> branch = QtRocket::Test::newBranch();
    EXPECT_TRUE(CustomExpressionFlight(*branch, std::nullopt).lastValues().empty());
}

// The time step OPTION of the conditions' simulation (RangeExpression.java:115); none without a
// simulation.
TEST(CustomExpressionFlight, TheTimeStepOfTheStatussSimulation)
{
    CustomExpressionTestStatus test(0.01);
    test.status().setFlightDataBranch(syntheticFlightBranch());
    EXPECT_EQ(CustomExpressionFlight::timeStepOf(test.status()), 0.01);
    EXPECT_EQ(CustomExpressionFlight(test.status()).timeStep(), 0.01);

    const TestStatus plain;
    EXPECT_EQ(CustomExpressionFlight::timeStepOf(plain.status), std::nullopt);
}

TEST(CustomExpressionFlight, AStatusWithoutABranchIsABug)
{
    TestStatus test;
    test.status.setFlightDataBranch(nullptr);
    EXPECT_THROW(static_cast<void>(CustomExpressionFlight(test.status)), QtRocket::BugError);
}

}  // namespace
