#include "QtRocket/simulation/extension/example/PrintSimulation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/PrintSimulationProvider.h"
#include "QtRocket/simulation/listeners/SimulationEventListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Strings.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/extension/CapturingExtensionOutput.h"
#include "simulation/extension/example/StableExtensionFlight.h"

namespace
{

using QtRocket::Coordinate;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::FlightEvent;
using QtRocket::PrintSimulation;
using QtRocket::PrintSimulationProvider;
using QtRocket::SimulationConditions;
using QtRocket::SimulationEventListener;
using QtRocket::SimulationExtension;
using QtRocket::SimulationExtensionOutput;
using QtRocket::SimulationListener;
using QtRocket::Test::CapturingExtensionOutput;
using QtRocket::Test::flyStableSimpleRocket;
using QtRocket::Test::StableExtensionFlight;
using QtRocket::Test::stableFlightDifferences;
using QtRocket::Test::TestStatus;

// OpenRocket has no test of PrintSimulation. The expectations here are the Java source's
// (PrintSimulation.java, PrintSimulationProvider.java), the provider and its extension as the M7
// extensions scout's probe printed them (handoff/m7-scout/evidence/m7-scout-extensions/evidence/
// java-gui-transcript.txt, "== providers"), and for the flight what OpenRocket's compiled core
// printed for the first simulation of "A simple model rocket" at the stable step (the scout's
// java-simulations-transcript.txt, "PrintSimulation": 1758 lines, the first six and the last four
// of them; run 2's probe S1FlightProbe printed them all, and QtRocket's output was compared with
// them number by number when this test was written: the same text, 1321 lines byte for byte, the
// others with a time or an altitude of Double.toString() 1.3e-12 apart at most).

static_assert(std::is_final_v<PrintSimulation>);
static_assert(!std::is_copy_assignable_v<PrintSimulation>);

TEST(PrintSimulation, HasOpenRocketsIdNameAndDescription)
{
    const PrintSimulation print(SimulationExtensionOutput::quiet());
    EXPECT_EQ(PrintSimulation::kId,
              "info.openrocket.core.simulation.extension.example.PrintSimulation");
    EXPECT_EQ(print.getId(), PrintSimulation::kId);
    EXPECT_EQ(print.getName(), "Print Simulation Values");
    EXPECT_EQ(print.getDescription(),
              "Print summary of simulation progress to standard output after every step");
    EXPECT_FALSE(print.isMonteCarloSafe());
    EXPECT_TRUE(print.getFlightDataTypes().empty());
    EXPECT_TRUE(print.getConfig().keySet().empty());
    EXPECT_TRUE(print.getInputNumbers().empty());
}

TEST(PrintSimulation, CloneCopiesTheConfigurationAndTheOutput)
{
    const CapturingExtensionOutput             captured;
    const PrintSimulation                      print(captured.output());
    const std::unique_ptr<SimulationExtension> copy  = print.clone();
    const auto* const                          clone = dynamic_cast<PrintSimulation*>(copy.get());
    ASSERT_NE(clone, nullptr);
    EXPECT_EQ(clone->getId(), PrintSimulation::kId);
    clone->getOutput().printLine("from the clone");
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{"from the clone"}));
}

TEST(PrintSimulationProvider, MakesPrintSimulationsUnderOpenRocketsMenuName)
{
    const CapturingExtensionOutput captured;
    const PrintSimulationProvider  provider(captured.output());
    EXPECT_EQ(provider.getIds(), (std::vector<std::string>{std::string(PrintSimulation::kId)}));
    EXPECT_EQ(provider.getName(PrintSimulation::kId),
              (std::vector<std::string>{"Reports", "Print Simulation"}));
    EXPECT_EQ(provider.getName("something.Else"), std::nullopt);

    const std::unique_ptr<SimulationExtension> made  = provider.getInstance(PrintSimulation::kId);
    const auto* const                          print = dynamic_cast<PrintSimulation*>(made.get());
    ASSERT_NE(print, nullptr);
    EXPECT_NE(provider.getInstance(PrintSimulation::kId), made);
    print->getOutput().printLine("from the provider's extension");
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{"from the provider's extension"}));
}

// --------------------------------------------------------------------------- the listener

/// The listener of a PrintSimulation on a hand-made status of the Estes Alpha III.
struct Hooked
{
    TestStatus                          s;
    std::shared_ptr<SimulationListener> listener;

    explicit Hooked(PrintSimulation& extension) : listener(listenerOf(s, extension)) { }

    /// Initialises @p extension with the conditions of @p status and returns the listener that
    /// added.
    [[nodiscard]] static std::shared_ptr<SimulationListener> listenerOf(TestStatus&      status,
                                                                        PrintSimulation& extension)
    {
        extension.initialize(*status.conditions);
        return status.conditions->getSimulationListenerList().back();
    }

    /// The listener's handleFlightEvent() of @p event; false when it is no event listener.
    [[nodiscard]] bool handle(const FlightEvent& event)
    {
        auto* const events = dynamic_cast<SimulationEventListener*>(listener.get());
        if (events == nullptr)
        {
            ADD_FAILURE() << "the listener is no event listener";
            return false;
        }
        return events->handleFlightEvent(s.status, event);
    }
};

TEST(PrintSimulationListener, IsAUserListenerThatInitializeAdds)
{
    PrintSimulation      print(SimulationExtensionOutput::quiet());
    SimulationConditions conditions;
    print.initialize(conditions);
    ASSERT_EQ(conditions.getSimulationListenerList().size(), 1U);
    EXPECT_FALSE(conditions.getSimulationListenerList()[0]->isSystemListener());
}

// Every event, as FlightEvent.toString() and Coordinate.toString() print it, and the event is
// handled.
TEST(PrintSimulationListener, PrintsEveryEventWithThePositionAndTheVelocity)
{
    const CapturingExtensionOutput captured;
    PrintSimulation                print(captured.output());
    Hooked                         hooked(print);
    hooked.s.status.setRocketPosition(Coordinate(1.0, 2.0, 3.5));
    hooked.s.status.setRocketVelocity(Coordinate(0.0, -0.5, 10.0));
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::APOGEE, 1.25)));
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::ALTITUDE, 0.5)));
    EXPECT_EQ(captured.lines(),
              (std::vector<std::string>{
                  "*** handleEvent *** FlightEvent[type=APOGEE,time=1.25,source=null,data=null] "
                  "position=(1.00000,2.00000,3.50000) velocity=(0.00000,-0.50000,10.00000)",
                  "*** handleEvent *** FlightEvent[type=ALTITUDE,time=0.5,source=null,data=null] "
                  "position=(1.00000,2.00000,3.50000) velocity=(0.00000,-0.50000,10.00000)"}));
}

// After every step: the time, the position, the velocity and the speed, and the last thrust,
// drag, mass and accelerations of the branch, each with Java's %.3f (half up on the shortest
// decimal digits: 1.0005 is 1.001, 0.0005 is 0.001), NaN for a value the branch does not have.
TEST(PrintSimulationListener, PrintsTwoLinesAfterEveryStep)
{
    const CapturingExtensionOutput captured;
    PrintSimulation                print(captured.output());
    Hooked                         hooked(print);
    hooked.s.status.setSimulationTime(1.0005);
    hooked.s.status.setRocketPosition(Coordinate(0.0, 0.0, 12.0));
    hooked.s.status.setRocketVelocity(Coordinate(3.0, 4.0, 0.0));
    hooked.listener->postStep(hooked.s.status);

    hooked.s.branch->addPoint();
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_THRUST_FORCE),
                              12.3456);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_DRAG_FORCE), 0.0005);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_MASS), 0.0654);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_ACCELERATION_Z),
                              -9.80665);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_ACCELERATION_TOTAL),
                              9.80665);
    hooked.listener->postStep(hooked.s.status);

    EXPECT_EQ(captured.lines(),
              (std::vector<std::string>{
                  "*** stepTaken *** time=1.001 position=(0.00000,0.00000,12.00000) "
                  "velocity=(3.00000,4.00000,0.00000)=5.000",
                  "                  thrust=NaNN drag==NaNN mass=NaNkg accZ=NaNm/s2 acc=NaNm/s2",
                  "*** stepTaken *** time=1.001 position=(0.00000,0.00000,12.00000) "
                  "velocity=(3.00000,4.00000,0.00000)=5.000",
                  "                  thrust=12.346N drag==0.001N mass=0.065kg accZ=-9.807m/s2 "
                  "acc=9.807m/s2"}));
}

// --------------------------------------------------------------------------- the flight

/// A line of the output cut into its text and its numbers: every number (an optional '-',
/// digits, an optional fraction and exponent, or NaN, Infinity) is replaced by '#' in the text
/// and kept in the numbers.
struct CutLine
{
    std::string         text;
    std::vector<double> numbers;
};

/// @p line cut (see CutLine).
[[nodiscard]] CutLine cut(std::string_view line)
{
    CutLine           result;
    const std::size_t size = line.size();
    for (std::size_t i = 0; i < size;)
    {
        std::size_t end = i;
        if (line.substr(i).starts_with("NaN"))
        {
            end = i + 3;
        }
        else if (line.substr(i).starts_with("Infinity"))
        {
            end = i + 8;
        }
        else
        {
            const std::size_t digits = line[i] == '-' ? i + 1 : i;
            if (digits < size && std::isdigit(static_cast<unsigned char>(line[digits])) != 0)
            {
                end = line.find_first_not_of("0123456789.E-", digits);
                end = end == std::string_view::npos ? size : end;
            }
        }
        if (end == i)
        {
            result.text += line[i];
            ++i;
            continue;
        }
        result.text += '#';
        result.numbers.push_back(
            QtRocket::Strings::javaParseDouble(line.substr(i, end - i)).value_or(-1e300));
        i = end;
    }
    return result;
}

/// Whether @p actual is the line @p expected that OpenRocket printed: the same text, and every
/// number within 1e-3 (the last digit of %.3f; a time is Double.toString()'s, whose digits a
/// difference in the last bits changes) or 1e-6 of its size.
[[nodiscard]] ::testing::AssertionResult isJavasLine(std::string_view expected,
                                                     std::string_view actual)
{
    const CutLine javaLine = cut(expected);
    const CutLine ours     = cut(actual);
    bool same = javaLine.text == ours.text && javaLine.numbers.size() == ours.numbers.size();
    for (std::size_t i = 0; same && i < javaLine.numbers.size(); ++i)
    {
        const double e = javaLine.numbers[i];
        const double a = ours.numbers[i];
        same           = (std::isnan(e) && std::isnan(a)) ||
                         std::abs(e - a) <= std::max(1e-3, 1e-6 * std::abs(e));
    }
    if (same)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << "\n  OpenRocket: " << expected << "\n  QtRocket:   " << actual;
}

/// The kind of @p line: 'e' for an event, 's' for the first line of a step, 't' for its second,
/// '?' for none of them.
[[nodiscard]] char kindOf(std::string_view line)
{
    if (line.starts_with("*** handleEvent *** FlightEvent[type="))
    {
        return 'e';
    }
    if (line.starts_with("*** stepTaken *** time="))
    {
        return 's';
    }
    if (line.starts_with("                  thrust="))
    {
        return 't';
    }
    return '?';
}

/// The kinds of @p lines (see kindOf()), and how many of each.
[[nodiscard]] std::string kindCounts(const std::vector<std::string>& lines)
{
    std::size_t events = 0;
    std::size_t steps  = 0;
    std::size_t second = 0;
    std::size_t other  = 0;
    std::size_t paired = 0;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        switch (kindOf(lines[i]))
        {
            case 'e':
                ++events;
                break;
            case 's':
                ++steps;
                paired += i + 1 < lines.size() && kindOf(lines[i + 1]) == 't' ? 1U : 0U;
                break;
            case 't':
                ++second;
                break;
            default:
                ++other;
                break;
        }
    }
    return std::format("events={} steps={} second lines={} paired={} other={}", events, steps,
                       second, paired, other);
}

/// How many of @p lines are those of an ALTITUDE event.
[[nodiscard]] std::size_t altitudeEvents(const std::vector<std::string>& lines)
{
    std::size_t count = 0;
    for (const std::string& line : lines)
    {
        count += line.contains("FlightEvent[type=ALTITUDE,") ? 1U : 0U;
    }
    return count;
}

/// Expects @p lines to start with @p first, as they are.
void expectFirstLines(const std::vector<std::string>&   lines,
                      std::span<const std::string_view> first)
{
    ASSERT_GE(lines.size(), first.size());
    for (std::size_t i = 0; i < first.size(); ++i)
    {
        EXPECT_EQ(lines[i], first[i]) << "line " << i;
    }
}

/// Expects @p lines to end with OpenRocket's lines @p last (isJavasLine()).
void expectLastLines(const std::vector<std::string>& lines, std::span<const std::string_view> last)
{
    ASSERT_GE(lines.size(), last.size());
    for (std::size_t i = 0; i < last.size(); ++i)
    {
        EXPECT_TRUE(isJavasLine(last[i], lines[lines.size() - last.size() + i]));
    }
}

/// The first eight lines OpenRocket printed (run 2's probe S1FlightProbe; the scout's transcript
/// has the first six).
// NOLINTBEGIN(bugprone-suspicious-missing-comma): each line is cut into several literals
constexpr std::array<std::string_view, 8> kFirstLines{
    "*** handleEvent *** FlightEvent[type=LAUNCH,time=0.0,source=A simple model rocket,"
    "data=null] position=(0.00000,0.00000,0.00000) velocity=(0.00000,0.00000,0.00000)",
    "*** handleEvent *** FlightEvent[type=IGNITION,time=0.0,source=Inner Tube,data=A8] "
    "position=(0.00000,0.00000,0.00000) velocity=(0.00000,0.00000,0.00000)",
    "*** handleEvent *** FlightEvent[type=ALTITUDE,time=0.0,source=Inner Tube,data=null] "
    "position=(0.00000,0.00000,0.00000) velocity=(0.00000,0.00000,0.00000)",
    "*** stepTaken *** time=0.002 position=(0.00000,0.00000,0.00000) "
    "velocity=(0.00000,0.00000,0.00000)=0.000",
    "                  thrust=0.000N drag==0.000N mass=0.065kg accZ=0.000m/s2 acc=0.000m/s2",
    "*** handleEvent *** FlightEvent[type=ALTITUDE,time=0.002,source=A simple model rocket,"
    "data=[0.0;0.0]] position=(0.00000,0.00000,0.00000) velocity=(0.00000,0.00000,0.00000)",
    "*** stepTaken *** time=0.004 position=(0.00000,0.00000,0.00000) "
    "velocity=(0.00000,0.00000,0.00000)=0.000",
    "                  thrust=0.025N drag==0.000N mass=0.065kg accZ=0.000m/s2 acc=0.000m/s2"};
/// The last five lines OpenRocket printed.
constexpr std::array<std::string_view, 5> kLastLines{
    "*** handleEvent *** FlightEvent[type=GROUND_HIT,time=15.859193448539541,source=null,"
    "data=null] position=(-19.05300,0.00002,0.00000) velocity=(-2.00000,-0.00000,-4.16305)",
    "*** handleEvent *** FlightEvent[type=ALTITUDE,time=15.859193448539541,source=A simple "
    "model rocket,data=[1.2780405451198444;0.0]] position=(-19.05300,0.00002,0.00000) "
    "velocity=(0.00000,0.00000,0.00000)",
    "*** stepTaken *** time=15.859 position=(-19.05300,0.00002,0.00000) "
    "velocity=(0.00000,0.00000,0.00000)=0.000",
    "                  thrust=0.000N drag==0.600N mass=0.061kg accZ=0.001m/s2 acc=0.001m/s2",
    "*** handleEvent *** FlightEvent[type=SIMULATION_END,time=15.859193448539541,source=null,"
    "data=null] position=(-19.05300,0.00002,0.00000) velocity=(0.00000,0.00000,0.00000)"};
// NOLINTEND(bugprone-suspicious-missing-comma)

// OpenRocket's 1758 lines: 608 events (598 of them ALTITUDE) and 575 steps of two lines, the
// first eight and the last five of them as OpenRocket printed them. The listener changes nothing:
// the flight is the flight without it, to the last bit (the wall clock aside).
TEST(PrintSimulationFlight, PrintsAsOpenRocketPrints)
{
    const CapturingExtensionOutput captured;
    const StableExtensionFlight    flight =
        flyStableSimpleRocket({std::make_shared<PrintSimulation>(captured.output())});
    ASSERT_TRUE(flight.flew) << flight.error;
    const std::vector<std::string> lines = captured.lines();
    ASSERT_EQ(lines.size(), 1758U);
    EXPECT_EQ(kindCounts(lines), "events=608 steps=575 second lines=575 paired=575 other=0");
    EXPECT_EQ(altitudeEvents(lines), 598U);

    expectFirstLines(lines, kFirstLines);
    expectLastLines(lines, kLastLines);

    const StableExtensionFlight plain = flyStableSimpleRocket({});
    ASSERT_TRUE(plain.flew) << plain.error;
    EXPECT_EQ(stableFlightDifferences(plain, flight), "");
}

}  // namespace
