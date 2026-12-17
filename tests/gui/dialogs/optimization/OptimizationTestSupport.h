#pragma once

// What the tests of the rocket optimizer's dialogs share (dialogs/optimization/): an example design
// as the Rocket optimization dialog sees it, its working copy and the copy's simulation modifiers.

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/SimulationModifier.h"

namespace QtRocket
{
class RocketComponent;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// An example design as the Rocket optimization dialog sees it, as the optimizer pins took it
/// (OptimizerPins.h): loaded and settled as the core's goldens load it
/// (QtRocket::Test::loadSettledGoldenExample()), its working copy (OpenRocketDocument::copy(),
/// settled) and the copy's simulation modifiers (DefaultSimulationModifierService::
/// getModifiers()). The copy goes before the loaded design, whose simulations' preferences its
/// own share.
struct OptimizationExample
{
    LoadedDocument                                   loaded;
    std::unique_ptr<OpenRocketDocument>              copy;
    std::vector<std::shared_ptr<SimulationModifier>> modifiers;

    /// The copy's first simulation (the dialog's simulation at first), or null.
    [[nodiscard]] const Simulation* firstSimulation() const;
    /// The copy's rocket.
    [[nodiscard]] const RocketComponent& rocket() const;
};

/// The example @p file of data/examples ("A simple model rocket.ork") as OptimizationExample;
/// nullopt, and a test failure, when it cannot be loaded or settled.
[[nodiscard]] std::optional<OptimizationExample> loadOptimizationExample(std::string_view file);

/// The modifier of @p modifiers of the component @p component whose English name is @p name
/// ("Length"); null, and a test failure, when there is none.
[[nodiscard]] std::shared_ptr<SimulationModifier> optimizationModifierOf(
    const std::vector<std::shared_ptr<SimulationModifier>>& modifiers,
    const RocketComponent& component, std::string_view name);

}  // namespace QtRocket::Gui::Test
