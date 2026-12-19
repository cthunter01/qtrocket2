#pragma once

#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/Color.h"

namespace QtRocket
{

class OptimizableParameter;
class RocketComponent;
class SimulationModifier;
class Unit;

/// What OpenRocket's optimization plot shows, without the chart (swing
/// gui/dialogs/optimization/OptimizationPlotDialog.java, its create1DPlot(), create2DPlot(),
/// getTooltip() and GradientScale): for an optimization's path and evaluation history, the
/// modifiers optimized (one or two) and the parameter, the series with their tool tips, the axes
/// with their labels and the ranges JFreeChart shows, the optimization's limits, the colours of the
/// evaluations and the optimum. The GUI's plot (gui/plot/OptimizationPlot) draws this with
/// rocketplot; the Rocket optimization dialog's "Plot path" opens it (Milestone 7).
///
/// One modifier (create1DPlot()):
/// - Titled "Optimization result" (OptimizationPlotDialog.plot1d.title), no legend.
/// - One series, "Optimization result" (plot1d.series), of every evaluation with a parameter value
///   (getParameterValue() != null: the point lay in the domain), in the history's order inserted
///   as JFreeChart's auto-sorted XYSeries inserts (an increasing x, a point after those of the
///   same x): x the modifier's value (the evaluation's state) in its group's default unit, y the
///   parameter's value in the goal's unit (@p parameterUnit). A NaN value is kept (a gap).
/// - The x axis labelled "<component>: <modifier> / <unit>", the y axis "<parameter> / <unit of
///   the goal>"; the limits x1 and x2, the modifier's minimum and maximum in its unit, drawn as
///   vertical lines; the x axis shows [x1, x2] unless x1 >= x2 - kSingularWidth, when it fits the
///   data as JFreeChart's x axis does (NumberAxisAutoRange without zero); the y axis fits the
///   values whose x lies within the x axis' range as JFreeChart's y axis does (its default
///   settings: zero included; [90, 120] gives [0, 126]).
/// - The optimum: the point of the last point of the path, when it was evaluated with a value.
/// Two modifiers (create2DPlot()):
/// - Titled "Optimization path" (plot2d.title), with a legend: the path, then the evaluations.
/// - The path ("Optimization path", plot2d.path): every point of the path that was evaluated, in
///   the path's order, x and y the two modifiers' values in their units, drawn over the
///   evaluations.
/// - The evaluations ("Evaluations", plot2d.evals): every evaluation of the history, in its order,
///   with the parameter's value in the goal's unit (NaN outside the domain), coloured by it from
///   blue to red over the colour range (GradientScale), black for a NaN (OUT_OF_DOMAIN_COLOR); the
///   colour key labelled "<parameter> / <unit of the goal>".
/// - The colour range: the smallest and the largest value, or (0, 1) unless the smallest lies
///   below the largest less kSingularWidth.
/// - The axes labelled as the 1D x axis is, each modifier's; each axis shows its limits unless
///   they are singular, when it fits the data (x without zero, y with zero); the domain, the
///   rectangle of the limits.
/// - The optimum: the last point of the path series.
/// The tool tips (getTooltip()): "<html><parameter>: <value in the parameter's default unit><br>"
/// (without a value, none), then "Stability: <the domain's reference>" (plot.ttip.stability) when
/// the domain measured one. The optimum is labelled "Optimum" (plot.label.optimum), its pointer at
/// Java's angle (getOptimumAngle()).
///
/// Texts: the names OpenRocket translates are English unless a Translator is given, which the model
/// asks for each with its key of messages.properties (OptimizationPlotDialog.*, the modifiers'
/// getNameKey(), the parameter's getNameKey(), its getNameSuffix() appended as it is). A
/// modifier's component is named as @p rocket names it (RocketComponent::toString(), Java's
/// getRelatedObject().toString()).
///
/// The evaluation history is Java's LinkedHashMap<Point, FunctionEvaluationData>: each point once,
/// in the order first evaluated; a point of the path is looked up in it as Java's HashMap.get()
/// looks it up (findEvaluation()).
///
/// Lifetime: the model keeps the values and texts it computed at construction (the units' default
/// units then); it holds no modifier, unit or component. A value object, made on the thread that
/// owns the design, read anywhere.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 166, fixed: the 1D tool tips belong to their points. OpenRocket's series
///   sorts its points by x while their tool tips stay in the history's order
///   (OptimizationPlotDialog.java:144, 152, 217-219: CustomXYToolTipGenerator looks a tool tip up
///   by the point's index), so a point's tool tip describes another evaluation.
/// - OpenRocket bug 169, fixed: a 2D plot whose path has no evaluated point (a start outside the
///   unit square, where every point of the multidirectional search stays outside and none is
///   evaluated, as the probe optimization-plot shows) has no optimum. OpenRocket reads the last
///   point of the empty path series (:331-333) and fails with an IndexOutOfBoundsException.
/// - An empty path has no optimum (Java's 1D plot fails reading it; "Plot path" is disabled
///   then). An optimum whose place is not finite (a NaN value) has none (Java's pointer at NaN
///   draws nothing).
/// - The colour range is over the finite values (an infinite goal value: rocketplot shows no
///   infinite scale), and colorOf() never fails (OpenRocket bug 172): Java's MathUtil.map() throws
///   while painting when the two ends of a range wider than kSingularWidth are equal within
///   MathUtil's relative tolerance (values above 1e4 within 2e-4 of each other).
class OptimizationPlotModel
{
public:
    /// Translates the text of OpenRocket's key @p key whose English text is @p englishText (see
    /// the class comment).
    using Translator =
        std::function<std::string(std::string_view key, std::string_view englishText)>;

    /// The colour of the path and of the 1D result (PATH_COLOR).
    static constexpr Color kPathColor{220, 0, 0};
    /// The colour of an evaluation outside the domain (OUT_OF_DOMAIN_COLOR).
    static constexpr Color kOutOfDomainColor = Color::black();
    /// A range is singular unless its minimum lies below its maximum less this (in the unit shown).
    static constexpr double kSingularWidth = 0.0001;
    /// The angle of the optimum's pointer (XYPointerAnnotation's, Java2D's: clockwise from the
    /// right, y downward): below the point in 1D, up and to the right in 2D.
    static constexpr double kOptimumAngle1D = std::numbers::pi / 2.0;
    static constexpr double kOptimumAngle2D = -std::numbers::pi / 5.0;
    /// XYPointerAnnotation's defaults: its arrow from kArrowBaseRadius to kArrowTipRadius pixels
    /// from the point, its label at kOptimumLabelDistance (the base radius and the label offset).
    static constexpr double kArrowBaseRadius      = 30.0;
    static constexpr double kArrowTipRadius       = 10.0;
    static constexpr double kOptimumLabelDistance = 33.0;

    /// The keys of the plot's texts in messages.properties, each with its English text (what the
    /// model asks its Translator for).
    static constexpr std::string_view kPlot1DTitleKey   = "OptimizationPlotDialog.plot1d.title";
    static constexpr std::string_view kPlot1DTitleText  = "Optimization result";
    static constexpr std::string_view kPlot1DSeriesKey  = "OptimizationPlotDialog.plot1d.series";
    static constexpr std::string_view kPlot1DSeriesText = "Optimization result";
    static constexpr std::string_view kPlot2DTitleKey   = "OptimizationPlotDialog.plot2d.title";
    static constexpr std::string_view kPlot2DTitleText  = "Optimization path";
    static constexpr std::string_view kPlot2DPathKey    = "OptimizationPlotDialog.plot2d.path";
    static constexpr std::string_view kPlot2DPathText   = "Optimization path";
    static constexpr std::string_view kPlot2DEvaluationsKey = "OptimizationPlotDialog.plot2d.evals";
    static constexpr std::string_view kPlot2DEvaluationsText = "Evaluations";
    static constexpr std::string_view kStabilityKey  = "OptimizationPlotDialog.plot.ttip.stability";
    static constexpr std::string_view kStabilityText = "Stability:";
    static constexpr std::string_view kOptimumKey    = "OptimizationPlotDialog.plot.label.optimum";
    static constexpr std::string_view kOptimumText   = "Optimum";

    /// A range of an axis or of the colours; NaN for none.
    struct Range
    {
        double min{std::numeric_limits<double>::quiet_NaN()};
        double max{std::numeric_limits<double>::quiet_NaN()};

        friend bool operator==(const Range&, const Range&) = default;
    };

    /// A point of a series (1D the result, 2D the path) with its tool tip.
    struct Point
    {
        double      x{0.0};
        double      y{0.0};
        std::string toolTip;
    };

    /// An evaluation of the 2D plot: its place, the parameter's value in the goal's unit (NaN
    /// outside the domain) and its tool tip.
    struct Evaluation
    {
        double      x{0.0};
        double      y{0.0};
        double      value{std::numeric_limits<double>::quiet_NaN()};
        std::string toolTip;
    };

    /// Where the optimum is.
    struct Optimum
    {
        double x{0.0};
        double y{0.0};
    };

    /// The plot of the optimization whose path (the optimizer's points, the first step's old point
    /// then each step's new one) is @p path and whose evaluation history is @p evaluations, of
    /// @p modifiers (one or two, each with its current minimum and maximum) and @p parameter, its
    /// values in @p parameterUnit (the goal's unit), the modifiers' components named as @p rocket
    /// names them (see the class comment).
    /// @throws BugError for other than one or two modifiers (Java: IllegalArgumentException
    ///         "Invalid dimensionality"), a null modifier, or an evaluation whose state has fewer
    ///         values than there are modifiers
    OptimizationPlotModel(std::span<const OptimizationPoint>                   path,
                          std::span<const FunctionEvaluationData>              evaluations,
                          std::span<const std::shared_ptr<SimulationModifier>> modifiers,
                          const OptimizableParameter& parameter, const Unit& parameterUnit,
                          const RocketComponent& rocket, const Translator& translator = {});

    /// 1 or 2: the number of modifiers.
    [[nodiscard]] std::size_t getDimension() const noexcept { return m_dimension; }

    //// Titles, axes and legend

    /// "Optimization result" (1D) or "Optimization path" (2D).
    [[nodiscard]] const std::string& getTitle() const noexcept { return m_title; }
    /// "<component>: <modifier> / <unit>" of the first modifier.
    [[nodiscard]] const std::string& getXLabel() const noexcept { return m_xLabel; }
    /// 1D "<parameter> / <unit of the goal>", 2D as the x label, of the second modifier.
    [[nodiscard]] const std::string& getYLabel() const noexcept { return m_yLabel; }
    /// Whether the chart has a legend: in 2D.
    [[nodiscard]] bool hasLegend() const noexcept { return m_dimension == 2; }

    /// The limits of the first modifier in its unit (x1, x2): 1D the vertical lines, 2D the
    /// rectangle's x.
    [[nodiscard]] const Range& getXLimits() const noexcept { return m_xLimits; }
    /// The limits of the second modifier in its unit (y1, y2): the rectangle's y; NaN in 1D.
    [[nodiscard]] const Range& getYLimits() const noexcept { return m_yLimits; }
    /// Whether the x (y) axis shows its limits rather than fitting the data: they are not
    /// singular (the y axis of 1D always fits).
    [[nodiscard]] bool isXRangeFixed() const noexcept { return m_xFixed; }
    [[nodiscard]] bool isYRangeFixed() const noexcept { return m_yFixed; }
    /// The ranges JFreeChart's axes show (the chart's home ranges; see the class comment).
    [[nodiscard]] const Range& getXRange() const noexcept { return m_xRange; }
    [[nodiscard]] const Range& getYRange() const noexcept { return m_yRange; }

    //// The series

    /// The name of the series of getPoints(): "Optimization result" (1D) or "Optimization path"
    /// (2D).
    [[nodiscard]] const std::string& getSeriesName() const noexcept { return m_seriesName; }
    /// 1D the result, sorted by x; 2D the path's evaluated points, in the path's order.
    [[nodiscard]] const std::vector<Point>& getPoints() const noexcept { return m_points; }
    /// "Evaluations" (2D); empty in 1D.
    [[nodiscard]] const std::string& getEvaluationsName() const noexcept
    {
        return m_evaluationsName;
    }
    /// The evaluations of the 2D plot, in the history's order; empty in 1D.
    [[nodiscard]] const std::vector<Evaluation>& getEvaluations() const noexcept
    {
        return m_evaluations;
    }

    //// Colours (2D)

    /// The values the colours run between; (0, 1) in 1D.
    [[nodiscard]] const Range& getColorRange() const noexcept { return m_colorRange; }
    /// "<parameter> / <unit of the goal>" (2D); empty in 1D.
    [[nodiscard]] const std::string& getColorLabel() const noexcept { return m_colorLabel; }
    /// The colour of @p value: gradientColor() over getColorRange().
    [[nodiscard]] Color colorOf(double value) const noexcept;
    /// GradientScale.getPaint() of @p value over [@p min, @p max]: kOutOfDomainColor for a NaN;
    /// else the value mapped to [0, 1] and clamped, t, as Color(t, 0, 1 - t) of Java's floats
    /// (each channel (int) (c * 255f + 0.5)). @p min must lie below @p max.
    [[nodiscard]] static Color gradientColor(double value, double min, double max) noexcept;

    //// The optimum

    /// Where the optimum is (see the class comment); nullopt for none.
    [[nodiscard]] const std::optional<Optimum>& getOptimum() const noexcept { return m_optimum; }
    /// "Optimum".
    [[nodiscard]] const std::string& getOptimumLabel() const noexcept { return m_optimumLabel; }
    /// kOptimumAngle1D or kOptimumAngle2D.
    [[nodiscard]] double getOptimumAngle() const noexcept;

    /// The evaluation of @p point in @p evaluations, a history (see the class comment), as Java's
    /// HashMap.get() finds it: the first whose point has the hash code of @p point
    /// (OptimizationPoint::hashCode()) and which @p point equals (OptimizationPoint::equals());
    /// null when there is none.
    [[nodiscard]] static const FunctionEvaluationData* findEvaluation(
        std::span<const FunctionEvaluationData> evaluations, const OptimizationPoint& point);

private:
    /// The units of the plot, read at construction.
    struct Units
    {
        /// The first and the second modifier's default units (the second null in 1D).
        const Unit* x{nullptr};
        const Unit* y{nullptr};
        /// The goal's unit.
        const Unit* parameter{nullptr};
        /// The parameter's default unit, of the tool tips.
        const Unit* parameterDefault{nullptr};
    };

    /// create1DPlot(): the result, the ranges and the optimum.
    void build1D(std::span<const OptimizationPoint>      path,
                 std::span<const FunctionEvaluationData> evaluations, const Units& units);
    /// create2DPlot(): the path, the evaluations, the colours, the ranges and the optimum.
    void build2D(std::span<const OptimizationPoint>      path,
                 std::span<const FunctionEvaluationData> evaluations, const Units& units);
    /// The 2D axes' ranges: the limits, or the data JFreeChart fits (see the class comment).
    void fitAxes2D();
    /// getTooltip() of @p data, its parameter value in @p parameterDefault.
    [[nodiscard]] std::string toolTipOf(const FunctionEvaluationData& data,
                                        const Unit&                   parameterDefault) const;

    std::size_t             m_dimension{1};
    std::string             m_title;
    std::string             m_xLabel;
    std::string             m_yLabel;
    std::string             m_seriesName;
    std::string             m_evaluationsName;
    std::string             m_colorLabel;
    std::string             m_optimumLabel;
    std::string             m_parameterName;
    std::string             m_stabilityText;
    Range                   m_xLimits;
    Range                   m_yLimits;
    bool                    m_xFixed{false};
    bool                    m_yFixed{false};
    Range                   m_xRange;
    Range                   m_yRange;
    std::vector<Point>      m_points;
    std::vector<Evaluation> m_evaluations;
    Range                   m_colorRange{.min = 0.0, .max = 1.0};
    std::optional<Optimum>  m_optimum;
};

}  // namespace QtRocket
