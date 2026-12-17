#pragma once

#include <memory>
#include <vector>

namespace QtRocket
{
class SimulationExtension;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SimulationExtensionConfigurator;

/// QtRocket's configurators of simulation extensions (OpenRocket: the injector's
/// Set<SwingSimulationExtensionConfigurator>, the swing classes annotated @Plugin, which
/// SimulationOptionsPanel.findConfigurator() searches): AirStartConfigurator,
/// RollControlConfigurator and StopSimulationConfigurator, in OpenRocket's order (ClassGraph's, by
/// class name). Each call makes new ones: a configurator holds no state, so nothing of this is
/// process-wide.
///
/// Deviation from OpenRocket: there are no configurators of the Java code and the scripting
/// extensions (JavaCodeConfigurator and ScriptingConfigurator: QtRocket keeps and saves those
/// extensions but never runs them, the user's decision U-M7-1 and O-M7-9), so they get no Configure
/// button. CSV Save, Damping moment and Print Simulation have none in OpenRocket either.
class SimulationExtensionConfigurators final
{
public:
    SimulationExtensionConfigurators() = delete;

    /// The configurators, in OpenRocket's order: Air-start's, Roll Control's, Stop Simulation's.
    [[nodiscard]] static std::vector<std::unique_ptr<SimulationExtensionConfigurator>> all();

    /// The first configurator of all() that supports @p extension (Java: findConfigurator()), or
    /// null when none does.
    [[nodiscard]] static std::unique_ptr<SimulationExtensionConfigurator> find(
        const SimulationExtension& extension);
};

}  // namespace QtRocket::Gui
