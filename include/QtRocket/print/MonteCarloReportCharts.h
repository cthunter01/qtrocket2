#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/LineStyle.h"

namespace QtRocket
{

class Unit;

/// A font of the Monte Carlo report's charts: a sans serif one, its size in pixels of the raster
/// (MonteCarloReportCharts::kRasterWidth).
struct MonteCarloReportChartFont
{
    double size{0.0};
    bool   bold{false};

    [[nodiscard]] bool operator==(const MonteCarloReportChartFont&) const = default;
};

/// How a series of the report's landing chart is drawn: a filled shape at each of its points, or
/// a line through them. The sizes are in pixels of the raster.
struct MonteCarloReportSeriesStyle
{
    enum class PointShape
    {
        /// None: the series is a line (an ellipse).
        NONE,
        CIRCLE,
        SQUARE,
        /// A square that stands on a corner.
        DIAMOND,
    };

    PointShape shape{PointShape::NONE};
    /// The shape's width and height: a circle's diameter, a square's side, a diamond's diagonal.
    double size{0.0};
    /// The line's width and its dashes (dashes(), in pixels of the raster), of a series without
    /// a shape.
    double    lineWidth{0.0};
    LineStyle lineStyle{LineStyle::SOLID};
    Color     color{MonteCarloReportColors::kEllipse};

    [[nodiscard]] bool operator==(const MonteCarloReportSeriesStyle&) const = default;
};

// The comment is formatted by hand: the markers of the OpenRocket bugs stay on one line each,
// unbroken, so that they are found when the bugs get their numbers.
// clang-format off
/// The charts of the Monte Carlo report: what OpenRocket's MonteCarloReportCharts (swing
/// gui/print/MonteCarloReportCharts.java) makes as JFreeChart charts, as descriptions without
/// Qt. The GUI paints each into the place MonteCarloReportModel gives it, its CHART item.
///
/// create() describes every chart of the report (MonteCarloReportModel::charts()):
/// - LANDING (landingChart()): a LandingDispersionPlotModel of the landing body: the landings,
///   the nominal landing, the mean, the launch pad and the 1, 2 and 3 sigma ellipses, in the
///   distance unit. The legend lists those that have a point.
/// - HISTOGRAM and BOX_PLOT (histogramChart() and boxPlotChart()): one
///   MonteCarloMetricPlotModel of the flight branch's metric, which both charts of the metric
///   share. The box plot is horizontal: its value axis at the bottom, its one category beside it
///   without an axis label. Over the histogram's bars the 5 % to 95 % interval, and over both
///   charts the lines of the nominal value (when it is finite) and of the mean, in the legend in
///   this order; the interval is not in the legend. No marker has a label.
/// The plot models are the results dialog's charts' (Milestone 7): the report's Java computes
/// every dataset as the dialog's does (the bins, the padding of a constant metric, the series'
/// order, the legend), so nothing is computed here. The report's titles are its own
/// (MonteCarloReportChartTexts), and so is how the charts are drawn, below.
///
/// How a chart is painted, in the constants of this class (Java's values; the family
/// monte-carlo-report of tools/openrocket-print holds them in its manifest's chartStyle): in the
/// pixels of OpenRocket's raster, kRasterWidth by kRasterHeight, which its item's box is the
/// place of: a size here times pointsPerPixel(box.width) is a size on the page. The colours are
/// MonteCarloReportColors'. The legend is at the bottom, below the axis; the grid lines lie
/// under the data (both axes' in the landing chart and the histogram, the value axis' alone in
/// the box plot), the markers over it.
///
/// OpenRocket bug (to be numbered): The report's landing chart is not drawn to scale
/// OpenRocket sets the landing chart's axes no range: JFreeChart ranges each for itself and both
/// fill the plot, so that a metre east and a metre north have different lengths on the page, a
/// round landing pattern is printed flat, and the launch pad sits on the plot's edge when every
/// landing lies on one side of it. Here the ranges are the results dialog's
/// (LandingDispersionPlotModel::homeRanges(): every point and the pad with 15 % to spare, 10 m at
/// least), and the chart is painted with aspectRatio() 1: the painter widens one of the two for
/// the plot area it has (LandingDispersionPlotModel::fittedRanges() of the area's width over its
/// height), so that a metre is as long on both axes.
///
/// OpenRocket bug (to be numbered): The Nominal line is off the report's histogram and box plot
/// OpenRocket bug 159 on paper: JFreeChart leaves the markers out of an axis' automatic range, so
/// that a nominal value outside the runs' values is in the legend and not on the chart. Here the
/// value axes hold the nominal value (MonteCarloMetricPlotModel's home ranges, its class comment
/// has the rule).
///
/// Kept as OpenRocket has it: the box plot of a metric that has one value in every run has a
/// value axis 1e-8 wide (JFreeChart's smallest automatic range), on which every tick has the same
/// label, while the histogram above it pads the value by 1 %; and the mean of a metric with
/// outliers can lie beyond the box plot's whiskers and so off its axis. So have the results
/// dialog's charts.
///
/// Deviations from OpenRocket: OpenRocket prints a picture of each chart; QtRocket paints it as
/// vectors. And a metric whose values overflow (MonteCarloMetricPlotModel::hasChart() false:
/// beyond about 1e305, which no flight gives) has the placeholder's title and no data, where
/// OpenRocket fails to print the report.
// clang-format on
class MonteCarloReportCharts
{
public:
    /// The raster OpenRocket draws a chart into, in pixels: the unit of every size below.
    static constexpr double kRasterWidth  = 1400.0;
    static constexpr double kRasterHeight = 820.0;

    /// The fonts of the title, the subtitle, the axes' labels, their ticks' labels and the legend.
    static constexpr MonteCarloReportChartFont kTitleFont{.size = 32.0, .bold = true};
    static constexpr MonteCarloReportChartFont kSubtitleFont{.size = 24.0, .bold = false};
    static constexpr MonteCarloReportChartFont kAxisLabelFont{.size = 26.0, .bold = true};
    static constexpr MonteCarloReportChartFont kTickFont{.size = 22.0, .bold = false};
    static constexpr MonteCarloReportChartFont kLegendFont{.size = 22.0, .bold = false};

    /// The chart's padding inside its raster (applyTheme()).
    static constexpr double kPaddingTop    = 24.0;
    static constexpr double kPaddingLeft   = 16.0;
    static constexpr double kPaddingBottom = 16.0;
    static constexpr double kPaddingRight  = 16.0;

    /// The grid lines: dashed, kGridDash pixels on and off (JFreeChart's default, in the
    /// report's colour).
    static constexpr double kGridLineWidth = 0.5;
    static constexpr double kGridDash      = 2.0;
    /// The lines of the axes and their tick marks, and the plot's outline.
    static constexpr double kAxisLineWidth    = 0.5;
    static constexpr double kPlotOutlineWidth = 0.5;
    static constexpr double kTickMarkLength   = 2.0;
    /// The gap between the plot's area and its axes' lines, on every side (JFreeChart's default).
    static constexpr double kAxisOffset = 4.0;

    /// The lines of the nominal value and the mean, and their entries in the legend.
    static constexpr double kMarkerLineWidth        = 2.0;
    static constexpr double kMarkerLegendLineLength = 14.0;
    /// How opaque the 5 % to 95 % interval is drawn, on top of its colour's alpha.
    static constexpr double kIntervalOpacity = 0.8;

    /// The box plot: the margins on both sides of its one category and the most the box may take,
    /// as shares of the category axis' length (the category has 0.2 of it, so the box takes its
    /// most, 0.14 of the plot's height); the whiskers' caps as a share of the box's height; the
    /// line of the box's outline and of the whiskers.
    static constexpr double kBoxCategoryMargin  = 0.4;
    static constexpr double kBoxMaximumBarWidth = 0.14;
    static constexpr double kBoxWhiskerWidth    = 0.8;
    static constexpr double kBoxOutlineWidth    = 2.4;

    /// The styles of a landing chart's series, in LandingDispersionPlotModel's order
    /// (configureLandingRenderer()).
    static constexpr std::array<MonteCarloReportSeriesStyle,
                                LandingDispersionPlotModel::kSeriesCount>
        kLandingSeriesStyles{{
            {.shape = MonteCarloReportSeriesStyle::PointShape::CIRCLE,
             .size  = 5.0,
             .color = MonteCarloReportColors::kLanding},
            {.shape = MonteCarloReportSeriesStyle::PointShape::SQUARE,
             .size  = 10.0,
             .color = MonteCarloReportColors::kNominal},
            {.shape = MonteCarloReportSeriesStyle::PointShape::CIRCLE,
             .size  = 10.0,
             .color = MonteCarloReportColors::kMean},
            {.shape = MonteCarloReportSeriesStyle::PointShape::DIAMOND,
             .size  = 12.0,
             .color = MonteCarloReportColors::kLaunchPad},
            {.lineWidth = 1.8, .lineStyle = LineStyle::SOLID},
            {.lineWidth = 1.8, .lineStyle = LineStyle::DASHED},
            {.lineWidth = 1.8, .lineStyle = LineStyle::DASHDOT},
        }};
    /// The length of an ellipse's line in the landing chart's legend.
    static constexpr double kLandingLegendLineLength = 24.0;

    /// The units the charts are drawn in.
    struct Units
    {
        /// The landing charts' distance unit; never null.
        const Unit* distance{nullptr};
        /// Each metric's unit by ordinal(); never null.
        std::array<const Unit*, kMonteCarloMetricCount> metrics{};

        /// OpenRocket's: the default distance unit and the default unit of each metric's group
        /// (monteCarloMetricUnitGroup()), as they are now: those MonteCarloReportModel::create()
        /// prints the report's numbers in.
        [[nodiscard]] static Units defaults();
    };

    /// An axis of a chart as it is painted.
    struct Axis
    {
        /// Its label; empty for the box plot's category axis.
        std::string label;
        /// Its range; nullopt for the box plot's category axis.
        std::optional<NumberAxisAutoRange::Range> range;
    };

    /// A chart of the report.
    class Chart
    {
    public:
        /// Which chart it is (MonteCarloReportModel::charts()).
        [[nodiscard]] const MonteCarloReportChart& chart() const noexcept { return m_chart; }

        /// A LANDING chart's model; null for another chart.
        [[nodiscard]] const LandingDispersionPlotModel* landing() const noexcept
        {
            return m_landing.get();
        }
        /// A HISTOGRAM's or a BOX_PLOT's model, the same object for the two charts of a metric;
        /// null for a LANDING chart.
        [[nodiscard]] const MonteCarloMetricPlotModel* metric() const noexcept
        {
            return m_metric.get();
        }

        /// Whether the chart lies on its side: true for the BOX_PLOT, whose value axis is the
        /// horizontal one.
        [[nodiscard]] bool isHorizontal() const noexcept;

        [[nodiscard]] std::string title() const;
        [[nodiscard]] std::string subtitle() const;
        /// The axis at the chart's bottom: east, or the metric's values.
        [[nodiscard]] Axis horizontalAxis() const;
        /// The axis at its left: north, the count of runs, or the box plot's category axis,
        /// whose one category has the branch's name for its tick label
        /// (MonteCarloMetricPlotModel::branchName()).
        [[nodiscard]] Axis verticalAxis() const;
        /// The legend's entries, in order: a LANDING chart's series that have a point (and the
        /// dispersed landings), the other charts' value lines.
        [[nodiscard]] std::vector<std::string> legend() const;

        /// How many times as long a unit of the vertical axis is painted as one of the
        /// horizontal axis: 1 for a LANDING chart, whose shorter range is widened for it (the
        /// class comment); nullopt for a chart whose two axes fill the plot.
        [[nodiscard]] std::optional<double> aspectRatio() const noexcept;

    private:
        friend class MonteCarloReportCharts;

        MonteCarloReportChart                             m_chart;
        std::shared_ptr<const LandingDispersionPlotModel> m_landing;
        std::shared_ptr<const MonteCarloMetricPlotModel>  m_metric;
    };

    /// The descriptions of @p charts, the charts of the report MonteCarloReportModel makes of
    /// @p data (its charts()), one for each in their order, in @p units with @p texts. Nothing of
    /// @p data is kept.
    /// @throws BugError for a chart that is not of @p data: an entry, landing body or flight
    ///         branch it does not have, or an entry without a result
    [[nodiscard]] static std::vector<Chart> create(const MonteCarloReportData&            data,
                                                   std::span<const MonteCarloReportChart> charts,
                                                   const Units&                           units,
                                                   const MonteCarloReportChartTexts& texts = {});

    /// The points a pixel of the raster takes on the page in a chart's box @p boxWidth points
    /// wide: what every size of this class is multiplied by.
    [[nodiscard]] static constexpr double pointsPerPixel(double boxWidth) noexcept
    {
        return boxWidth / kRasterWidth;
    }
};

}  // namespace QtRocket
