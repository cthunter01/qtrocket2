#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string_view>

namespace QtRocket
{

/// Where the simulation extensions that report put what they report: the lines that
/// OpenRocket's PrintSimulation and StopSimulation print to the standard output
/// (System.out.println() and printf()), and the directory in which CSVSave creates its files
/// "simulation-NNN.csv" (OpenRocket: the current directory of the process). It has no
/// counterpart in OpenRocket, whose extensions write there directly; QtRocket injects both, so
/// that a test can run them without writing to the standard output or to the current directory.
///
/// A program's output is standard(): each line printed whole to the standard output, the CSV
/// directory the current directory, as in OpenRocket. A test's is quiet() (lines discarded, no
/// CSV directory) or one made of functions of its own (a sink that keeps the lines, a temporary
/// directory).
///
/// How an extension gets it: SimulationExtensionRegistry::bundled() hands an output to the
/// providers of the extensions that report, each provider to every extension it makes, and an
/// extension's clone() keeps the output of the extension it copies (as do the copies a
/// simulation makes of its extensions: a run on another thread, undo, a duplicated simulation).
/// The listener an extension adds to a run takes a copy, so that it stays valid when it
/// outlives the extension. There is no process-wide output.
///
/// It is a value: a copy holds copies of the two functions, which share whatever the functions
/// refer to (a capturing sink's lines, say).
///
/// Threads: the listeners of the extensions call printLine() and csvDirectory() on the threads
/// that run simulations (SimulationRunner's workers), several at once, so both functions must be
/// safe to call from any thread at the same time. standard()'s and quiet()'s are.
class SimulationExtensionOutput
{
public:
    /// Takes one line of an extension's text, without its line end. Called concurrently from
    /// the simulation threads (see the class comment). Must not throw.
    using LineSink = std::function<void(std::string_view line)>;

    /// Gives the directory in which CSVSave creates its files, or nullopt when there is none
    /// (CSVSave then gives a flight warning and writes nothing). Asked when a simulation starts,
    /// concurrently from the simulation threads (see the class comment). Must not throw.
    using CsvDirectorySource = std::function<std::optional<std::filesystem::path>()>;

    /// An output whose lines go to @p lines and whose CSV directory @p csvDirectory gives. An
    /// empty @p lines discards every line, and an empty @p csvDirectory gives no directory.
    SimulationExtensionOutput(LineSink lines, CsvDirectorySource csvDirectory);

    /// The program's output, as OpenRocket's: every line is printed whole to the standard
    /// output with its line end ('\n') and flushed at once, one line at a time (a mutex keeps the
    /// lines of simulations that run at once from mixing); a failure to write is ignored, as
    /// Java's System.out ignores it. The CSV directory is the current directory of the process
    /// (std::filesystem::current_path()) when it is asked, which is when a simulation starts,
    /// and nullopt when that fails (the current directory was removed, say).
    [[nodiscard]] static SimulationExtensionOutput standard();

    /// An output that discards every line and has no CSV directory: a test's, so that a run of
    /// an extension that reports writes nothing.
    [[nodiscard]] static SimulationExtensionOutput quiet();

    /// Hands @p line (without its line end) to the line sink; nothing with an empty sink.
    void printLine(std::string_view line) const;

    /// The directory in which CSVSave creates its files now; nullopt when there is none.
    [[nodiscard]] std::optional<std::filesystem::path> csvDirectory() const;

private:
    LineSink           m_lines;
    CsvDirectorySource m_csvDirectory;
};

}  // namespace QtRocket
