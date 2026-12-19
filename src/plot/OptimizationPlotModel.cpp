#include "QtRocket/plot/OptimizationPlotModel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// The text of @p key: @p translator's, or @p englishText without one.
[[nodiscard]] std::string translated(const OptimizationPlotModel::Translator& translator,
                                     std::string_view key, std::string_view englishText)
{
    return translator ? translator(key, englishText) : std::string(englishText);
}

/// OptimizableParameter.getName(): the text of the parameter's key, then its suffix.
[[nodiscard]] std::string parameterNameOf(const OptimizableParameter&              parameter,
                                          const OptimizationPlotModel::Translator& translator)
{
    std::string       english = parameter.getName();
    const std::string suffix  = parameter.getNameSuffix();
    if (!suffix.empty() && english.ends_with(suffix))
    {
        english.resize(english.size() - suffix.size());
    }
    return translated(translator, parameter.getNameKey(), english) + suffix;
}

/// The label of the axis of @p modifier in @p unit: getRelatedObject().toString() + ": " +
/// getName() + " / " + unit.getUnit(), the component as @p rocket names it (the name alone when
/// @p rocket has no such component).
[[nodiscard]] std::string axisLabelOf(const SimulationModifier& modifier,
                                      const RocketComponent& rocket, const Unit& unit,
                                      const OptimizationPlotModel::Translator& translator)
{
    const std::string name = translated(translator, modifier.getNameKey(), modifier.getName());
    const RocketComponent* const component =
        rocket.findComponent(modifier.getRelatedComponent().id);
    const std::string label = component != nullptr ? component->toString() + ": " + name : name;
    return label + " / " + unit.getUnit();
}

/// JFreeChart's XYDataItem.compareTo() of two x values: the sign of their difference, 0 for a
/// NaN difference.
[[nodiscard]] int compareX(double x, double other) noexcept
{
    const double difference = x - other;
    if (difference > 0.0)
    {
        return 1;
    }
    if (difference < 0.0)
    {
        return -1;
    }
    return 0;
}

/// Adds @p point to @p points as JFreeChart's XYSeries.add() of an auto-sorted series that allows
/// duplicate x values: Collections.binarySearch() for its x, then after the points of the same x
/// that follow the one found.
void insertSorted(std::vector<OptimizationPlotModel::Point>& points,
                  OptimizationPlotModel::Point               point)
{
    // Collections.indexedBinarySearch(): midVal.compareTo(key).
    std::ptrdiff_t                low   = 0;
    std::ptrdiff_t                high  = std::ssize(points) - 1;
    std::optional<std::ptrdiff_t> found = std::nullopt;
    while (low <= high)
    {
        const std::ptrdiff_t mid      = (low + high) / 2;
        const int            compared = compareX(points[static_cast<std::size_t>(mid)].x, point.x);
        if (compared < 0)
        {
            low = mid + 1;
        }
        else if (compared > 0)
        {
            high = mid - 1;
        }
        else
        {
            found = mid;
            break;
        }
    }
    auto index = static_cast<std::size_t>(found.value_or(low));
    if (found.has_value())
    {
        // "need to make sure we are adding *after* any duplicates": item.compareTo(data.get(i)).
        while (index < points.size() && compareX(point.x, points[index].x) == 0)
        {
            ++index;
        }
    }
    points.insert(std::next(points.begin(), static_cast<std::ptrdiff_t>(index)), std::move(point));
}

/// The smallest and the largest of values, as JFreeChart finds a dataset's bounds: Java's
/// Math.min() and Math.max() from +infinity and -infinity, NaNs skipped, none while the smallest is
/// +infinity (DatasetUtils' null).
class Bounds
{
public:
    void add(double value) noexcept
    {
        if (!std::isnan(value))
        {
            m_min = MathUtil::javaMin(m_min, value);
            m_max = MathUtil::javaMax(m_max, value);
        }
    }

    /// Range.combine(): the smaller of the minimums, the larger of the maximums.
    void add(const std::optional<NumberAxisAutoRange::Range>& range) noexcept
    {
        if (range.has_value())
        {
            m_min = MathUtil::javaMin(m_min, range->lower);
            m_max = MathUtil::javaMax(m_max, range->upper);
        }
    }

    [[nodiscard]] std::optional<NumberAxisAutoRange::Range> range() const noexcept
    {
        if (m_min == kInfinity)
        {
            return std::nullopt;
        }
        return NumberAxisAutoRange::Range{.lower = m_min, .upper = m_max};
    }

    /// range() with 0.0 added to each end (XYShapeRenderer.findDomainBounds() and
    /// findRangeBounds(): an offset of 0, which makes a -0.0 end 0.0).
    [[nodiscard]] std::optional<NumberAxisAutoRange::Range> shapeRendererRange() const noexcept
    {
        std::optional<NumberAxisAutoRange::Range> bounds = range();
        if (bounds.has_value())
        {
            bounds->lower += 0.0;
            bounds->upper += 0.0;
        }
        return bounds;
    }

private:
    double m_min = kInfinity;
    double m_max = -kInfinity;
};

/// Range.contains(): within [lower, upper], the ends included.
[[nodiscard]] bool contains(const OptimizationPlotModel::Range& range, double value) noexcept
{
    return value >= range.min && value <= range.max;
}

/// The model's range of a JFreeChart range.
[[nodiscard]] OptimizationPlotModel::Range rangeOf(const NumberAxisAutoRange::Range& range) noexcept
{
    return {.min = range.lower, .max = range.upper};
}

/// The settings of the x axis of ChartFactory.createXYLineChart(): zero not included.
[[nodiscard]] NumberAxisAutoRange::Settings domainAxisSettings() noexcept
{
    NumberAxisAutoRange::Settings settings;
    settings.includesZero = false;
    return settings;
}

/// LinearInterpolator.getValue(@p t) over the points (0, @p atZero) and (1, @p atOne), @p t in
/// [0, 1]: a key's own value, else (t - 0) / (1 - 0) * (y2 - y1) + y1.
[[nodiscard]] double interpolated(double t, double atZero, double atOne) noexcept
{
    if (t == 0.0)
    {
        return atZero;
    }
    if (t == 1.0)
    {
        return atOne;
    }
    return ((t - 0.0) / (1.0 - 0.0) * (atOne - atZero)) + atZero;
}

/// A channel of java.awt.Color(float, float, float): (int) (c * 255 + 0.5), the product in float,
/// the sum in double (a value of [0, 255.5], which the cast truncates: its floor).
[[nodiscard]] int colorChannel(double value) noexcept
{
    const float product = static_cast<float>(value) * 255.0F;
    return static_cast<int>(std::floor(static_cast<double>(product) + 0.5));
}

}  // namespace

OptimizationPlotModel::OptimizationPlotModel(
    std::span<const OptimizationPoint> path, std::span<const FunctionEvaluationData> evaluations,
    std::span<const std::shared_ptr<SimulationModifier>> modifiers,
    const OptimizableParameter& parameter, const Unit& parameterUnit, const RocketComponent& rocket,
    const Translator& translator)
  : m_dimension(modifiers.size())
{
    if (m_dimension != 1 && m_dimension != 2)
    {
        bug("Invalid dimensionality, dim=" + std::to_string(m_dimension));
    }
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        QTROCKET_ASSERT(modifier != nullptr);
    }
    for (const FunctionEvaluationData& evaluation : evaluations)
    {
        QTROCKET_ASSERT(evaluation.state.size() >= m_dimension);
    }

    m_parameterName = parameterNameOf(parameter, translator);
    m_stabilityText = translated(translator, kStabilityKey, kStabilityText);
    m_optimumLabel  = translated(translator, kOptimumKey, kOptimumText);

    Units units;
    units.parameter                = &parameterUnit;
    units.parameterDefault         = &unitGroup(parameter.getUnitGroup()).getDefaultUnit();
    const SimulationModifier& modX = *modifiers[0];
    units.x                        = &unitGroup(modX.getUnitGroup()).getDefaultUnit();
    m_xLabel                       = axisLabelOf(modX, rocket, *units.x, translator);
    m_xLimits                      = {.min = units.x->toUnit(modX.getMinValue()),
                                      .max = units.x->toUnit(modX.getMaxValue())};

    if (m_dimension == 1)
    {
        m_title      = translated(translator, kPlot1DTitleKey, kPlot1DTitleText);
        m_seriesName = translated(translator, kPlot1DSeriesKey, kPlot1DSeriesText);
        m_yLabel     = m_parameterName + " / " + parameterUnit.getUnit();
        build1D(path, evaluations, units);
    }
    else
    {
        const SimulationModifier& modY = *modifiers[1];
        units.y                        = &unitGroup(modY.getUnitGroup()).getDefaultUnit();
        m_yLabel                       = axisLabelOf(modY, rocket, *units.y, translator);
        m_yLimits                      = {.min = units.y->toUnit(modY.getMinValue()),
                                          .max = units.y->toUnit(modY.getMaxValue())};
        m_title                        = translated(translator, kPlot2DTitleKey, kPlot2DTitleText);
        m_seriesName                   = translated(translator, kPlot2DPathKey, kPlot2DPathText);
        m_evaluationsName = translated(translator, kPlot2DEvaluationsKey, kPlot2DEvaluationsText);
        m_colorLabel      = m_parameterName + " / " + parameterUnit.getUnit();
        build2D(path, evaluations, units);
    }
}

void OptimizationPlotModel::build1D(std::span<const OptimizationPoint>      path,
                                    std::span<const FunctionEvaluationData> evaluations,
                                    const Units&                            units)
{
    // The optimization path, with autosort; each point's tool tip goes with it (OpenRocket bug
    // 166: Java's tool tips stay in the history's order).
    for (const FunctionEvaluationData& data : evaluations)
    {
        if (data.parameterValue.has_value())
        {
            insertSorted(m_points,
                         Point{.x       = units.x->toUnit(data.state[0].getValue()),
                               .y       = units.parameter->toUnit(data.parameterValue->getValue()),
                               .toolTip = toolTipOf(data, *units.parameterDefault)});
        }
    }

    // The x axis shows the limits unless they are singular; else it fits the data (XYSeries'
    // bounds of x, NaN skipped).
    m_xFixed = m_xLimits.min < m_xLimits.max - kSingularWidth;
    if (m_xFixed)
    {
        m_xRange = m_xLimits;
    }
    else
    {
        Bounds xBounds;
        for (const Point& point : m_points)
        {
            xBounds.add(point.x);
        }
        m_xRange = rangeOf(NumberAxisAutoRange::autoRange(xBounds.range(), domainAxisSettings()));
    }
    // The y axis fits the values of the points within the x axis' range
    // (AbstractXYItemRenderer.findRangeBounds(): the data bounds of the visible series only).
    Bounds yBounds;
    for (const Point& point : m_points)
    {
        if (contains(m_xRange, point.x))
        {
            yBounds.add(point.y);
        }
    }
    m_yRange = rangeOf(NumberAxisAutoRange::autoRange(yBounds.range()));

    // Mark the optimum point: the last point of the path, evaluated with a value.
    if (!path.empty())
    {
        const FunctionEvaluationData* const data = findEvaluation(evaluations, path.back());
        if (data != nullptr && data->parameterValue.has_value())
        {
            const double x = units.x->toUnit(data->state[0].getValue());
            const double y = units.parameter->toUnit(data->parameterValue->getValue());
            if (std::isfinite(x) && std::isfinite(y))
            {
                m_optimum = Optimum{.x = x, .y = y};
            }
        }
    }
}

void OptimizationPlotModel::build2D(std::span<const OptimizationPoint>      path,
                                    std::span<const FunctionEvaluationData> evaluations,
                                    const Units&                            units)
{
    // The optimization path: its points that were evaluated.
    for (const OptimizationPoint& point : path)
    {
        if (const FunctionEvaluationData* const data = findEvaluation(evaluations, point);
            data != nullptr)
        {
            m_points.push_back(Point{.x       = units.x->toUnit(data->state[0].getValue()),
                                     .y       = units.y->toUnit(data->state[1].getValue()),
                                     .toolTip = toolTipOf(*data, *units.parameterDefault)});
        }
    }

    // The evaluations, and the range of their values (the finite ones: see the class comment).
    double minimum = kInfinity;
    double maximum = -kInfinity;
    for (const FunctionEvaluationData& data : evaluations)
    {
        const double value = data.parameterValue.has_value()
                                 ? units.parameter->toUnit(data.parameterValue->getValue())
                                 : std::numeric_limits<double>::quiet_NaN();
        m_evaluations.push_back(Evaluation{.x       = units.x->toUnit(data.state[0].getValue()),
                                           .y       = units.y->toUnit(data.state[1].getValue()),
                                           .value   = value,
                                           .toolTip = toolTipOf(data, *units.parameterDefault)});
        if (std::isfinite(value))
        {
            // Java's "if (value < min) min = value" and "if (value > max) max = value".
            minimum = std::min(minimum, value);
            maximum = std::max(maximum, value);
        }
    }
    // A singular gradient scale is reset to (0, 1).
    if (minimum < maximum - kSingularWidth)
    {
        m_colorRange = {.min = minimum, .max = maximum};
    }

    fitAxes2D();

    // The optimum: the last point of the path series, when it has one (OpenRocket bug 169: Java
    // reads the last point of an empty series and fails).
    if (!m_points.empty() && std::isfinite(m_points.back().x) && std::isfinite(m_points.back().y))
    {
        m_optimum = Optimum{.x = m_points.back().x, .y = m_points.back().y};
    }
}

void OptimizationPlotModel::fitAxes2D()
{
    // Each axis shows the limits unless they are singular; else it fits the data of both
    // datasets: the path's (XYSeries' bounds) and the evaluations' (XYShapeRenderer's), the y
    // axis the path's points within the x axis' range only.
    m_xFixed = m_xLimits.min < m_xLimits.max - kSingularWidth;
    m_yFixed = m_yLimits.min < m_yLimits.max - kSingularWidth;
    Bounds pathX;
    Bounds evaluationX;
    for (const Point& point : m_points)
    {
        pathX.add(point.x);
    }
    for (const Evaluation& evaluation : m_evaluations)
    {
        evaluationX.add(evaluation.x);
    }
    Bounds dataX;
    dataX.add(pathX.range());
    dataX.add(evaluationX.shapeRendererRange());
    m_xRange = m_xFixed
                   ? m_xLimits
                   : rangeOf(NumberAxisAutoRange::autoRange(dataX.range(), domainAxisSettings()));

    Bounds pathY;
    Bounds evaluationY;
    for (const Point& point : m_points)
    {
        if (contains(m_xRange, point.x))
        {
            pathY.add(point.y);
        }
    }
    for (const Evaluation& evaluation : m_evaluations)
    {
        evaluationY.add(evaluation.y);
    }
    Bounds dataY;
    dataY.add(pathY.range());
    dataY.add(evaluationY.shapeRendererRange());
    m_yRange = m_yFixed ? m_yLimits : rangeOf(NumberAxisAutoRange::autoRange(dataY.range()));
}

std::string OptimizationPlotModel::toolTipOf(const FunctionEvaluationData& data,
                                             const Unit&                   parameterDefault) const
{
    std::string toolTip = "<html>";
    if (data.parameterValue.has_value())
    {
        toolTip += m_parameterName + ": " +
                   parameterDefault.toStringUnit(data.parameterValue->getValue()) + "<br>";
    }
    if (data.domainReference.has_value())
    {
        toolTip += m_stabilityText + " " + data.domainReference->toString();
    }
    return toolTip;
}

Color OptimizationPlotModel::colorOf(double value) const noexcept
{
    return gradientColor(value, m_colorRange.min, m_colorRange.max);
}

Color OptimizationPlotModel::gradientColor(double value, double min, double max) noexcept
{
    if (std::isnan(value))
    {
        return kOutOfDomainColor;
    }
    // MathUtil.map(value, min, max, 0.0, 1.0) (without its checks: OpenRocket bug 172), then
    // MathUtil.clamp().
    double t = ((value - min) / (max - min) * (1.0 - 0.0)) + 0.0;
    if (t < 0.0)
    {
        t = 0.0;
    }
    else if (t > 1.0)
    {
        t = 1.0;
    }
    // RED (0, 0) to (1, 1), GREEN 0, BLUE (0, 1) to (1, 0).
    return {colorChannel(interpolated(t, 0.0, 1.0)), colorChannel(interpolated(t, 0.0, 0.0)),
            colorChannel(interpolated(t, 1.0, 0.0))};
}

double OptimizationPlotModel::getOptimumAngle() const noexcept
{
    return m_dimension == 1 ? kOptimumAngle1D : kOptimumAngle2D;
}

const FunctionEvaluationData* OptimizationPlotModel::findEvaluation(
    std::span<const FunctionEvaluationData> evaluations, const OptimizationPoint& point)
{
    const std::int32_t hash = point.hashCode();
    for (const FunctionEvaluationData& evaluation : evaluations)
    {
        if (evaluation.point.hashCode() == hash && point.equals(evaluation.point))
        {
            return &evaluation;
        }
    }
    return nullptr;
}

}  // namespace QtRocket
