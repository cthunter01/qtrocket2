#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Strings.h"
#include "simulation/extension/CapturingExtensionOutput.h"

namespace
{

using QtRocket::SimulationExtensionOutput;
using QtRocket::Test::CapturingExtensionOutput;

// QtRocket's own: where the extensions that report put their output (OpenRocket's print to
// System.out and write into the current directory). The program's output is standard(), a test's
// quiet() or one of its own.

// The program's output prints every line with its line end to the standard output at once (the
// test captures the standard output, so that nothing reaches it).
TEST(SimulationExtensionOutput, TheStandardOutputPrintsEachLineToTheStandardOutput)
{
    const SimulationExtensionOutput output = SimulationExtensionOutput::standard();
    ::testing::internal::CaptureStdout();
    output.printLine("Simulation starting.");
    output.printLine("");
    output.printLine("Stopping simulation, step=547 time=10.030");
    EXPECT_EQ(::testing::internal::GetCapturedStdout(),
              "Simulation starting.\n\nStopping simulation, step=547 time=10.030\n");
}

// The CSV directory of the program's output is the current directory, read when it is asked.
TEST(SimulationExtensionOutput, TheStandardCsvDirectoryIsTheCurrentDirectory)
{
    EXPECT_EQ(SimulationExtensionOutput::standard().csvDirectory(),
              std::filesystem::current_path());
}

// The lines of simulations that run at once come out whole and one after another.
TEST(SimulationExtensionOutput, TheStandardOutputKeepsTheLinesOfThreadsWhole)
{
    constexpr int                   kThreads = 4;
    constexpr int                   kLines   = 50;
    const SimulationExtensionOutput output   = SimulationExtensionOutput::standard();
    ::testing::internal::CaptureStdout();
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t)
        {
            threads.emplace_back([&output, t] {
                for (int i = 0; i < kLines; ++i)
                {
                    output.printLine(
                        std::format("thread {} line {} {}", t, i, std::string(40, 'x')));
                }
            });
        }
    }
    const std::string              text  = ::testing::internal::GetCapturedStdout();
    const std::vector<std::string> lines = QtRocket::Strings::split(text, '\n');
    std::size_t                    whole = 0;
    for (const std::string& line : lines)
    {
        whole += line.starts_with("thread ") && line.ends_with(std::string(40, 'x')) ? 1U : 0U;
    }
    EXPECT_EQ(whole, static_cast<std::size_t>(kThreads * kLines)) << text;
}

// A test's: the lines go nowhere (the standard output gets nothing), and there is no CSV
// directory, so CSVSave writes nothing.
TEST(SimulationExtensionOutput, TheQuietOutputDiscardsTheLinesAndHasNoCsvDirectory)
{
    const SimulationExtensionOutput output = SimulationExtensionOutput::quiet();
    ::testing::internal::CaptureStdout();
    output.printLine("Simulation starting.");
    EXPECT_EQ(::testing::internal::GetCapturedStdout(), "");
    EXPECT_EQ(output.csvDirectory(), std::nullopt);
}

// An output of functions of its own; a copy shares what they refer to, and an empty function
// discards the lines or gives no directory.
TEST(SimulationExtensionOutput, AnOutputOfItsOwnHandsOnTheLinesAndTheDirectory)
{
    const CapturingExtensionOutput  captured(std::filesystem::path("some") / "where");
    const SimulationExtensionOutput output = captured.output();
    SimulationExtensionOutput       copy   = SimulationExtensionOutput::quiet();
    copy                                   = output;
    output.printLine("one");
    copy.printLine("two");
    EXPECT_EQ(captured.lines(), (std::vector<std::string>{"one", "two"}));
    EXPECT_EQ(copy.csvDirectory(), std::filesystem::path("some") / "where");
    EXPECT_EQ(CapturingExtensionOutput().output().csvDirectory(), std::nullopt);

    const SimulationExtensionOutput empty{SimulationExtensionOutput::LineSink(),
                                          SimulationExtensionOutput::CsvDirectorySource()};
    empty.printLine("nothing");
    EXPECT_EQ(empty.csvDirectory(), std::nullopt);
    const SimulationExtensionOutput none{[](std::string_view /*line*/) { },
                                         [] { return std::optional<std::filesystem::path>(); }};
    EXPECT_EQ(none.csvDirectory(), std::nullopt);
}

}  // namespace
