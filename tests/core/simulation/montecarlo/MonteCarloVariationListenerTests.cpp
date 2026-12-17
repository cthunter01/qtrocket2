// MonteCarloVariationListener, the sampled uncertainties applied to one trajectory (OpenRocket's
// core simulation/montecarlo/MonteCarloVariationListener.java). The suite
// MonteCarloVariationListener ports MonteCarloVariationListenerTest (5 tests; Java's Mockito
// statuses are TestStatus, a real status of the Estes Alpha III, whose event queue shows what the
// listener queued) and adds OpenRocket bug 158 and flights of the examples at the stable step (the
// chaotic-flight rule: 0.01 s, no turbulence), which compare QtRocket with itself. The suite
// MonteCarloVariationListenerThreading flies trajectories on a SimulationRunner's workers, as an
// analysis does (a threaded suite: QTROCKET_THREADED_SUITES).

#include "QtRocket/simulation/montecarlo/MonteCarloVariationListener.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/aero/AerodynamicForces.h"
#include "QtRocket/mass/RigidBody.h"
#include "QtRocket/models/AtmosphericConditions.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/EventQueue.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "simulation/FlightDifferences.h"
#include "simulation/SimulationRunnerSupport.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/montecarlo/MonteCarloTestSupport.h"

namespace
{

using QtRocket::AerodynamicForces;
using QtRocket::AtmosphericConditions;
using QtRocket::Coordinate;
using QtRocket::FlightData;
using QtRocket::FlightEvent;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloVariationListener;
using QtRocket::RigidBody;
using QtRocket::SimulationListener;
using QtRocket::Test::TestStatus;

constexpr double kEpsilon = 1.0e-12;

/// The variations of a sample, as Java's tests give them (an EnumMap).
using Variations = std::map<MonteCarloParameter, double>;

/// Java's listener(values): the listener of run 1, seed 42, with @p values.
[[nodiscard]] MonteCarloVariationListener listenerOf(const Variations& values)
{
    return MonteCarloVariationListener(MonteCarloSample(1, 42, values));
}

/// Java's forces(): every coefficient the listener scales set, the CP (1, 0, 0) with CNa 2.
[[nodiscard]] AerodynamicForces javaTestForces()
{
    AerodynamicForces forces;
    forces.setCP(Coordinate(1, 0, 0, 2));
    forces.setCDaxial(2);
    forces.setCD(2);
    forces.setPressureCD(2);
    forces.setBaseCD(2);
    forces.setFrictionCD(2);
    forces.setOverrideCD(2);
    forces.setCN(3);
    forces.setCm(4);
    forces.setCside(5);
    forces.setCyaw(6);
    forces.setPitchDampingMoment(7);
    forces.setYawDampingMoment(8);
    return forces;
}

/// @p value's content, or @p fallback after a failure when it is empty (Java's tests use the
/// value without a check: a null fails them with an exception).
template <class T>
[[nodiscard]] T presentOr(const std::optional<T>& value, T fallback)
{
    if (!value.has_value())
    {
        ADD_FAILURE() << "the listener changed nothing";
        return fallback;
    }
    return *value;
}

/// The mass data @p listener makes of @p massData.
[[nodiscard]] RigidBody variedMass(MonteCarloVariationListener& listener, const RigidBody& massData)
{
    TestStatus fixture;
    return presentOr(listener.postMassCalculation(fixture.status, massData),
                     RigidBody(Coordinate(), 0, 0, 0));
}

/// The forces @p listener makes of @p forces in @p status.
[[nodiscard]] AerodynamicForces variedForces(MonteCarloVariationListener& listener,
                                             QtRocket::SimulationStatus&  status,
                                             const AerodynamicForces&     forces)
{
    return presentOr(listener.postAerodynamicCalculation(status, forces), AerodynamicForces());
}

/// The events of @p status's queue, each "<type>@<time>" with the time as std::format prints it.
[[nodiscard]] std::vector<std::string> queuedEvents(const QtRocket::SimulationStatus& status)
{
    std::vector<std::string> events;
    for (const FlightEvent& event : status.getEventQueue())
    {
        events.push_back(std::format("{}@{}", QtRocket::name(event.getType()), event.getTime()));
    }
    return events;
}

// Port of MonteCarloVariationListenerTest.testMassAndCgVariationPreservePhysicalScaling.
TEST(MonteCarloVariationListener, MassAndCgVariationPreservePhysicalScaling)
{
    MonteCarloVariationListener listener = listenerOf(
        {{MonteCarloParameter::TOTAL_MASS, 0.10}, {MonteCarloParameter::CG_AXIAL, 0.01}});
    const RigidBody nominal(Coordinate(0.5, 0.02, 0.03, 2), 3, 4, 5);

    const RigidBody varied = variedMass(listener, nominal);
    EXPECT_NEAR(2.2, varied.getMass(), kEpsilon);
    EXPECT_NEAR(0.51, varied.getCM().x, kEpsilon);
    // Only the axial component is varied; no stepper reads a radial CG offset.
    EXPECT_NEAR(0.02, varied.getCM().y, kEpsilon);
    EXPECT_NEAR(0.03, varied.getCM().z, kEpsilon);
    EXPECT_NEAR(3.3, varied.getIxx(), kEpsilon);
    EXPECT_NEAR(4.4, varied.getIyy(), kEpsilon);
    EXPECT_NEAR(5.5, varied.getIzz(), kEpsilon);
}

// Port of MonteCarloVariationListenerTest.testAtmosphereAerodynamicsAndThrustAreScaled. Java's
// assertNotSame(nominal, varied) and assertSame(forces, variedForces) have no counterpart: the
// hooks take a constant reference and return a changed copy (SimulationComputationListener).
TEST(MonteCarloVariationListener, AtmosphereAerodynamicsAndThrustAreScaled)
{
    MonteCarloVariationListener listener = listenerOf({{MonteCarloParameter::AIR_DENSITY, 0.10},
                                                       {MonteCarloParameter::AXIAL_DRAG, 0.20},
                                                       {MonteCarloParameter::NORMAL_FORCE, -0.10},
                                                       {MonteCarloParameter::THRUST, 0.05}});
    TestStatus                  fixture;

    const AtmosphericConditions nominalAtmosphere(280, 90'000);
    const AtmosphericConditions variedAtmosphere = presentOr(
        listener.postAtmosphericModel(fixture.status, nominalAtmosphere), AtmosphericConditions());
    EXPECT_NEAR(90'000, nominalAtmosphere.getPressure(), kEpsilon);
    EXPECT_NEAR(nominalAtmosphere.getPressure() * 1.1, variedAtmosphere.getPressure(), kEpsilon);

    const AerodynamicForces forces = variedForces(listener, fixture.status, javaTestForces());
    EXPECT_NEAR(2.4, forces.getCDaxial(), kEpsilon);
    EXPECT_NEAR(2.7, forces.getCN(), kEpsilon);
    EXPECT_NEAR(3.6, forces.getCm(), kEpsilon);
    EXPECT_NEAR(1.8, forces.getCP().weight, kEpsilon);
    EXPECT_NEAR(105, listener.postSimpleThrustCalculation(fixture.status, 100), kEpsilon);
}

// Port of MonteCarloVariationListenerTest.testRecoveryDragAppliesOnlyAfterDeployment.
TEST(MonteCarloVariationListener, RecoveryDragAppliesOnlyAfterDeployment)
{
    MonteCarloVariationListener listener = listenerOf({{MonteCarloParameter::RECOVERY_DRAG, 0.25}});
    TestStatus                  fixture;
    EXPECT_FALSE(listener.postAerodynamicCalculation(fixture.status, javaTestForces()).has_value());

    fixture.status.getDeployedRecoveryDevices().add(fixture.alpha.chute);
    EXPECT_NEAR(2.5, variedForces(listener, fixture.status, javaTestForces()).getCDaxial(),
                kEpsilon);
}

// Port of MonteCarloVariationListenerTest.testNegativeDeploymentDelayCannotPrecedeTrigger. Java's
// mock captures the event the listener adds; here the status's queue holds it.
TEST(MonteCarloVariationListener, NegativeDeploymentDelayCannotPrecedeTrigger)
{
    MonteCarloVariationListener listener =
        listenerOf({{MonteCarloParameter::DEPLOYMENT_DELAY, -2.0}});
    TestStatus fixture;
    fixture.status.setSimulationTime(10.0);
    const FlightEvent event(FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT, 11.0,
                            fixture.alpha.chute);

    EXPECT_FALSE(listener.addFlightEvent(fixture.status, event));
    ASSERT_EQ(fixture.status.getEventQueue().size(), 1U);
    const FlightEvent* added = fixture.status.getEventQueue().peek();
    ASSERT_NE(added, nullptr);
    EXPECT_NEAR(10.001, added->getTime(), kEpsilon);
    EXPECT_EQ(added->getSource(), fixture.alpha.chute);
    EXPECT_EQ(added->getType(), FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT);
}

// Port of MonteCarloVariationListenerTest.testIgnitionOffsetSkipsTheInitialLaunchIgnition.
TEST(MonteCarloVariationListener, IgnitionOffsetSkipsTheInitialLaunchIgnition)
{
    MonteCarloVariationListener listener = listenerOf({{MonteCarloParameter::IGNITION_DELAY, 0.5}});

    // Before liftoff the event is the pad ignition; shifting it would only translate the whole
    // flight in time, so it must pass through untouched.
    TestStatus        onPad;
    const FlightEvent padIgnition(FlightEvent::Type::IGNITION, 0.0, nullptr);
    EXPECT_TRUE(listener.addFlightEvent(onPad.status, padIgnition));
    EXPECT_TRUE(onPad.status.getEventQueue().empty());

    // An air-start queued after liftoff is genuinely dispersive and must be shifted.
    TestStatus inFlight;
    inFlight.status.setLiftoff(true);
    inFlight.status.setSimulationTime(4.0);
    const FlightEvent airStart(FlightEvent::Type::IGNITION, 5.0, nullptr);
    EXPECT_FALSE(listener.addFlightEvent(inFlight.status, airStart));
    EXPECT_EQ(queuedEvents(inFlight.status), std::vector<std::string>{"IGNITION@5.5"});
}

// OpenRocket bug 158: the engine queues a launch-triggered ignition with a delay while it
// handles the LAUNCH event, before liftoff; Java's listener (status.isLiftoff() only) lets it pass
// unmoved and this test fails on that rule. QtRocket moves an ignition queued for a later time
// than now; the pad ignition at the launch time stays (the test above).
TEST(MonteCarloVariationListener, Bug158ALaunchTriggeredAirStartIsMovedBeforeLiftoff)
{
    MonteCarloVariationListener listener = listenerOf({{MonteCarloParameter::IGNITION_DELAY, 0.5}});
    TestStatus                  onPad;
    const FlightEvent           delayedIgnition(FlightEvent::Type::IGNITION, 1.0, nullptr);

    EXPECT_FALSE(onPad.status.isLiftoff());
    EXPECT_FALSE(listener.addFlightEvent(onPad.status, delayedIgnition));
    EXPECT_EQ(queuedEvents(onPad.status), std::vector<std::string>{"IGNITION@1.5"});

    // A negative offset cannot take it before now + 1 ms.
    MonteCarloVariationListener early = listenerOf({{MonteCarloParameter::IGNITION_DELAY, -3.0}});
    TestStatus                  again;
    EXPECT_FALSE(early.addFlightEvent(again.status, delayedIgnition));
    EXPECT_EQ(queuedEvents(again.status), std::vector<std::string>{"IGNITION@0.001"});
}

// The moved copy goes through the listeners again (status.addEvent()), this one included: its
// guard lets the copy pass unmoved, and the original is dropped. As a system listener it adds no
// "listeners affected the simulation" warning when it drops an event.
TEST(MonteCarloVariationListener, TheMovedCopyPassesThroughTheListenerOnce)
{
    TestStatus fixture;
    fixture.conditions->getSimulationListenerList().push_back(
        std::make_shared<MonteCarloVariationListener>(
            MonteCarloSample(1, 42, {{MonteCarloParameter::DEPLOYMENT_DELAY, 0.75}})));
    fixture.status.setLiftoff(true);
    fixture.status.setSimulationTime(4.0);

    fixture.status.addEvent(
        FlightEvent(FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT, 5.0, fixture.alpha.chute));
    EXPECT_EQ(queuedEvents(fixture.status),
              std::vector<std::string>{"RECOVERY_DEVICE_DEPLOYMENT@5.75"});
    EXPECT_TRUE(fixture.status.getWarnings()->empty());

    // Every other event passes.
    fixture.status.addEvent(FlightEvent(FlightEvent::Type::APOGEE, 4.5));
    EXPECT_EQ(fixture.status.getEventQueue().size(), 2U);
}

// A multiplier is never below 0.01, the thrust never negative, a value that is not finite stays,
// and a hook whose multiplier is 1 changes nothing.
TEST(MonteCarloVariationListener, MultipliersAreBoundedAndOnlyFiniteValuesScale)
{
    MonteCarloVariationListener listener =
        listenerOf({{MonteCarloParameter::THRUST, -1.5}, {MonteCarloParameter::AXIAL_DRAG, -2.0}});
    TestStatus fixture;
    EXPECT_EQ(MonteCarloVariationListener::kMinMultiplier, 0.01);
    EXPECT_EQ(listener.postSimpleThrustCalculation(fixture.status, 100), 100 * 0.01);
    EXPECT_EQ(listener.postSimpleThrustCalculation(fixture.status, -5), 0.0);

    AerodynamicForces forces = javaTestForces();
    forces.setCD(std::numeric_limits<double>::infinity());
    const AerodynamicForces varied = variedForces(listener, fixture.status, forces);
    EXPECT_EQ(varied.getCDaxial(), 2 * 0.01);
    EXPECT_EQ(varied.getCD(), std::numeric_limits<double>::infinity());
    EXPECT_EQ(varied.getCN(), 3.0);  // NORMAL_FORCE does not vary
    EXPECT_FALSE(
        listener.postAtmosphericModel(fixture.status, AtmosphericConditions()).has_value());
    EXPECT_FALSE(
        listener.postMassCalculation(fixture.status, RigidBody(Coordinate(), 1, 1, 1)).has_value());
}

// The nominal sample changes nothing: every hook says "no change", every event passes.
TEST(MonteCarloVariationListener, TheNominalSampleChangesNothing)
{
    MonteCarloVariationListener listener(MonteCarloSample::nominal(13579));
    TestStatus                  fixture;
    fixture.status.setLiftoff(true);
    fixture.status.getDeployedRecoveryDevices().add(fixture.alpha.chute);

    EXPECT_TRUE(listener.isSystemListener());
    EXPECT_FALSE(
        listener.postAtmosphericModel(fixture.status, AtmosphericConditions()).has_value());
    EXPECT_FALSE(
        listener.postMassCalculation(fixture.status, RigidBody(Coordinate(), 1, 1, 1)).has_value());
    EXPECT_FALSE(listener.postAerodynamicCalculation(fixture.status, javaTestForces()).has_value());
    EXPECT_TRUE(std::isnan(listener.postSimpleThrustCalculation(fixture.status, 100)));
    EXPECT_TRUE(listener.addFlightEvent(fixture.status,
                                        FlightEvent(FlightEvent::Type::IGNITION, 7.0, nullptr)));
    EXPECT_TRUE(listener.addFlightEvent(
        fixture.status,
        FlightEvent(FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT, 7.0, fixture.alpha.chute)));
    EXPECT_TRUE(fixture.status.getEventQueue().empty());
}

// A clone (what the engine runs most hooks on) applies the same variations.
TEST(MonteCarloVariationListener, AClonePlaysTheSameSample)
{
    const MonteCarloVariationListener listener = listenerOf(
        {{MonteCarloParameter::THRUST, 0.2}, {MonteCarloParameter::DEPLOYMENT_DELAY, 1.0}});
    const std::shared_ptr<SimulationListener> clone = listener.clone();
    auto* const copy = dynamic_cast<MonteCarloVariationListener*>(clone.get());
    ASSERT_NE(copy, nullptr);
    TestStatus fixture;
    EXPECT_EQ(copy->postSimpleThrustCalculation(fixture.status, 10), 10 * (1 + 0.2));
    EXPECT_FALSE(copy->addFlightEvent(
        fixture.status,
        FlightEvent(FlightEvent::Type::RECOVERY_DEVICE_DEPLOYMENT, 2.0, fixture.alpha.chute)));
    EXPECT_EQ(queuedEvents(fixture.status),
              std::vector<std::string>{"RECOVERY_DEVICE_DEPLOYMENT@3"});
}

/// The difference between the flight of @p source flown plainly and with the variation listener
/// of the nominal sample (no options applied): "" when they are the same flight to the last bit.
[[nodiscard]] std::string nominalListenerDifference(const QtRocket::Simulation& source)
{
    std::unique_ptr<QtRocket::Simulation> plain = source.duplicateForIndependentSimulation();
    const std::stop_source                neverStopped;
    const QtRocket::Result<void>          flew = plain->simulate(neverStopped.get_token());
    const QtRocket::Test::FlownTrajectory nominal =
        QtRocket::Test::flyTrajectory(source, MonteCarloSample::nominal(0), {}, false);
    if (!flew.has_value() || !nominal.outcome.has_value() || nominal.data() == nullptr ||
        plain->getSimulatedData() == nullptr)
    {
        return "a flight failed";
    }
    return QtRocket::Test::flightDifferences(*plain->getSimulatedData(), *nominal.data());
}

/// The maximum altitude and the ground hit velocity of a flight.
struct FlightSummary
{
    double maxAltitude;
    double groundHitVelocity;
};

/// The summary of @p data; NaN for both after a failure when there is no flight data (a helper,
/// not a dereference after an ASSERT in the TEST: GCC's -Wnull-dereference).
[[nodiscard]] FlightSummary flightSummaryOf(const FlightData* data)
{
    if (data == nullptr)
    {
        ADD_FAILURE() << "no flight data";
        constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
        return {.maxAltitude = kNaN, .groundHitVelocity = kNaN};
    }
    return {.maxAltitude       = data->getMaxAltitude(),
            .groundHitVelocity = data->getGroundHitVelocity()};
}

// 'A simple model rocket' #1 at 0.01 s without turbulence: the nominal listener leaves the flight
// as it is, to the last bit; a thrust 10 % higher flies higher, a recovery drag 50 % higher lands
// slower.
TEST(MonteCarloVariationListener, TheVariationsReachTheFlight)
{
    const QtRocket::Test::StableExampleSimulation example =
        QtRocket::Test::loadStableExampleSimulation("A simple model rocket.ork", 0);
    ASSERT_NE(example.simulation, nullptr);
    EXPECT_EQ(nominalListenerDifference(*example.simulation), "");

    const QtRocket::Test::FlownTrajectory nominal =
        QtRocket::Test::flyTrajectory(*example.simulation, MonteCarloSample::nominal(0));
    const QtRocket::Test::FlownTrajectory varied = QtRocket::Test::flyTrajectory(
        *example.simulation,
        MonteCarloSample(
            1, 0, {{MonteCarloParameter::THRUST, 0.1}, {MonteCarloParameter::RECOVERY_DRAG, 0.5}}));
    const FlightSummary nominalSummary = flightSummaryOf(nominal.data());
    const FlightSummary variedSummary  = flightSummaryOf(varied.data());
    EXPECT_GT(variedSummary.maxAltitude, nominalSummary.maxAltitude);
    EXPECT_LT(variedSummary.groundHitVelocity, nominalSummary.groundHitVelocity);
}

/// The time of each IGNITION event of the branches of @p data by the name of its source (the
/// motor mount).
[[nodiscard]] std::map<std::string, double> ignitionTimes(const FlightData* data)
{
    std::map<std::string, double> times;
    if (data == nullptr)
    {
        ADD_FAILURE() << "no flight data";
        return times;
    }
    for (std::size_t i = 0; i < data->getBranchCount(); ++i)
    {
        for (const FlightEvent& event : data->getBranch(i).getEvents())
        {
            if (event.getType() == FlightEvent::Type::IGNITION && event.getSource() != nullptr)
            {
                times.emplace(event.getSource()->getName(), event.getTime());
            }
        }
    }
    return times;
}

/// Ends a flight after its first step that ends at or after a time (a system listener): queues
/// SIMULATION_END straight into the event queue, as ApogeeEndListener does. For the flights that
/// only their first seconds matter to.
class EndAfter final : public QtRocket::CloneableSimulationListener<EndAfter>
{
public:
    explicit EndAfter(double endTime) : m_endTime(endTime) { }

    void postStep(QtRocket::SimulationStatus& status) override
    {
        if (!m_ended && status.getSimulationTime() >= m_endTime)
        {
            m_ended = true;
            status.getEventQueue().add(
                FlightEvent(FlightEvent::Type::SIMULATION_END, status.getSimulationTime()));
        }
    }

    [[nodiscard]] bool isSystemListener() const override { return true; }

private:
    double m_endTime;
    bool   m_ended{false};
};

/// The ignition times of @p simulation, flown for its first 2 s with the IGNITION_DELAY offset
/// @p offset.
[[nodiscard]] std::map<std::string, double> earlyIgnitions(const QtRocket::Simulation& simulation,
                                                           double                      offset)
{
    const std::vector<std::shared_ptr<SimulationListener>> twoSeconds{
        std::make_shared<EndAfter>(2.0)};
    const QtRocket::Test::FlownTrajectory trajectory = QtRocket::Test::flyTrajectory(
        simulation, MonteCarloSample(1, 7, {{MonteCarloParameter::IGNITION_DELAY, offset}}),
        twoSeconds);
    EXPECT_TRUE(trajectory.outcome.has_value());
    return ignitionTimes(trajectory.data());
}

// OpenRocket bug 158 in a flight: OpenRocket's own "Airstart timing" (the scouting's
// IgnitionProbe; the stable step, flown for 2 s). Its second simulation ignites the 38 mm air
// start 1 s after launch; with an IGNITION_DELAY of +0.5 s it ignites at 1.5 s (Java: still at
// 1 s, as without the offset), and the pad motor stays at 0. The first simulation's air start
// ignites at launch, so it stays.
TEST(MonteCarloVariationListener, Bug158IgnitionTimingMovesTheAirStartOfAirstartTiming)
{
    const QtRocket::Test::StableExampleSimulation example =
        QtRocket::Test::loadStableExampleSimulation("Airstart timing.ork", 1);
    ASSERT_NE(example.simulation, nullptr);
    const std::shared_ptr<QtRocket::Simulation> atLaunch = example.document->getSimulation(0);
    QtRocket::Test::setStableOptions(*atLaunch);

    const std::map<std::string, double> expectedWithoutOffset{{"38mm airstart", 1.0},
                                                              {"54mm center", 0.0}};
    const std::map<std::string, double> expectedWithOffset{{"38mm airstart", 1.5},
                                                           {"54mm center", 0.0}};
    const std::map<std::string, double> expectedAtLaunch{{"38mm airstart", 0.0},
                                                         {"54mm center", 0.0}};
    EXPECT_EQ(earlyIgnitions(*example.simulation, 0.0), expectedWithoutOffset);
    EXPECT_EQ(earlyIgnitions(*example.simulation, 0.5), expectedWithOffset);
    EXPECT_EQ(earlyIgnitions(*atLaunch, 0.5), expectedAtLaunch);
}

/// What differs between the trajectory @p sample of @p source flown on the test's thread and
/// @p run, which flew it on a worker: their flights to the last bit, and their results' landing
/// points; "" when they are the same.
[[nodiscard]] std::string workerDifference(const QtRocket::Simulation&    source,
                                           const MonteCarloSample&        sample,
                                           const QtRocket::SimulationRun& run)
{
    const QtRocket::Test::FlownTrajectory serial = QtRocket::Test::flyTrajectory(source, sample);
    const FlightData* const               workerData = run.getDuplicate().getSimulatedData().get();
    if (serial.data() == nullptr || workerData == nullptr ||
        run.getOutcome() != QtRocket::SimulationRun::Outcome::SUCCEEDED)
    {
        return "a trajectory did not fly";
    }
    const QtRocket::MonteCarloRunResult workerResult =
        QtRocket::MonteCarloTrajectory::extractRunResult(sample, workerData, std::nullopt);
    if (workerResult.landingPoints() != serial.result().landingPoints())
    {
        return "the landing points differ";
    }
    return QtRocket::Test::flightDifferences(*serial.data(), *workerData);
}

/// Flies @p samples of @p source as an analysis submits its trajectories: each a SimulationRun
/// with its sampled options and a fresh variation listener, on a runner of two threads, polled
/// on the test's thread until every one ended. The differences of each from the same trajectory
/// flown on the test's thread (workerDifference()), in order.
[[nodiscard]] std::vector<std::string> trajectoriesOnWorkers(
    const QtRocket::Simulation& source, const std::vector<MonteCarloSample>& samples)
{
    QtRocket::SimulationRunner                            runner(2);
    std::vector<std::shared_ptr<QtRocket::SimulationRun>> runs;
    for (const MonteCarloSample& sample : samples)
    {
        auto run = std::make_shared<QtRocket::SimulationRun>(source);
        QtRocket::MonteCarloTrajectory::applySampledOptions(run->getDuplicate().getOptions(),
                                                            sample);
        static_cast<void>(runner.submit(run, {}, nullptr,
                                        {std::make_shared<MonteCarloVariationListener>(sample)}));
        runs.push_back(std::move(run));
    }
    QtRocket::Test::RunnerPoller poller(runner);
    std::vector<std::string>     differences;
    if (!poller.pollUntilIdle())
    {
        return differences;
    }
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        differences.push_back(workerDifference(source, samples.at(i), *runs.at(i)));
    }
    return differences;
}

// Two trajectories of 'A simple model rocket' #1 at the stable step, each a SimulationRun with
// its sampled options and a fresh listener on a runner of two threads (as an analysis submits
// them), give exactly the flights the same trajectories give on the test's thread.
TEST(MonteCarloVariationListenerThreading, TrajectoriesOnWorkersAreTheSerialOnes)
{
    const QtRocket::Test::StableExampleSimulation example =
        QtRocket::Test::loadStableExampleSimulation("A simple model rocket.ork", 0);
    ASSERT_NE(example.simulation, nullptr);
    const std::vector<MonteCarloSample> samples{
        MonteCarloSample(1, 11,
                         {{MonteCarloParameter::THRUST, 0.05},
                          {MonteCarloParameter::CG_AXIAL, 0.003},
                          {MonteCarloParameter::DEPLOYMENT_DELAY, 0.3},
                          {MonteCarloParameter::WIND_SPEED, 0.5}}),
        MonteCarloSample(2, -12,
                         {{MonteCarloParameter::AXIAL_DRAG, -0.1},
                          {MonteCarloParameter::AIR_DENSITY, 0.02},
                          {MonteCarloParameter::LAUNCH_GUIDE_ANGLE, 0.02},
                          {MonteCarloParameter::RECOVERY_DRAG, 0.15}})};

    EXPECT_EQ(trajectoriesOnWorkers(*example.simulation, samples),
              std::vector<std::string>(2, std::string()));
}

}  // namespace
