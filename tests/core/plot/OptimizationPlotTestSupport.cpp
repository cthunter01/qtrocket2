#include "plot/OptimizationPlotTestSupport.h"

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/SimulationModifierDefinitions.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Test
{

namespace
{

/// The modifier of OpenRocket's row @p nameKey for @p kind, of @p component, its range
/// [@p min, @p max].
[[nodiscard]] std::shared_ptr<SimulationModifier> optimizationPlotModifier(
    ComponentKind kind, std::string_view nameKey, const RocketComponent& component, double min,
    double max)
{
    for (const ComponentModifierDefinition& definition :
         SimulationModifierDefinitions::forKind(kind))
    {
        if (definition.texts.nameKey == nameKey)
        {
            auto modifier = std::make_shared<ComponentModifier>(definition, component.getId());
            modifier->setMaxValue(max);
            modifier->setMinValue(min);
            modifier->setMaxValue(max);
            return modifier;
        }
    }
    bug("OpenRocket's table has no such modifier");
}

[[nodiscard]] std::optional<Value> optimizationPlotValue(std::optional<double> si,
                                                         UnitGroupId           group)
{
    if (!si.has_value())
    {
        return std::nullopt;
    }
    return Value(*si, unitGroup(group));
}

}  // namespace

std::unique_ptr<OptimizationPlotDesign> makeOptimizationPlotDesign()
{
    auto        design = std::make_unique<OptimizationPlotDesign>();
    AxialStage& stage  = design->rocket.addChild(std::make_unique<AxialStage>());
    design->nose       = &stage.addChild(std::make_unique<NoseCone>());
    design->nose->setName("Nose cone");
    design->tube = &stage.addChild(std::make_unique<BodyTube>());
    design->tube->setName("Body tube");
    return design;
}

std::shared_ptr<SimulationModifier> optimizationPlotNoseLength(const OptimizationPlotDesign& design,
                                                               double min, double max)
{
    return optimizationPlotModifier(
        ComponentKind::NOSE_CONE, "optimization.modifier.nosecone.length", *design.nose, min, max);
}

std::shared_ptr<SimulationModifier> optimizationPlotTubeLength(const OptimizationPlotDesign& design,
                                                               double min, double max)
{
    return optimizationPlotModifier(
        ComponentKind::BODY_TUBE, "optimization.modifier.bodytube.length", *design.tube, min, max);
}

const Unit& optimizationPlotUnit(UnitGroupId group, std::string_view name)
{
    const Unit* const unit = unitGroup(group).getUnit(name);
    QTROCKET_ASSERT(unit != nullptr);
    return *unit;
}

FunctionEvaluationData optimizationPlotEvaluation1D(double scaled, double xSi,
                                                    std::optional<double> apogeeSi,
                                                    std::optional<double> stability)
{
    return {.point           = OptimizationPoint{scaled},
            .state           = {Value(xSi, unitGroup(UnitGroupId::LENGTH))},
            .domainReference = optimizationPlotValue(stability, UnitGroupId::STABILITY_CALIBERS),
            .parameterValue  = optimizationPlotValue(apogeeSi, UnitGroupId::DISTANCE),
            .goalValue       = 0.0};
}

FunctionEvaluationData optimizationPlotEvaluation2D(double sx, double sy, double xSi, double ySi,
                                                    std::optional<double> value,
                                                    std::optional<double> stability,
                                                    UnitGroupId           group)
{
    return {.point           = OptimizationPoint{sx, sy},
            .state           = {Value(xSi, unitGroup(UnitGroupId::LENGTH)),
                                Value(ySi, unitGroup(UnitGroupId::LENGTH))},
            .domainReference = optimizationPlotValue(stability, UnitGroupId::STABILITY_CALIBERS),
            .parameterValue  = optimizationPlotValue(value, group),
            .goalValue       = 0.0};
}

std::vector<FunctionEvaluationData> optimizationPlotGoldenSectionHistory()
{
    return {optimizationPlotEvaluation1D(0.0, 0.05, 90.0, 1.1),
            optimizationPlotEvaluation1D(1.0, 0.15, 120.0, 2.25),
            optimizationPlotEvaluation1D(0.381966, 0.0881966, 110.0, 1.5),
            optimizationPlotEvaluation1D(0.618034, 0.1118034, 115.5, 1.75),
            optimizationPlotEvaluation1D(0.236068, 0.0736068, std::nullopt, 0.9),
            optimizationPlotEvaluation1D(0.4, 0.09, 110.0, 1.52)};
}

std::vector<FunctionEvaluationData> optimizationPlotTwoDimensionalHistory()
{
    constexpr UnitGroupId kCalibers = UnitGroupId::STABILITY_CALIBERS;
    return {optimizationPlotEvaluation2D(0.5, 0.5, 0.10, 0.30, 1.5, 1.5, kCalibers),
            optimizationPlotEvaluation2D(1.0, 0.5, 0.15, 0.30, 2.0, 2.0, kCalibers),
            optimizationPlotEvaluation2D(0.5, 1.0, 0.10, 0.40, 2.5, 2.5, kCalibers),
            optimizationPlotEvaluation2D(0.0, 0.5, 0.05, 0.30, std::nullopt, 0.5, kCalibers),
            optimizationPlotEvaluation2D(1.0, 1.0, 0.15, 0.40, 3.0, 3.0, kCalibers),
            optimizationPlotEvaluation2D(0.75, 0.75, 0.125, 0.35, 2.25, 2.25, kCalibers)};
}

}  // namespace QtRocket::Test
