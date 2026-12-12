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
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Test
{

ComponentModifierDefinition trapezoidFinSetHeightDefinition()
{
    return ComponentModifierDefinition{
        .texts         = {.nameKey        = "optimization.modifier.trapezoidfinset.height",
                          .name           = "Height",
                          .descriptionKey = "optimization.modifier.trapezoidfinset.height.desc",
                          .description    = "Optimize the height (semi-span) of the fin set."},
        .unitGroup     = UnitGroupId::LENGTH,
        .multiplier    = 1.0,
        .componentKind = ComponentKind::TRAPEZOID_FIN_SET,
        .getter =
            [](const RocketComponent& c) {
                return dynamic_cast<const TrapezoidFinSet&>(c).getHeight();
            },
        .setter    = [](RocketComponent& c,
                        double value) { dynamic_cast<TrapezoidFinSet&>(c).setHeight(value); },
        .automatic = nullptr};
}

ComponentModifierDefinition noseConeLengthDefinition()
{
    return ComponentModifierDefinition{
        .texts         = {.nameKey        = "optimization.modifier.nosecone.length",
                          .name           = "Length",
                          .descriptionKey = "optimization.modifier.nosecone.length.desc",
                          .description    = "Optimize the nose cone length."},
        .unitGroup     = UnitGroupId::LENGTH,
        .multiplier    = 1.0,
        .componentKind = ComponentKind::NOSE_CONE,
        .getter =
            [](const RocketComponent& c) { return dynamic_cast<const NoseCone&>(c).getLength(); },
        .setter    = [](RocketComponent& c,
                        double           value) { dynamic_cast<NoseCone&>(c).setLength(value); },
        .automatic = nullptr};
}

ComponentModifierDefinition bodyTubeOuterDiameterDefinition()
{
    return ComponentModifierDefinition{
        .texts         = {.nameKey        = "optimization.modifier.bodytube.outerDiameter",
                          .name           = "Outer diameter",
                          .descriptionKey = "optimization.modifier.bodytube.outerDiameter.desc",
                          .description    = "Optimize the body tube outer diameter while "
                                            "maintaining the wall thickness."},
        .unitGroup     = UnitGroupId::LENGTH,
        .multiplier    = 2.0,
        .componentKind = ComponentKind::BODY_TUBE,
        .getter =
            [](const RocketComponent& c) {
                return dynamic_cast<const BodyTube&>(c).getOuterRadius();
            },
        .setter = [](RocketComponent& c,
                     double           value) { dynamic_cast<BodyTube&>(c).setOuterRadius(value); },
        .automatic =
            [](const RocketComponent& c) {
                return dynamic_cast<const BodyTube&>(c).isOuterRadiusAutomatic();
            }};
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
