#include "QtRocket/simulation/customexpression/CustomExpressionSimulationListener.h"

// Tests of the listener that stores the custom expressions' values during a flight: the port of
// OpenRocket's CustomExpressionSimulationListenerTest, the order of the expressions within a
// step, OpenRocket bugs 145 and 152, and (suite CustomExpressionSimulationListenerThreading, for
// the tsan preset) clones of one listener on two SimulationRunner workers at once, each flight
// the same as one run alone. The flights are fresh, so they are compared with each other in this
// process only, never with pinned values (the chaotic-flight rule).

#include <cmath>
#include <cstddef>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "rocket/TestRockets.h"
#include "simulation/FlightDifferences.h"
#include "simulation/SimulationRunSupport.h"
#include "simulation/SimulationRunnerSupport.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

namespace
{

using QtRocket::CustomExpression;
using QtRocket::CustomExpressionSimulationListener;
using QtRocket::FlightData;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::Simulation;
using QtRocket::SimulationListener;
using QtRocket::SimulationRun;
using QtRocket::SimulationRunner;
using QtRocket::Test::CustomExpressionTestStatus;
using QtRocket::Test::flightDifferences;
using QtRocket::Test::JavaTestPreferences;
using QtRocket::Test::newDocumentFlightDataTypes;
using QtRocket::Test::RunnerPoller;
using QtRocket::Test::StepMeeting;
using QtRocket::Test::syntheticFlightBranch;
using QtRocket::Test::TestEstesAlphaIII;
using QtRocket::Test::testFcid;

/// The flight data types of a new document that holds @p expressions (their types registered).
[[nodiscard]] std::vector<const FlightDataType*> typesWith(
    const std::vector<CustomExpression>& expressions)
{
    std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    for (const CustomExpression& expression : expressions)
    {
        const FlightDataType& type = expression.getType();
        types.push_back(&type);
    }
    return types;
}

/// A status of the synthetic flight whose simulation samples ranges at 0.05 s.
struct SyntheticStatus
{
    CustomExpressionTestStatus        test{0.05};
    std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();

    SyntheticStatus() { test.status().setFlightDataBranch(branch); }
};

// Port of CustomExpressionSimulationListenerTest.snapshotsExpressionsAtConstruction: the listener
// evaluates the expressions it was given, not those the list holds later. Java's test mocks an
// expression whose type is TYPE_TIME and checks setValue(TYPE_TIME, 12.5); a QtRocket expression
// never writes into a built-in column (OpenRocket bug 145), so the original here has a type of
// its own.
TEST(CustomExpressionSimulationListener, SnapshotsExpressionsAtConstruction)
{
    const CustomExpression        originalExpression("QtRocket test original", "qtrCxOriginal", "",
                                                     "12.5");
    const CustomExpression        laterExpression("QtRocket test later", "qtrCxLater", "", "7");
    std::vector<CustomExpression> expressions{originalExpression};
    const std::vector<const FlightDataType*> types =
        typesWith({originalExpression, laterExpression});
    CustomExpressionSimulationListener listener(expressions, types);

    expressions.clear();
    expressions.push_back(laterExpression);

    SyntheticStatus status;
    listener.postStep(status.test.status());

    EXPECT_EQ(status.branch->getLast(originalExpression.getType()), 12.5);
    EXPECT_FALSE(status.branch->hasType(laterExpression.getType()));
}

TEST(CustomExpressionSimulationListener, IsASystemListener)
{
    const CustomExpressionSimulationListener listener({}, newDocumentFlightDataTypes());
    EXPECT_TRUE(listener.isSystemListener());
    EXPECT_EQ(listener.size(), 0U);
}

// Each expression in the list's order: one that reads an earlier one gets this step's value,
// one that reads a later one NaN (the step stored its row before postStep()).
TEST(CustomExpressionSimulationListener, TheExpressionsAreEvaluatedInTheirOrder)
{
    const std::vector<CustomExpression> expressions{
        CustomExpression("QtRocket test reads later", "qtrCxReadsLater", "", "qtrCxDoubled+1"),
        CustomExpression("QtRocket test doubled", "qtrCxDoubled", "m", "h*2"),
        CustomExpression("QtRocket test reads earlier", "qtrCxReadsEarlier", "", "qtrCxDoubled+1"),
    };
    CustomExpressionSimulationListener listener(expressions, typesWith(expressions));
    SyntheticStatus                    status;
    listener.postStep(status.test.status());
    EXPECT_TRUE(std::isnan(status.branch->getLast(expressions[0].getType())));
    EXPECT_EQ(status.branch->getLast(expressions[1].getType()), 320.0);
    EXPECT_EQ(status.branch->getLast(expressions[2].getType()), 321.0);
}

// OpenRocket bug 145: an expression named like a built-in type (ignoring case, from a file: the
// dialog refuses the name) is not written; Java's writes its values into the built-in column and
// doubles the reported altitude.
TEST(CustomExpressionSimulationListener, NeverWritesABuiltInColumn)
{
    const std::vector<CustomExpression> expressions{
        CustomExpression("altitude", "qtrCxAltitude", "m", "h*2"),
        CustomExpression("QtRocket test kept", "qtrCxKept", "m", "h*3"),
    };
    CustomExpressionSimulationListener listener(expressions, typesWith(expressions));
    EXPECT_EQ(listener.storedType(0), nullptr);
    EXPECT_EQ(listener.storedType(1), &expressions[1].getType());
    SyntheticStatus   status;
    const std::size_t typesBefore = status.branch->getTypes().size();
    listener.postStep(status.test.status());
    EXPECT_EQ(status.branch->getLast(FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE)),
              160.0);
    EXPECT_EQ(status.branch->getTypes().size(), typesBefore + 1);
    EXPECT_EQ(status.branch->getLast(expressions[1].getType()), 480.0);
}

// OpenRocket bug 152: an expression that fails stores NaN; Java's postStep() throws, which ends
// the simulation with an internal error.
TEST(CustomExpressionSimulationListener, AFailureStoresNaN)
{
    const std::vector<CustomExpression> expressions{
        CustomExpression("QtRocket test broken", "qtrCxBroken", "", "h)"),
        CustomExpression("QtRocket test missing", "qtrCxMissing", "", "Cd[0.5]"),
        CustomExpression("QtRocket test after", "qtrCxAfter", "", "h+1"),
    };
    CustomExpressionSimulationListener listener(expressions, typesWith(expressions));
    SyntheticStatus                    status;
    listener.postStep(status.test.status());
    EXPECT_TRUE(std::isnan(status.branch->getLast(expressions[0].getType())));
    EXPECT_TRUE(std::isnan(status.branch->getLast(expressions[1].getType())));
    EXPECT_EQ(status.branch->getLast(expressions[2].getType()), 161.0);
}

// The clones share the compiled expressions (they are compiled once, in the constructor).
TEST(CustomExpressionSimulationListener, ClonesShareTheCompiledExpressions)
{
    const std::vector<CustomExpression> expressions{
        CustomExpression("QtRocket test shared", "qtrCxShared", "", "mean(h[0:t])")};
    const CustomExpressionSimulationListener  listener(expressions, typesWith(expressions));
    const std::shared_ptr<SimulationListener> clone = listener.clone();
    const auto* const copy = dynamic_cast<const CustomExpressionSimulationListener*>(clone.get());
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(&copy->expression(0), &listener.expression(0));
    EXPECT_EQ(copy->expression(0).substitutedExpression(), "mean($0)");
}

TEST(CustomExpressionSimulationListener, AStatusWithoutABranchIsABug)
{
    const std::vector<CustomExpression> expressions{
        CustomExpression("QtRocket test unbranched", "qtrCxUnbranched", "", "1")};
    CustomExpressionSimulationListener listener(expressions, typesWith(expressions));
    CustomExpressionTestStatus         test(0.05);
    test.status().setFlightDataBranch(nullptr);
    EXPECT_THROW(listener.postStep(test.status()), QtRocket::BugError);
}

// ============================================================================== the threading

/// The step after which the two runs wait for each other.
constexpr int kStepsBeforeTheMeeting = 30;

/// The Estes Alpha III [A8-0] as OpenRocket's tests set a simulation up, with the expressions of
/// the test.
struct ExpressionFlight
{
    JavaTestPreferences           preferences;
    TestEstesAlphaIII             alpha;
    Simulation                    simulation;
    std::vector<CustomExpression> expressions{
        CustomExpression("QtRocket test thread doubled", "qtrCxThreadDoubled", "m", "h*2"),
        CustomExpression("QtRocket test thread mean", "qtrCxThreadMean", "m", "mean(h[0:t])"),
        CustomExpression("QtRocket test thread past", "qtrCxThreadPast", "m/s", "Vz[t-0.5]"),
    };
    std::shared_ptr<CustomExpressionSimulationListener> listener;

    ExpressionFlight() : simulation(*alpha.rocket, preferences.store)
    {
        alpha.rocket->setSelectedConfiguration(testFcid(0));
        simulation.setFlightConfigurationId(testFcid(0));
        QtRocket::SimulationOptions& options = simulation.getOptions();
        options.setIsaAtmosphere(true);
        options.setTimeStep(0.05);
        options.setRandomSeed(1);
        options.setRandomSeedFixed(true);
        listener = std::make_shared<CustomExpressionSimulationListener>(expressions,
                                                                        typesWith(expressions));
    }
};

/// What is wrong with the expressions' columns of @p data: the doubled altitude is twice the
/// altitude in every row the listener set (the others, event rows, are NaN).
[[nodiscard]] std::string doubledAltitudeProblem(const FlightData&     data,
                                                 const FlightDataType& doubled)
{
    const FlightDataBranch&    branch = data.getBranch(0);
    const std::vector<double>* altitude =
        branch.getView(FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE));
    const std::vector<double>* twice = branch.getView(doubled);
    if (altitude == nullptr || twice == nullptr)
    {
        return "no column";
    }
    std::size_t set = 0;
    for (std::size_t row = 0; row < altitude->size(); ++row)
    {
        if (std::isnan((*twice)[row]))
        {
            continue;
        }
        ++set;
        if ((*twice)[row] != 2 * (*altitude)[row])
        {
            return "row " + std::to_string(row);
        }
    }
    return set > altitude->size() / 2 ? "" : "too few rows set";
}

// Clones of one listener run on two workers of a SimulationRunner at the same time (they meet
// after step 30, each waiting for the other): the workers evaluate the shared compiled
// expressions, and each flight, its expressions' columns included, is the one a run alone on
// this thread gives, to the last bit.
TEST(CustomExpressionSimulationListenerThreading, ClonesRunOnTwoWorkersAtOnce)
{
    ExpressionFlight flight;

    const std::unique_ptr<Simulation> alone = flight.simulation.duplicateForIndependentSimulation();
    const QtRocket::Result<void>      result = alone->simulate({flight.listener->clone()});
    ASSERT_TRUE(result.has_value()) << result.error().message;
    ASSERT_NE(alone->getSimulatedData(), nullptr);
    EXPECT_EQ(doubledAltitudeProblem(*alone->getSimulatedData(), flight.expressions[0].getType()),
              "");

    const auto             first  = std::make_shared<SimulationRun>(flight.simulation);
    const auto             second = std::make_shared<SimulationRun>(flight.simulation);
    const StepMeeting      meeting(2, kStepsBeforeTheMeeting);
    const std::stop_source firstStop;
    const std::stop_source secondStop;
    SimulationRunner       runner(2);
    RunnerPoller           poller(runner);
    runner.submit(first, {}, nullptr,
                  {flight.listener->clone(), meeting.listener(firstStop.get_token())}, firstStop);
    runner.submit(second, {}, nullptr,
                  {flight.listener->clone(), meeting.listener(secondStop.get_token())}, secondStop);
    EXPECT_TRUE(poller.pollUntilIdle());

    EXPECT_TRUE(meeting.allMet());
    for (const std::shared_ptr<SimulationRun>& run : {first, second})
    {
        EXPECT_EQ(run->getOutcome(), SimulationRun::Outcome::SUCCEEDED);
        const std::shared_ptr<FlightData>& data = run->getDuplicate().getSimulatedData();
        ASSERT_NE(data, nullptr);
        EXPECT_EQ(flightDifferences(*alone->getSimulatedData(), *data), "");
    }
}

}  // namespace
