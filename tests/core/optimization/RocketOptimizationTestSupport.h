#pragma once

// What the tests of the rocket optimization layer (tests/core/optimization) share: three rows of
// OpenRocket's modifier table (SimulationModifierDefinitions'), components found by name, modifiers
// with the service's default range, the example "A simple model rocket" as the probe
// rocket-optimization loads it, and a relative comparison of doubles. Test-only.

#include <memory>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/simulation/Simulation.h"

namespace QtRocket
{
class Rocket;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// OpenRocket's row "optimization.modifier.trapezoidfinset.height" (UNITS_LENGTH, multiplier 1,
/// TrapezoidFinSet's Height; DefaultSimulationModifierService.java:75), looked up in the
/// production table SimulationModifierDefinitions::forKind() (a BugError when it is missing).
[[nodiscard]] ComponentModifierDefinition trapezoidFinSetHeightDefinition();

/// OpenRocket's row "optimization.modifier.nosecone.length" (UNITS_LENGTH, multiplier 1,
/// NoseCone's Length; DefaultSimulationModifierService.java:59), from forKind() as above.
[[nodiscard]] ComponentModifierDefinition noseConeLengthDefinition();

/// OpenRocket's row "optimization.modifier.bodytube.outerDiameter" (UNITS_LENGTH, multiplier 2,
/// BodyTube's OuterRadius, gated by isOuterRadiusAutomatic;
/// DefaultSimulationModifierService.java:69), from forKind() as above.
[[nodiscard]] ComponentModifierDefinition bodyTubeOuterDiameterDefinition();

/// The first component named @p name in @p rocket, in tree order; null when there is none.
[[nodiscard]] RocketComponent* optimizationComponentNamed(Rocket& rocket, std::string_view name);

/// The modifier of @p definition for @p component with OpenRocket's default range
/// (DefaultSimulationModifierService.setDefaultMinMax(): the minimum the current value in
/// @p simulation divided by 2, then the maximum the current value times 2).
[[nodiscard]] std::shared_ptr<ComponentModifier> modifierWithDefaultRange(
    const ComponentModifierDefinition& definition, const RocketComponent& component,
    const Simulation& simulation);

/// "A simple model rocket" as the probe rocket-optimization optimizes it: the example of
/// data/examples, loaded and settled as the goldens describe it (OpenRocket computes its automatic
/// dimensions as it goes), its first simulation, and the modifiers of its fin set's height and its
/// nose cone's length with the service's default ranges ([0.015, 0.06] and [0.05, 0.2] m).
struct SimpleModelRocketOptimization
{
    LoadedDocument                     loaded;
    std::shared_ptr<Simulation>        simulation;
    std::shared_ptr<ComponentModifier> height;
    std::shared_ptr<ComponentModifier> length;
};

/// Loads SimpleModelRocketOptimization; null, and a failure of the test, when it does not load.
[[nodiscard]] std::unique_ptr<SimpleModelRocketOptimization> loadSimpleModelRocketOptimization();

/// loadSimpleModelRocketOptimization() with its simulation at the stable step without wind: 0.01 s,
/// no average wind and no turbulence, a fixed seed (the chaotic-flight rule: a fresh flight only
/// so, and compared with another flight of this process only).
[[nodiscard]] std::unique_ptr<SimpleModelRocketOptimization>
loadStableSimpleModelRocketOptimization();

/// The probe's evaluation copy of @p rocket at the point (@p height, @p length) of its two
/// modifiers: a duplicateForIndependentSimulation() of its simulation, modified.
[[nodiscard]] std::unique_ptr<Simulation> simpleModelRocketCopyAt(
    const SimpleModelRocketOptimization& rocket, double height, double length);

/// Whether @p actual equals @p expected within @p relative of |@p expected| (exactly when
/// @p expected is 0; NaN equals NaN).
[[nodiscard]] testing::AssertionResult relativelyEqualOptimizationValue(double expected,
                                                                        double actual,
                                                                        double relative);

}  // namespace QtRocket::Test
