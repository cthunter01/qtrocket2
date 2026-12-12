#pragma once

// A SimulationExtensionOutput for the tests of the extensions that report (PrintSimulation,
// StopSimulation, CSVSave): it keeps the lines the extensions print, from whatever thread, and
// has the CSV directory the test gives it (a TestTempDir's) or none. Test-only.

#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

namespace QtRocket::Test
{

/// Keeps the lines of the outputs it makes (output()). The simulation threads may hand it lines
/// at once (a mutex guards them); a copy of the object and every output() share the lines.
class CapturingExtensionOutput
{
public:
    /// Outputs without a CSV directory.
    CapturingExtensionOutput() = default;

    /// Outputs whose CSV directory is @p csvDirectory.
    explicit CapturingExtensionOutput(std::filesystem::path csvDirectory)
      : m_csvDirectory(std::move(csvDirectory))
    {
    }

    /// An output to make an extension with: its lines are kept here.
    [[nodiscard]] SimulationExtensionOutput output() const
    {
        return {[captured = m_captured](std::string_view line) {
                    const std::scoped_lock lock(captured->mutex);
                    captured->lines.emplace_back(line);
                },
                [directory = m_csvDirectory] { return directory; }};
    }

    /// The lines so far, in the order they came.
    [[nodiscard]] std::vector<std::string> lines() const
    {
        const std::scoped_lock lock(m_captured->mutex);
        return m_captured->lines;
    }

private:
    struct Captured
    {
        std::mutex               mutex;
        std::vector<std::string> lines;
    };

    std::shared_ptr<Captured>            m_captured = std::make_shared<Captured>();
    std::optional<std::filesystem::path> m_csvDirectory;
};

}  // namespace QtRocket::Test
