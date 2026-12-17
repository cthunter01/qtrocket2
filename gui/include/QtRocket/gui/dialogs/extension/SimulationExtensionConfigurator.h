#pragma once

#include <memory>

class QWidget;

namespace QtRocket
{
class Simulation;
class SimulationExtension;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// A configurator of simulation extensions (OpenRocket's SwingSimulationExtensionConfigurator,
/// swing simulation/extension/): it tells whether it configures an extension (supports()) and
/// opens the dialog that does (configure()). QtRocket's configurators are those of
/// SimulationExtensionConfigurators (find(): Air-start, Roll Control and Stop Simulation, each on
/// AbstractSimulationExtensionConfigurator); the simulation settings' list of extensions gives an
/// extension a Configure button when one supports it.
///
/// Deviation from OpenRocket: configure() says whether the extension's configuration changed, so
/// that its caller can tell the simulation (Simulation::notifyExtensionsChanged(), OpenRocket bug
/// 136: a changed configuration makes the simulation's data outdated, the design modified, and
/// the settings dialog's Cancel undo it); Java's configure() returns nothing, and a configuration
/// changed in its dialog is no change of the simulation.
class SimulationExtensionConfigurator
{
public:
    SimulationExtensionConfigurator()                                                  = default;
    virtual ~SimulationExtensionConfigurator()                                         = default;
    SimulationExtensionConfigurator(const SimulationExtensionConfigurator&)            = delete;
    SimulationExtensionConfigurator& operator=(const SimulationExtensionConfigurator&) = delete;
    SimulationExtensionConfigurator(SimulationExtensionConfigurator&&)                 = delete;
    SimulationExtensionConfigurator& operator=(SimulationExtensionConfigurator&&)      = delete;

    /// Whether this configurator configures @p extension (Java: support(), an instanceof test of
    /// the extension's class).
    [[nodiscard]] virtual bool supports(const SimulationExtension& extension) const = 0;

    /// Opens a dialog that configures @p extension, an extension of @p simulation, modal for the
    /// whole application, over @p parent (Java: configure(extension, simulation, parent window);
    /// null for a dialog without a parent), and returns when it is closed. The edits are live:
    /// each changes the extension at once (its changed() is emitted), and closing the dialog,
    /// whichever way, keeps them.
    /// @return whether the extension's configuration differs from the one it had when the dialog
    ///         opened (Config::sameEntries(): the same keys with equal values of the same type, in
    ///         whatever order), which the caller tells @p simulation with
    ///         Simulation::notifyExtensionsChanged() (OpenRocket bug 136)
    /// @throws BugError when @p extension is null or the configurator does not support it
    [[nodiscard]] virtual bool configure(const std::shared_ptr<SimulationExtension>& extension,
                                         const Simulation& simulation, QWidget* parent) const = 0;
};

}  // namespace QtRocket::Gui
