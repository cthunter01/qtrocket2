#include "QtRocket/simulation/extension/example/CSVSave.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <latch>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/logging/MessagePriority.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/CSVSaveProvider.h"
#include "QtRocket/simulation/listeners/SimulationEventListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "TestTempDir.h"
#include "simulation/FlightDifferences.h"
#include "simulation/SimulationRunnerSupport.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/extension/CapturingExtensionOutput.h"
#include "simulation/extension/example/ExtensionFlightPins.h"
#include "simulation/extension/example/SimpleRocketExtensionFlightPins.h"
#include "simulation/extension/example/StableExtensionFlight.h"

namespace
{

using QtRocket::Coordinate;
using QtRocket::CSVSave;
using QtRocket::CSVSaveProvider;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::FlightEvent;
using QtRocket::MessagePriority;
using QtRocket::SimulationConditions;
using QtRocket::SimulationEventListener;
using QtRocket::SimulationExtension;
using QtRocket::SimulationExtensionOutput;
using QtRocket::SimulationListener;
using QtRocket::SimulationRun;
using QtRocket::SimulationRunner;
using QtRocket::Warning;
using QtRocket::WarningSet;
using QtRocket::Test::CapturingExtensionOutput;
using QtRocket::Test::flyStableFlight;
using QtRocket::Test::flyStableSimpleRocket;
using QtRocket::Test::kSimpleRocketCsvSavePin;
using QtRocket::Test::prepareStableSimpleRocket;
using QtRocket::Test::RunnerPoller;
using QtRocket::Test::StableExtensionFlight;
using QtRocket::Test::stableFlightDifferences;
using QtRocket::Test::StepMeeting;
using QtRocket::Test::TempDir;
using QtRocket::Test::TestStatus;

// OpenRocket has no test of CSVSave. The expectations here are the Java source's (CSVSave.java,
// CSVSaveProvider.java), the provider as the M7 extensions scout's probe printed it
// (handoff/m7-scout/evidence/m7-scout-extensions/evidence/java-gui-transcript.txt, "==
// providers"), and for the flight what the probe tools/openrocket-probes/extension-flights
// printed of the file CSVSave writes for the first simulation of "A simple model rocket" at the
// stable step (SimpleRocketExtensionFlightPins.h, kSimpleRocketCsvSavePin): the same file as the
// scout's java-csvsave-simulation-001.csv, 586 lines (the probe's sums of every column are those
// of that file to the last bit).

static_assert(std::is_final_v<CSVSave>);
static_assert(!std::is_copy_assignable_v<CSVSave>);

/// The text of the file @p file, "" when it cannot be read.
[[nodiscard]] std::string fileText(const std::filesystem::path& file)
{
    return QtRocket::readTextFile(file).value_or("");
}

/// The lines of the file @p file without their line ends ('\n').
[[nodiscard]] std::vector<std::string> fileLines(const std::filesystem::path& file)
{
    std::vector<std::string> lines = QtRocket::Strings::split(fileText(file), '\n');
    if (!lines.empty() && lines.back().empty())
    {
        lines.pop_back();
    }
    return lines;
}

/// The names of the entries of the directory @p directory, sorted.
[[nodiscard]] std::vector<std::string> entriesOf(const std::filesystem::path& directory)
{
    std::vector<std::string> names;
    std::error_code          error;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory, error))
    {
        names.push_back(QtRocket::pathToUtf8(entry.path().filename()));
    }
    std::ranges::sort(names);
    return names;
}

TEST(CSVSave, HasOpenRocketsIdNameAndDescription)
{
    const CSVSave csv(SimulationExtensionOutput::quiet());
    EXPECT_EQ(CSVSave::kId, "info.openrocket.core.simulation.extension.example.CSVSave");
    EXPECT_EQ(csv.getId(), CSVSave::kId);
    EXPECT_EQ(csv.getName(), "CSVSave");
    // Verbatim, with its two spaces and the space at its end.
    EXPECT_EQ(csv.getDescription(),
              "dump a CSV file with a predetermined set of flight variables to a CSV file while "
              "running.  Note: this is an example of reading simulation variables from an "
              "extension, not a practical way of exporting them. If your actual goal is to dump "
              "the simulation variables, use the Export Data tab in the Edit simulation dialog ");
    EXPECT_FALSE(csv.isMonteCarloSafe());
    EXPECT_TRUE(csv.getFlightDataTypes().empty());
    EXPECT_TRUE(csv.getConfig().keySet().empty());
    EXPECT_TRUE(csv.getInputNumbers().empty());
}

TEST(CSVSave, CloneCopiesTheConfigurationAndTheOutput)
{
    const std::filesystem::path                directory("csv");
    const CapturingExtensionOutput             captured(directory);
    const CSVSave                              csv(captured.output());
    const std::unique_ptr<SimulationExtension> copy  = csv.clone();
    const auto* const                          clone = dynamic_cast<CSVSave*>(copy.get());
    ASSERT_NE(clone, nullptr);
    EXPECT_EQ(clone->getId(), CSVSave::kId);
    EXPECT_EQ(clone->getOutput().csvDirectory(), directory);
}

// Java's FILENAME_FORMAT, "simulation-%03d.csv".
TEST(CSVSave, NamesItsFilesAsOpenRocket)
{
    EXPECT_EQ(CSVSave::fileName(1), "simulation-001.csv");
    EXPECT_EQ(CSVSave::fileName(42), "simulation-042.csv");
    EXPECT_EQ(CSVSave::fileName(999), "simulation-999.csv");
    EXPECT_EQ(CSVSave::fileName(1000), "simulation-1000.csv");
}

// The header is "# " and the names of the 30 constants of CSVSave.Types, in their order.
TEST(CSVSave, TheHeaderNamesTheColumnsInOpenRocketsOrder)
{
    std::vector<std::string> names;
    names.reserve(CSVSave::kColumns.size());
    for (const std::string_view name : CSVSave::kColumns)
    {
        names.emplace_back(name);
    }
    EXPECT_EQ(CSVSave::kHeader, "# " + QtRocket::Strings::join(",", names));
    EXPECT_EQ(CSVSave::kColumns.front(), "TIME");
    EXPECT_EQ(CSVSave::kColumns.at(28), "CONTROL_ANGLE");
    EXPECT_EQ(CSVSave::kColumns.back(), "MASS");
}

TEST(CSVSaveProvider, MakesCSVSavesUnderOpenRocketsMenuName)
{
    const std::filesystem::path    directory("files");
    const CapturingExtensionOutput captured(directory);
    const CSVSaveProvider          provider(captured.output());
    EXPECT_EQ(provider.getIds(), (std::vector<std::string>{std::string(CSVSave::kId)}));
    EXPECT_EQ(provider.getName(CSVSave::kId), (std::vector<std::string>{"Reports", "CSV Save"}));
    EXPECT_EQ(provider.getName("something.Else"), std::nullopt);

    const std::unique_ptr<SimulationExtension> made = provider.getInstance(CSVSave::kId);
    const auto* const                          csv  = dynamic_cast<CSVSave*>(made.get());
    ASSERT_NE(csv, nullptr);
    EXPECT_NE(provider.getInstance(CSVSave::kId), made);
    EXPECT_EQ(csv->getOutput().csvDirectory(), directory);
}

// --------------------------------------------------------------------------- the listener

/// The listener of a CSVSave on a hand-made status of the Estes Alpha III.
struct Hooked
{
    TestStatus                          s;
    std::shared_ptr<SimulationListener> listener;

    explicit Hooked(CSVSave& extension) : listener(listenerOf(s, extension)) { }

    /// Initialises @p extension with the conditions of @p status and returns the listener that
    /// added.
    [[nodiscard]] static std::shared_ptr<SimulationListener> listenerOf(TestStatus& status,
                                                                        CSVSave&    extension)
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

    /// The texts of the warnings of the status, each with its priority.
    [[nodiscard]] std::vector<std::string> warnings() const
    {
        std::vector<std::string>           texts;
        const std::shared_ptr<WarningSet>& set = s.status.getWarnings();
        if (set != nullptr)
        {
            for (const Warning& warning : *set)
            {
                texts.push_back(
                    std::format("{} {}", exportLabel(warning.priority()), warning.toString()));
            }
        }
        return texts;
    }
};

TEST(CSVSaveListener, IsAUserListenerThatInitializeAdds)
{
    CSVSave              csv(SimulationExtensionOutput::quiet());
    SimulationConditions conditions;
    csv.initialize(conditions);
    ASSERT_EQ(conditions.getSimulationListenerList().size(), 1U);
    EXPECT_FALSE(conditions.getSimulationListenerList()[0]->isSystemListener());
}

// The header when the simulation starts; every event but ALTITUDE, as FlightEvent.toString()
// prints it; after every step the 30 values, Double.toString() each, NaN for what the branch does
// not have; and nothing once the simulation ended (the file is closed).
TEST(CSVSaveListener, WritesTheHeaderTheEventsButAltitudeAndARowAfterEveryStep)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    CSVSave                        csv(captured.output());
    Hooked                         hooked(csv);
    hooked.s.status.setSimulationTime(1.5);
    hooked.s.status.setRocketPosition(Coordinate(1.0, -2.0, 3.25));
    hooked.s.status.setRocketVelocity(Coordinate(0.0, 0.5, 10.0));

    hooked.listener->startSimulation(hooked.s.status);
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::LAUNCH, 0.0)));
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::ALTITUDE, 0.5)));
    hooked.listener->postStep(hooked.s.status);

    hooked.s.branch->addPoint();
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_ORIENTATION_THETA),
                              0.25);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_DRAG_FORCE), 0.0005);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_REYNOLDS_NUMBER),
                              123456.0);
    hooked.s.branch->setValue(FlightDataType::builtin(FlightDataTypeId::TYPE_MASS), 0.0654);
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::APOGEE, 1.25)));
    hooked.listener->postStep(hooked.s.status);
    hooked.listener->endSimulation(hooked.s.status, nullptr);
    hooked.listener->postStep(hooked.s.status);
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::SIMULATION_END, 2.0)));

    EXPECT_EQ(entriesOf(dir.path()), std::vector<std::string>{"simulation-001.csv"});
    EXPECT_EQ(
        fileText(dir.resolve("simulation-001.csv")),
        std::string(CSVSave::kHeader) +
            "\n# Event FlightEvent[type=LAUNCH,time=0.0,source=null,data=null]\n"
            "1.5,1.0,-2.0,3.25,0.0,0.5,10.0,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,"
            "NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,0.0,NaN\n"
            "# Event FlightEvent[type=APOGEE,time=1.25,source=null,data=null]\n"
            "1.5,1.0,-2.0,3.25,0.0,0.5,10.0,0.25,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,5.0E-4,NaN,"
            "NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,123456.0,0.0,0.0654\n");
    EXPECT_EQ(hooked.warnings(), std::vector<std::string>{});
}

// CONTROL_ANGLE: the cant of the first fin set named "CONTROL" in the simulated rocket; a
// component of that name that is no fin set does not count.
TEST(CSVSaveListener, TheControlAngleIsTheCantOfTheFinSetNamedControl)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    CSVSave                        csv(captured.output());
    Hooked                         hooked(csv);
    hooked.s.alpha.body->setName("CONTROL");
    hooked.s.alpha.fins->setName("CONTROL");
    hooked.s.alpha.fins->setCantAngle(0.125);
    hooked.listener->startSimulation(hooked.s.status);
    hooked.listener->postStep(hooked.s.status);
    hooked.s.alpha.fins->setName("control");
    hooked.listener->postStep(hooked.s.status);
    hooked.listener->endSimulation(hooked.s.status, nullptr);

    const std::vector<std::string> lines = fileLines(dir.resolve("simulation-001.csv"));
    ASSERT_EQ(lines.size(), 3U);
    const std::vector<std::string> first  = QtRocket::Strings::split(lines[1], ',');
    const std::vector<std::string> second = QtRocket::Strings::split(lines[2], ',');
    ASSERT_EQ(first.size(), CSVSave::kColumns.size());
    ASSERT_EQ(second.size(), CSVSave::kColumns.size());
    EXPECT_EQ(first.at(28), "0.125");
    EXPECT_EQ(second.at(28), "0.0");
}

// The file takes the first number that no entry of the directory has, and no entry is
// overwritten (Java: createNewFile()).
TEST(CSVSaveListener, TakesTheFirstFreeNumberAndOverwritesNothing)
{
    const TempDir dir;
    static_cast<void>(dir.write("simulation-001.csv", "a file of the user"));
    std::filesystem::create_directory(dir.resolve("simulation-002.csv"));
    static_cast<void>(dir.write("simulation-004.csv", "another"));
    const CapturingExtensionOutput captured(dir.path());
    CSVSave                        csv(captured.output());
    Hooked                         hooked(csv);
    hooked.listener->startSimulation(hooked.s.status);
    hooked.listener->endSimulation(hooked.s.status, nullptr);

    EXPECT_EQ(entriesOf(dir.path()),
              (std::vector<std::string>{"simulation-001.csv", "simulation-002.csv",
                                        "simulation-003.csv", "simulation-004.csv"}));
    EXPECT_EQ(fileText(dir.resolve("simulation-001.csv")), "a file of the user");
    EXPECT_EQ(fileText(dir.resolve("simulation-003.csv")), std::string(CSVSave::kHeader) + "\n");
    EXPECT_EQ(fileText(dir.resolve("simulation-004.csv")), "another");
}

// The clones of the listener (those of the branches of a separated stage) write into the file
// of the listener they were cloned from, and the end of the simulation closes it for all.
TEST(CSVSaveListener, TheClonesOfTheListenerWriteIntoTheOneFile)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    CSVSave                        csv(captured.output());
    Hooked                         hooked(csv);
    hooked.listener->startSimulation(hooked.s.status);
    const std::shared_ptr<SimulationListener> clone = hooked.listener->clone();
    clone->postStep(hooked.s.status);
    hooked.listener->postStep(hooked.s.status);
    clone->endSimulation(hooked.s.status, nullptr);
    hooked.listener->postStep(hooked.s.status);

    EXPECT_EQ(entriesOf(dir.path()), std::vector<std::string>{"simulation-001.csv"});
    EXPECT_EQ(fileLines(dir.resolve("simulation-001.csv")).size(), 3U);
}

// Every listener that initialize() makes, one per run, writes a file of its own; and one that
// starts again closes its file and opens the next (Java: "Just in case a prior run somehow
// failed to close the file").
TEST(CSVSaveListener, EveryRunWritesAFileOfItsOwn)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    CSVSave                        csv(captured.output());
    Hooked                         first(csv);
    Hooked                         second(csv);
    first.listener->startSimulation(first.s.status);
    second.listener->startSimulation(second.s.status);
    first.listener->postStep(first.s.status);
    second.listener->startSimulation(second.s.status);
    second.listener->postStep(second.s.status);
    first.listener->endSimulation(first.s.status, nullptr);
    second.listener->endSimulation(second.s.status, nullptr);

    EXPECT_EQ(entriesOf(dir.path()),
              (std::vector<std::string>{"simulation-001.csv", "simulation-002.csv",
                                        "simulation-003.csv"}));
    EXPECT_EQ(fileLines(dir.resolve("simulation-001.csv")).size(), 2U);
    EXPECT_EQ(fileLines(dir.resolve("simulation-002.csv")).size(), 1U);
    EXPECT_EQ(fileLines(dir.resolve("simulation-003.csv")).size(), 2U);
}

// OpenRocket bug 141: Java shows an error dialog from the simulation thread when the file cannot
// be created. Here the flight gets a warning, and the simulation goes on writing nothing: without
// a directory (a quiet output, a current directory that is gone),
TEST(CSVSaveListener, Bug141WithoutADirectoryTheFlightGetsAWarning)
{
    CSVSave csv(SimulationExtensionOutput::quiet());
    Hooked  hooked(csv);
    hooked.listener->startSimulation(hooked.s.status);
    EXPECT_TRUE(hooked.handle(FlightEvent(FlightEvent::Type::LAUNCH, 0.0)));
    hooked.listener->postStep(hooked.s.status);
    hooked.listener->endSimulation(hooked.s.status, nullptr);
    EXPECT_EQ(hooked.warnings(),
              std::vector<std::string>{
                  "HIGH Error Opening File: simulation-001.csv: no directory to create it in"});
}

// in a directory that does not exist,
TEST(CSVSaveListener, Bug141AMissingDirectoryGivesAWarning)
{
    const TempDir                  dir;
    const std::filesystem::path    missing = dir.resolve("missing");
    const CapturingExtensionOutput captured(missing);
    CSVSave                        csv(captured.output());
    Hooked                         hooked(csv);
    hooked.listener->startSimulation(hooked.s.status);
    hooked.listener->postStep(hooked.s.status);
    hooked.listener->endSimulation(hooked.s.status, nullptr);

    const std::vector<std::string> warnings = hooked.warnings();
    ASSERT_EQ(warnings.size(), 1U);
    const std::string start =
        "HIGH Error Opening File: " + QtRocket::pathToUtf8(missing / "simulation-001.csv") + ": ";
    EXPECT_TRUE(warnings[0].starts_with(start)) << warnings[0];
    EXPECT_GT(warnings[0].size(), start.size()) << "no reason given";
    EXPECT_FALSE(std::filesystem::exists(missing));
}

// and in a directory that cannot be written to (POSIX permissions).
TEST(CSVSaveListener, Bug141ADirectoryThatCannotBeWrittenToGivesAWarning)
{
#ifdef _WIN32
    GTEST_SKIP() << "Windows directories have no POSIX permissions";
#else
    const TempDir               dir;
    const std::filesystem::path locked = dir.resolve("locked");
    std::filesystem::create_directory(locked);
    std::filesystem::permissions(
        locked, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec);
    if (QtRocket::writeTextFile(locked / "probe.txt", "x").has_value())
    {
        GTEST_SKIP() << "this user can write into a directory without write permission";
    }
    const CapturingExtensionOutput captured(locked);
    CSVSave                        csv(captured.output());
    Hooked                         hooked(csv);
    hooked.listener->startSimulation(hooked.s.status);
    hooked.listener->postStep(hooked.s.status);
    hooked.listener->endSimulation(hooked.s.status, nullptr);

    const std::vector<std::string> warnings = hooked.warnings();
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_TRUE(warnings[0].starts_with(
        "HIGH Error Opening File: " + QtRocket::pathToUtf8(locked / "simulation-001.csv") + ": "))
        << warnings[0];
    EXPECT_EQ(entriesOf(locked), std::vector<std::string>{});
#endif
}

// --------------------------------------------------------------------------- the flight

/// What the probe printed of a column of the file: "nan=<n> sum=<s> magnitudes=<m> largest=<l>"
/// after "sums <name>".
struct CsvColumnSums
{
    std::size_t nan{0};
    double      sum{0.0};
    double      magnitudes{0.0};
    double      largest{0.0};
};

/// What the probe printed of the file (kSimpleRocketCsvSavePin).
struct CsvSavePin
{
    /// "lines=<n> events=<n> rows=<n> columns=<n>", from its first line.
    std::string counts;
    /// The lines it printed in full, with their index in the file.
    std::vector<std::pair<std::size_t, std::string>> lines;
    /// The sums of every column, in the order of the columns.
    std::vector<CsvColumnSums> sums;
};

/// A number of the file or of the probe, read as Java reads it (NaN included).
[[nodiscard]] double csvNumber(std::string_view text)
{
    return QtRocket::Strings::javaParseDouble(text).value_or(-1e300);
}

/// The number of the token "<key>=<number>" @p token; -1e300 when it is not one.
[[nodiscard]] double tokenNumber(std::string_view token, std::string_view key)
{
    if (!token.starts_with(key) || token.size() <= key.size() || token[key.size()] != '=')
    {
        return -1e300;
    }
    return csvNumber(token.substr(key.size() + 1));
}

[[nodiscard]] CsvColumnSums csvColumnSums(std::string_view line)
{
    const std::vector<std::string> tokens = QtRocket::Strings::split(line, ' ');
    CsvColumnSums                  sums;
    if (tokens.size() != 4)
    {
        ADD_FAILURE() << "not the sums of a column: " << line;
        return sums;
    }
    sums.nan        = static_cast<std::size_t>(tokenNumber(tokens[0], "nan"));
    sums.sum        = tokenNumber(tokens[1], "sum");
    sums.magnitudes = tokenNumber(tokens[2], "magnitudes");
    sums.largest    = tokenNumber(tokens[3], "largest");
    return sums;
}

[[nodiscard]] CsvSavePin csvSavePin()
{
    CsvSavePin pin;
    for (const std::string_view line : kSimpleRocketCsvSavePin.lines)
    {
        if (line.starts_with("CSVSAVE "))
        {
            pin.counts = std::string(line.substr(line.find(" lines=") + 1));
        }
        else if (line.starts_with("  line "))
        {
            const std::string_view rest  = line.substr(7);
            const std::size_t      space = rest.find(' ');
            pin.lines.emplace_back(static_cast<std::size_t>(csvNumber(rest.substr(0, space))),
                                   std::string(rest.substr(space + 1)));
        }
        else if (line.starts_with("  sums "))
        {
            pin.sums.push_back(csvColumnSums(line.substr(line.find(' ', 7) + 1)));
        }
    }
    return pin;
}

/// The counts of @p lines as the probe prints them: "lines=<n> events=<n> rows=<n>
/// columns=<n>".
[[nodiscard]] std::string countsOf(const std::vector<std::string>& lines)
{
    std::size_t events = 0;
    std::size_t rows   = 0;
    for (const std::string& line : lines)
    {
        events += line.starts_with("# Event ") ? 1U : 0U;
        rows += line.starts_with('#') ? 0U : 1U;
    }
    const std::size_t columns =
        lines.empty() ? 0 : QtRocket::Strings::split(lines.front().substr(2), ',').size();
    return std::format("lines={} events={} rows={} columns={}", lines.size(), events, rows,
                       columns);
}

/// Whether @p actual is OpenRocket's event line @p expected: the same text, and the same time
/// within 1e-4 s (the time of an event of a reproducible flight, as extension_flight_tests.cpp
/// compares it: Double.toString() writes the last bits).
[[nodiscard]] bool isOpenRocketsEventLine(std::string_view expected, std::string_view actual)
{
    constexpr std::string_view kTime = ",time=";
    const std::size_t          e     = expected.find(kTime);
    const std::size_t          a     = actual.find(kTime);
    if (e == std::string_view::npos || a == std::string_view::npos ||
        expected.substr(0, e) != actual.substr(0, a))
    {
        return expected == actual;
    }
    const std::size_t eEnd = expected.find(',', e + kTime.size());
    const std::size_t aEnd = actual.find(',', a + kTime.size());
    return eEnd != std::string_view::npos && aEnd != std::string_view::npos &&
           expected.substr(eEnd) == actual.substr(aEnd) &&
           std::abs(csvNumber(expected.substr(e + kTime.size(), eEnd - e - kTime.size())) -
                    csvNumber(actual.substr(a + kTime.size(), aEnd - a - kTime.size()))) <= 1e-4;
}

/// Whether @p actual is OpenRocket's line @p expected of the file: the header the same, an event
/// as isOpenRocketsEventLine(), and a row with the same number of values, each within 1e-6 of
/// its column's scale (the larger of its own magnitude and the column's largest, @p sums) or
/// both NaN: the rule by which extension_flight_tests.cpp compares a reproducible flight.
[[nodiscard]] ::testing::AssertionResult isOpenRocketsCsvLine(std::string_view expected,
                                                              std::string_view actual,
                                                              std::span<const CsvColumnSums> sums)
{
    bool same = false;
    if (expected.starts_with("# Event "))
    {
        same = isOpenRocketsEventLine(expected, actual);
    }
    else if (expected.starts_with('#'))
    {
        same = expected == actual;
    }
    else
    {
        const std::vector<std::string> javaValues = QtRocket::Strings::split(expected, ',');
        const std::vector<std::string> ourValues  = QtRocket::Strings::split(actual, ',');
        same = javaValues.size() == ourValues.size() && javaValues.size() == sums.size();
        for (std::size_t i = 0; same && i < javaValues.size(); ++i)
        {
            const double e = csvNumber(javaValues[i]);
            const double a = csvNumber(ourValues[i]);
            same           = (std::isnan(e) && std::isnan(a)) ||
                             std::abs(e - a) <= 1e-6 * std::max(std::abs(e), sums[i].largest);
        }
    }
    if (same)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << "\n  OpenRocket: " << expected << "\n  QtRocket:   " << actual;
}

/// The sums of the column @p column of the rows of @p lines.
[[nodiscard]] CsvColumnSums sumsOf(const std::vector<std::string>& lines, std::size_t column)
{
    CsvColumnSums sums;
    for (const std::string& line : lines)
    {
        if (line.starts_with('#'))
        {
            continue;
        }
        const std::vector<std::string> values = QtRocket::Strings::split(line, ',');
        const double value = column < values.size() ? csvNumber(values[column]) : -1e300;
        if (std::isnan(value))
        {
            ++sums.nan;
            continue;
        }
        sums.sum += value;
        sums.magnitudes += std::abs(value);
        sums.largest = std::max(sums.largest, std::abs(value));
    }
    return sums;
}

/// Whether the sums @p actual of column @p column are OpenRocket's, @p expected, over @p rows
/// rows: the same number of NaN values, and every sum within 1e-6 of the column's largest
/// magnitude for every row (what the rule of a value allows each of them).
[[nodiscard]] ::testing::AssertionResult areOpenRocketsSums(const CsvColumnSums& expected,
                                                            const CsvColumnSums& actual,
                                                            std::size_t column, std::size_t rows)
{
    const double allowed = 1e-6 * expected.largest * static_cast<double>(rows);
    if (expected.nan == actual.nan && std::abs(expected.sum - actual.sum) <= allowed &&
        std::abs(expected.magnitudes - actual.magnitudes) <= allowed &&
        std::abs(expected.largest - actual.largest) <= 1e-6 * expected.largest)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << CSVSave::kColumns.at(column) << ": OpenRocket nan=" << expected.nan
           << " sum=" << expected.sum << " magnitudes=" << expected.magnitudes
           << " largest=" << expected.largest << "; QtRocket nan=" << actual.nan
           << " sum=" << actual.sum << " magnitudes=" << actual.magnitudes
           << " largest=" << actual.largest;
}

/// Expects every line of the file that the probe printed in full (@p pin) to be OpenRocket's in
/// @p lines.
void expectOpenRocketsCsvLines(const CsvSavePin& pin, const std::vector<std::string>& lines)
{
    for (const auto& [index, text] : pin.lines)
    {
        ASSERT_LT(index, lines.size());
        EXPECT_TRUE(isOpenRocketsCsvLine(text, lines[index], pin.sums)) << "line " << index;
    }
}

/// Expects the sums of every column of @p lines to be OpenRocket's (@p pin).
void expectOpenRocketsCsvSums(const CsvSavePin& pin, const std::vector<std::string>& lines)
{
    const std::size_t rows = lines.size() - 11;
    for (std::size_t column = 0; column < pin.sums.size(); ++column)
    {
        EXPECT_TRUE(areOpenRocketsSums(pin.sums[column], sumsOf(lines, column), column, rows));
    }
}

/// Expects the lines @p lines of the file to be OpenRocket's (kSimpleRocketCsvSavePin): the
/// counts, every line the probe printed, and the sums of every column.
void expectOpenRocketsCsvFile(const std::vector<std::string>& lines)
{
    const CsvSavePin pin = csvSavePin();
    EXPECT_EQ(countsOf(lines), pin.counts);
    ASSERT_EQ(pin.lines.size(), 29U);
    ASSERT_EQ(pin.sums.size(), CSVSave::kColumns.size());
    ASSERT_GT(lines.size(), 11U);
    expectOpenRocketsCsvLines(pin, lines);
    expectOpenRocketsCsvSums(pin, lines);
}

// The file of the first simulation of "A simple model rocket" at the stable step is OpenRocket's:
// 586 lines (the header, 10 events, 575 rows), the events and the 18 rows the probe printed, the
// sums of every column; and the listener changes nothing in the flight.
TEST(CSVSaveFlight, WritesTheFileOpenRocketWrites)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    const StableExtensionFlight    flight =
        flyStableSimpleRocket({std::make_shared<CSVSave>(captured.output())});
    ASSERT_TRUE(flight.flew) << flight.error;
    ASSERT_EQ(entriesOf(dir.path()), std::vector<std::string>{"simulation-001.csv"});
    const std::string text = fileText(dir.resolve("simulation-001.csv"));
    EXPECT_FALSE(text.contains('\r'));
    expectOpenRocketsCsvFile(fileLines(dir.resolve("simulation-001.csv")));

    const StableExtensionFlight plain = flyStableSimpleRocket({});
    ASSERT_TRUE(plain.flew) << plain.error;
    EXPECT_EQ(stableFlightDifferences(plain, flight), "");
}

// A second run of the simulation writes the next file, the same flight again.
TEST(CSVSaveFlight, ASecondRunWritesTheNextFile)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    StableExtensionFlight          flight =
        flyStableSimpleRocket({std::make_shared<CSVSave>(captured.output())});
    ASSERT_TRUE(flight.flew) << flight.error;
    flyStableFlight(flight);
    ASSERT_TRUE(flight.flew) << flight.error;
    EXPECT_EQ(entriesOf(dir.path()),
              (std::vector<std::string>{"simulation-001.csv", "simulation-002.csv"}));
    EXPECT_EQ(fileText(dir.resolve("simulation-002.csv")),
              fileText(dir.resolve("simulation-001.csv")));
    EXPECT_EQ(fileLines(dir.resolve("simulation-002.csv")).size(), 586U);
}

/// What is not as a flight whose CSVSave could not create its file should be (with a quiet
/// output, which has no directory): its one warning, HIGH, and the SIM_WARN event at 0 s that
/// opens its branch; "" when all is so.
[[nodiscard]] std::string openFailureProblems(const StableExtensionFlight& flight)
{
    const QtRocket::FlightData* const       data   = flight.data();
    const QtRocket::FlightDataBranch* const branch = flight.sustainer();
    if (data == nullptr || branch == nullptr)
    {
        return "no flight data";
    }
    const Warning::Other expected =
        Warning::fromString("Error Opening File: simulation-001.csv: no directory to create it in",
                            MessagePriority::HIGH);
    std::string problems;
    if (data->getWarningSet().size() != 1 || !data->getWarningSet().contains(expected))
    {
        problems += "the warnings: " + data->getWarningSet().toString() + "\n";
    }
    if (branch->getEvents().empty() ||
        branch->getEvents().front().getType() != FlightEvent::Type::SIM_WARN ||
        branch->getEvents().front().getTime() != 0.0)
    {
        problems += "no SIM_WARN event at 0 s first\n";
    }
    return problems;
}

/// What differs between the summaries and the columns of the flights @p expected and @p actual
/// (not their warnings and events), to the last bit; "" when nothing does.
[[nodiscard]] std::string valueDifferences(const StableExtensionFlight& expected,
                                           const StableExtensionFlight& actual)
{
    if (expected.data() == nullptr || actual.data() == nullptr || expected.sustainer() == nullptr ||
        actual.sustainer() == nullptr)
    {
        return "no flight data";
    }
    return QtRocket::Test::summaryDifferences(*expected.data(), *actual.data()) +
           QtRocket::Test::columnDifferences(*expected.sustainer(), *actual.sustainer());
}

// OpenRocket bug 141 in a flight: the run succeeds with the warning, which the status gives the
// flight as it gives every warning (and a SIM_WARN event at the start), and the flight is the one
// without the extension: the summary and every value of every column, to the last bit.
TEST(CSVSaveFlight, Bug141AFileThatCannotBeCreatedIsAWarningOfTheFlight)
{
    const StableExtensionFlight flight =
        flyStableSimpleRocket({std::make_shared<CSVSave>(SimulationExtensionOutput::quiet())});
    ASSERT_TRUE(flight.flew) << flight.error;
    EXPECT_EQ(openFailureProblems(flight), "");

    const StableExtensionFlight plain = flyStableSimpleRocket({});
    ASSERT_TRUE(plain.flew) << plain.error;
    EXPECT_EQ(valueDifferences(plain, flight), "");
}

// Two runs of a simulation with CSVSave started at once on a SimulationRunner (they meet after
// step 30, so both run at the same time, each having created its file): each gets a file of its
// own, as the exclusive creation gives them, with the whole flight.
TEST(CSVSaveThreading, TwoRunsStartedAtOnceWriteTwoFiles)
{
    const TempDir                  dir;
    const CapturingExtensionOutput captured(dir.path());
    const StableExtensionFlight    flight =
        prepareStableSimpleRocket({std::make_shared<CSVSave>(captured.output())});
    ASSERT_NE(flight.simulation, nullptr);

    const auto             first  = std::make_shared<SimulationRun>(*flight.simulation);
    const auto             second = std::make_shared<SimulationRun>(*flight.simulation);
    const StepMeeting      meeting(2, 30);
    const std::stop_source firstStop;
    const std::stop_source secondStop;
    SimulationRunner       runner(2);
    RunnerPoller           poller(runner);
    runner.submit(first, {}, nullptr, {meeting.listener(firstStop.get_token())}, firstStop);
    runner.submit(second, {}, nullptr, {meeting.listener(secondStop.get_token())}, secondStop);
    EXPECT_TRUE(poller.pollUntilIdle());

    EXPECT_TRUE(meeting.allMet());
    EXPECT_EQ(first->getOutcome(), SimulationRun::Outcome::SUCCEEDED);
    EXPECT_EQ(second->getOutcome(), SimulationRun::Outcome::SUCCEEDED);
    ASSERT_EQ(entriesOf(dir.path()),
              (std::vector<std::string>{"simulation-001.csv", "simulation-002.csv"}));
    EXPECT_EQ(fileLines(dir.resolve("simulation-001.csv")).size(), 586U);
    EXPECT_EQ(fileText(dir.resolve("simulation-002.csv")),
              fileText(dir.resolve("simulation-001.csv")));
}

/// Starts the listener of each of @p runs on a thread of its own, all released at once by a
/// latch (so that their creations of a file overlap), and ends them once every thread is done.
void startAllAtOnce(const std::vector<std::unique_ptr<Hooked>>& runs)
{
    std::latch start(static_cast<std::ptrdiff_t>(runs.size()));
    {
        std::vector<std::jthread> threads;
        threads.reserve(runs.size());
        for (const std::unique_ptr<Hooked>& run : runs)
        {
            threads.emplace_back([&start, &hooked = *run] {
                start.arrive_and_wait();
                hooked.listener->startSimulation(hooked.s.status);
            });
        }
    }
    for (const std::unique_ptr<Hooked>& run : runs)
    {
        run->listener->endSimulation(run->s.status, nullptr);
    }
}

/// What differs from one file per run of @p runs in @p directory, "simulation-001.csv" onwards,
/// each holding the header line alone, and from runs without warnings; "" when nothing does.
[[nodiscard]] std::string headerOnlyFileProblems(const std::filesystem::path& directory,
                                                 const std::vector<std::unique_ptr<Hooked>>& runs)
{
    std::vector<std::string> expected;
    for (std::size_t number = 1; number <= runs.size(); ++number)
    {
        expected.push_back(CSVSave::fileName(static_cast<int>(number)));
    }
    if (entriesOf(directory) != expected)
    {
        return "the files: " + QtRocket::Strings::join(", ", entriesOf(directory));
    }
    std::string problems;
    for (const std::string& name : expected)
    {
        if (fileText(directory / name) != std::string(CSVSave::kHeader) + "\n")
        {
            problems += name + " is not the header alone\n";
        }
    }
    for (const std::unique_ptr<Hooked>& run : runs)
    {
        for (const std::string& warning : run->warnings())
        {
            problems += "a warning: " + warning + "\n";
        }
    }
    return problems;
}

// The exclusive creation itself (Java's File.createNewFile()), forced to overlap: eight runs'
// listeners, each started on a thread of its own at the same moment, take eight names, one file
// each; a creation that checked the name before it created the file would let two take one.
TEST(CSVSaveThreading, ListenersStartedAtOnceCreateAFileEach)
{
    constexpr std::size_t                kRuns = 8;
    const TempDir                        dir;
    const CapturingExtensionOutput       captured(dir.path());
    CSVSave                              csv(captured.output());
    std::vector<std::unique_ptr<Hooked>> runs;
    runs.reserve(kRuns);
    for (std::size_t run = 0; run < kRuns; ++run)
    {
        runs.push_back(std::make_unique<Hooked>(csv));
    }
    startAllAtOnce(runs);
    EXPECT_EQ(headerOnlyFileProblems(dir.path(), runs), "");
}

}  // namespace
