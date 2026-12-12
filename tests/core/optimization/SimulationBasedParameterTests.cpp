#include "QtRocket/optimization/SimulationBasedParameter.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/DeploymentVelocityParameter.h"
#include "QtRocket/optimization/GroundHitVelocityParameter.h"
#include "QtRocket/optimization/LandingDistanceParameter.h"
#include "QtRocket/optimization/MaximumAccelerationParameter.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/MaximumVelocityParameter.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/TotalFlightTimeParameter.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/exception/SimulationCalculationException.h"
#include "QtRocket/simulation/exception/SimulationCancelledException.h"
#include "QtRocket/simulation/exception/SimulationException.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/simulation/listeners/system/ApogeeEndListener.h"
#include "QtRocket/simulation/listeners/system/RecoveryDeviceDeploymentEndListener.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "optimization/RocketOptimizationTestSupport.h"
#include "rocket/TestRockets.h"
#include "simulation/SimulationRunSupport.h"

namespace
{

using QtRocket::ApogeeEndListener;
using QtRocket::CloneableSimulationListener;
using QtRocket::ErrorCode;
using QtRocket::FlightData;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::FlightEvent;
using QtRocket::OptimizableParameter;
using QtRocket::RecoveryDeviceDeploymentEndListener;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::SimulationBasedParameter;
using QtRocket::SimulationListener;
using QtRocket::SimulationRun;
using QtRocket::SimulationStatus;
using QtRocket::UnitGroupId;
using QtRocket::Test::SimpleModelRocketOptimization;
using QtRocket::Test::testFcid;

// ============================================================================ test support

/// How the listener of a failing flight fails, at its first step.
enum class FlightFailure
{
    NONE,                     ///< it does not
    CALCULATION_WITH_BRANCH,  ///< a SimulationCalculationException for the status's branch
    CALCULATION_NO_BRANCH,    ///< a SimulationCalculationException without a branch
    SIMULATION_EXCEPTION,     ///< a SimulationException
    CANCELLATION,             ///< a SimulationCancelledException
    BUG,                      ///< a BugError
};

/// A listener that fails its flight at the first step.
class FlightFailingListener final : public CloneableSimulationListener<FlightFailingListener>
{
public:
    explicit FlightFailingListener(FlightFailure failure) : m_failure(failure) { }

    void postStep(SimulationStatus& status) override
    {
        switch (m_failure)
        {
            case FlightFailure::NONE:
                return;
            case FlightFailure::CALCULATION_WITH_BRANCH:
                throw QtRocket::SimulationCalculationException("the numbers went wrong",
                                                               status.getFlightDataBranch());
            case FlightFailure::CALCULATION_NO_BRANCH:
                throw QtRocket::SimulationCalculationException("the numbers went wrong", nullptr);
            case FlightFailure::SIMULATION_EXCEPTION:
                throw QtRocket::SimulationException("the listener gave up");
            case FlightFailure::CANCELLATION:
                throw QtRocket::SimulationCancelledException("the listener cancelled the run");
            case FlightFailure::BUG:
                QtRocket::bug("a listener with a bug");
        }
    }

private:
    FlightFailure m_failure;
};

/// A flight parameter whose flight fails as it is told: the last time of the flight.
class FailingFlightParameter final : public SimulationBasedParameter
{
public:
    explicit FailingFlightParameter(FlightFailure failure) : m_failure(failure) { }

    [[nodiscard]] std::string      getName() const override { return "Failing"; }
    [[nodiscard]] std::string_view getNameKey() const override { return "Failing.name"; }
    [[nodiscard]] UnitGroupId      getUnitGroup() const override { return UnitGroupId::LONG_TIME; }
    [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> simulationListeners()
        const override
    {
        return {std::make_shared<FlightFailingListener>(m_failure)};
    }

protected:
    [[nodiscard]] double getResultValue(const FlightData& simulatedData) const override
    {
        return simulatedData.getBranch(0).getLast(
            FlightDataType::builtin(FlightDataTypeId::TYPE_TIME));
    }

private:
    FlightFailure m_failure;
};

/// The Estes Alpha III [A8-0] of TestRockets under OpenRocket's test preferences: a short flight.
struct AlphaFlight
{
    QtRocket::Test::JavaTestPreferences preferences;
    QtRocket::Test::TestEstesAlphaIII   alpha;
    Simulation                          simulation{*alpha.rocket, preferences.store};

    AlphaFlight()
    {
        alpha.rocket->setSelectedConfiguration(testFcid(0));
        simulation.setFlightConfigurationId(testFcid(0));
        QtRocket::SimulationOptions& options = simulation.getOptions();
        options.setIsaAtmosphere(true);
        options.setTimeStep(0.05);
        options.setRandomSeed(1);
    }
};

/// The value of @p parameter for @p simulation, flown on this thread with no stop.
[[nodiscard]] Result<double> valueOf(const OptimizableParameter& parameter,
                                     const Simulation&           simulation)
{
    return parameter.computeValue(simulation, std::stop_token{});
}

/// The value of a flight of @p failure.
[[nodiscard]] Result<double> failingValue(FlightFailure failure)
{
    const AlphaFlight flight;
    return valueOf(FailingFlightParameter(failure), flight.simulation);
}

/// The value of @p result, or NaN and a failure of the test for an Error.
[[nodiscard]] double valueOrFailure(const Result<double>& result)
{
    if (!result.has_value())
    {
        ADD_FAILURE() << result.error().message;
        return std::nan("");
    }
    return *result;
}

/// The column @p id of the first branch of @p data.
[[nodiscard]] const FlightDataType& column(FlightDataTypeId id)
{
    return FlightDataType::builtin(id);
}

/// The whole flight of @p simulation (a duplicate flown without a listener of its own).
[[nodiscard]] std::shared_ptr<FlightData> wholeFlight(const Simulation& simulation)
{
    const std::unique_ptr<Simulation> alone  = simulation.duplicateForIndependentSimulation();
    const Result<void>                result = alone->simulate();
    EXPECT_TRUE(result.has_value()) << (result.has_value() ? "" : result.error().message);
    return alone->getSimulatedData();
}

/// The flight of @p simulation with the listeners of @p parameter, as computeValue() flies it.
[[nodiscard]] std::shared_ptr<FlightData> parameterFlight(const SimulationBasedParameter& parameter,
                                                          const Simulation& simulation)
{
    SimulationRun run(simulation);
    run.run(std::stop_token{}, parameter.simulationListeners());
    EXPECT_EQ(run.getOutcome(), SimulationRun::Outcome::SUCCEEDED);
    return run.getDuplicate().getSimulatedData();
}

/// The value of the column @p id in the row @p row of the first branch of @p flight; NaN, and a
/// failure, when it has no such row.
[[nodiscard]] double rowValue(const FlightData& flight, FlightDataTypeId id, std::size_t row)
{
    const std::vector<double>* const values = flight.getBranch(0).getView(column(id));
    if (values == nullptr || row >= values->size())
    {
        ADD_FAILURE() << "the flight has no row " << row;
        return std::nan("");
    }
    return (*values)[row];
}

/// Whether @p flight has an event of @p type in its first branch.
[[nodiscard]] bool hasEvent(const FlightData& flight, FlightEvent::Type type)
{
    return flight.getBranch(0).getFirstEvent(type) != nullptr;
}

// ================================================================================== the texts

// The probe's PARAMETERS lines: the names (messages.properties:3243-3250) and the unit groups.
TEST(SimulationBasedParameter, HasOpenRocketsNamesAndUnits)
{
    EXPECT_EQ(QtRocket::MaximumAltitudeParameter().getName(), "Apogee altitude");
    EXPECT_EQ(QtRocket::MaximumAltitudeParameter().getNameKey(), "MaximumAltitudeParameter.name");
    EXPECT_EQ(QtRocket::MaximumAltitudeParameter().getUnitGroup(), UnitGroupId::DISTANCE);
    EXPECT_EQ(QtRocket::MaximumVelocityParameter().getName(), "Maximum velocity");
    EXPECT_EQ(QtRocket::MaximumVelocityParameter().getNameKey(), "MaximumVelocityParameter.name");
    EXPECT_EQ(QtRocket::MaximumVelocityParameter().getUnitGroup(), UnitGroupId::VELOCITY);
    EXPECT_EQ(QtRocket::MaximumAccelerationParameter().getName(), "Maximum acceleration");
    EXPECT_EQ(QtRocket::MaximumAccelerationParameter().getNameKey(),
              "MaximumAccelerationParameter.name");
    EXPECT_EQ(QtRocket::MaximumAccelerationParameter().getUnitGroup(), UnitGroupId::ACCELERATION);
    EXPECT_EQ(QtRocket::GroundHitVelocityParameter().getName(), "Ground hit speed");
    EXPECT_EQ(QtRocket::GroundHitVelocityParameter().getNameKey(),
              "GroundHitVelocityParameter.name");
    EXPECT_EQ(QtRocket::GroundHitVelocityParameter().getUnitGroup(), UnitGroupId::VELOCITY);
    EXPECT_EQ(QtRocket::LandingDistanceParameter().getName(), "Landing distance");
    EXPECT_EQ(QtRocket::LandingDistanceParameter().getNameKey(), "LandingDistanceParameter.name");
    EXPECT_EQ(QtRocket::LandingDistanceParameter().getUnitGroup(), UnitGroupId::DISTANCE);
    EXPECT_EQ(QtRocket::TotalFlightTimeParameter().getName(), "Total flight time");
    EXPECT_EQ(QtRocket::TotalFlightTimeParameter().getNameKey(), "TotalFlightTimeParameter.name");
    EXPECT_EQ(QtRocket::TotalFlightTimeParameter().getUnitGroup(), UnitGroupId::LONG_TIME);
    EXPECT_EQ(QtRocket::DeploymentVelocityParameter().getName(),
              "Velocity at parachute deployment");
    EXPECT_EQ(QtRocket::DeploymentVelocityParameter().getNameKey(),
              "DeploymentVelocityParameter.name");
    EXPECT_EQ(QtRocket::DeploymentVelocityParameter().getUnitGroup(), UnitGroupId::VELOCITY);
    EXPECT_EQ(QtRocket::DeploymentVelocityParameter().getNameSuffix(), "");
}

// Java's getSimulationListeners() of each parameter, new objects at every call (a listener
// belongs to one live run).
TEST(SimulationBasedParameter, GivesNewEndListenersForEveryFlight)
{
    const QtRocket::MaximumAltitudeParameter altitude;
    const auto                               first  = altitude.simulationListeners();
    const auto                               second = altitude.simulationListeners();
    ASSERT_EQ(first.size(), 1U);
    ASSERT_EQ(second.size(), 1U);
    EXPECT_NE(first.front(), second.front());
    EXPECT_NE(std::dynamic_pointer_cast<ApogeeEndListener>(first.front()), nullptr);
    EXPECT_EQ(QtRocket::MaximumVelocityParameter().simulationListeners().size(), 1U);
    EXPECT_EQ(QtRocket::MaximumAccelerationParameter().simulationListeners().size(), 1U);
    const auto deployment = QtRocket::DeploymentVelocityParameter().simulationListeners();
    ASSERT_EQ(deployment.size(), 1U);
    EXPECT_NE(std::dynamic_pointer_cast<RecoveryDeviceDeploymentEndListener>(deployment.front()),
              nullptr);
    EXPECT_TRUE(QtRocket::GroundHitVelocityParameter().simulationListeners().empty());
    EXPECT_TRUE(QtRocket::LandingDistanceParameter().simulationListeners().empty());
    EXPECT_TRUE(QtRocket::TotalFlightTimeParameter().simulationListeners().empty());
}

// ==================================================================== how a flight can end

TEST(SimulationBasedParameter, IsTheValueOfASuccessfulFlight)
{
    const AlphaFlight flight;
    const double      value =
        valueOrFailure(valueOf(FailingFlightParameter(FlightFailure::NONE), flight.simulation));
    EXPECT_GT(value, 1.0);
    // The simulation itself is not simulated: a SimulationRun flies a duplicate.
    EXPECT_EQ(flight.simulation.getSimulatedData(), nullptr);
}

// SimulationBasedParameter.java:270-272: "Calculation errors result in illegal value".
TEST(SimulationBasedParameter, IsNaNForAFailedCalculation)
{
    const Result<double> value = failingValue(FlightFailure::CALCULATION_WITH_BRANCH);
    ASSERT_TRUE(value.has_value());
    EXPECT_TRUE(std::isnan(*value));
}

// A SimulationCalculationException without a branch is QtRocket's where Java throws a
// BugException (decision D3), which fails Java's optimization: the run's Error.
TEST(SimulationBasedParameter, FailsForACalculationThatNamesNoBranch)
{
    const Result<double> value = failingValue(FlightFailure::CALCULATION_NO_BRANCH);
    ASSERT_FALSE(value.has_value());
    EXPECT_EQ(value.error().code, ErrorCode::SIMULATION_ABORTED);
    EXPECT_EQ(value.error().message, "the numbers went wrong");
}

// SimulationBasedParameter.java:276-279: "Other exceptions fail" (an OptimizationException).
TEST(SimulationBasedParameter, FailsForAnotherSimulationException)
{
    const Result<double> value = failingValue(FlightFailure::SIMULATION_EXCEPTION);
    ASSERT_FALSE(value.has_value());
    EXPECT_EQ(value.error().code, ErrorCode::SIMULATION_ABORTED);
    EXPECT_EQ(value.error().message, "the listener gave up");
}

// SimulationBasedParameter.java:273-275: "Simulation cancellation stops the optimization".
TEST(SimulationBasedParameter, IsCancelledByACancelledFlight)
{
    const Result<double> value = failingValue(FlightFailure::CANCELLATION);
    ASSERT_FALSE(value.has_value());
    EXPECT_EQ(value.error().code, ErrorCode::CANCELLED);
    EXPECT_EQ(value.error().message, "the listener cancelled the run");
}

// Java's InterruptListener: a stop requested before the flight cancels it.
TEST(SimulationBasedParameter, IsCancelledByAStop)
{
    const AlphaFlight flight;
    // Held through a pointer: request_stop() is a const member in libstdc++ only.
    const auto           source = std::make_shared<std::stop_source>();
    const Result<double> value  = FailingFlightParameter(FlightFailure::NONE)
                                      .computeValue(flight.simulation, source->get_token());
    EXPECT_TRUE(value.has_value());
    source->request_stop();
    const Result<double> stopped = FailingFlightParameter(FlightFailure::NONE)
                                       .computeValue(flight.simulation, source->get_token());
    ASSERT_FALSE(stopped.has_value());
    EXPECT_EQ(stopped.error().code, ErrorCode::CANCELLED);
}

// A BugError of the flight leaves computeValue() (Java's RuntimeException).
TEST(SimulationBasedParameter, RethrowsABugOfTheFlight)
{
    EXPECT_THROW(std::ignore = failingValue(FlightFailure::BUG), QtRocket::BugError);
}

TEST(SimulationBasedParameter, RefusesARunThatHasNotRun)
{
    const AlphaFlight   flight;
    const SimulationRun run(flight.simulation);
    EXPECT_THROW(std::ignore = FailingFlightParameter(FlightFailure::NONE).resultOf(run),
                 QtRocket::BugError);
}

// ============================================================= the parameters of a flight

// Ground hit speed, landing distance and total flight time: the last values of the whole flight
// (no listener of their own), the very flight a duplicate flies on its own.
TEST(SimulationBasedParameter, ReadsTheEndOfTheWholeFlight)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        QtRocket::Test::loadStableSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const std::shared_ptr<FlightData> whole = wholeFlight(*rocket->simulation);
    ASSERT_NE(whole, nullptr);
    const QtRocket::FlightDataBranch& branch = whole->getBranch(0);
    EXPECT_TRUE(hasEvent(*whole, FlightEvent::Type::GROUND_HIT));
    EXPECT_EQ(valueOrFailure(valueOf(QtRocket::GroundHitVelocityParameter(), *rocket->simulation)),
              branch.getLast(column(FlightDataTypeId::TYPE_VELOCITY_TOTAL)));
    EXPECT_EQ(valueOrFailure(valueOf(QtRocket::LandingDistanceParameter(), *rocket->simulation)),
              branch.getLast(column(FlightDataTypeId::TYPE_POSITION_XY)));
    EXPECT_EQ(valueOrFailure(valueOf(QtRocket::TotalFlightTimeParameter(), *rocket->simulation)),
              whole->getFlightTime());
}

// Apogee altitude, maximum velocity and maximum acceleration: flights that end at apogee
// (ApogeeEndListener), identical to the whole flight until then, so their maxima are the whole
// flight's (reached before apogee, in this flight).
TEST(SimulationBasedParameter, ReadsTheMaximaOfAFlightToApogee)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        QtRocket::Test::loadStableSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const std::shared_ptr<FlightData> whole = wholeFlight(*rocket->simulation);
    ASSERT_NE(whole, nullptr);
    const QtRocket::MaximumAltitudeParameter altitude;
    const std::shared_ptr<FlightData> toApogee = parameterFlight(altitude, *rocket->simulation);
    ASSERT_NE(toApogee, nullptr);
    EXPECT_TRUE(hasEvent(*toApogee, FlightEvent::Type::APOGEE));
    EXPECT_FALSE(hasEvent(*toApogee, FlightEvent::Type::GROUND_HIT));
    EXPECT_LT(toApogee->getFlightTime(), whole->getFlightTime());

    EXPECT_EQ(valueOrFailure(valueOf(altitude, *rocket->simulation)), whole->getMaxAltitude());
    EXPECT_EQ(valueOrFailure(valueOf(QtRocket::MaximumVelocityParameter(), *rocket->simulation)),
              whole->getMaxVelocity());
    EXPECT_EQ(
        valueOrFailure(valueOf(QtRocket::MaximumAccelerationParameter(), *rocket->simulation)),
        whole->getBranch(0).getMaximum(column(FlightDataTypeId::TYPE_ACCELERATION_TOTAL)));
}

// Velocity at parachute deployment: a flight that ends when the parachute deploys
// (RecoveryDeviceDeploymentEndListener), identical to the whole flight until then: its last total
// velocity, the whole flight's at that row. (Not FlightData's deployment velocity, which is that
// at the event's time: the flight ends a step later than the event, as Java's does.)
TEST(SimulationBasedParameter, ReadsTheVelocityOfAFlightToTheDeployment)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        QtRocket::Test::loadStableSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const std::shared_ptr<FlightData> whole = wholeFlight(*rocket->simulation);
    ASSERT_NE(whole, nullptr);
    const QtRocket::DeploymentVelocityParameter deployment;
    const std::shared_ptr<FlightData>           toDeployment =
        parameterFlight(deployment, *rocket->simulation);
    ASSERT_NE(toDeployment, nullptr);
    EXPECT_TRUE(hasEvent(*toDeployment, FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT));
    EXPECT_FALSE(hasEvent(*toDeployment, FlightEvent::Type::GROUND_HIT));
    EXPECT_LT(toDeployment->getFlightTime(), whole->getFlightTime());

    const std::size_t rows = toDeployment->getBranch(0).getLength();
    ASSERT_GT(rows, 0U);
    EXPECT_EQ(rowValue(*whole, FlightDataTypeId::TYPE_TIME, rows - 1),
              toDeployment->getFlightTime());
    EXPECT_EQ(valueOrFailure(valueOf(deployment, *rocket->simulation)),
              rowValue(*whole, FlightDataTypeId::TYPE_VELOCITY_TOTAL, rows - 1));
}

}  // namespace
