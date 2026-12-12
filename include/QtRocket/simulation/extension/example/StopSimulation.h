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

/// A simulation listener that stops the simulation after a specified number of steps or after a
/// specified amount of simulation time (OpenRocket's simulation/extension/example/StopSimulation).
///
/// The configuration (the keys of the Config, which a .ork file stores, with the defaults a
/// getter returns while the key is absent or holds no number; a number that is no integer is
/// cut to one, as Java's Number.intValue() cuts it):
/// - "reportRate" (500): every this many steps the listener reports its progress;
/// - "stopStep" (5000): the step at which the simulation ends at the latest;
/// - "stopTime" (10 s): the simulation time at which the simulation ends at the latest.
///
/// The run: initialize() adds a listener to the conditions, which counts the steps after which
/// its postStep() hook is called, from 1.
/// - When the LAUNCH event is handled, it prints "Simulation starting." and starts its clock.
/// - After every step whose count is a multiple of the report rate, it prints
///   "Step <count, %4d>, time=<the simulation time, %.3f>, took <us> us/step (avg. <us> us/step)",
///   the wall-clock time per step since the last report and since the launch (in whole
///   microseconds: not deterministic).
/// - After a step that reaches the stop time (the simulation time is at least the stop time) or
///   the stop step, it prints "Stopping simulation, step=<count> time=<the simulation time,
///   %.3f>" and adds the event SIMULATION_END at the simulation time straight to the event queue
///   of the status (not through the engine's addEvent()), which ends the branch as OpenRocket's
///   engine ends it: without a GROUND_HIT, and with the flight data ending at the row the
///   stopping step started from.
/// The lines go to the extension's SimulationExtensionOutput (OpenRocket prints them to the
/// standard output), which the extension is made with and its clone() keeps. As in Java the
/// listener is cloned with the status of the simulation (see SimulationListener, "Clones"), and
/// the step count is a value member: a clone counts on from the count it was made with, so the
/// branch of a separated stage counts on from the separation.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 138: a report rate of 0 ends Java's run with an ArithmeticException (a
///   division by zero) at the first step, which its run dialog shows as an error; a negative
///   one reports every |rate| steps with a negative time per step. Here a report rate of 0 or
///   below never reports, and the run goes on (as with any other rate, without the reports).
/// - The setters emit changed() (Java's fire no event): QtRocket's configurator dialog binds its
///   fields to the extension and hears its changes through that signal, as it hears AirStart's
///   and RollControl's.
/// - The listener takes the three settings when initialize() makes it; Java's listener is an
///   inner class that reads them from the extension at every step. They cannot change during a
///   run of Simulation::simulate(), and a listener that outlives its extension stays valid.
/// - The lines go to the injected output (see SimulationExtensionOutput), not to System.out.
/// - The wall clock is std::chrono::steady_clock (Java: System.nanoTime()).
/// - The constructor is public and takes the output (Java: the provider's injector makes the
///   extension).
class StopSimulation final : public AbstractSimulationExtension
{
public:
    /// OpenRocket's class name: the id a .ork file names the extension by.
    static constexpr std::string_view kId =
        "info.openrocket.core.simulation.extension.example.StopSimulation";

    /// An extension with an empty configuration (every getter returns its default) whose
    /// listener prints to @p output.
    explicit StopSimulation(SimulationExtensionOutput output);

    /// Adds the stop listener, with the three settings and the output as they are now, to
    /// @p conditions.
    void initialize(SimulationConditions& conditions) override;

    /// "Stop Simulation".
    [[nodiscard]] std::string getName() const override;

    /// OpenRocket's description, verbatim, its typo included: "Stop simulafter at a configurable
    /// simulation time or step count".
    [[nodiscard]] std::optional<std::string> getDescription() const override;

    /// A copy with the configuration and the output (see AbstractSimulationExtension: no
    /// connections to changed()).
    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override;

    /// Every how many steps the listener reports its progress; 0 or below never (bug 138).
    [[nodiscard]] int getReportRate() const;
    void              setReportRate(int reportRate);

    /// The step at which the simulation ends at the latest.
    [[nodiscard]] int getStopStep() const;
    void              setStopStep(int stopStep);

    /// The simulation time at which the simulation ends at the latest, s. Each setter stores
    /// its value in the configuration (an Integer, as Java's) and emits changed() (always; see
    /// the class comment).
    [[nodiscard]] int getStopTime() const;
    void              setStopTime(int stopTime);

    /// Where the listener prints its lines.
    [[nodiscard]] const SimulationExtensionOutput& getOutput() const noexcept { return m_output; }

private:
    SimulationExtensionOutput m_output;
};

}  // namespace QtRocket
