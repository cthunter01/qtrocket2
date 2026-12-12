#pragma once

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

/// An extension that prints a summary of the simulation's progress after every step
/// (OpenRocket's simulation/extension/example/PrintSimulation). It has no configuration.
///
/// The run: initialize() adds a listener to the conditions, which prints, as Java prints them
/// (every number with %.3f is Strings::formatFixed(value, 3), every Coordinate its toString(),
/// "(x,y,z)" with five decimals each):
/// - for every flight event, before it is handled (handleFlightEvent(), ALTITUDE included):
///   "*** handleEvent *** <FlightEvent::toString()> position=<the rocket's position>
///   velocity=<its velocity>";
/// - after every step two lines: "*** stepTaken *** time=<the simulation time, %.3f>
///   position=<the position> velocity=<the velocity>=<the speed, %.3f>", and 18 spaces and
///   "thrust=<%.3f>N drag==<%.3f>N mass=<%.3f>kg accZ=<%.3f>m/s2 acc=<%.3f>m/s2", the last values
///   of the thrust, the drag force, the mass, the vertical and the total acceleration in the
///   flight data branch (NaN for a value the branch does not have yet).
/// The lines go to the extension's SimulationExtensionOutput (OpenRocket prints them to the
/// standard output), which the extension is made with and its clone() keeps. A number of the
/// first kind of line is Java's Double.toString() as Strings::javaDoubleToString() gives it,
/// which may write other digits than JDK 17 (see there). The listener handles every event
/// (handleFlightEvent() returns true) and changes nothing in the simulation.
///
/// Not safe in a Monte Carlo analysis (it writes: isMonteCarloSafe() is false, as in Java).
///
/// Deviations from OpenRocket:
/// - The lines go to the injected output (see SimulationExtensionOutput), not to System.out.
/// - The constructor is public and takes the output (Java: the provider's injector makes the
///   extension).
class PrintSimulation final : public AbstractSimulationExtension
{
public:
    /// OpenRocket's class name: the id a .ork file names the extension by.
    static constexpr std::string_view kId =
        "info.openrocket.core.simulation.extension.example.PrintSimulation";

    /// An extension whose listener prints to @p output.
    explicit PrintSimulation(SimulationExtensionOutput output);

    /// Adds the printing listener, with the output, to @p conditions.
    void initialize(SimulationConditions& conditions) override;

    /// "Print Simulation Values".
    [[nodiscard]] std::string getName() const override;

    /// "Print summary of simulation progress to standard output after every step".
    [[nodiscard]] std::optional<std::string> getDescription() const override;

    /// A copy with the configuration and the output (see AbstractSimulationExtension: no
    /// connections to changed()).
    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override;

    /// Where the listener prints its lines.
    [[nodiscard]] const SimulationExtensionOutput& getOutput() const noexcept { return m_output; }

private:
    SimulationExtensionOutput m_output;
};

}  // namespace QtRocket
