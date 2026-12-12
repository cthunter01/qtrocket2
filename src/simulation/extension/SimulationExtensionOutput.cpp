#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

#include <cstdio>
#include <filesystem>
#include <mutex>
#include <optional>
#include <print>
#include <string_view>
#include <system_error>
#include <utility>

namespace QtRocket
{

namespace
{

/// standard()'s line sink: @p line and '\n' to the standard output at once, then flushed.
void printToStandardOutput(std::string_view line)
{
    // The process has one standard output, so every standard() output takes the same lock: the
    // lines of simulations that run at once come out whole and one after the other.
    static std::mutex      s_mutex;
    const std::scoped_lock lock(s_mutex);
    try
    {
        std::print(stdout, "{}\n", line);
    }
    catch (const std::system_error&)
    {
        // Java's System.out never throws: a failed write only sets its error flag.
        return;
    }
    static_cast<void>(std::fflush(stdout));
}

/// standard()'s CSV directory: the current directory of the process, or nullopt.
[[nodiscard]] std::optional<std::filesystem::path> currentDirectory()
{
    std::error_code                      error;
    std::optional<std::filesystem::path> directory(std::filesystem::current_path(error));
    if (error)
    {
        directory.reset();
    }
    return directory;
}

}  // namespace

SimulationExtensionOutput::SimulationExtensionOutput(LineSink           lines,
                                                     CsvDirectorySource csvDirectory)
  : m_lines(std::move(lines)), m_csvDirectory(std::move(csvDirectory))
{
}

SimulationExtensionOutput SimulationExtensionOutput::standard()
{
    return {&printToStandardOutput, &currentDirectory};
}

SimulationExtensionOutput SimulationExtensionOutput::quiet()
{
    return {LineSink(), CsvDirectorySource()};
}

void SimulationExtensionOutput::printLine(std::string_view line) const
{
    if (m_lines)
    {
        m_lines(line);
    }
}

std::optional<std::filesystem::path> SimulationExtensionOutput::csvDirectory() const
{
    if (!m_csvDirectory)
    {
        return std::nullopt;
    }
    return m_csvDirectory();
}

}  // namespace QtRocket
