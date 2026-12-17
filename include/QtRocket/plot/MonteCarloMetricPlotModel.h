#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

namespace QtRocket
{

class MonteCarloFlightBranch;
class MonteCarloResult;
class Unit;

/// What OpenRocket's Monte Carlo metric charts show, without the chart (Swing
/// gui/simulation/MonteCarloMetricsPanel, its chart parts: createHistogram(), createBoxPlot(),
/// finishChart(), the static formatters and getExportName()): for one metric of one flight
/// branch of a landing-dispersion result, in one unit, the values the histogram and the box plot
/// are drawn from, their bins and box statistics, the markers (the 5 % to 95 % band, the nominal
/// value and the mean), the axes' home ranges, the texts (title, subtitle, axis labels, legend)
/// and the tool tips. The GUI's metric chart (run 4) draws this with rocketplot, and Milestone
/// 8's Monte Carlo report reuses it.
///
/// What is computed, at construction, as OpenRocket does (MetricTableModel.setBranch() for the
/// row, then the chart of the row):
/// - The values: the finite values of the metric of the branch in the dispersed trajectories
///   that did not fail (MonteCarloResult::getMetricValues(), in run order, SI), and the nominal
///   trajectory's value of the metric (NaN when the nominal trajectory has no such branch or
///   value). values() are the dispersed ones in the unit shown (Unit::toUnit()).
/// - statistics(): MetricStatistics of the SI values (nullopt without any), whose mean, 5 % and
///   95 % quantiles (nearest rank) are the markers, converted to the unit shown.
/// - histogram(): HistogramBins::forMetric() of values() (OpenRocket's createHistogramDataset():
///   binsForSampleCount() bins over the values' range, a zero spread padded), the bins JFreeChart
///   draws.
/// - box(): BoxAndWhiskerStatistics of values() (JFreeChart's BoxAndWhiskerCalculator: the
///   createBoxDataset() of the box plot and the source of its tool tip, whose mean sums in the
///   order given, unlike MetricStatistics').
/// - The nominal marker: the nominal value in the unit shown, when the SI value is finite
///   (Double.isFinite(row.nominal)); otherwise neither a marker nor a legend entry.
/// - The home ranges: JFreeChart 1.5.6's automatic ranges of the histogram's x and y axes and of
///   the box plot's value axis (NumberAxisAutoRange: the bins' extremes, the counts, the
///   whiskers' ends, 5 % margins, zero not included on the value axes), to be shown with no
///   margins of the chart's own; but see OpenRocket bug 159 below.
/// - The texts (Texts, English unless the GUI gives its tr() texts): the title "Monte Carlo
///   histogram - <metric>" or "Monte Carlo box plot - <metric>" (LandingDispersionResultsDlg.
///   metrics.chartTitle.*), the value axis "<metric> (<unit>)", the count axis "Runs", the
///   subtitle "<branch> . <valid> of <runs> dispersed runs valid . seed <seed>", the legend
///   ("Nominal" when there is a nominal marker, then "Mean": createMarkerLegendItems()), the box
///   plot's one category, the branch's name; the histogram's tool tip of a bin "<start>-<end>
///   <unit>: <count> runs" (formatHistogramTooltip()) and the box's HTML tool tip
///   (formatBoxTooltip()), each number through DecimalFormat("0.###") on Java's general path
///   (5e-4 shows "0"; util/DecimalFormat's rule), the count through "0"; and the export name
///   "<simulation>-<branch>-<metric name in lower case>" (getExportName(), which the results
///   dialog makes safe with LandingDispersionPlotModel::safeFileName() and ".png").
/// - Without a value (statistics() nullopt), OpenRocket shows its placeholder chart: an empty
///   histogram titled "No flight metric available" with no x label and the count axis' label;
///   title() then gives that title and hasChart() is false.
///
/// Infinite values (run 1's observation that OpenRocket cannot draw an infinite metric, its
/// markers refusing a value that is not finite: "Must be finite."): a metric value that is not
/// finite never reaches the chart, as in OpenRocket: getMetricValues() keeps the finite ones, and
/// the nominal marker needs a finite value. What is left is an overflow of values beyond about
/// 1e305 that no flight gives: a value or marker whose conversion to the unit shown, the mean's
/// sum, the width of the bins (whose range would hold an infinity: JFreeChart, and HistogramBins,
/// refuse a bin that starts above its end) or an axis' range is not finite. QtRocket then shows
/// the placeholder chart (hasChart() false), where OpenRocket fails to draw; a nominal value that
/// overflows only loses its marker.
///
/// OpenRocket bug 159, fixed: JFreeChart leaves the markers out of an axis' automatic range
/// (MonteCarloMetricsPanel.java:244-256 and 274-283), so a nominal value outside the dispersed
/// values' range is not shown while the inset legend still lists "Nominal" (few runs, a skewed
/// metric, a zero spread). Here the histogram's x bounds and the box plot's value bounds are
/// widened to hold the nominal value (MathUtil::javaMin and javaMax) before the automatic range,
/// with the same settings; the histogram's count axis is ranged over the widened x range. The
/// mean and the 5 % to 95 % band lie within the values' range and need nothing (but the box
/// plot's mean can lie beyond its whiskers, as in OpenRocket: its axis spans the whiskers).
///
/// Deviations from OpenRocket (Java's createHistogram()/createBoxPlot() build JFreeChart charts;
/// this is their data):
/// - The model takes its texts (Texts) instead of reading the translator, and fills them with
///   MonteCarloChartText::fill() (Qt's %1 placeholders) instead of String.format().
/// - The unit is given (OpenRocket: the default unit of the metric's group, which the GUI
///   passes).
/// - A value object: built from copies of the result's numbers and names, on any thread; it
///   holds no reference to the result.
class MonteCarloMetricPlotModel
{
public:
    /// The kinds of chart (Java's MetricPlotType).
    enum class PlotType
    {
        HISTOGRAM,
        BOX_PLOT
    };

    /// The markers drawn across the chart, which the inset legend names.
    enum class Marker
    {
        NOMINAL,
        MEAN
    };

    /// A range of an axis.
    using Range = NumberAxisAutoRange::Range;

    /// The texts of the chart, English by default (messages.properties' text of each key), with
    /// Qt's placeholders where Java's String.format() has its own. The GUI gives its tr() of the
    /// same keys.
    struct Texts
    {
        /// The metrics' names by ordinal() (MonteCarloChartText::metricLabelKey()).
        std::array<std::string, kMonteCarloMetricCount> metricLabels{
            MonteCarloChartText::englishMetricLabels()};
        /// LandingDispersionResultsDlg.metrics.chartTitle.histogram (%1: the metric).
        std::string histogramTitle{"Monte Carlo histogram \xE2\x80\x94 %1"};
        /// LandingDispersionResultsDlg.metrics.chartTitle.boxPlot (%1: the metric).
        std::string boxPlotTitle{"Monte Carlo box plot \xE2\x80\x94 %1"};
        /// LandingDispersionResultsDlg.metrics.noMetric: the placeholder chart's title.
        std::string noMetric{"No flight metric available"};
        /// LandingDispersionResultsDlg.metrics.frequency: the histogram's count axis.
        std::string frequency{"Runs"};
        /// LandingDispersionResultsDlg.metrics.subtitle (%1: the branch, %2: the valid runs,
        /// %3: the runs, %4: the seed).
        std::string subtitle{"%1 \xC2\xB7 %2 of %3 dispersed runs valid \xC2\xB7 seed %4"};
        /// LandingDispersionResultsDlg.metrics.nominal and .mean: the legend's entries and the
        /// box tool tip's mean.
        std::string nominal{"Nominal"};
        std::string mean{"Mean"};
        /// LandingDispersionResultsDlg.metrics.col.median, .q1, .q3, .lowerWhisker and
        /// .upperWhisker: the box tool tip's other lines.
        std::string median{"Median"};
        std::string firstQuartile{"First quartile"};
        std::string thirdQuartile{"Third quartile"};
        std::string lowerWhisker{"Lower whisker"};
        std::string upperWhisker{"Upper whisker"};
        /// LandingDispersionResultsDlg.metrics.histogram.ttip (%1: the bin's start, %2: its end,
        /// %3: the unit, %4: the count).
        std::string histogramToolTip{"%1\xE2\x80\x93%2 %3: %4 runs"};
    };

    /// What a chart is made of: one row of the metrics table (Java's MetricRow and the names the
    /// chart adds).
    struct Input
    {
        MonteCarloMetric metric{MonteCarloMetric::APOGEE_ALTITUDE};
        /// The flight branch's name (the subtitle, the box's category, the export name).
        std::string branchName;
        /// The valid dispersed values, SI (MonteCarloResult::getMetricValues()); a value that is
        /// not finite is left out, as there.
        std::vector<double> values;
        /// The nominal trajectory's value, SI; NaN for none.
        double nominal{std::numeric_limits<double>::quiet_NaN()};
        /// The analysis' run count and seed (MonteCarloSettings), for the subtitle.
        int          runCount{0};
        std::int32_t seed{0};
        /// The simulation's name, for the export name.
        std::string simulationName;
    };

    /// One entry of the inset legend.
    struct LegendEntry
    {
        Marker      marker{Marker::MEAN};
        std::string name;

        friend bool operator==(const LegendEntry&, const LegendEntry&) = default;
    };

    /// The metrics the metrics table lists for the branch @p branchId, in the metrics' order
    /// (MetricTableModel.setBranch()): those with a valid dispersed value or a finite nominal
    /// value.
    [[nodiscard]] static std::vector<MonteCarloMetric> tableMetrics(const MonteCarloResult& result,
                                                                    std::string_view branchId);

    /// The input of the chart of @p metric of @p branch in @p result (MetricTableModel's row).
    [[nodiscard]] static Input inputOf(const MonteCarloResult&       result,
                                       const MonteCarloFlightBranch& branch,
                                       MonteCarloMetric metric, std::string simulationName);

    /// MetricsPanel.getExportName() with its fallbacks: "<simulation>-<branch>-<metric>", the
    /// branch "flight" without a branch, the metric "metrics" without a row.
    [[nodiscard]] static std::string exportName(std::string_view                simulationName,
                                                const std::string*              branchName,
                                                std::optional<MonteCarloMetric> metric);

    /// The chart of @p input shown in @p unit with the English texts (see the class comment); the
    /// unit is not kept.
    MonteCarloMetricPlotModel(Input input, const Unit& unit);
    /// The same with @p texts.
    MonteCarloMetricPlotModel(Input input, const Unit& unit, Texts texts);

    [[nodiscard]] MonteCarloMetric   metric() const noexcept { return m_input.metric; }
    [[nodiscard]] const std::string& branchName() const noexcept { return m_input.branchName; }
    /// The metric's name (Texts::metricLabels).
    [[nodiscard]] const std::string& metricLabel() const;
    /// The symbol of the unit shown.
    [[nodiscard]] const std::string& unitSymbol() const noexcept { return m_unitSymbol; }

    /// Whether a chart is drawn; false for OpenRocket's placeholder chart (see the class
    /// comment).
    [[nodiscard]] bool hasChart() const noexcept { return m_hasChart; }

    /// The statistics of the valid dispersed values, SI; nullopt without any.
    [[nodiscard]] const std::optional<MetricStatistics>& statistics() const noexcept
    {
        return m_statistics;
    }
    /// The nominal value, SI; NaN for none.
    [[nodiscard]] double nominal() const noexcept { return m_input.nominal; }

    /// The valid dispersed values in the unit shown, in run order.
    [[nodiscard]] const std::vector<double>& values() const noexcept { return m_values; }
    /// The histogram's bins; nullopt without a chart.
    [[nodiscard]] const std::optional<HistogramBins>& histogram() const noexcept
    {
        return m_histogram;
    }
    /// The box plot's statistics; nullopt without a chart.
    [[nodiscard]] const std::optional<BoxAndWhiskerStatistics>& box() const noexcept
    {
        return m_box;
    }

    /// The markers in the unit shown: the 5 % and 95 % quantiles (the band), the mean, and the
    /// nominal value (nullopt for no marker). NaN, and nullopt, without a chart.
    [[nodiscard]] double                p5() const noexcept { return m_p5; }
    [[nodiscard]] double                p95() const noexcept { return m_p95; }
    [[nodiscard]] double                mean() const noexcept { return m_mean; }
    [[nodiscard]] std::optional<double> nominalMarker() const noexcept { return m_nominalMarker; }

    /// The home ranges (OpenRocket bug 159 fixed: see the class comment): the histogram's x and
    /// y axes and the box plot's value axis. [0, 1] without a chart.
    [[nodiscard]] Range histogramDomainRange() const noexcept { return m_histogramDomainRange; }
    [[nodiscard]] Range histogramCountRange() const noexcept { return m_histogramCountRange; }
    [[nodiscard]] Range boxValueRange() const noexcept { return m_boxValueRange; }

    /// The title of the chart of @p type; the placeholder's without a chart.
    [[nodiscard]] std::string title(PlotType type) const;
    /// The subtitle (finishChart()); empty without a chart.
    [[nodiscard]] std::string subtitle() const;
    /// "<metric> (<unit>)": the histogram's x axis, the box plot's value axis (metricAxisLabel())
    /// and the table's metric column.
    [[nodiscard]] std::string valueAxisLabel() const;
    /// The histogram's count axis ("Runs"), also the placeholder's y axis.
    [[nodiscard]] const std::string& countAxisLabel() const noexcept { return m_texts.frequency; }
    /// The inset legend: the nominal marker's entry when it has one, then the mean's.
    [[nodiscard]] std::vector<LegendEntry> legend() const;

    /// The tool tip of the histogram's bin @p bin.
    /// @throws BugError without a chart or for a bin out of range
    [[nodiscard]] std::string histogramToolTip(std::size_t bin) const;
    /// The box plot's tool tip (HTML); its values carry the unit's symbol unless that is blank
    /// (Java's String.isBlank(): Strings::javaIsBlank()).
    /// @throws BugError without a chart
    [[nodiscard]] std::string boxToolTip() const;

    /// The export name (getExportName()), not yet safe for a file.
    [[nodiscard]] std::string exportName() const;

private:
    void computeChart();

    Input                                  m_input;
    Texts                                  m_texts;
    std::string                            m_unitSymbol;
    std::vector<double>                    m_values;
    std::optional<MetricStatistics>        m_statistics;
    std::optional<HistogramBins>           m_histogram;
    std::optional<BoxAndWhiskerStatistics> m_box;
    double                                 m_p5{std::numeric_limits<double>::quiet_NaN()};
    double                                 m_p95{std::numeric_limits<double>::quiet_NaN()};
    double                                 m_mean{std::numeric_limits<double>::quiet_NaN()};
    std::optional<double>                  m_nominalMarker;
    Range                                  m_histogramDomainRange{.lower = 0.0, .upper = 1.0};
    Range                                  m_histogramCountRange{.lower = 0.0, .upper = 1.0};
    Range                                  m_boxValueRange{.lower = 0.0, .upper = 1.0};
    bool                                   m_hasChart{false};
};

}  // namespace QtRocket
