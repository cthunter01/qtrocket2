#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

namespace QtRocket
{

class SimulationConditions;

/// An extension that writes a fixed set of flight variables to a CSV file while the simulation
/// runs (OpenRocket's simulation/extension/example/CSVSave). It has no configuration, and its
/// name is "CSVSave" (Java's default: the class's simple name).
///
/// The run: initialize() adds a listener to the conditions, which
/// - when the simulation starts (startSimulation()), creates the file "simulation-NNN.csv" (Java's
///   "simulation-%03d.csv": "simulation-001.csv", ..., "simulation-1000.csv") with the first number
///   from 1 whose name no entry of the directory has, and writes the header line kHeader: "# "
///   and the 30 column names of kColumns, separated by ',';
/// - for every flight event but ALTITUDE (handleFlightEvent(), before the event is handled),
///   writes "# Event <FlightEvent::toString()>";
/// - after every step (postStep()), writes the 30 values of kColumns separated by ',', each as
///   Java's Double.toString() as Strings::javaDoubleToString() gives it (which may write other
///   digits than JDK 17: compare the numbers, not the text): TIME, the simulation time;
///   POSITION_X to ALTITUDE and VELOCITY_X to VELOCITY_Z, the rocket's position and velocity in
///   the status; CONTROL_ANGLE, the cant of the first fin set named "CONTROL" in the simulated
///   rocket (in pre-order, the rocket first), 0 without one; the others the last value of their
///   flight data type in the branch (NaN for one the branch does not have yet): THETA
///   TYPE_ORIENTATION_THETA, PHI TYPE_ORIENTATION_PHI, AOA TYPE_AOA, ROLLRATE TYPE_ROLL_RATE,
///   PITCHRATE TYPE_PITCH_RATE, PITCHMOMENT TYPE_PITCH_MOMENT_COEFF, YAWMOMENT
///   TYPE_YAW_MOMENT_COEFF, ROLLMOMENT TYPE_ROLL_MOMENT_COEFF, NORMALFORCE
///   TYPE_NORMAL_FORCE_COEFF, SIDEFORCE TYPE_SIDE_FORCE_COEFF, AXIALFORCE TYPE_DRAG_FORCE,
///   WINDSPEED TYPE_WIND_VELOCITY, WINDDIRECTION TYPE_WIND_DIRECTION, PITCHDAMPING
///   TYPE_PITCH_DAMPING_MOMENT_COEFF, CA TYPE_AXIAL_DRAG_COEFF, CD TYPE_DRAG_COEFF, CDpressure
///   TYPE_PRESSURE_DRAG_COEFF, CDfriction TYPE_FRICTION_DRAG_COEFF, CDbase TYPE_BASE_DRAG_COEFF,
///   MACH TYPE_MACH_NUMBER, RE TYPE_REYNOLDS_NUMBER and MASS TYPE_MASS;
/// - when the simulation ends (endSimulation(), also after an exception), closes the file.
/// Every line is flushed when it is written, as Java's println() and flush() do. The listener
/// handles every event (handleFlightEvent() returns true) and changes nothing in the simulation
/// but, when its file cannot be created or opened, the flight's warnings (and the SIM_WARN event
/// that the warning queues; see below).
///
/// The file belongs to one run: the listener that initialize() makes opens its own, and the
/// clones of that listener (those of the branches of a separated stage) write into the same one,
/// as Java's clones of the inner listener share the extension's field. A clone of the extension
/// (a run on another thread, a duplicated simulation) makes a listener of its own, and so a file
/// of its own.
///
/// Where the file goes: the directory the extension's SimulationExtensionOutput gives
/// (csvDirectory(), asked when the simulation starts; OpenRocket: the current directory of the
/// process, which standard() gives too). The file is created exclusively, so that two
/// simulations that start at once (QtRocket runs simulations on several threads: the
/// SimulationRunner's workers, the design view's estimate) never take the same name: as Java's
/// File.createNewFile(), the name is taken only when no entry of that name exists, atomically
/// (POSIX open() with O_CREAT | O_EXCL; _wsopen_s() with _O_CREAT | _O_EXCL on Windows, where
/// the "access denied" of a name that a directory has counts as an existing entry, as Java's
/// WinNTFileSystem counts it), and another process's file of that name is never overwritten
/// either. The file is then written in binary mode with '\n' line ends.
///
/// When the file cannot be created or opened (the directory does not exist or cannot be written
/// to; or the output has no directory: SimulationExtensionOutput::quiet() has none), the listener
/// adds the warning "Error Opening File: <the file>: <why>" (kOpenFailurePrefix, the file's path
/// or, without a directory, its name, and the reason; HIGH priority) to the flight through the
/// status, which also queues a SIM_WARN event, as for every warning of a flight; nothing is
/// written, and the simulation goes on. A line that cannot be written later (a full disk) is lost
/// silently, as Java's PrintStream loses it.
///
/// Not safe in a Monte Carlo analysis (it writes: isMonteCarloSafe() is false, as in Java).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 141: when the file cannot be created or opened, Java shows an error dialog
///   ("Error Opening File: <the file>" with "Error Opening File:" and the exception's message)
///   from the simulation thread, off Swing's event thread, which blocks the simulation until it
///   is closed. Here that failure is the flight warning above, never a dialog.
/// - The file goes into the directory of the injected output (see SimulationExtensionOutput), not
///   always into the current directory.
/// - The lines end with '\n' on every platform; Java's println() writes the platform's line
///   separator ("\r\n" on Windows).
/// - Java's log messages (the file's name, every line logged, the warning about a file a
///   previous run left open) are not written: QtRocket has no log.
/// - The listener takes the output when initialize() makes it; Java's inner listener reads the
///   extension's fields.
/// - The constructor is public and takes the output (Java: the provider's injector makes the
///   extension).
class CSVSave final : public AbstractSimulationExtension
{
public:
    /// OpenRocket's class name: the id a .ork file names the extension by.
    static constexpr std::string_view kId =
        "info.openrocket.core.simulation.extension.example.CSVSave";

    /// The names of the 30 columns, in the order of the values of a line (Java: the constants of
    /// CSVSave.Types, in their order).
    static constexpr std::array<std::string_view, 30> kColumns{
        "TIME",         "POSITION_X", "POSITION_Y",  "ALTITUDE",      "VELOCITY_X",
        "VELOCITY_Y",   "VELOCITY_Z", "THETA",       "PHI",           "AOA",
        "ROLLRATE",     "PITCHRATE",  "PITCHMOMENT", "YAWMOMENT",     "ROLLMOMENT",
        "NORMALFORCE",  "SIDEFORCE",  "AXIALFORCE",  "WINDSPEED",     "WINDDIRECTION",
        "PITCHDAMPING", "CA",         "CD",          "CDpressure",    "CDfriction",
        "CDbase",       "MACH",       "RE",          "CONTROL_ANGLE", "MASS"};

    /// The first line of a file: "# " and the names of kColumns separated by ','.
    static constexpr std::string_view kHeader =
        "# TIME,POSITION_X,POSITION_Y,ALTITUDE,VELOCITY_X,VELOCITY_Y,VELOCITY_Z,THETA,PHI,AOA,"
        "ROLLRATE,PITCHRATE,PITCHMOMENT,YAWMOMENT,ROLLMOMENT,NORMALFORCE,SIDEFORCE,AXIALFORCE,"
        "WINDSPEED,WINDDIRECTION,PITCHDAMPING,CA,CD,CDpressure,CDfriction,CDbase,MACH,RE,"
        "CONTROL_ANGLE,MASS";

    /// What the warning of a file that cannot be created or opened starts with (Java's title of
    /// its error dialog, which the file's name follows).
    static constexpr std::string_view kOpenFailurePrefix = "Error Opening File: ";

    /// An extension whose files go into the CSV directory of @p output.
    explicit CSVSave(SimulationExtensionOutput output);

    /// Adds the listener that writes the file, with the output, to @p conditions.
    void initialize(SimulationConditions& conditions) override;

    /// OpenRocket's description, verbatim, its trailing space included: "dump a CSV file with a
    /// predetermined set of flight variables to a CSV file while running. ...".
    [[nodiscard]] std::optional<std::string> getDescription() const override;

    /// A copy with the configuration and the output (see AbstractSimulationExtension: no
    /// connections to changed()).
    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override;

    /// Where the listener creates its files.
    [[nodiscard]] const SimulationExtensionOutput& getOutput() const noexcept { return m_output; }

    /// The name of the file of number @p number: "simulation-001.csv" for 1 (Java's
    /// String.format("simulation-%03d.csv", number)).
    [[nodiscard]] static std::string fileName(int number);

private:
    SimulationExtensionOutput m_output;
};

}  // namespace QtRocket
