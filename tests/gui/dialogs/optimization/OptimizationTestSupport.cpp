#include "dialogs/optimization/OptimizationTestSupport.h"

#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Gui::Test
{

const Simulation* OptimizationExample::firstSimulation() const
{
    // The document keeps holding it.
    return copy->getSimulationCount() == 0 ? nullptr : copy->getSimulation(0).get();
}

const RocketComponent& OptimizationExample::rocket() const
{
    return copy->getRocket();
}

std::optional<OptimizationExample> loadOptimizationExample(std::string_view file)
{
    const QtRocket::Test::GoldenExample* const example = QtRocket::Test::findGoldenExample(file);
    if (example == nullptr)
    {
        ADD_FAILURE() << file << ": no such example";
        return std::nullopt;
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << file << ": " << loaded.error().message;
        return std::nullopt;
    }
    OptimizationExample result{.loaded = std::move(*loaded), .copy = nullptr, .modifiers = {}};
    result.copy = result.loaded.document->copy();
    if (!settleAutomaticDimensions(result.copy->getRocket()).has_value())
    {
        ADD_FAILURE() << file << ": the copy does not settle";
        return std::nullopt;
    }
    result.modifiers = DefaultSimulationModifierService::getModifiers(*result.copy);
    return result;
}

std::shared_ptr<SimulationModifier> optimizationModifierOf(
    const std::vector<std::shared_ptr<SimulationModifier>>& modifiers,
    const RocketComponent& component, std::string_view name)
{
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        if (modifier->getRelatedComponent().id == component.getId() && modifier->getName() == name)
        {
            return modifier;
        }
    }
    ADD_FAILURE() << "no modifier " << name << " of " << component.getName();
    return nullptr;
}

}  // namespace QtRocket::Gui::Test
