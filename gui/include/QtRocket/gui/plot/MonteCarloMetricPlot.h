#pragma once

#include <optional>

#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QWidget>

#include <rocketplot/BarSeries.h>
#include <rocketplot/BoxSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ShadedSpan.h>

#include "QtRocket/gui/plot/PlotReadout.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

class QShowEvent;

namespace QtRocket::Gui
{

class GuiServices;

/// The chart of OpenRocket's Monte Carlo metrics panel (swing gui/simulation/
/// MonteCarloMetricsPanel.java, its JFreeChart charts and ChartPanel: createChart(),
/// createChartPanel(), configureChartInteraction(), updateChart(), createHistogram(),
/// createBoxPlot(), configureBoxRenderer(), configureBoxPlot(), the inset marker legend,
/// finishChart() and applyChartTheme()): the core's MonteCarloMetricPlotModel of one metric of
/// one flight branch drawn as a histogram or a horizontal box plot on a rocketplot PlotWidget that
/// fills this widget (plotWidget(), objectName "chart", Java's JFreeChart; this widget is
/// "chartPanel", Java's ChartPanel). The metrics panel (dialogs/simulation/MonteCarloMetricsPanel)
/// shows it and gives it the model of the metric its table selects in the kind of chart its combo
/// box chooses (setChart(), Java's updateChart(), which makes a new chart every time: whatever the
/// chart showed before goes).
///
/// The histogram (PlotType::HISTOGRAM, createHistogram()), as the model has it (see
/// MonteCarloMetricPlotModel for the computing):
/// - the model's bins (histogram()) as bars (rocketplot's BarSeries, bars(): the bins' edges and
///   counts as they are, not rocketplot's own histogram), solid, touching, without outlines, in
///   MONTE_CARLO_HISTOGRAM (XYBarRenderer with StandardXYBarPainter, no shadow), unnamed: the
///   legend lists only the markers;
/// - the 5 % to 95 % band (p5() to p95()) as a span across the plot (interval(): Java's
///   IntervalMarker, its default alpha kIntervalOpacity on MONTE_CARLO_INTERVAL's own alpha), over
///   the bars as Java's markers are (Layer.FOREGROUND), without a legend entry;
/// - the nominal value (nominalMarker(), when the model has one) and the mean (mean()) as solid
///   vertical lines kMarkerLineWidth wide in MONTE_CARLO_NOMINAL and MONTE_CARLO_MEAN
///   (nominalLine(), meanLine(): Java's ValueMarkers with MARKER_STROKE), over the bars, their
///   legend entries "Nominal" and "Mean" in that order (createMarkerLegendItems());
/// - x: the model's value axis label and histogramDomainRange(); y: "Runs" and
///   histogramCountRange(), from 0; both grids.
/// The box plot (PlotType::BOX_PLOT, createBoxPlot(), configureBoxPlot(), configureBoxRenderer()):
/// - one box lying along x (Qt::Horizontal, box(): PlotOrientation.HORIZONTAL with the value axis
///   at the bottom) at the one category of a CATEGORY y axis, the branch's name, which shows from
///   -kCategoryHalfRange to kCategoryHalfRange (Java's margins of 0.4 on either side leave the
///   category the middle fifth), and the box is kBoxWidth of the axis' length across
///   (setMaximumBarWidth(0.14)); in MONTE_CARLO_HISTOGRAM (the outline and the whiskers,
///   setUseOutlinePaintForWhiskers()), filled at MONTE_CARLO_BOX_FILL's alpha (its colour is the
///   histogram's in both themes), lines kBoxLineWidth wide, the median in MONTE_CARLO_MEDIAN,
///   whisker caps kWhiskerCapRatio of the box's width, no mean symbol and no outliers (Java's
///   horizontal box draws none); its numbers are the model's box() (JFreeChart's quartiles and
///   whiskers, filled in by hand: rocketplot's BoxStatistics::fromValues() interpolates other
///   quartiles);
/// - the nominal value and the mean as the histogram's lines (range markers), with the same
///   legend; the mean can lie beyond the whiskers and off the axis, as in OpenRocket;
/// - x: the model's value axis label and boxValueRange(), its grid; y: no label, no grid.
/// Both: the model's title (title()) and subtitle; the legend inside the plot area at its top right
/// (Java's XYTitleAnnotation at (0.985, 0.985) TOP_RIGHT and InsetLegendCategoryAnnotation),
/// without values, shown even with the mean's entry alone. The ranges are the axes' home ranges,
/// shown exactly (no margins of the axes' own), and a new chart shows them (resetView()).
/// The placeholder (showPlaceholder(), createChart(), and a model without a chart: hasChart()
/// false): the title "No flight metric available", no x label, "Runs" on y, JFreeChart's ranges of
/// no data (NumberAxisAutoRange::autoRange() without data: [0, 1.05] on both axes), no bars, no
/// markers, no legend.
///
/// The pointer only reads the chart (PlotInputBindings::setReadoutOnly(): no zoom, no pan, no
/// wheel, no context menu, so that a chart shown anew shows its home ranges: Java's
/// configureChartInteraction()). The readout (PlotReadout) shows the model's tool tips: over a
/// histogram's bar (the crosshair on it) histogramToolTip() of its bin; over the box's body (the
/// crosshair, on one of the box's points or not, inside the rectangle from the first to the third
/// quartile across the box's width: Java's box entity; rocketplot's box has no hover of its own,
/// its N24) boxToolTip(); none elsewhere (the whiskers, the markers, the placeholder). The colours
/// are the MONTE_CARLO_* keys of ThemeColors for the plot's palette, read again whenever the plot's
/// theme changes (Java's refreshTheme()).
///
/// Deliberate differences (the user's decisions U-M3-6a, U-M3-6b and U-M4-6, as DataPlot's): the
/// look is rocketplot's (fonts, the light or dark palette, the plot area's background and grid
/// colours, the legend's frame and swatches; OpenRocket's MONTE_CARLO_PLOT_BACKGROUND and
/// MONTE_CARLO_GRID are not used; no line border around the chart); the legend's inset is
/// rocketplot's TOP_RIGHT margin, not 1.5 % of the plot area; the whiskers are drawn as wide as the
/// box's outline (kBoxLineWidth; JFreeChart draws them with its 1 pixel item stroke); the readout's
/// crosshair snaps to a bar or a box statistic, its lines and axis tags drawn, where OpenRocket
/// shows only the tool tip (so that over the body within rocketplot's 20 pixels of a whisker's end
/// outside it, the crosshair is on the whisker and no tool tip shows). A histogram whose bins
/// rocketplot cannot draw (bins narrower than the doubles tell apart, so that edges repeat;
/// JFreeChart draws such bars with no width) is drawn without its bars, and a box whose numbers are
/// not finite and in order without its box; an axis' range rocketplot cannot show
/// (DataPlot::showableRange()) leaves that axis to autoscale. JFreeChart's zero baselines of a
/// histogram (ChartFactory.createHistogram(): black, half a pixel) are not drawn: no metric is
/// negative, so they could only lie on the plot area's left and bottom edges.
///
/// The plot holds the model (values and texts); nothing here refers to the result or the design.
class MonteCarloMetricPlot final : public QWidget
{
    Q_OBJECT

public:
    using PlotType = MonteCarloMetricPlotModel::PlotType;

    /// The nominal and mean lines' stroke (MARKER_STROKE).
    static constexpr double kMarkerLineWidth = 2.0;
    /// The 5 % to 95 % band's opacity on its colour's own alpha (IntervalMarker's default alpha).
    static constexpr double kIntervalOpacity = 0.8;
    /// The range the category axis shows on either side of its one category, at 0: an axis one
    /// unit long (configureBoxPlot()'s margins of 0.4 on either side, setLowerMargin(0.4) and
    /// setUpperMargin(0.4), leave the category its middle fifth, where the box stands).
    static constexpr double kCategoryHalfRange = 0.5;
    /// The box's width across, as a share of the category axis' length, which is its width in the
    /// axis' units (setMaximumBarWidth(0.14)).
    static constexpr double kBoxWidth = 0.14;
    /// The box's outline, whiskers and median (setSeriesOutlineStroke(0, 1.8)).
    static constexpr double kBoxLineWidth = 1.8;
    /// The whiskers' caps as a share of the box's width (setWhiskerWidth(0.8)).
    static constexpr double kWhiskerCapRatio = 0.8;
    /// The chart's least size in the metrics panel (chartPanel.setMinimumSize(340, 260)).
    static constexpr int kMinimumWidth  = 340;
    static constexpr int kMinimumHeight = 260;
    /// The size an image is laid out in while the chart has never been shown (the results
    /// dialog's FALLBACK_EXPORT_WIDTH and FALLBACK_EXPORT_HEIGHT for a panel without a size).
    static constexpr int kFallbackExportWidth  = 800;
    static constexpr int kFallbackExportHeight = 600;

    /// The placeholder chart (createChart()), not yet shown.
    explicit MonteCarloMetricPlot(QWidget* parent = nullptr);
    ~MonteCarloMetricPlot() override;
    MonteCarloMetricPlot(const MonteCarloMetricPlot&)            = delete;
    MonteCarloMetricPlot& operator=(const MonteCarloMetricPlot&) = delete;
    MonteCarloMetricPlot(MonteCarloMetricPlot&&)                 = delete;
    MonteCarloMetricPlot& operator=(MonteCarloMetricPlot&&)      = delete;

    /// The chart's texts, the GUI's tr() of messages.properties' texts of the metrics panel's
    /// charts and of the metrics' names (MonteCarloLabels.metric(): metricLabel()), with Qt's
    /// placeholders (the model's Texts).
    [[nodiscard]] static MonteCarloMetricPlotModel::Texts texts();
    /// The name of @p metric (MonteCarloLabels.metric(): the text of
    /// MonteCarloChartText::metricLabelKey()), the GUI's tr().
    [[nodiscard]] static QString metricLabel(MonteCarloMetric metric);

    /// Shows the placeholder chart instead (createChart(): no row, or a row without statistics).
    void showPlaceholder();
    /// Shows the chart of @p model as @p type (createHistogram() or createBoxPlot()); the
    /// placeholder for a model without a chart (MonteCarloMetricPlotModel::hasChart()).
    void setChart(MonteCarloMetricPlotModel model, PlotType type);

    /// The model shown; nullopt for the placeholder of no row.
    [[nodiscard]] const std::optional<MonteCarloMetricPlotModel>& model() const noexcept
    {
        return m_model;
    }
    /// The kind of chart shown (HISTOGRAM for the placeholder).
    [[nodiscard]] PlotType plotType() const noexcept { return m_type; }
    /// Whether a histogram or a box plot is shown (not the placeholder).
    [[nodiscard]] bool hasChart() const noexcept;

    /// The plot, for plot/ and the tests; the areas after plot/ never name it.
    [[nodiscard]] rocketplot::PlotWidget& plotWidget() const noexcept { return *m_plot; }
    /// The histogram's bars; null for a box plot, the placeholder and bars rocketplot cannot draw.
    [[nodiscard]] rocketplot::BarSeries* bars() const noexcept { return m_bars.data(); }
    /// The box plot's box; null otherwise.
    [[nodiscard]] rocketplot::BoxSeries* box() const noexcept { return m_box.data(); }
    /// The histogram's 5 % to 95 % band; null otherwise.
    [[nodiscard]] rocketplot::ShadedSpan* interval() const noexcept { return m_interval.data(); }
    /// The nominal value's line; null without one (and for the placeholder).
    [[nodiscard]] rocketplot::ReferenceLine* nominalLine() const noexcept
    {
        return m_nominal.data();
    }
    /// The mean's line; null for the placeholder.
    [[nodiscard]] rocketplot::ReferenceLine* meanLine() const noexcept { return m_mean.data(); }

    /// The size an image of the chart is laid out in (the chart's size where it has been shown,
    /// else kFallbackExportWidth x kFallbackExportHeight, as the results dialog's export takes the
    /// panel's size or the fallback).
    [[nodiscard]] QSize exportSize() const;
    /// Exports the chart as OpenRocket's "Export plot..." does on the metrics tab (the results
    /// dialog's exportPlot()): asks @p request through @p services' prompts (PlotExport::
    /// exportPlot() with an ImageExport) and writes a PNG image laid out at exportSize() and
    /// LandingDispersionPlotModel::exportScale() of its width times as sharp
    /// (ChartUtils.writeScaledChartAsPNG()), showing @p errorTitle and @p errorText ("%1": the
    /// file) when it cannot. Whether the file was written.
    bool exportImage(const GuiServices& services, const UserPrompts::SaveFileRequest& request,
                     const QString& errorTitle, const QString& errorText);

    /// The readout's tool tip from now on: @p hook, or, for an empty one, QToolTip (the default).
    /// Tests give a recorder, so that no tool tip window is left behind.
    void setReadoutHook(PlotReadout::Hook hook);
    /// The readout's text now: the model's tool tip of where the crosshair is (see the class
    /// comment), empty elsewhere.
    [[nodiscard]] const QString& readout() const noexcept { return m_readout->text(); }

protected:
    /// Records that the chart has been shown (exportSize()).
    void showEvent(QShowEvent* event) override;

private:
    /// Empties the plot (Java's new chart): its series, annotations and the items' pointers.
    void clearChart();
    /// Sets the axes as a histogram's (and the placeholder's) or a box plot's.
    void configureAxes(PlotType type, const QString& category);
    /// The histogram of the model.
    void buildHistogram(const MonteCarloMetricPlotModel& model);
    /// The box plot of the model.
    void buildBoxPlot(const MonteCarloMetricPlotModel& model);
    /// The nominal and mean lines at the model's values, along x, with their legend entries.
    void addMarkers(const MonteCarloMetricPlotModel& model);
    /// The title, subtitle, axis labels and legend of what is shown, the view at its home ranges.
    void finishChart(const QString& title, const QString& subtitle, const QString& xLabel,
                     const QString& yLabel, bool legendShown);
    /// Gives the bars, the box, the band and the lines the theme's colours now.
    void applyThemeColors();
    /// The model's tool tip of where the crosshair is; none elsewhere.
    [[nodiscard]] QString readoutText(const PlotReadout::Target& target) const;

    // The state first: the children made below may send events.
    std::optional<MonteCarloMetricPlotModel> m_model;
    PlotType                                 m_type  = PlotType::HISTOGRAM;
    bool                                     m_shown = false;

    rocketplot::PlotWidget*             m_plot;
    QPointer<rocketplot::BarSeries>     m_bars;
    QPointer<rocketplot::BoxSeries>     m_box;
    QPointer<rocketplot::ShadedSpan>    m_interval;
    QPointer<rocketplot::ReferenceLine> m_nominal;
    QPointer<rocketplot::ReferenceLine> m_mean;
    PlotReadout*                        m_readout;
};

}  // namespace QtRocket::Gui
