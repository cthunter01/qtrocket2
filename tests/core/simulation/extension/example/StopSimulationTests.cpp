#include "QtRocket/simulation/extension/example/StopSimulation.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/EventQueue.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/StopSimulationProvider.h"
#include "QtRocket/simulation/listeners/SimulationEventListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/Signal.h"
#include "goldens/GoldenStableSimulations.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/extension/CapturingExtensionOutput.h"
#include "simulation/extension/example/StableExtensionFlight.h"

namespace
{

using QtRocket::Config;
using QtRocket::FlightEvent;
using QtRocket::SimulationConditions;
using QtRocket::SimulationEventListener;
using QtRocket::SimulationExtension;
using QtRocket::SimulationExtensionOutput;
using QtRocket::SimulationListener;
using QtRocket::StopSimulation;
using QtRocket::StopSimulationProvider;
using QtRocket::Test::CapturingExtensionOutput;
using QtRocket::Test::flyStableSimpleRocket;
using QtRocket::Test::kStableSummaryRelative;
using QtRocket::Test::kStableTimeAbsolute;
using QtRocket::Test::StableExtensionFlight;
using QtRocket::Test::TestStatus;

// OpenRocket has no test of StopSimulation. The expectations here are the Java source's
// (StopSimulation.java, StopSimulationProvider.java), the provider and its extension as the M7
// extensions scout's probe printed them (handoff/m7-scout/evidence/m7-scout-extensions/evidence/
// java-gui-transcript.txt, "== providers"), and for the flights the output of OpenRocket's
// compiled core on the first simulation of "A simple model rocket" at the stable step (the scout's
// java-simulations-transcript.txt, its section "A simple model rocket #1 with each extension",
// and run 2's probe S1FlightProbe, which printed the same flights with their times in full).

static_assert(std::is_final_v<StopSimulation>);
static_assert(!std::is_copy_assignable_v<StopSimulation>);

/// Counts the emissions of a signal while it lives.
class ChangeCounter
{
public:
    explicit ChangeCounter(QtRocket::Signal<>& signal)
      : m_connection(signal.connect([this] { ++m_count; }))
    {
    }

    [[nodiscard]] int count() const noexcept { return m_count; }

private:
    mutable int                          m_count{0};
    QtRocket::Signal<>::ScopedConnection m_connection;
};

// ------------------------------------------------------------------------- the extension

TEST(StopSimulation, HasOpenRocketsIdNameAndDescription)
{
    const StopSimulation stop(SimulationExtensionOutput::quiet());
    EXPECT_EQ(StopSimulation::kId,
              "info.openrocket.core.simulation.extension.example.StopSimulation");
    EXPECT_EQ(stop.getId(), StopSimulation::kId);
    EXPECT_EQ(stop.getName(), "Stop Simulation");
    // Verbatim, OpenRocket's typo included.
    EXPECT_EQ(stop.getDescription(),
              "Stop simulafter at a configurable simulation time or step count");
    EXPECT_FALSE(stop.isMonteCarloSafe());
    EXPECT_TRUE(stop.getFlightDataTypes().empty());
    EXPECT_TRUE(stop.getInputNumbers().empty());
}

TEST(StopSimulation, HasJavasDefaults)
{
    const StopSimulation stop(SimulationExtensionOutput::quiet());
    EXPECT_TRUE(stop.getConfig().keySet().empty());
    EXPECT_EQ(stop.getReportRate(), 500);
    EXPECT_EQ(stop.getStopStep(), 5000);
    EXPECT_EQ(stop.getStopTime(), 10);
}

// Java's setters fire no event; QtRocket's emit changed() for the configurator's bindings (a
// deviation, see the class comment).
TEST(StopSimulation, EverySetterStoresItsKeyAndAnnouncesTheChange)
{
    StopSimulation      stop(SimulationExtensionOutput::quiet());
    const ChangeCounter events(stop.changed());

    stop.setReportRate(50);
    stop.setStopStep(2000);
    stop.setStopTime(3);
    EXPECT_EQ(events.count(), 3);
    EXPECT_EQ(stop.getReportRate(), 50);
    EXPECT_EQ(stop.getStopStep(), 2000);
    EXPECT_EQ(stop.getStopTime(), 3);

    // The keys a .ork file holds, with Java's type: three Integers.
    const Config config = stop.getConfig();
    EXPECT_EQ(config.keySet(), (std::vector<std::string>{"reportRate", "stopStep", "stopTime"}));
    EXPECT_TRUE(config.get("reportRate") == Config::Value{50});
    EXPECT_TRUE(config.get("stopStep") == Config::Value{2000});
    EXPECT_TRUE(config.get("stopTime") == Config::Value{3});

    // A setter announces also a value that is the stored one.
    stop.setStopTime(3);
    EXPECT_EQ(events.count(), 4);
}

// What the .ork reader does: setConfig() with the entries of the file (SingleSimulationHandler's
// case r3 has <entry key="stopTime" type="number">3.5</entry>, a Double). Java's getInt() is
// Number.intValue(): a Double is cut to an integer.
TEST(StopSimulation, ReadsItsSettingsFromAConfiguration)
{
    Config config;
    config.put("reportRate", std::int64_t{50});  // a Long
    config.put("stopStep", 2000.9);              // a Double
    config.put("stopTime", 3.5);
    StopSimulation stop(SimulationExtensionOutput::quiet());
    stop.setConfig(config);
    EXPECT_EQ(stop.getReportRate(), 50);
    EXPECT_EQ(stop.getStopStep(), 2000);
    EXPECT_EQ(stop.getStopTime(), 3);

    // An entry that is no number is the default.
    Config texts;
    texts.put("reportRate", "often");
    texts.put("stopStep", true);
    stop.setConfig(texts);
    EXPECT_EQ(stop.getReportRate(), 500);
    EXPECT_EQ(stop.getStopStep(), 5000);
    EXPECT_EQ(stop.getStopTime(), 10);
    EXPECT_TRUE(stop.getConfig().sameEntries(texts));
}

TEST(StopSimulation, CloneCopiesTheConfigurationAndTheOutput)
{
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setStopTime(3);
    const ChangeCounter events(stop.changed());

    const std::unique_ptr<SimulationExtension> copy  = stop.clone();
    auto*                                      clone = dynamic_cast<StopSimulation*>(copy.get());
    ASSERT_NE(clone, nullptr);
    EXPECT_EQ(clone->getId(), StopSimulation::kId);
    EXPECT_TRUE(clone->getConfig().sameEntries(stop.getConfig()));

    clone->setStopTime(1);
    EXPECT_EQ(stop.getStopTime(), 3);
    EXPECT_EQ(events.count(), 0);

    // The clone prints where the original prints.
    clone->getOutput().printLine("from the clone");
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{"from the clone"}));
}

TEST(StopSimulationProvider, MakesStopSimulationsUnderOpenRocketsMenuName)
{
    const CapturingExtensionOutput captured;
    const StopSimulationProvider   provider(captured.output());
    EXPECT_EQ(provider.getIds(), (std::vector<std::string>{std::string(StopSimulation::kId)}));
    EXPECT_EQ(provider.getName(StopSimulation::kId),
              (std::vector<std::string>{"Simulation Conditions", "Stop Simulation"}));
    EXPECT_EQ(provider.getName("something.Else"), std::nullopt);

    const std::unique_ptr<SimulationExtension> made = provider.getInstance(StopSimulation::kId);
    const auto* const                          stop = dynamic_cast<StopSimulation*>(made.get());
    ASSERT_NE(stop, nullptr);
    EXPECT_TRUE(made->getConfig().keySet().empty());
    // A new instance every time, each printing to the provider's output.
    EXPECT_NE(provider.getInstance(StopSimulation::kId), made);
    stop->getOutput().printLine("from the provider's extension");
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{"from the provider's extension"}));
}

// --------------------------------------------------------------------------- the listener

/// The listener of a StopSimulation on a hand-made status of the Estes Alpha III, driven as the
/// engine drives it.
struct Hooked
{
    TestStatus                          s;
    std::shared_ptr<SimulationListener> listener;

    explicit Hooked(StopSimulation& extension) : listener(listenerOf(s, extension)) { }

    /// Initialises @p extension with the conditions of @p status and returns the listener that
    /// added.
    [[nodiscard]] static std::shared_ptr<SimulationListener> listenerOf(TestStatus&     status,
                                                                        StopSimulation& extension)
    {
        extension.initialize(*status.conditions);
        return status.conditions->getSimulationListenerList().back();
    }

    /// The LAUNCH event handled at time 0; whether the listener lets it be handled.
    [[nodiscard]] bool launch()
    {
        auto* const events = dynamic_cast<SimulationEventListener*>(listener.get());
        if (events == nullptr)
        {
            ADD_FAILURE() << "the listener is no event listener";
            return false;
        }
        return events->handleFlightEvent(s.status, FlightEvent(FlightEvent::Type::LAUNCH, 0.0));
    }

    /// One step that ends at the simulation time @p time, and the hook after it.
    void step(double time)
    {
        s.status.setSimulationTime(time);
        listener->postStep(s.status);
    }

    /// The times of the SIMULATION_END events in the queue of the status, in its array order.
    [[nodiscard]] std::vector<double> endsQueued() const
    {
        std::vector<double> times;
        for (const FlightEvent& event : s.status.getEventQueue())
        {
            if (event.getType() == FlightEvent::Type::SIMULATION_END)
            {
                times.push_back(event.getTime());
            }
        }
        return times;
    }
};

/// @p lines with the wall-clock timings of the report lines ("took <n> us/step (avg. <n>
/// us/step)", which are not deterministic) replaced by "took <t>", as the scout's probe masked
/// them. A report line whose timings are not of that shape keeps them, so that it fails.
[[nodiscard]] std::vector<std::string> masked(const std::vector<std::string>& lines)
{
    const auto isInteger = [](std::string_view text) {
        if (text.starts_with('-'))
        {
            text.remove_prefix(1);
        }
        return !text.empty() && text.find_first_not_of("0123456789") == std::string_view::npos;
    };
    std::vector<std::string> result;
    for (const std::string& line : lines)
    {
        constexpr std::string_view kTook    = ", took ";
        constexpr std::string_view kAverage = " us/step (avg. ";
        constexpr std::string_view kEnd     = " us/step)";
        const std::size_t          took     = line.find(kTook);
        const std::size_t          average  = line.find(kAverage);
        const std::string_view     view(line);
        if (took != std::string::npos && average != std::string::npos && average > took &&
            view.ends_with(kEnd) &&
            isInteger(view.substr(took + kTook.size(), average - took - kTook.size())) &&
            isInteger(view.substr(average + kAverage.size(),
                                  view.size() - kEnd.size() - average - kAverage.size())))
        {
            result.push_back(line.substr(0, took) + ", took <t>");
        }
        else
        {
            result.push_back(line);
        }
    }
    return result;
}

TEST(StopSimulationListener, IsAUserListenerThatInitializeAdds)
{
    StopSimulation       stop(SimulationExtensionOutput::quiet());
    SimulationConditions conditions;
    stop.initialize(conditions);
    ASSERT_EQ(conditions.getSimulationListenerList().size(), 1U);
    EXPECT_FALSE(conditions.getSimulationListenerList()[0]->isSystemListener());

    // Every initialize() adds a listener of its own.
    stop.initialize(conditions);
    ASSERT_EQ(conditions.getSimulationListenerList().size(), 2U);
    EXPECT_NE(conditions.getSimulationListenerList()[0], conditions.getSimulationListenerList()[1]);
}

// The LAUNCH event starts the report; every reportRate-th step reports; the step that reaches
// the stop step prints the stop and queues SIMULATION_END at its time, as do the steps after it.
TEST(StopSimulationListener, ReportsEveryReportRateStepsAndStopsAtTheStopStep)
{
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setReportRate(2);
    stop.setStopStep(5);
    stop.setStopTime(1000);
    Hooked hooked(stop);
    ASSERT_TRUE(hooked.s.status.getEventQueue().empty());

    EXPECT_TRUE(hooked.launch());
    hooked.step(0.1);
    hooked.step(0.2);
    hooked.step(0.3);
    hooked.step(0.4);
    EXPECT_TRUE(hooked.endsQueued().empty());
    hooked.step(0.5);
    EXPECT_EQ(hooked.endsQueued(), (std::vector<double>{0.5}));
    hooked.step(0.6);
    EXPECT_EQ(hooked.endsQueued(), (std::vector<double>{0.5, 0.6}));
    EXPECT_EQ(masked(captured.lines()), (std::vector<std::string>{
                                            "Simulation starting.",
                                            "Step    2, time=0.200, took <t>",
                                            "Step    4, time=0.400, took <t>",
                                            "Stopping simulation, step=5 time=0.500",
                                            "Step    6, time=0.600, took <t>",
                                            "Stopping simulation, step=6 time=0.600",
                                        }));
    // Other events are handled and print nothing.
    auto* const events = dynamic_cast<SimulationEventListener*>(hooked.listener.get());
    ASSERT_NE(events, nullptr);
    EXPECT_TRUE(
        events->handleFlightEvent(hooked.s.status, FlightEvent(FlightEvent::Type::APOGEE, 0.7)));
    EXPECT_EQ(captured.lines().size(), 6U);
}

// The stop time is reached when the simulation time is at least the stop time (an integer).
TEST(StopSimulationListener, StopsAtTheFirstStepThatReachesTheStopTime)
{
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setStopTime(1);
    Hooked hooked(stop);
    hooked.step(0.5);
    hooked.step(0.9999999999999999);
    EXPECT_TRUE(hooked.endsQueued().empty());
    hooked.step(1.0);
    EXPECT_EQ(hooked.endsQueued(), (std::vector<double>{1.0}));
    // No LAUNCH: no "Simulation starting.".
    EXPECT_EQ(captured.lines(),
              (std::vector<std::string>{"Stopping simulation, step=3 time=1.000"}));

    // A stop time of 0 stops at the first step; one below never lets a step pass either.
    const CapturingExtensionOutput atOnce;
    StopSimulation                 zero(atOnce.output());
    zero.setStopTime(0);
    Hooked first(zero);
    first.step(0.002);
    EXPECT_EQ(first.endsQueued(), (std::vector<double>{0.002}));
    EXPECT_EQ(atOnce.lines(), (std::vector<std::string>{"Stopping simulation, step=1 time=0.002"}));
}

/// Expects the listener of a StopSimulation with the report rate @p reportRate and the stop step
/// 4 to print the start and the stop, and nothing between, over four steps, and to stop at the
/// fourth.
void expectNoReportWithTheRate(int reportRate)
{
    SCOPED_TRACE(std::format("report rate {}", reportRate));
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setReportRate(reportRate);
    stop.setStopStep(4);
    Hooked hooked(stop);
    EXPECT_TRUE(hooked.launch());
    hooked.step(0.1);
    hooked.step(0.2);
    hooked.step(0.3);
    hooked.step(0.4);
    EXPECT_EQ(hooked.endsQueued(), (std::vector<double>{0.4}));
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{
                                    "Simulation starting.",
                                    "Stopping simulation, step=4 time=0.400",
                                }));
}

// OpenRocket bug 138: Java computes step % reportRate after every step, so a report rate of 0
// ends its run with an ArithmeticException at the first step, and a negative one reports every
// |rate| steps with a negative time per step. Here a report rate of 0 or below never reports, and
// the listener goes on counting and stops where it should.
TEST(StopSimulationListener, Bug138AReportRateOfZeroOrBelowNeverReports)
{
    expectNoReportWithTheRate(0);
    expectNoReportWithTheRate(-1);
    expectNoReportWithTheRate(-2);
    // And a rate of 1 reports after every step.
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setReportRate(1);
    stop.setStopStep(2);
    Hooked hooked(stop);
    hooked.step(0.1);
    hooked.step(0.2);
    EXPECT_EQ(masked(captured.lines()), (std::vector<std::string>{
                                            "Step    1, time=0.100, took <t>",
                                            "Step    2, time=0.200, took <t>",
                                            "Stopping simulation, step=2 time=0.200",
                                        }));
}

// The settings are taken when initialize() makes the listener (see the class comment).
TEST(StopSimulationListener, KeepsTheSettingsItWasMadeWith)
{
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setStopStep(2);
    Hooked hooked(stop);
    stop.setStopStep(1);
    hooked.step(0.1);
    EXPECT_TRUE(hooked.endsQueued().empty());
    hooked.step(0.2);
    EXPECT_EQ(hooked.endsQueued(), (std::vector<double>{0.2}));
}

// The step count is a value of each clone (Java: a primitive field of the listener, which
// Object.clone() copies): a clone counts on from the count it was made with, and the original
// does not hear the clone's steps.
TEST(StopSimulationListener, ACloneCountsOnFromTheCountItWasMadeWith)
{
    const CapturingExtensionOutput captured;
    StopSimulation                 stop(captured.output());
    stop.setStopStep(4);
    Hooked hooked(stop);
    hooked.step(0.1);
    hooked.step(0.2);
    const std::shared_ptr<SimulationListener> clone = hooked.listener->clone();
    clone->postStep(hooked.s.status);
    EXPECT_TRUE(hooked.endsQueued().empty());
    clone->postStep(hooked.s.status);
    EXPECT_EQ(hooked.endsQueued().size(), 1U);
    hooked.step(0.3);
    EXPECT_EQ(hooked.endsQueued().size(), 1U);
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{
                                    "Stopping simulation, step=4 time=0.200",
                                }));
}

// ---------------------------------------------------------------------------
// the flights

/// One event of a flight: the name of its type and its time.
struct EventAt
{
    std::string_view type;
    double           time;
};

/// What a flight of "A simple model rocket" #1 with a StopSimulation gave in
/// OpenRocket.
struct StopFlight
{
    int         reportRate{500};
    int         stopStep{5000};
    int         stopTime{10};
    std::size_t rows{0};
    double      lastTime{0.0};
    double      maxAltitude{0.0};
    /// The events of the sustainer's branch, in order.
    std::vector<EventAt> events;
    /// What the listener printed, the timings masked.
    std::vector<std::string> lines;
};

/// Whether @p actual is @p expected within @p tolerance.
[[nodiscard]] ::testing::AssertionResult within(double expected, double actual, double tolerance)
{
    if (std::abs(expected - actual) <= tolerance)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << std::format("{} is not {} within {}", actual, expected, tolerance);
}

/// Whether the events of @p branch are @p expected: the same types in the same
/// order, each at its time within kStableTimeAbsolute.
[[nodiscard]] ::testing::AssertionResult hasEvents(const QtRocket::FlightDataBranch& branch,
                                                   const std::vector<EventAt>&       expected)
{
    const std::vector<FlightEvent>& events = branch.getEvents();
    std::string                     actual;
    for (const FlightEvent& event : events)
    {
        actual += std::format(" {}@{}", QtRocket::name(event.getType()), event.getTime());
    }
    if (events.size() != expected.size())
    {
        return ::testing::AssertionFailure() << "events:" << actual;
    }
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        if (QtRocket::name(events[i].getType()) != expected[i].type ||
            !within(expected[i].time, events[i].getTime(), kStableTimeAbsolute))
        {
            return ::testing::AssertionFailure() << "event " << i << " differs; events:" << actual;
        }
    }
    return ::testing::AssertionSuccess();
}

/// What differs between @p flight and OpenRocket's flight @p expected, one line
/// each: the number of branches (one), the rows, the flight time (that of the
/// last row), the maximum altitude, the events, and the warnings (none: adding
/// SIMULATION_END to the queue is nothing the engine warns of, as in
/// OpenRocket). "" when nothing differs.
[[nodiscard]] std::string stopFlightDifferences(const StableExtensionFlight& flight,
                                                const StopFlight&            expected)
{
    if (!flight.flew)
    {
        return "the flight failed: " + flight.error;
    }
    const QtRocket::FlightData*       data   = flight.data();
    const QtRocket::FlightDataBranch* branch = flight.sustainer();
    if (data == nullptr || branch == nullptr)
    {
        return "no flight data";
    }
    std::string differences;
    if (data->getBranchCount() != 1)
    {
        differences += std::format("{} branches\n", data->getBranchCount());
    }
    if (branch->getLength() != expected.rows)
    {
        differences += std::format("{} rows, not {}\n", branch->getLength(), expected.rows);
    }
    if (const ::testing::AssertionResult time =
            within(expected.lastTime, data->getFlightTime(), kStableTimeAbsolute);
        !time)
    {
        differences += std::format("flight time: {}\n", time.message());
    }
    if (const ::testing::AssertionResult altitude =
            within(expected.maxAltitude, data->getMaxAltitude(),
                   (kStableSummaryRelative * expected.maxAltitude) + 1e-9);
        !altitude)
    {
        differences += std::format("maximum altitude: {}\n", altitude.message());
    }
    if (const ::testing::AssertionResult events = hasEvents(*branch, expected.events); !events)
    {
        differences += std::format("{}\n", events.message());
    }
    if (!data->getWarningSet().empty())
    {
        differences += std::format("{} warnings\n", data->getWarningSet().size());
    }
    return differences;
}

/// Flies @p expected's StopSimulation and compares the flight with
/// OpenRocket's.
void expectStopFlight(const StopFlight& expected)
{
    SCOPED_TRACE(std::format("reportRate={} stopStep={} stopTime={}", expected.reportRate,
                             expected.stopStep, expected.stopTime));
    const CapturingExtensionOutput captured;
    const auto                     stop = std::make_shared<StopSimulation>(captured.output());
    stop->setReportRate(expected.reportRate);
    stop->setStopStep(expected.stopStep);
    stop->setStopTime(expected.stopTime);
    EXPECT_EQ(stopFlightDifferences(flyStableSimpleRocket({stop}), expected), "");
    EXPECT_EQ(masked(captured.lines()), expected.lines);
}

/// The events of OpenRocket's flights up to the burnout, and @p after.
[[nodiscard]] std::vector<EventAt> eventsToBurnoutAnd(const std::vector<EventAt>& after)
{
    std::vector<EventAt> events{{.type = "LAUNCH", .time = 0.0},
                                {.type = "IGNITION", .time = 0.0},
                                {.type = "LIFTOFF", .time = 0.10400000000000002},
                                {.type = "LAUNCHROD", .time = 0.246},
                                {.type = "BURNOUT", .time = 0.73}};
    events.insert(events.end(), after.begin(), after.end());
    return events;
}

/// The events of OpenRocket's flights that are stopped at 10 s on the way down.
[[nodiscard]] std::vector<EventAt> eventsToTheStopAtTenSeconds()
{
    return eventsToBurnoutAnd({{.type = "APOGEE", .time = 3.507153193701128},
                               {.type = "EJECTION_CHARGE", .time = 3.73},
                               {.type = "RECOVERY_DEVICE_DEPLOYMENT", .time = 3.731},
                               {.type = "SIMULATION_END", .time = 10.030316630050041}});
}

// The probes' flights: the defaults stop at the stop time on the way down under
// the parachute (no GROUND_HIT), a stop time of 3 s before the apogee, a stop
// step of 100 on the launch rod, and a stop time of 0 after the first step. The
// data end with the row the stopping step started from. A report rate of 50
// reports at every 50th step until the stop.
TEST(StopSimulationFlight, StopsWhereOpenRocketStops)
{
    expectStopFlight({.rows        = 547,
                      .lastTime    = 9.817817329159622,
                      .maxAltitude = 50.48279814900187,
                      .events      = eventsToTheStopAtTenSeconds(),
                      .lines       = {"Simulation starting.", "Step  500, time=3.577, took <t>",
                                      "Stopping simulation, step=547 time=10.030"}});
    expectStopFlight(
        {.stopTime    = 3,
         .rows        = 443,
         .lastTime    = 2.997153193701139,
         .maxAltitude = 49.43861003457075,
         .events      = eventsToBurnoutAnd({{.type = "SIMULATION_END", .time = 3.007153193701139}}),
         .lines       = {"Simulation starting.", "Stopping simulation, step=443 time=3.007"}});
    expectStopFlight(
        {.stopStep    = 100,
         .stopTime    = 1000,
         .rows        = 100,
         .lastTime    = 0.194,
         .maxAltitude = 0.38512528885629854,
         .events      = {{.type = "LAUNCH", .time = 0.0},
                         {.type = "IGNITION", .time = 0.0},
                         {.type = "LIFTOFF", .time = 0.10400000000000002},
                         {.type = "SIMULATION_END", .time = 0.196}},
         .lines       = {"Simulation starting.", "Stopping simulation, step=100 time=0.196"}});
    expectStopFlight({.stopTime    = 0,
                      .rows        = 1,
                      .lastTime    = 0.0,
                      .maxAltitude = 0.0,
                      .events      = {{.type = "LAUNCH", .time = 0.0},
                                      {.type = "IGNITION", .time = 0.0},
                                      {.type = "SIMULATION_END", .time = 0.002}},
                      .lines = {"Simulation starting.", "Stopping simulation, step=1 time=0.002"}});
    expectStopFlight(
        {.reportRate  = 50,
         .rows        = 547,
         .lastTime    = 9.817817329159622,
         .maxAltitude = 50.48279814900187,
         .events      = eventsToTheStopAtTenSeconds(),
         .lines       = {"Simulation starting.", "Step   50, time=0.098, took <t>",
                         "Step  100, time=0.196, took <t>", "Step  150, time=0.385, took <t>",
                         "Step  200, time=0.678, took <t>", "Step  250, time=1.077, took <t>",
                         "Step  300, time=1.577, took <t>", "Step  350, time=2.077, took <t>",
                         "Step  400, time=2.577, took <t>", "Step  450, time=3.077, took <t>",
                         "Step  500, time=3.577, took <t>",
                         "Stopping simulation, step=547 time=10.030"}});
}

// OpenRocket bug 138 in a flight: with a report rate of 0, OpenRocket's run
// ends at the first step with an ArithmeticException (the scout's probe:
// "EXCEPTION java.lang.ArithmeticException: / by zero", one row, no
// SIMULATION_END); here it flies as with the default rate, without the report.
// A negative rate, which OpenRocket reports with (every 100 steps for -100,
// with a negative time per step: run 2's probe), reports nothing either.
TEST(StopSimulationFlight, Bug138AReportRateOfZeroOrBelowFliesWithoutReporting)
{
    for (const int reportRate : {0, -100})
    {
        expectStopFlight(
            {.reportRate  = reportRate,
             .rows        = 547,
             .lastTime    = 9.817817329159622,
             .maxAltitude = 50.48279814900187,
             .events      = eventsToTheStopAtTenSeconds(),
             .lines       = {"Simulation starting.", "Stopping simulation, step=547 time=10.030"}});
    }
}

}  // namespace
