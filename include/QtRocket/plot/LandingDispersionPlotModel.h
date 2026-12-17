#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"

namespace QtRocket
{

class MonteCarloResult;
class Unit;

/// What OpenRocket's landing-dispersion chart shows, without the chart (Swing
/// gui/simulation/LandingDispersionResultsDialog, its chart parts: updateSelectedBody(),
/// updateChart(), addEllipseSeries(), createRenderer()'s legend flags, chartTitle(),
/// chartSubtitle(), the axes' labels, StandardXYToolTipGenerator's tool tips, fitAxisRanges(),
/// exportScale(), safeFileName() and the plot's export name): for one landing body of a
/// landing-dispersion result (or none), in one distance unit, the seven series, their legend
/// entries, the texts, the tool tips and the fit of the view. The GUI's landing chart (run 4)
/// draws this with rocketplot, to scale, and Milestone 8's Monte Carlo report reuses it.
///
/// What is computed, at construction, as OpenRocket does:
/// - The body's landing points (MonteCarloResult::getLandingPoints(): the dispersed trajectories
///   in which the body landed and did not fail), the nominal landing point (the nominal
///   trajectory's, unless the body failed there: Java's getFailureMessage() check) and
///   DispersionStatistics of the landing points (nullopt without any).
/// - series(), in Java's order, every point in the distance unit (Unit::toUnit()):
///   0. "Dispersed landings": the landing points, sorted by their east coordinate (JFreeChart's
///      XYSeries sorts its items by x: a stable sort, -0.0 and 0.0 equal; a NaN east, which no
///      landing gives, sorts last here);
///   1. "Nominal landing": the nominal landing point, or nothing;
///   2. "Mean landing": the statistics' mean, or nothing;
///   3. "Launch pad": (0, 0);
///   4. to 6. the 1, 2 and 3 sigma covariance ellipses: 97 points each (kEllipsePoints) in the
///      order of their perimeter (not sorted), closed (the last point is the first one's angle,
///      2 pi), or nothing without statistics (ellipsePolyline()).
///   A series is in the legend (Series::visibleInLegend) unless it is the nominal landing
///   without one, or the mean or an ellipse without statistics (createRenderer()); an empty
///   "Dispersed landings" stays in it, as in Java.
/// - The texts (Texts, English unless the GUI gives its tr() texts): the title "Landing
///   dispersion - <simulation>" (chartTitle()), the subtitle "<body> . <landed> of <runs>
///   dispersed runs landed . seed <seed>", empty without a body (chartSubtitle()), the axes "East
///   displacement (<unit>)" and "North displacement (<unit>)", the series' names, and the tool
///   tip of a point "<series>: (<east>, <north>)" (JFreeChart's StandardXYToolTipGenerator: each
///   number through DecimalFormat's format(double) of "#,##0.###", Java's
///   NumberFormat.getNumberInstance(), util/DecimalFormat's exact path).
/// - The fit of the view (fitAxisRanges(), "Fit all landings"): the extremes of every point of
///   every series, the launch pad included (and so 0 on both axes), each span times 1.15 and at
///   least 10 m in the distance unit, centred on the extremes' middle. homeRanges() gives these
///   spans before the aspect rule, as the GUI's chart takes them with an aspect ratio of 1 and
///   no margins (rocketplot widens one axis, which gives fittedRanges()); fittedRanges() widens
///   the span that is too narrow for the plot area's aspect ratio, as Java does.
/// - The export name: "<simulation>-<body>-landing-dispersion", "<simulation>-landing-dispersion"
///   without a body (exportPlot()), which safeFileName() makes safe for a file; exportScale()
///   the factor an exported image is scaled by.
///
/// Accuracy: the points of the landings, the nominal landing, the pad and the mean, and the
/// spans of a fit without ellipses, are the results of + - * / alone and equal Java's bit for
/// bit; an ellipse's points (cos and sin of the C++ library, DispersionStatistics' axes) may
/// differ from Java's in the last bit on some platforms, and so may a fit that an ellipse
/// reaches.
///
/// Deviations from OpenRocket (Java's dialog builds a JFreeChart chart; this is its data):
/// - The model takes its texts (Texts) instead of reading the translator, and fills them with
///   MonteCarloChartText::fill() (Qt's %1 placeholders) instead of String.format().
/// - The distance unit is given (OpenRocket: UNITS_DISTANCE's default unit, which the GUI
///   passes).
/// - A value object: built from copies of the result's points and names, on any thread; it
///   holds no reference to the result.
class LandingDispersionPlotModel
{
public:
    /// The series, in their order (Java's series indices 0 to 6).
    enum class SeriesKind
    {
        LANDINGS,
        NOMINAL,
        MEAN,
        LAUNCH_PAD,
        ONE_SIGMA,
        TWO_SIGMA,
        THREE_SIGMA
    };

    /// How many series there are.
    static constexpr std::size_t kSeriesCount = 7;
    /// The segments and points of an ellipse's polyline (addEllipseSeries()).
    static constexpr int         kEllipseSegments = 96;
    static constexpr std::size_t kEllipsePoints   = 97;
    /// The fit's factor on the extremes' spans and its smallest span, m (fitAxisRanges()).
    static constexpr double kFitSpanFactor = 1.15;
    static constexpr double kMinimumSpan   = 10.0;
    /// exportScale()'s target width, px, and its bounds.
    static constexpr int kExportTargetWidth = 2400;
    static constexpr int kMinExportScale    = 2;
    static constexpr int kMaxExportScale    = 6;

    /// A range of an axis.
    using Range = NumberAxisAutoRange::Range;

    /// A point of a series in the distance unit: east, north.
    struct Point
    {
        double x{0.0};
        double y{0.0};

        friend bool operator==(const Point&, const Point&) = default;
    };

    /// One series of the chart.
    struct Series
    {
        SeriesKind         kind{SeriesKind::LANDINGS};
        std::string        name;
        std::vector<Point> points;
        /// Whether the legend lists it (createRenderer()'s setSeriesVisibleInLegend()).
        bool visibleInLegend{true};
    };

    /// The ranges of the east (x) and north (y) axes.
    struct Ranges
    {
        Range x;
        Range y;

        friend bool operator==(const Ranges&, const Ranges&) = default;
    };

    /// The texts of the chart, English by default (messages.properties' text of each key), with
    /// Qt's placeholders where Java's String.format() has its own. The GUI gives its tr() of the
    /// same keys.
    struct Texts
    {
        /// LandingDispersionResultsDlg.chart.title (%1: the simulation).
        std::string title{"Landing dispersion \xE2\x80\x94 %1"};
        /// LandingDispersionResultsDlg.chart.subtitle (%1: the body, %2: the landed runs, %3:
        /// the runs, %4: the seed).
        std::string subtitle{"%1 \xC2\xB7 %2 of %3 dispersed runs landed \xC2\xB7 seed %4"};
        /// LandingDispersionResultsDlg.chart.east and .north (%1: the unit).
        std::string eastAxis{"East displacement (%1)"};
        std::string northAxis{"North displacement (%1)"};
        /// LandingDispersionResultsDlg.series.landings, .nominal, .mean, .pad, .oneSigma,
        /// .twoSigma and .threeSigma, in the series' order.
        std::array<std::string, kSeriesCount> seriesNames{"Dispersed landings",
                                                          "Nominal landing",
                                                          "Mean landing",
                                                          "Launch pad",
                                                          "1\xCF\x83 covariance ellipse",
                                                          "2\xCF\x83 covariance ellipse",
                                                          "3\xCF\x83 covariance ellipse"};
    };

    /// What a chart is made of: the selected body and what the dialog takes of the result.
    struct Input
    {
        /// The landing body; nullopt for none (no body landed or failed: Java's null body).
        std::optional<LandingBody> body;
        /// The body's landing points in the dispersed trajectories (getLandingPoints()), SI.
        std::vector<LandingPoint> points;
        /// The nominal landing point, unless the body failed in the nominal trajectory.
        std::optional<LandingPoint> nominal;
        /// The analysis' run count and seed (MonteCarloSettings), for the subtitle.
        int          runCount{0};
        std::int32_t seed{0};
        /// The simulation's name (the title, the export name).
        std::string simulationName;
    };

    /// The input of the chart of @p body (null for none) in @p result (updateSelectedBody()).
    [[nodiscard]] static Input inputOf(const MonteCarloResult& result, const LandingBody* body,
                                       std::string simulationName);

    /// addEllipseSeries(): the 97 points of the covariance ellipse of @p sigma of
    /// @p statistics in the order of its perimeter, from the major axis' end (parameter 2 pi i /
    /// 96 for i = 0 to 96), in @p unit.
    /// @throws BugError where DispersionStatistics::getEllipse() does (a sigma that is negative
    ///         or not finite)
    [[nodiscard]] static std::vector<Point> ellipsePolyline(const DispersionStatistics& statistics,
                                                            double sigma, const Unit& unit);

    /// exportScale(): the factor an image of a chart @p width pixels wide is exported at,
    /// ceil(2400 / width) within [2, 6]; 6 for a width that is not above 0.
    [[nodiscard]] static int exportScale(int width) noexcept;

    /// safeFileName(): @p name with every run of characters other than ASCII letters, digits,
    /// '.', '_' and '-' replaced by one '-' (Java's replaceAll("[^a-zA-Z0-9._-]+", "-"); a run
    /// of non-ASCII characters is one run here as there).
    [[nodiscard]] static std::string safeFileName(std::string_view name);

    /// The chart of @p input in @p distanceUnit with the English texts (see the class comment);
    /// the unit is not kept.
    LandingDispersionPlotModel(Input input, const Unit& distanceUnit);
    /// The same with @p texts.
    LandingDispersionPlotModel(Input input, const Unit& distanceUnit, Texts texts);

    /// The body; nullopt for none.
    [[nodiscard]] const std::optional<LandingBody>& body() const noexcept { return m_input.body; }
    /// The body's landing points, SI, in the result's order.
    [[nodiscard]] const std::vector<LandingPoint>& landingPoints() const noexcept
    {
        return m_input.points;
    }
    /// The nominal landing point, SI; nullopt for none.
    [[nodiscard]] const std::optional<LandingPoint>& nominalLanding() const noexcept
    {
        return m_input.nominal;
    }
    /// The statistics of the landing points, SI; nullopt without any.
    [[nodiscard]] const std::optional<DispersionStatistics>& statistics() const noexcept
    {
        return m_statistics;
    }

    /// The seven series, in SeriesKind's order.
    [[nodiscard]] const std::vector<Series>& series() const noexcept { return m_series; }
    [[nodiscard]] const Series&              series(SeriesKind kind) const;

    [[nodiscard]] std::string title() const;
    /// The subtitle; empty without a body.
    [[nodiscard]] std::string subtitle() const;
    [[nodiscard]] std::string eastAxisLabel() const;
    [[nodiscard]] std::string northAxisLabel() const;
    /// The symbol of the distance unit.
    [[nodiscard]] const std::string& unitSymbol() const noexcept { return m_unitSymbol; }

    /// The tool tip of the point @p index of the series @p kind.
    /// @throws BugError for a point out of range
    [[nodiscard]] std::string toolTip(SeriesKind kind, std::size_t index) const;

    /// The fit's spans before the aspect rule, centred (see the class comment): the home ranges
    /// of a chart shown to scale with no margins.
    [[nodiscard]] Ranges homeRanges() const noexcept { return m_homeRanges; }
    /// fitAxisRanges() for a plot area whose width is @p displayAspectRatio times its height:
    /// the span too narrow for it widened about its centre.
    [[nodiscard]] Ranges fittedRanges(double displayAspectRatio) const noexcept;

    /// The export name, not yet safe for a file (see the class comment).
    [[nodiscard]] std::string exportName() const;

private:
    void buildSeries(const Unit& distanceUnit);
    void computeFit(double minimumSpan);

    Input                               m_input;
    Texts                               m_texts;
    std::string                         m_unitSymbol;
    std::optional<DispersionStatistics> m_statistics;
    std::vector<Series>                 m_series;
    // The fit: the extremes' middle and the spans before the aspect rule.
    double m_eastCenter{0.0};
    double m_northCenter{0.0};
    double m_eastSpan{0.0};
    double m_northSpan{0.0};
    Ranges m_homeRanges;
};

}  // namespace QtRocket
