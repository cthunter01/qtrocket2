#pragma once

// The inputs of the optimization plot's tests (the core's OptimizationPlotModelTests and the GUI's
// OptimizationPlotTests and OptimizationPlotDialogTests): the design, modifiers and evaluation
// histories of the probe tools/openrocket-probes/optimization-plot (OptimizationPlotProbe), which
// made OpenRocket's own OptimizationPlotDialog of them. Test-only.

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{
class SimulationModifier;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// The probe's design: a stage with a nose cone "Nose cone" and a body tube "Body tube".
struct OptimizationPlotDesign
{
    Rocket    rocket;
    NoseCone* nose = nullptr;
    BodyTube* tube = nullptr;
};

/// Makes OptimizationPlotDesign.
[[nodiscard]] std::unique_ptr<OptimizationPlotDesign> makeOptimizationPlotDesign();

/// The modifier of the nose cone's length (OpenRocket's row
/// "optimization.modifier.nosecone.length") of @p design, its range [@p min, @p max] m (the probe's
/// setters: the maximum, the minimum, the maximum again).
[[nodiscard]] std::shared_ptr<SimulationModifier> optimizationPlotNoseLength(
    const OptimizationPlotDesign& design, double min, double max);

/// The modifier of the body tube's length ("optimization.modifier.bodytube.length"), as above.
[[nodiscard]] std::shared_ptr<SimulationModifier> optimizationPlotTubeLength(
    const OptimizationPlotDesign& design, double min, double max);

/// The unit @p name of the group @p group (a BugError when it has none).
[[nodiscard]] const Unit& optimizationPlotUnit(UnitGroupId group, std::string_view name);

/// The probe's eval1(): an evaluation of the nose cone's length at the scaled point @p scaled, its
/// state @p xSi m, the apogee @p apogeeSi m (none outside the domain) and the domain's reference
/// @p stability cal (none for no reference).
[[nodiscard]] FunctionEvaluationData optimizationPlotEvaluation1D(double scaled, double xSi,
                                                                  std::optional<double> apogeeSi,
                                                                  std::optional<double> stability);

/// The probe's eval2(): an evaluation of both lengths at the scaled point (@p sx, @p sy), their
/// states @p xSi and @p ySi m, the value @p value in the group @p group (none outside the domain)
/// and the reference @p stability cal.
[[nodiscard]] FunctionEvaluationData optimizationPlotEvaluation2D(double sx, double sy, double xSi,
                                                                  double                ySi,
                                                                  std::optional<double> value,
                                                                  std::optional<double> stability,
                                                                  UnitGroupId           group);

/// The probe's 1D history of the case "1d-sorted-tooltips", in golden section's order (the ends,
/// then the golden points): (0, 5 cm, 90 m, 1.1 cal), (1, 15 cm, 120 m, 2.25 cal), (0.381966,
/// 8.81966 cm, 110 m, 1.5 cal), (0.618034, 11.18034 cm, 115.5 m, 1.75 cal), (0.236068, 7.36068 cm,
/// outside the domain, 0.9 cal), (0.4, 9 cm, 110 m, 1.52 cal).
[[nodiscard]] std::vector<FunctionEvaluationData> optimizationPlotGoldenSectionHistory();

/// The probe's 2D history of the case "2d-path", the stability in calibers: (0.5, 0.5) 1.5,
/// (1, 0.5) 2, (0.5, 1) 2.5, (0, 0.5) outside the domain (reference 0.5), (1, 1) 3 and
/// (0.75, 0.75) 2.25; the nose cone's length 10 cm at 0.5, the body tube's 30 cm at 0.5.
[[nodiscard]] std::vector<FunctionEvaluationData> optimizationPlotTwoDimensionalHistory();

}  // namespace QtRocket::Test
