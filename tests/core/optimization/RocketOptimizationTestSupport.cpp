#include "optimization/RocketOptimizationTestSupport.h"

#include <cmath>
#include <format>
#include <memory>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/SimulationModifierDefinitions.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Test
{

namespace
{

/// The row of OpenRocket's table (SimulationModifierDefinitions::forKind()) for @p kind with the
/// name key @p nameKey.
[[nodiscard]] ComponentModifierDefinition optimizationTableRow(ComponentKind    kind,
                                                               std::string_view nameKey)
{
    for (const ComponentModifierDefinition& definition :
         SimulationModifierDefinitions::forKind(kind))
    {
        if (definition.texts.nameKey == nameKey)
        {
            return definition;
        }
    }
    bug(std::format("no row {} in the modifier table", nameKey));
}

}  // namespace

ComponentModifierDefinition trapezoidFinSetHeightDefinition()
{
    return optimizationTableRow(ComponentKind::TRAPEZOID_FIN_SET,
                                "optimization.modifier.trapezoidfinset.height");
}

ComponentModifierDefinition noseConeLengthDefinition()
{
    return optimizationTableRow(ComponentKind::NOSE_CONE, "optimization.modifier.nosecone.length");
}

ComponentModifierDefinition bodyTubeOuterDiameterDefinition()
{
    return optimizationTableRow(ComponentKind::BODY_TUBE,
                                "optimization.modifier.bodytube.outerDiameter");
}

RocketComponent* optimizationComponentNamed(Rocket& rocket, std::string_view name)
{
    RocketComponent* found = nullptr;
    rocket.forEach([&found, name](RocketComponent& component) {
        if (found == nullptr && component.getName() == name)
        {
            found = &component;
        }
    });
    return found;
}

std::shared_ptr<ComponentModifier> modifierWithDefaultRange(
    const ComponentModifierDefinition& definition, const RocketComponent& component,
    const Simulation& simulation)
{
    auto modifier = std::make_shared<ComponentModifier>(definition, component.getId());
    const Result<double> current = modifier->getCurrentSIValue(simulation);
    if (!current.has_value())
    {
        ADD_FAILURE() << current.error().message;
        return modifier;
    }
    modifier->setMinValue(*current / 2.0);
    modifier->setMaxValue(*current * 2.0);
    return modifier;
}

std::unique_ptr<SimpleModelRocketOptimization> loadSimpleModelRocketOptimization()
{
    const GoldenExample* const example = findGoldenExample("A simple model rocket.ork");
    if (example == nullptr)
    {
        ADD_FAILURE() << "no example A simple model rocket.ork";
        return nullptr;
    }
    Result<LoadedDocument> loaded = loadSettledGoldenExample(*example);
    if (!loaded.has_value() || loaded->document->getSimulationCount() == 0)
    {
        ADD_FAILURE() << "A simple model rocket.ork did not load";
        return nullptr;
    }
    auto rocket                         = std::make_unique<SimpleModelRocketOptimization>();
    rocket->loaded                      = std::move(*loaded);
    rocket->simulation                  = rocket->loaded.document->getSimulation(0);
    Rocket&                      design = rocket->loaded.document->getRocket();
    const RocketComponent* const fins   = optimizationComponentNamed(design, "Trapezoidal fin set");
    const RocketComponent* const nose   = optimizationComponentNamed(design, "Nose cone");
    if (fins == nullptr || nose == nullptr)
    {
        ADD_FAILURE() << "A simple model rocket.ork has no fin set or nose cone";
        return nullptr;
    }
    rocket->height =
        modifierWithDefaultRange(trapezoidFinSetHeightDefinition(), *fins, *rocket->simulation);
    rocket->length =
        modifierWithDefaultRange(noseConeLengthDefinition(), *nose, *rocket->simulation);
    return rocket;
}

std::unique_ptr<SimpleModelRocketOptimization> loadStableSimpleModelRocketOptimization()
{
    std::unique_ptr<SimpleModelRocketOptimization> rocket = loadSimpleModelRocketOptimization();
    if (rocket != nullptr)
    {
        SimulationOptions& options = rocket->simulation->getOptions();
        options.setTimeStep(0.01);
        options.setWindModelType(WindModelType::AVERAGE);
        options.getAverageWindModel().setAverage(0);
        options.getAverageWindModel().setStandardDeviation(0);
        options.setRandomSeed(0);
        options.setRandomSeedFixed(true);
    }
    return rocket;
}

std::unique_ptr<Simulation> simpleModelRocketCopyAt(const SimpleModelRocketOptimization& rocket,
                                                    double height, double length)
{
    std::unique_ptr<Simulation> copy = rocket.simulation->duplicateForIndependentSimulation();
    const Result<void>          modifiedHeight = rocket.height->modify(*copy, height);
    const Result<void>          modifiedLength = rocket.length->modify(*copy, length);
    if (!modifiedHeight.has_value() || !modifiedLength.has_value())
    {
        ADD_FAILURE() << "the copy of A simple model rocket could not be modified";
    }
    return copy;
}

testing::AssertionResult relativelyEqualOptimizationValue(double expected, double actual,
                                                          double relative)
{
    if ((std::isnan(expected) && std::isnan(actual)) || expected == actual)
    {
        return testing::AssertionSuccess();
    }
    if (expected != 0.0 && std::abs(actual - expected) <= relative * std::abs(expected))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << std::format("{:.17g}, not {:.17g} (within a relative {})",
                                                      actual, expected, relative);
}

}  // namespace QtRocket::Test
