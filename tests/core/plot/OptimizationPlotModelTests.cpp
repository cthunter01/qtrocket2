#include "QtRocket/plot/OptimizationPlotModel.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/optimization/SynchronousOptimizationDriver.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "optimization/OptimizerPathTranscript.h"
#include "plot/OptimizationPlotTestSupport.h"

// The expected values are OpenRocket's own: its OptimizationPlotDialog made as "Plot path" makes it
// and read back, the probe tools/openrocket-probes/optimization-plot (OptimizationPlotProbe, its
// case named in each test), with the tool tips of OpenRocket bug 166 each given to its own point.

namespace
{

using QtRocket::Color;
using QtRocket::FunctionEvaluationData;
using QtRocket::OptimizationPlotModel;
using QtRocket::OptimizationPoint;
using QtRocket::SimulationModifier;
using QtRocket::UnitGroupId;

using QtRocket::Test::makeOptimizationPlotDesign;
using QtRocket::Test::OptimizationPlotDesign;
using QtRocket::Test::optimizationPlotEvaluation1D;
using QtRocket::Test::optimizationPlotEvaluation2D;
using QtRocket::Test::optimizationPlotGoldenSectionHistory;
using QtRocket::Test::optimizationPlotNoseLength;
using QtRocket::Test::optimizationPlotTubeLength;
using QtRocket::Test::optimizationPlotTwoDimensionalHistory;
using QtRocket::Test::optimizationPlotUnit;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] const QtRocket::Unit& calibers()
{
    return QtRocket::unitGroup(UnitGroupId::STABILITY_CALIBERS).getDefaultUnit();
}

[[nodiscard]] bool sameDouble(double expected, double actual)
{
    return (std::isnan(expected) && std::isnan(actual)) || expected == actual;
}

struct ExpectedPoint
{
    double           x;
    double           y;
    std::string_view toolTip;
};

[[nodiscard]] testing::AssertionResult samePoints(
    std::span<const ExpectedPoint>                   expected,
    const std::vector<OptimizationPlotModel::Point>& actual)
{
    if (expected.size() != actual.size())
    {
        return testing::AssertionFailure()
               << actual.size() << " points, expected " << expected.size();
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        if (!sameDouble(expected[i].x, actual[i].x) || !sameDouble(expected[i].y, actual[i].y) ||
            expected[i].toolTip != actual[i].toolTip)
        {
            return testing::AssertionFailure()
                   << "point " << i << ": (" << actual[i].x << ", " << actual[i].y << ") \""
                   << actual[i].toolTip << "\", expected (" << expected[i].x << ", "
                   << expected[i].y << ") \"" << expected[i].toolTip << "\"";
        }
    }
    return testing::AssertionSuccess();
}

struct ExpectedEvaluation
{
    double           x;
    double           y;
    double           value;
    Color            color;
    std::string_view toolTip;
};

[[nodiscard]] testing::AssertionResult sameEvaluations(std::span<const ExpectedEvaluation> expected,
                                                       const OptimizationPlotModel&        model)
{
    const std::vector<OptimizationPlotModel::Evaluation>& actual = model.getEvaluations();
    if (expected.size() != actual.size())
    {
        return testing::AssertionFailure()
               << actual.size() << " evaluations, expected " << expected.size();
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const Color color = model.colorOf(actual[i].value);
        if (!sameDouble(expected[i].x, actual[i].x) || !sameDouble(expected[i].y, actual[i].y) ||
            !sameDouble(expected[i].value, actual[i].value) || expected[i].color != color ||
            expected[i].toolTip != actual[i].toolTip)
        {
            return testing::AssertionFailure()
                   << "evaluation " << i << ": (" << actual[i].x << ", " << actual[i].y << ", "
                   << actual[i].value << ") " << color.toString() << " \"" << actual[i].toolTip
                   << "\"";
        }
    }
    return testing::AssertionSuccess();
}

[[nodiscard]] testing::AssertionResult sameRange(double min, double max,
                                                 const OptimizationPlotModel::Range& actual)
{
    if (sameDouble(min, actual.min) && sameDouble(max, actual.max))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << "[" << actual.min << ", " << actual.max << "], expected ["
                                       << min << ", " << max << "]";
}

[[nodiscard]] testing::AssertionResult optimumAt(double x, double y,
                                                 const OptimizationPlotModel& model)
{
    if (!model.getOptimum().has_value())
    {
        return testing::AssertionFailure() << "no optimum";
    }
    if (model.getOptimum()->x != x || model.getOptimum()->y != y)
    {
        return testing::AssertionFailure()
               << "optimum (" << model.getOptimum()->x << ", " << model.getOptimum()->y << ")";
    }
    return testing::AssertionSuccess();
}

/// The model of a 1D plot of the nose cone's length in [@p min, @p max] m and the apogee in
/// @p goalUnit.
[[nodiscard]] OptimizationPlotModel model1D(const OptimizationPlotDesign& design, double min,
                                            double max, std::span<const OptimizationPoint> path,
                                            std::span<const FunctionEvaluationData> evaluations,
                                            const QtRocket::Unit&                   goalUnit)
{
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(design, min, max)};
    const QtRocket::MaximumAltitudeParameter apogee;
    return {path, evaluations, modifiers, apogee, goalUnit, design.rocket};
}

/// The model of a 2D plot of the two lengths and the relative stability in calibers.
[[nodiscard]] OptimizationPlotModel model2D(
    const std::vector<std::shared_ptr<SimulationModifier>>& modifiers,
    const OptimizationPlotDesign& design, std::span<const OptimizationPoint> path,
    std::span<const FunctionEvaluationData> evaluations)
{
    const QtRocket::StabilityParameter stability(false, 0.3);
    return {path, evaluations, modifiers, stability, calibers(), design.rocket};
}

/// What the probe's GeneralOptimizationDialog records of a run: the path (the first step's old
/// point, then each step's new point; optimizationStepTaken()), stopped as OptimizationWorker stops
/// (a step below 0.005).
class PathRecorder final : public QtRocket::OptimizationController
{
public:
    [[nodiscard]] bool stepTaken(const QtRocket::OptimizationStepData& step) override
    {
        if (m_path.empty())
        {
            m_path.push_back(step.oldPoint);
        }
        m_path.push_back(step.newPoint);
        return !(step.stepSize < 0.005);
    }

    [[nodiscard]] const std::vector<OptimizationPoint>& path() const noexcept { return m_path; }

private:
    std::vector<OptimizationPoint> m_path;
};

// Probe case "1d-sorted-tooltips". OpenRocket bug 166: Java's tool tips stay in the history's
// order (90, 120, 110, 116, 110 m), so its second point (8.82 cm, 110 m) reads "120 m" and
// "2.25 cal", its third "Stability: 1.5 cal" and its last "110 m".
TEST(OptimizationPlotModel, OneModifierSortsItsResultWithTheToolTipsOfItsOwnEvaluations)
{
    const std::unique_ptr<OptimizationPlotDesign> design  = makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData>     history = optimizationPlotGoldenSectionHistory();
    const std::vector<OptimizationPoint> path{history[0].point, history[2].point, history[3].point};
    const OptimizationPlotModel model = model1D(*design, 0.05, 0.15, path, history,
                                                optimizationPlotUnit(UnitGroupId::DISTANCE, "m"));

    constexpr std::array<ExpectedPoint, 5> kExpected{{
        {.x = 5.0, .y = 90.0, .toolTip = "<html>Apogee altitude: 90 m<br>Stability: 1.1 cal"},
        {.x       = 8.819659999999999,
         .y       = 110.0,
         .toolTip = "<html>Apogee altitude: 110 m<br>Stability: 1.5 cal"},
        {.x = 9.0, .y = 110.0, .toolTip = "<html>Apogee altitude: 110 m<br>Stability: 1.52 cal"},
        {.x       = 11.18034,
         .y       = 115.5,
         .toolTip = "<html>Apogee altitude: 116 m<br>Stability: 1.75 cal"},
        {.x = 15.0, .y = 120.0, .toolTip = "<html>Apogee altitude: 120 m<br>Stability: 2.25 cal"},
    }};
    EXPECT_TRUE(samePoints(kExpected, model.getPoints()));
    EXPECT_EQ(model.getDimension(), 1U);
    EXPECT_EQ(model.getTitle(), "Optimization result");
    EXPECT_EQ(model.getSeriesName(), "Optimization result");
    EXPECT_FALSE(model.hasLegend());
    EXPECT_EQ(model.getXLabel(), "Nose cone: Length / cm");
    EXPECT_EQ(model.getYLabel(), "Apogee altitude / m");
    EXPECT_TRUE(sameRange(5.0, 15.0, model.getXLimits()));
    EXPECT_TRUE(model.isXRangeFixed());
    EXPECT_TRUE(sameRange(5.0, 15.0, model.getXRange()));
    EXPECT_TRUE(sameRange(0.0, 126.0, model.getYRange()));
    EXPECT_TRUE(optimumAt(11.18034, 115.5, model));
    EXPECT_EQ(model.getOptimumLabel(), "Optimum");
    EXPECT_EQ(model.getOptimumAngle(), std::numbers::pi / 2.0);
    EXPECT_TRUE(model.getEvaluations().empty());
    EXPECT_TRUE(model.getEvaluationsName().empty());
    EXPECT_TRUE(model.getColorLabel().empty());
}

// Probe case "1d-feet-optimum-outside-domain": the values in the goal's unit, the tool tips in
// the parameter's default unit; an optimum outside the domain has no pointer.
TEST(OptimizationPlotModel, TheResultIsInTheGoalsUnitAndAnOptimumWithoutAValueIsNotMarked)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData>     all    = optimizationPlotGoldenSectionHistory();
    const std::vector<FunctionEvaluationData>     history{all[0], all[1], all[2], all[3], all[4]};
    const std::vector<OptimizationPoint>          path{all[0].point, all[4].point};
    const OptimizationPlotModel model = model1D(*design, 0.05, 0.15, path, history,
                                                optimizationPlotUnit(UnitGroupId::DISTANCE, "ft"));

    constexpr std::array<ExpectedPoint, 4> kExpected{{
        {.x       = 5.0,
         .y       = 295.2755905511811,
         .toolTip = "<html>Apogee altitude: 90 m<br>Stability: 1.1 cal"},
        {.x       = 8.819659999999999,
         .y       = 360.89238845144354,
         .toolTip = "<html>Apogee altitude: 110 m<br>Stability: 1.5 cal"},
        {.x       = 11.18034,
         .y       = 378.9370078740157,
         .toolTip = "<html>Apogee altitude: 116 m<br>Stability: 1.75 cal"},
        {.x       = 15.0,
         .y       = 393.70078740157476,
         .toolTip = "<html>Apogee altitude: 120 m<br>Stability: 2.25 cal"},
    }};
    EXPECT_TRUE(samePoints(kExpected, model.getPoints()));
    EXPECT_EQ(model.getYLabel(), "Apogee altitude / ft");
    EXPECT_TRUE(sameRange(0.0, 413.3858267716535, model.getYRange()));
    EXPECT_FALSE(model.getOptimum().has_value());
}

// Probe cases "1d-optimum-not-evaluated" and "1d-no-value".
TEST(OptimizationPlotModel, AnOptimumNeverEvaluatedIsNotMarkedAndNoValueGivesTheDefaultRange)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData>     all    = optimizationPlotGoldenSectionHistory();
    const QtRocket::Unit& meters = optimizationPlotUnit(UnitGroupId::DISTANCE, "m");

    const std::vector<FunctionEvaluationData> ends{all[0], all[1]};
    const std::vector<OptimizationPoint>      notEvaluated{OptimizationPoint{0.5}};
    const OptimizationPlotModel model = model1D(*design, 0.05, 0.15, notEvaluated, ends, meters);
    EXPECT_EQ(model.getPoints().size(), 2U);
    EXPECT_TRUE(sameRange(0.0, 126.0, model.getYRange()));
    EXPECT_FALSE(model.getOptimum().has_value());

    const std::vector<FunctionEvaluationData> outside{all[4]};
    const std::vector<OptimizationPoint>      path{all[4].point};
    const OptimizationPlotModel noValue = model1D(*design, 0.05, 0.15, path, outside, meters);
    EXPECT_TRUE(noValue.getPoints().empty());
    EXPECT_TRUE(sameRange(5.0, 15.0, noValue.getXRange()));
    EXPECT_TRUE(sameRange(0.0, 1.05, noValue.getYRange()));
    EXPECT_FALSE(noValue.getOptimum().has_value());
}

// Probe cases "1d-singular", "1d-nearly-singular" and "1d-zero-range": limits closer than 1e-4 in
// the unit leave the x axis to fit the data (without zero), as JFreeChart's.
TEST(OptimizationPlotModel, ASingularRangeLetsTheXAxisFitTheData)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const QtRocket::Unit& meters = optimizationPlotUnit(UnitGroupId::DISTANCE, "m");

    const std::vector<FunctionEvaluationData> singular{
        optimizationPlotEvaluation1D(0.0, 0.1, 100.0, 1.0),
        optimizationPlotEvaluation1D(1.0, 0.1, 101.0, 1.0)};
    const std::vector<OptimizationPoint> path{singular[0].point};
    const OptimizationPlotModel          model = model1D(*design, 0.1, 0.1, path, singular, meters);
    EXPECT_TRUE(sameRange(10.0, 10.0, model.getXLimits()));
    EXPECT_FALSE(model.isXRangeFixed());
    EXPECT_TRUE(sameRange(9.999999995, 10.000000005, model.getXRange()));
    EXPECT_TRUE(sameRange(0.0, 106.05, model.getYRange()));
    EXPECT_TRUE(optimumAt(10.0, 100.0, model));

    const std::vector<FunctionEvaluationData> nearly{
        optimizationPlotEvaluation1D(0.0, 0.1, 100.0, 1.0),
        optimizationPlotEvaluation1D(1.0, 0.1000005, 101.0, 1.0)};
    const OptimizationPlotModel nearlyModel =
        model1D(*design, 0.1, 0.1000005, path, nearly, meters);
    EXPECT_FALSE(nearlyModel.isXRangeFixed());
    EXPECT_TRUE(sameRange(9.9999975, 10.0000525, nearlyModel.getXRange()));

    const std::vector<FunctionEvaluationData> zero{
        optimizationPlotEvaluation1D(0.0, 0.0, 100.0, 1.0)};
    const std::vector<OptimizationPoint> zeroPath{zero[0].point};
    const OptimizationPlotModel zeroModel = model1D(*design, 0.0, 0.0, zeroPath, zero, meters);
    EXPECT_TRUE(sameRange(-5.0e-9, 5.0e-9, zeroModel.getXRange()));
    EXPECT_TRUE(sameRange(0.0, 105.0, zeroModel.getYRange()));
}

// Probe case "1d-outside-x": a point beyond the x axis' range (a clamped state) is plotted but
// left out of the y axis' fit; the y axis takes negative values with zero.
TEST(OptimizationPlotModel, TheYAxisFitsOnlyThePointsWithinTheXAxis)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData>     history{
        optimizationPlotEvaluation1D(0.2, 0.07, 100.0, 1.0),
        optimizationPlotEvaluation1D(0.9, 0.30, 500.0, 1.0),
        optimizationPlotEvaluation1D(0.5, 0.10, -20.0, 1.0)};
    const std::vector<OptimizationPoint> path{history[0].point};
    const OptimizationPlotModel model = model1D(*design, 0.05, 0.15, path, history,
                                                optimizationPlotUnit(UnitGroupId::DISTANCE, "m"));
    constexpr std::array<ExpectedPoint, 3> kExpected{{
        {.x       = 7.000000000000001,
         .y       = 100.0,
         .toolTip = "<html>Apogee altitude: 100 m<br>Stability: 1 cal"},
        {.x = 10.0, .y = -20.0, .toolTip = "<html>Apogee altitude: -20 m<br>Stability: 1 cal"},
        {.x = 30.0, .y = 500.0, .toolTip = "<html>Apogee altitude: 500 m<br>Stability: 1 cal"},
    }};
    EXPECT_TRUE(samePoints(kExpected, model.getPoints()));
    EXPECT_TRUE(sameRange(-26.0, 106.0, model.getYRange()));
}

// Probe case "1d-duplicate-x": JFreeChart's auto-sorted series puts a point after those of the
// same x; a NaN value stays (a gap) and is left out of the fit. Probe case "1d-no-reference": no
// stability line without the domain's reference.
TEST(OptimizationPlotModel, PointsOfTheSameXKeepTheirOrderAndANaNValueStays)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const QtRocket::Unit& meters = optimizationPlotUnit(UnitGroupId::DISTANCE, "m");
    const std::vector<FunctionEvaluationData> history{
        optimizationPlotEvaluation1D(0.5, 0.10, 100.0, 1.0),
        optimizationPlotEvaluation1D(0.2, 0.07, 101.0, 1.1),
        optimizationPlotEvaluation1D(0.50000001, 0.10, 102.0, 1.2),
        optimizationPlotEvaluation1D(0.1, 0.06, kNaN, 1.3),
        optimizationPlotEvaluation1D(0.50000003, 0.10, 103.0, 1.4)};
    const std::vector<OptimizationPoint> path{history[0].point};
    const OptimizationPlotModel model = model1D(*design, 0.05, 0.15, path, history, meters);
    constexpr std::array<ExpectedPoint, 5> kExpected{{
        {.x = 6.0, .y = kNaN, .toolTip = "<html>Apogee altitude: N/A<br>Stability: 1.3 cal"},
        {.x       = 7.000000000000001,
         .y       = 101.0,
         .toolTip = "<html>Apogee altitude: 101 m<br>Stability: 1.1 cal"},
        {.x = 10.0, .y = 100.0, .toolTip = "<html>Apogee altitude: 100 m<br>Stability: 1 cal"},
        {.x = 10.0, .y = 102.0, .toolTip = "<html>Apogee altitude: 102 m<br>Stability: 1.2 cal"},
        {.x = 10.0, .y = 103.0, .toolTip = "<html>Apogee altitude: 103 m<br>Stability: 1.4 cal"},
    }};
    EXPECT_TRUE(samePoints(kExpected, model.getPoints()));
    EXPECT_TRUE(sameRange(0.0, 108.15, model.getYRange()));
    EXPECT_TRUE(optimumAt(10.0, 100.0, model));

    const std::vector<FunctionEvaluationData> negative{
        optimizationPlotEvaluation1D(0.5, 0.10, -5.0, std::nullopt),
        optimizationPlotEvaluation1D(0.7, 0.12, -9.0, std::nullopt)};
    const OptimizationPlotModel noReference = model1D(*design, 0.05, 0.15, path, negative, meters);
    constexpr std::array<ExpectedPoint, 2> kNegative{{
        {.x = 10.0, .y = -5.0, .toolTip = "<html>Apogee altitude: -5 m<br>"},
        {.x = 12.0, .y = -9.0, .toolTip = "<html>Apogee altitude: -9 m<br>"},
    }};
    EXPECT_TRUE(samePoints(kNegative, noReference.getPoints()));
    EXPECT_TRUE(sameRange(-9.45, 0.0, noReference.getYRange()));
}

// Probe case "2d-path".
TEST(OptimizationPlotModel, TwoModifiersPlotThePathOverTheEvaluationsColouredByValue)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const std::vector<FunctionEvaluationData> history = optimizationPlotTwoDimensionalHistory();
    const std::vector<OptimizationPoint> path{history[0].point, history[1].point, history[4].point,
                                              history[5].point};
    const OptimizationPlotModel          model = model2D(modifiers, *design, path, history);

    EXPECT_EQ(model.getDimension(), 2U);
    EXPECT_EQ(model.getTitle(), "Optimization path");
    EXPECT_TRUE(model.hasLegend());
    EXPECT_EQ(model.getSeriesName(), "Optimization path");
    EXPECT_EQ(model.getEvaluationsName(), "Evaluations");
    EXPECT_EQ(model.getXLabel(), "Nose cone: Length / cm");
    EXPECT_EQ(model.getYLabel(), "Body tube: Length / cm");
    EXPECT_EQ(model.getColorLabel(), "Stability (cal) / cal");
    constexpr std::array<ExpectedPoint, 4> kPath{{
        {.x = 10.0, .y = 30.0, .toolTip = "<html>Stability (cal): 1.5 cal<br>Stability: 1.5 cal"},
        {.x = 15.0, .y = 30.0, .toolTip = "<html>Stability (cal): 2 cal<br>Stability: 2 cal"},
        {.x = 15.0, .y = 40.0, .toolTip = "<html>Stability (cal): 3 cal<br>Stability: 3 cal"},
        {.x = 12.5, .y = 35.0, .toolTip = "<html>Stability (cal): 2.25 cal<br>Stability: 2.25 cal"},
    }};
    EXPECT_TRUE(samePoints(kPath, model.getPoints()));
    constexpr std::array<ExpectedEvaluation, 6> kEvaluations{{
        {.x       = 10.0,
         .y       = 30.0,
         .value   = 1.5,
         .color   = Color(0x00, 0x00, 0xff),
         .toolTip = "<html>Stability (cal): 1.5 cal<br>Stability: 1.5 cal"},
        {.x       = 15.0,
         .y       = 30.0,
         .value   = 2.0,
         .color   = Color(0x55, 0x00, 0xaa),
         .toolTip = "<html>Stability (cal): 2 cal<br>Stability: 2 cal"},
        {.x       = 10.0,
         .y       = 40.0,
         .value   = 2.5,
         .color   = Color(0xaa, 0x00, 0x55),
         .toolTip = "<html>Stability (cal): 2.5 cal<br>Stability: 2.5 cal"},
        {.x       = 5.0,
         .y       = 30.0,
         .value   = kNaN,
         .color   = Color(0x00, 0x00, 0x00),
         .toolTip = "<html>Stability: 0.5 cal"},
        {.x       = 15.0,
         .y       = 40.0,
         .value   = 3.0,
         .color   = Color(0xff, 0x00, 0x00),
         .toolTip = "<html>Stability (cal): 3 cal<br>Stability: 3 cal"},
        {.x       = 12.5,
         .y       = 35.0,
         .value   = 2.25,
         .color   = Color(0x80, 0x00, 0x80),
         .toolTip = "<html>Stability (cal): 2.25 cal<br>Stability: 2.25 cal"},
    }};
    EXPECT_TRUE(sameEvaluations(kEvaluations, model));
    EXPECT_TRUE(sameRange(1.5, 3.0, model.getColorRange()));
    EXPECT_TRUE(sameRange(5.0, 15.0, model.getXLimits()));
    EXPECT_TRUE(sameRange(20.0, 40.0, model.getYLimits()));
    EXPECT_TRUE(model.isXRangeFixed());
    EXPECT_TRUE(model.isYRangeFixed());
    EXPECT_TRUE(sameRange(5.0, 15.0, model.getXRange()));
    EXPECT_TRUE(sameRange(20.0, 40.0, model.getYRange()));
    EXPECT_TRUE(optimumAt(12.5, 35.0, model));
    EXPECT_EQ(model.getOptimumAngle(), -std::numbers::pi / 5.0);
}

// Probe case "2d-path-partly-evaluated": the path's points that were never evaluated (outside the
// unit square) are left out; the optimum is the last one plotted.
TEST(OptimizationPlotModel, PathPointsNeverEvaluatedAreLeftOut)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const std::vector<FunctionEvaluationData> all = optimizationPlotTwoDimensionalHistory();
    const std::vector<FunctionEvaluationData> history{all[0], all[1], all[2], all[3]};
    const std::vector<OptimizationPoint>      path{OptimizationPoint{-0.5, 0.5}, all[0].point,
                                                   OptimizationPoint{1.5, 0.5}, all[1].point,
                                                   OptimizationPoint{2.0, 2.0}};
    const OptimizationPlotModel               model = model2D(modifiers, *design, path, history);
    constexpr std::array<ExpectedPoint, 2>    kPath{{
        {.x = 10.0, .y = 30.0, .toolTip = "<html>Stability (cal): 1.5 cal<br>Stability: 1.5 cal"},
        {.x = 15.0, .y = 30.0, .toolTip = "<html>Stability (cal): 2 cal<br>Stability: 2 cal"},
    }};
    EXPECT_TRUE(samePoints(kPath, model.getPoints()));
    EXPECT_TRUE(sameRange(1.5, 2.5, model.getColorRange()));
    EXPECT_EQ(model.colorOf(2.0), Color(0x80, 0x00, 0x80));
    EXPECT_TRUE(optimumAt(15.0, 30.0, model));
}

// OpenRocket bug 169 (probe cases "2d-path-not-evaluated" and "2d-path-not-evaluated-no-
// evaluations"): a path none of whose points was evaluated makes OpenRocket's 2D plot fail
// (IndexOutOfBoundsException: Index -1 out of bounds for length 0, reading the last point of the
// empty path series); here the plot has no optimum.
TEST(OptimizationPlotModel, APathWithoutAnEvaluatedPointHasNoOptimum)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const std::vector<FunctionEvaluationData> all = optimizationPlotTwoDimensionalHistory();
    const std::vector<FunctionEvaluationData> history{all[0], all[1], all[2]};
    const std::vector<OptimizationPoint>      path{OptimizationPoint{-0.5, 1.5},
                                                   OptimizationPoint{-0.25, 1.25}};

    const OptimizationPlotModel model = model2D(modifiers, *design, path, history);
    EXPECT_TRUE(model.getPoints().empty());
    EXPECT_EQ(model.getEvaluations().size(), 3U);
    EXPECT_FALSE(model.getOptimum().has_value());

    const OptimizationPlotModel nothing = model2D(modifiers, *design, path, {});
    EXPECT_TRUE(nothing.getPoints().empty());
    EXPECT_TRUE(nothing.getEvaluations().empty());
    EXPECT_FALSE(nothing.getOptimum().has_value());
    EXPECT_TRUE(sameRange(0.0, 1.0, nothing.getColorRange()));
    EXPECT_TRUE(sameRange(5.0, 15.0, nothing.getXRange()));
    EXPECT_TRUE(sameRange(20.0, 40.0, nothing.getYRange()));
}

// OpenRocket bug 169 as a run meets it (probe line "REAL RUN"): a multidirectional search that
// starts outside the unit square (current values below their ranges) evaluates nothing, its
// simplex staying outside until the step is below 0.005: 7 steps, a path of 8 points, none
// evaluated, which OpenRocket's "Plot path" cannot plot.
TEST(OptimizationPlotModel, ARunStartedOutsideTheSquareHasAPathWithoutAnOptimum)
{
    QtRocket::MultidirectionalSearchOptimizer optimizer;
    auto function = QtRocket::Test::CallableOptimizationFunction::ofValues(
        [](const OptimizationPoint& /*point*/) { return 0.0; });
    PathRecorder recorder;
    EXPECT_EQ(QtRocket::SynchronousOptimizationDriver::run(optimizer, OptimizationPoint{-1.0, -1.0},
                                                           function, recorder),
              QtRocket::FunctionOptimizer::Status::FINISHED);
    EXPECT_EQ(function.calls(), 0U);
    ASSERT_EQ(recorder.path().size(), 8U);

    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const OptimizationPlotModel model = model2D(modifiers, *design, recorder.path(), {});
    EXPECT_TRUE(model.getPoints().empty());
    EXPECT_FALSE(model.getOptimum().has_value());
}

// Probe case "2d-singular": both axes fit the data (y with zero), and values within 1e-4 of each
// other give the colour range (0, 1).
TEST(OptimizationPlotModel, SingularLimitsAndValuesFallBackAsJavasDo)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.1, 0.1),
        optimizationPlotTubeLength(*design, 0.3, 0.3)};
    constexpr UnitGroupId                     kCalibers = UnitGroupId::STABILITY_CALIBERS;
    const std::vector<FunctionEvaluationData> history{
        optimizationPlotEvaluation2D(0.5, 0.5, 0.10, 0.30, 1.5, 1.5, kCalibers),
        optimizationPlotEvaluation2D(1.0, 0.5, 0.10, 0.30, 1.50001, 1.5, kCalibers)};
    const std::vector<OptimizationPoint> path{history[0].point};
    const OptimizationPlotModel          model = model2D(modifiers, *design, path, history);
    EXPECT_FALSE(model.isXRangeFixed());
    EXPECT_FALSE(model.isYRangeFixed());
    EXPECT_TRUE(sameRange(9.999999995, 10.000000005, model.getXRange()));
    EXPECT_TRUE(sameRange(0.0, 31.5, model.getYRange()));
    EXPECT_TRUE(sameRange(10.0, 10.0, model.getXLimits()));
    EXPECT_TRUE(sameRange(30.0, 30.0, model.getYLimits()));
    EXPECT_TRUE(sameRange(0.0, 1.0, model.getColorRange()));
    EXPECT_EQ(model.colorOf(1.5), Color(0xff, 0x00, 0x00));
    EXPECT_EQ(model.getEvaluations()[1].toolTip,
              "<html>Stability (cal): 1.5 cal<br>Stability: 1.5 cal");
    EXPECT_TRUE(optimumAt(10.0, 30.0, model));
}

// Probe cases "2d-no-value" and "2d-feet": no value at all gives the colour range (0, 1); the
// values and the colour key in the goal's unit, the tool tips in the parameter's default unit.
TEST(OptimizationPlotModel, TheColoursFollowTheGoalsUnit)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    constexpr UnitGroupId kCalibers = UnitGroupId::STABILITY_CALIBERS;

    const std::vector<FunctionEvaluationData> outside{
        optimizationPlotEvaluation2D(0.5, 0.5, 0.10, 0.30, std::nullopt, 0.5, kCalibers),
        optimizationPlotEvaluation2D(0.25, 0.5, 0.075, 0.30, kNaN, 0.6, kCalibers)};
    const std::vector<OptimizationPoint> path{outside[0].point};
    const OptimizationPlotModel          noValue = model2D(modifiers, *design, path, outside);
    EXPECT_TRUE(sameRange(0.0, 1.0, noValue.getColorRange()));
    constexpr std::array<ExpectedEvaluation, 2> kOutside{{
        {.x       = 10.0,
         .y       = 30.0,
         .value   = kNaN,
         .color   = Color(0, 0, 0),
         .toolTip = "<html>Stability: 0.5 cal"},
        {.x       = 7.5,
         .y       = 30.0,
         .value   = kNaN,
         .color   = Color(0, 0, 0),
         .toolTip = "<html>Stability (cal): N/A<br>Stability: 0.6 cal"},
    }};
    EXPECT_TRUE(sameEvaluations(kOutside, noValue));
    EXPECT_TRUE(optimumAt(10.0, 30.0, noValue));

    constexpr UnitGroupId                     kDistance = UnitGroupId::DISTANCE;
    const std::vector<FunctionEvaluationData> apogees{
        optimizationPlotEvaluation2D(0.5, 0.5, 0.10, 0.30, 100.0, 1.5, kDistance),
        optimizationPlotEvaluation2D(0.25, 0.5, 0.075, 0.30, 200.0, 1.6, kDistance)};
    const std::vector<OptimizationPoint>     both{apogees[0].point, apogees[1].point};
    const QtRocket::MaximumAltitudeParameter apogee;
    const OptimizationPlotModel              feet(both, apogees, modifiers, apogee,
                                                  optimizationPlotUnit(UnitGroupId::DISTANCE, "ft"),
                                                  design->rocket);
    EXPECT_EQ(feet.getColorLabel(), "Apogee altitude / ft");
    EXPECT_TRUE(sameRange(328.0839895013123, 656.1679790026246, feet.getColorRange()));
    constexpr std::array<ExpectedEvaluation, 2> kFeet{{
        {.x       = 10.0,
         .y       = 30.0,
         .value   = 328.0839895013123,
         .color   = Color(0x00, 0x00, 0xff),
         .toolTip = "<html>Apogee altitude: 100 m<br>Stability: 1.5 cal"},
        {.x       = 7.5,
         .y       = 30.0,
         .value   = 656.1679790026246,
         .color   = Color(0xff, 0x00, 0x00),
         .toolTip = "<html>Apogee altitude: 200 m<br>Stability: 1.6 cal"},
    }};
    EXPECT_TRUE(sameEvaluations(kFeet, feet));
    EXPECT_TRUE(optimumAt(7.5, 30.0, feet));
}

// The probe's paint(t) lines of every 2D case: GradientScale.getPaint() at min + t (max - min).
TEST(OptimizationPlotModel, GradientColorIsJavasGradientScale)
{
    const double min = 1.5;
    const double max = 3.0;
    EXPECT_EQ(OptimizationPlotModel::gradientColor(min - (0.5 * (max - min)), min, max),
              Color(0x00, 0x00, 0xff));
    EXPECT_EQ(OptimizationPlotModel::gradientColor(min, min, max), Color(0x00, 0x00, 0xff));
    EXPECT_EQ(OptimizationPlotModel::gradientColor(min + (0.25 * (max - min)), min, max),
              Color(0x40, 0x00, 0xbf));
    EXPECT_EQ(OptimizationPlotModel::gradientColor(min + (0.5 * (max - min)), min, max),
              Color(0x80, 0x00, 0x80));
    EXPECT_EQ(OptimizationPlotModel::gradientColor(max, min, max), Color(0xff, 0x00, 0x00));
    EXPECT_EQ(OptimizationPlotModel::gradientColor(max + (0.5 * (max - min)), min, max),
              Color(0xff, 0x00, 0x00));
    EXPECT_EQ(OptimizationPlotModel::gradientColor(kNaN, min, max),
              OptimizationPlotModel::kOutOfDomainColor);
    EXPECT_EQ(OptimizationPlotModel::kPathColor, Color(220, 0, 0));
    // OpenRocket bug 172: Java's MathUtil.map() would throw here, the ends being within its
    // relative tolerance of each other.
    EXPECT_EQ(OptimizationPlotModel::gradientColor(20000.0001, 20000.0, 20000.0002),
              Color(0x80, 0x00, 0x80));
    EXPECT_EQ(
        OptimizationPlotModel::gradientColor(std::numeric_limits<double>::infinity(), min, max),
        Color(0xff, 0x00, 0x00));
}

// An infinite value is plotted (red, the end it is past) but left out of the colour range, which
// rocketplot could not show.
TEST(OptimizationPlotModel, AnInfiniteValueIsLeftOutOfTheColourRange)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    constexpr UnitGroupId                     kCalibers = UnitGroupId::STABILITY_CALIBERS;
    const std::vector<FunctionEvaluationData> history{
        optimizationPlotEvaluation2D(0.5, 0.5, 0.10, 0.30, 1.0, 1.0, kCalibers),
        optimizationPlotEvaluation2D(1.0, 0.5, 0.15, 0.30, std::numeric_limits<double>::infinity(),
                                     1.0, kCalibers),
        optimizationPlotEvaluation2D(0.5, 1.0, 0.10, 0.40, 2.0, 1.0, kCalibers)};
    const std::vector<OptimizationPoint> path{history[0].point};
    const OptimizationPlotModel          model = model2D(modifiers, *design, path, history);
    EXPECT_TRUE(sameRange(1.0, 2.0, model.getColorRange()));
    EXPECT_EQ(model.colorOf(model.getEvaluations()[1].value), Color(0xff, 0x00, 0x00));
}

// Java's HashMap.get(): the same hash code and equals(); OptimizationPoint's tolerant equals() and
// bucketed hash code do not always agree.
TEST(OptimizationPlotModel, FindEvaluationLooksUpAsJavasHashMap)
{
    const std::vector<FunctionEvaluationData> history{
        optimizationPlotEvaluation1D(0.1 - 1e-12, 0.06, 1.0, 1.0),
        optimizationPlotEvaluation1D(0.5, 0.10, 2.0, 1.0),
        optimizationPlotEvaluation1D(0.5004, 0.10, 3.0, 1.0)};
    // (0.1) equals (0.1 - 1e-12), but their hash codes are 100 and 99.
    EXPECT_EQ(OptimizationPlotModel::findEvaluation(history, OptimizationPoint{0.1}), nullptr);
    EXPECT_EQ(OptimizationPlotModel::findEvaluation(history, OptimizationPoint{0.5 + 1e-12}),
              &history[1]);
    // The same hash code (500) as (0.5), not equal to it: the later one.
    EXPECT_EQ(OptimizationPlotModel::findEvaluation(history, OptimizationPoint{0.5004}),
              &history[2]);
    EXPECT_EQ(OptimizationPlotModel::findEvaluation({}, OptimizationPoint{0.5}), nullptr);
}

/// A translator that gives each key in angle brackets, whatever its English text.
[[nodiscard]] std::string bracketedKey(std::string_view key, std::string_view /*englishText*/)
{
    return "<" + std::string(key) + ">";
}

// The texts through a translator: OpenRocket's keys.
TEST(OptimizationPlotModel, ItsTextsComeFromTheTranslator)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData>     history{
        optimizationPlotEvaluation1D(0.5, 0.10, 100.0, 1.0)};
    const std::vector<OptimizationPoint>                   path{history[0].point};
    const std::vector<std::shared_ptr<SimulationModifier>> one{
        optimizationPlotNoseLength(*design, 0.05, 0.15)};
    const QtRocket::MaximumAltitudeParameter apogee;
    const OptimizationPlotModel              model(path, history, one, apogee,
                                                   optimizationPlotUnit(UnitGroupId::DISTANCE, "m"),
                                                   design->rocket, bracketedKey);
    EXPECT_EQ(model.getTitle(), "<OptimizationPlotDialog.plot1d.title>");
    EXPECT_EQ(model.getSeriesName(), "<OptimizationPlotDialog.plot1d.series>");
    EXPECT_EQ(model.getOptimumLabel(), "<OptimizationPlotDialog.plot.label.optimum>");
    EXPECT_EQ(model.getXLabel(), "Nose cone: <optimization.modifier.nosecone.length> / cm");
    EXPECT_EQ(model.getYLabel(), "<MaximumAltitudeParameter.name> / m");
    EXPECT_EQ(model.getPoints()[0].toolTip,
              "<html><MaximumAltitudeParameter.name>: 100 m<br>"
              "<OptimizationPlotDialog.plot.ttip.stability> 1 cal");
}

// The 2D texts through a translator, the stability's suffix kept as it is; a modifier whose
// component the design does not hold is named alone.
TEST(OptimizationPlotModel, ItsTwoDimensionalTextsComeFromTheTranslator)
{
    const std::unique_ptr<OptimizationPlotDesign>          design = makeOptimizationPlotDesign();
    const QtRocket::Rocket                                 other;
    const std::vector<FunctionEvaluationData>              history{optimizationPlotEvaluation2D(
        0.5, 0.5, 0.10, 0.30, 1.5, 1.5, UnitGroupId::STABILITY_CALIBERS)};
    const std::vector<OptimizationPoint>                   path{history[0].point};
    const std::vector<std::shared_ptr<SimulationModifier>> two{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const QtRocket::StabilityParameter stability(false, 0.3);
    const OptimizationPlotModel        model(path, history, two, stability, calibers(), other,
                                             bracketedKey);
    EXPECT_EQ(model.getTitle(), "<OptimizationPlotDialog.plot2d.title>");
    EXPECT_EQ(model.getSeriesName(), "<OptimizationPlotDialog.plot2d.path>");
    EXPECT_EQ(model.getEvaluationsName(), "<OptimizationPlotDialog.plot2d.evals>");
    EXPECT_EQ(model.getXLabel(), "<optimization.modifier.nosecone.length> / cm");
    EXPECT_EQ(model.getYLabel(), "<optimization.modifier.bodytube.length> / cm");
    EXPECT_EQ(model.getColorLabel(), "<StabilityParameter.name> (cal) / cal");
}

// Java: IllegalArgumentException "Invalid dimensionality, dim=" for other than one or two
// modifiers.
TEST(OptimizationPlotModel, OnlyOneOrTwoModifiersCanBePlotted)
{
    const std::unique_ptr<OptimizationPlotDesign> design = makeOptimizationPlotDesign();
    const QtRocket::MaximumAltitudeParameter      apogee;
    const QtRocket::Unit& meters = optimizationPlotUnit(UnitGroupId::DISTANCE, "m");
    const std::vector<std::shared_ptr<SimulationModifier>> none;
    EXPECT_THROW(
        static_cast<void>(OptimizationPlotModel({}, {}, none, apogee, meters, design->rocket)),
        QtRocket::BugError);
    const std::vector<std::shared_ptr<SimulationModifier>> three{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    EXPECT_THROW(
        static_cast<void>(OptimizationPlotModel({}, {}, three, apogee, meters, design->rocket)),
        QtRocket::BugError);
    const std::vector<std::shared_ptr<SimulationModifier>> null{nullptr};
    EXPECT_THROW(
        static_cast<void>(OptimizationPlotModel({}, {}, null, apogee, meters, design->rocket)),
        QtRocket::BugError);
    // An evaluation of one value for two modifiers.
    const std::vector<std::shared_ptr<SimulationModifier>> two{
        optimizationPlotNoseLength(*design, 0.05, 0.15),
        optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const std::vector<FunctionEvaluationData> short1D{
        optimizationPlotEvaluation1D(0.5, 0.10, 100.0, 1.0)};
    EXPECT_THROW(
        static_cast<void>(OptimizationPlotModel({}, short1D, two, apogee, meters, design->rocket)),
        QtRocket::BugError);
}

}  // namespace
