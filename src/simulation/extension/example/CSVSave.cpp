#include "QtRocket/simulation/extension/example/CSVSave.h"

#include <array>
#include <cerrno>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "QtRocket/logging/MessagePriority.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/exception/SimulationException.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"

// The exclusive creation of a file (Java's File.createNewFile()): the C++ library has none
// (std::ios::noreplace is C++23 and not in every standard library QtRocket is built with), so
// the platform's own. Each branch is an #ifdef of its own.
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#endif
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace QtRocket
{

namespace
{

/// What createNewFile() did.
struct NewFile
{
    /// Whether the file was created (it did not exist before).
    bool created{false};
    /// Whether nothing was created because an entry of that name exists.
    bool exists{false};
    /// Why the file could not be created, when it was not and no entry of that name exists.
    std::error_code error;
};

/// Creates the empty file @p path when no entry of that name exists, atomically: Java's
/// File.createNewFile(), O_CREAT | O_EXCL.
[[nodiscard]] NewFile createNewFile(const std::filesystem::path& path)
{
    NewFile result;
#ifdef _WIN32
    int           descriptor = -1;
    const errno_t error =
        _wsopen_s(&descriptor, path.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _SH_DENYNO,
                  _S_IREAD | _S_IWRITE);
    if (error != 0)
    {
        // Windows refuses to create a file where a directory of that name is with "access
        // denied", which Java's createNewFile() (WinNTFileSystem) takes for an existing entry
        // when the name exists.
        std::error_code ignored;
        result.exists =
            error == EEXIST || (error == EACCES && std::filesystem::exists(path, ignored));
        result.error = std::error_code(error, std::generic_category());
        return result;
    }
    static_cast<void>(_close(descriptor));
#endif
#ifndef _WIN32
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): POSIX's open() takes the mode so
    const int descriptor = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (descriptor < 0)
    {
        const int error = errno;
        result.exists   = error == EEXIST;
        result.error    = std::error_code(error, std::generic_category());
        return result;
    }
    static_cast<void>(::close(descriptor));
#endif
    result.created = true;
    return result;
}

/// The warning of a file that cannot be created or opened: "Error Opening File: <file>: <why>"
/// (OpenRocket bug 141: Java's error dialog).
[[nodiscard]] Warning::Other openFailure(std::string_view file, std::string_view why)
{
    return Warning::fromString(std::format("{}{}: {}", CSVSave::kOpenFailurePrefix, file, why),
                               MessagePriority::HIGH);
}

/// The flight data types of the columns THETA to RE, in their order (Java: CSVSave.Types).
constexpr std::array<FlightDataTypeId, 21> kBranchColumns{
    FlightDataTypeId::TYPE_ORIENTATION_THETA,
    FlightDataTypeId::TYPE_ORIENTATION_PHI,
    FlightDataTypeId::TYPE_AOA,
    FlightDataTypeId::TYPE_ROLL_RATE,
    FlightDataTypeId::TYPE_PITCH_RATE,
    FlightDataTypeId::TYPE_PITCH_MOMENT_COEFF,
    FlightDataTypeId::TYPE_YAW_MOMENT_COEFF,
    FlightDataTypeId::TYPE_ROLL_MOMENT_COEFF,
    FlightDataTypeId::TYPE_NORMAL_FORCE_COEFF,
    FlightDataTypeId::TYPE_SIDE_FORCE_COEFF,
    FlightDataTypeId::TYPE_DRAG_FORCE,
    FlightDataTypeId::TYPE_WIND_VELOCITY,
    FlightDataTypeId::TYPE_WIND_DIRECTION,
    FlightDataTypeId::TYPE_PITCH_DAMPING_MOMENT_COEFF,
    FlightDataTypeId::TYPE_AXIAL_DRAG_COEFF,
    FlightDataTypeId::TYPE_DRAG_COEFF,
    FlightDataTypeId::TYPE_PRESSURE_DRAG_COEFF,
    FlightDataTypeId::TYPE_FRICTION_DRAG_COEFF,
    FlightDataTypeId::TYPE_BASE_DRAG_COEFF,
    FlightDataTypeId::TYPE_MACH_NUMBER,
    FlightDataTypeId::TYPE_REYNOLDS_NUMBER,
};

/// The column CONTROL_ANGLE: the cant of the first fin set named "CONTROL" in the simulated
/// rocket, 0 without one (Java: Types.CONTROL_ANGLE, which walks the rocket's iterator()).
[[nodiscard]] double controlAngle(const SimulationStatus& status)
{
    for (const RocketComponent& component : status.getConfiguration().getRocket().subtree())
    {
        const auto* const finset = dynamic_cast<const FinSet*>(&component);
        if (finset != nullptr && component.getName() == "CONTROL")
        {
            return finset->getCantAngle();
        }
    }
    return 0;
}

/// Appends ',' and Double.toString(@p value) to @p line.
void appendValue(std::string& line, double value)
{
    line += ',';
    line += Strings::javaDoubleToString(value);
}

/// The line of the values of the columns after a step of @p status (Java: postStep()).
[[nodiscard]] std::string valueLine(const SimulationStatus& status)
{
    const std::shared_ptr<FlightDataBranch>& branch = status.getFlightDataBranch();
    if (branch == nullptr)
    {
        bug("The simulation status has no flight data branch");
    }
    const Coordinate& position = status.getRocketPosition();
    const Coordinate& velocity = status.getRocketVelocity();
    std::string       line     = Strings::javaDoubleToString(status.getSimulationTime());
    for (const double value :
         {position.x, position.y, position.z, velocity.x, velocity.y, velocity.z})
    {
        appendValue(line, value);
    }
    for (const FlightDataTypeId id : kBranchColumns)
    {
        appendValue(line, branch->getLast(FlightDataType::builtin(id)));
    }
    appendValue(line, controlAngle(status));
    appendValue(line, branch->getLast(FlightDataType::builtin(FlightDataTypeId::TYPE_MASS)));
    return line;
}

/// The file of one run, which the listener of the run and its clones share (Java: the field
/// output of the extension, which its inner listener and the listener's clones use).
struct CsvFile
{
    std::ofstream stream;

    /// Writes @p line and its line end and flushes (Java: println() and flush()). A failure is
    /// not reported, as Java's PrintStream does not report one.
    void writeLine(std::string_view line)
    {
        stream << line << '\n';
        stream.flush();
    }
};

/// Java's CSVSave.CSVSaveListener.
class CsvSaveListener final : public CloneableSimulationListener<CsvSaveListener>
{
public:
    explicit CsvSaveListener(SimulationExtensionOutput output) : m_output(std::move(output)) { }

    void startSimulation(SimulationStatus& status) override
    {
        // Just in case a prior run somehow failed to close the file.
        if (m_file->stream.is_open())
        {
            m_file->stream.close();
        }

        const std::optional<std::filesystem::path> directory = m_output.csvDirectory();
        if (!directory.has_value())
        {
            status.addWarning(openFailure(CSVSave::fileName(1), "no directory to create it in"));
            return;
        }
        // Construct filename, atomically create and open file
        for (int n = 1; n < std::numeric_limits<int>::max(); n++)
        {
            const std::filesystem::path file    = *directory / CSVSave::fileName(n);
            const NewFile               created = createNewFile(file);
            if (created.exists)
            {
                continue;
            }
            if (!created.created)
            {
                // OpenRocket bug 141: Java shows an error dialog from the simulation thread.
                status.addWarning(openFailure(pathToUtf8(file), created.error.message()));
                return;
            }
            m_file->stream.open(file, std::ios::binary | std::ios::trunc);
            if (!m_file->stream.is_open())
            {
                // OpenRocket bug 141, as above.
                status.addWarning(openFailure(pathToUtf8(file), "cannot open it for writing"));
                return;
            }
            // Write column headers
            m_file->writeLine(CSVSave::kHeader);
            return;
        }
        status.addWarning(
            openFailure(pathToUtf8(*directory / CSVSave::fileName(std::numeric_limits<int>::max())),
                        "every file name is taken"));
    }

    [[nodiscard]] bool handleFlightEvent(SimulationStatus& /*status*/,
                                         const FlightEvent& event) override
    {
        // ALTITUDE events are special in the sense that they are just used to schedule
        // simulation steps. We want to hear about all the others
        if (m_file->stream.is_open() && event.getType() != FlightEvent::Type::ALTITUDE)
        {
            m_file->writeLine("# Event " + event.toString());
        }
        return true;
    }

    void postStep(SimulationStatus& status) override
    {
        if (m_file->stream.is_open())
        {
            m_file->writeLine(valueLine(status));
        }
    }

    void endSimulation(SimulationStatus& /*status*/,
                       const SimulationException* /*exception*/) override
    {
        if (m_file->stream.is_open())
        {
            m_file->stream.close();
        }
    }

private:
    SimulationExtensionOutput m_output;
    std::shared_ptr<CsvFile>  m_file{std::make_shared<CsvFile>()};
};

}  // namespace

CSVSave::CSVSave(SimulationExtensionOutput output)
  : AbstractSimulationExtension(std::string(kId)), m_output(std::move(output))
{
}

void CSVSave::initialize(SimulationConditions& conditions)
{
    conditions.getSimulationListenerList().push_back(std::make_shared<CsvSaveListener>(m_output));
}

std::optional<std::string> CSVSave::getDescription() const
{
    return "dump a CSV file with a predetermined set of flight variables to a CSV file while "
           "running.  Note: this is an example of reading simulation variables from an "
           "extension, not a practical way of exporting them. If your actual goal is to dump the "
           "simulation variables, use the Export Data tab in the Edit simulation dialog ";
}

std::unique_ptr<SimulationExtension> CSVSave::clone() const
{
    return std::make_unique<CSVSave>(*this);
}

std::string CSVSave::fileName(int number)
{
    return std::format("simulation-{:03}.csv", number);
}

}  // namespace QtRocket
