#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>
#include <rocketplot/Axis.h>
#include <rocketplot/BarSeries.h>
#include <rocketplot/BoxSeries.h>
#include <rocketplot/BoxStatistics.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/Series.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/gui/plot/PlotExport.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/unit/UnitGroup.h"
#include "ScopedApplicationPalette.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "plot/PlotReadback.h"

// The Monte Carlo metric charts (OpenRocket's MonteCarloMetricsPanel, its histogram, box plot and
// placeholder): the core's MonteCarloMetricPlotModel (tests/core/plot, which compares it with
// OpenRocket's own charts) drawn on a rocketplot plot, read back without pixels (PlotReadback.h).
// Ports the widget half of MonteCarloMetricsPanelTest (testBoxPlotRendererIsNarrowAndThemeAware,
// testMetricMarkerLegendIdentifiesBothLines, testMetricLegendIsInsetAtThePlotTopRight,
// testBoxPlotIsHorizontal, testMetricChartsDoNotRetainInteractiveZoomState).

namespace QtRocket::Gui
{

namespace
{

using MonteCarloMetricPlotTest = Gui::Test::GuiTest;
using Palette                  = Gui::Test::ScopedApplicationPalette;
using PlotType                 = MonteCarloMetricPlotModel::PlotType;
using Key                      = ThemeColors::Key;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The size the chart is shown at.
constexpr int kShownWidth  = 600;
constexpr int kShownHeight = 420;

/// Ten apogees, m: JFreeChart's first quartile 107, median 110.5, third quartile 116, whiskers 100
/// and 120 (130 is an outlier), mean 112.
[[nodiscard]] std::vector<double> spreadApogees()
{
    return {100.0, 104.0, 107.0, 109.0, 110.0, 111.0, 113.0, 116.0, 120.0, 130.0};
}

/// The apogee chart of the branch "Sustainer" of @p values (m) and @p nominal, of 12 runs with the
/// seed 42, in metres, with the GUI's texts.
[[nodiscard]] MonteCarloMetricPlotModel apogeeModel(std::vector<double> values,
                                                    double              nominal = kNaN)
{
    return {MonteCarloMetricPlotModel::Input{.metric         = MonteCarloMetric::APOGEE_ALTITUDE,
                                             .branchName     = "Sustainer",
                                             .values         = std::move(values),
                                             .nominal        = nominal,
                                             .runCount       = 12,
                                             .seed           = 42,
                                             .simulationName = "Sim A"},
            unitGroup(UnitGroupId::DISTANCE).getSIUnit(), MonteCarloMetricPlot::texts()};
}

/// The model @p plot shows; a failure and an empty model without one.
[[nodiscard]] const MonteCarloMetricPlotModel& modelOf(const MonteCarloMetricPlot& plot)
{
    static const MonteCarloMetricPlotModel kNoModel = apogeeModel({});
    if (!plot.model().has_value())
    {
        ADD_FAILURE() << "no model";
        return kNoModel;
    }
    return *plot.model();
}

/// The box statistics of @p model; a failure and no values without them.
[[nodiscard]] const BoxAndWhiskerStatistics& boxStatisticsOf(const MonteCarloMetricPlotModel& model)
{
    static const BoxAndWhiskerStatistics kNoBox{std::span<const double>{}};
    if (!model.box().has_value())
    {
        ADD_FAILURE() << "no box statistics";
        return kNoBox;
    }
    return *model.box();
}

/// What a readout hook was given: each text.
struct MetricReadoutTexts
{
    void operator()(const QPoint& /*position*/, const QString& text) const
    {
        texts->push_back(text);
    }

    std::shared_ptr<std::vector<QString>> texts = std::make_shared<std::vector<QString>>();
};

/// A metric chart, its readout recorded.
class MetricPlotUnderTest
{
public:
    MetricPlotUnderTest() { m_plot.setReadoutHook(m_readout); }

    /// The chart of @p model as @p type.
    MetricPlotUnderTest(MonteCarloMetricPlotModel model, PlotType type) : MetricPlotUnderTest()
    {
        m_plot.setChart(std::move(model), type);
    }

    [[nodiscard]] MonteCarloMetricPlot&       plot() noexcept { return m_plot; }
    [[nodiscard]] const MonteCarloMetricPlot& plot() const noexcept { return m_plot; }
    [[nodiscard]] rocketplot::PlotWidget& widget() const noexcept { return m_plot.plotWidget(); }

    /// Shows the chart (offscreen) at kShownWidth x kShownHeight, laid out.
    void show()
    {
        m_plot.resize(kShownWidth, kShownHeight);
        m_plot.show();
        QCoreApplication::processEvents();
    }

private:
    MetricReadoutTexts   m_readout;
    MonteCarloMetricPlot m_plot;
};

/// The light theme's colour of @p key.
[[nodiscard]] QColor lightColor(Key key)
{
    return ThemeColors::themeColor(key, ThemeColors::Theme::LIGHT);
}

/// The dark theme's colour of @p key.
[[nodiscard]] QColor darkColor(Key key)
{
    return ThemeColors::themeColor(key, ThemeColors::Theme::DARK);
}

/// @p range as rocketplot's.
[[nodiscard]] rocketplot::Range rangeOf(const NumberAxisAutoRange::Range& range)
{
    return {.min = range.lower, .max = range.upper};
}

/// The bars of @p plot read back; a failure and empty bars without them.
[[nodiscard]] Gui::Test::BarsReadback barsOf(const MonteCarloMetricPlot& plot)
{
    const rocketplot::BarSeries* const bars = plot.bars();
    if (bars == nullptr)
    {
        ADD_FAILURE() << "no bars";
        return {};
    }
    std::optional<Gui::Test::BarsReadback> read = Gui::Test::readBars(*bars);
    if (!read.has_value())
    {
        ADD_FAILURE() << "no bar series";
        return {};
    }
    return std::move(*read);
}

/// The series of the bars (@p box false) or of the box of @p plot read back; a failure and an
/// empty readback without it.
[[nodiscard]] Gui::Test::SeriesReadback metricSeriesOf(const MonteCarloMetricPlot& plot, bool box)
{
    const rocketplot::Series* const series =
        box ? static_cast<const rocketplot::Series*>(plot.box()) : plot.bars();
    if (series == nullptr)
    {
        ADD_FAILURE() << "no series";
        return {};
    }
    return Gui::Test::readSeries(*series);
}

/// The box of @p plot read back; a failure and an empty box without it.
[[nodiscard]] Gui::Test::BoxReadback boxOf(const MonteCarloMetricPlot& plot)
{
    const rocketplot::BoxSeries* const box = plot.box();
    if (box == nullptr)
    {
        ADD_FAILURE() << "no box";
        return {};
    }
    std::optional<Gui::Test::BoxReadback> read = Gui::Test::readBox(*box);
    if (!read.has_value())
    {
        ADD_FAILURE() << "no box series";
        return {};
    }
    return std::move(*read);
}

/// The names of the entries of @p plot's legend, in its order.
[[nodiscard]] QStringList metricLegendNamesOf(const rocketplot::PlotWidget& plot)
{
    QStringList names;
    for (const Gui::Test::LegendEntryReadback& entry : Gui::Test::readLegend(plot))
    {
        names.push_back(entry.name);
    }
    return names;
}

/// Whether @p bars are the bins of @p model as they are: their edges and counts.
[[nodiscard]] testing::AssertionResult areTheModelsBins(const Gui::Test::BarsReadback&   bars,
                                                        const MonteCarloMetricPlotModel& model)
{
    if (!model.histogram().has_value())
    {
        return testing::AssertionFailure() << "the model has no bins";
    }
    const std::vector<HistogramBins::Bin>& bins = model.histogram()->bins();
    if (bars.edges.size() != bins.size() + 1 || bars.heights.size() != bins.size())
    {
        return testing::AssertionFailure() << bars.heights.size() << " bars for " << bins.size();
    }
    for (std::size_t bin = 0; bin < bins.size(); ++bin)
    {
        if (bars.edges[bin] != bins[bin].start || bars.edges[bin + 1] != bins[bin].end ||
            bars.heights[bin] != static_cast<double>(bins[bin].count))
        {
            return testing::AssertionFailure() << "bin " << bin << " differs";
        }
    }
    return testing::AssertionSuccess();
}

/// A marker's line as the chart draws it: vertical at @p value, solid, 2 pixels, over the series,
/// in @p color, its legend entry @p name.
[[nodiscard]] Gui::Test::ReferenceLineReadback markerLine(double value, const QColor& color,
                                                          const QString& name)
{
    return {.orientation    = Qt::Vertical,
            .value          = value,
            .label          = {},
            .color          = color,
            .lineWidth      = 2.0,
            .lineStyle      = Qt::SolidLine,
            .secondaryYAxis = false,
            .visible        = true,
            .legendName     = name};
}

/// Whether every annotation of @p plot is drawn over the series (JFreeChart's markers on
/// Layer.FOREGROUND).
[[nodiscard]] testing::AssertionResult everyMarkerIsOverTheSeries(
    const rocketplot::PlotWidget& plot)
{
    for (const rocketplot::Annotation* const annotation : plot.annotations())
    {
        if (annotation->layer() != rocketplot::AnnotationLayer::ABOVE_SERIES)
        {
            return testing::AssertionFailure() << "an annotation under the series";
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p plot shows the placeholder chart: no series, no annotations, no legend, its titles,
/// labels and ranges (createChart(): an empty histogram titled @p title).
[[nodiscard]] testing::AssertionResult isThePlaceholder(const MonteCarloMetricPlot& plot,
                                                        const QString&              title)
{
    const rocketplot::PlotWidget& widget = plot.plotWidget();
    const Gui::Test::PlotReadback read   = Gui::Test::readPlot(widget);
    if (!widget.series().isEmpty() || !widget.annotations().isEmpty() || plot.hasChart() ||
        plot.bars() != nullptr || plot.box() != nullptr || plot.meanLine() != nullptr)
    {
        return testing::AssertionFailure() << "something drawn";
    }
    if (read.title != rocketplot::literalText(title) || !read.subtitle.isEmpty() ||
        !read.xAxis.label.isEmpty() || read.yAxis.label != QStringLiteral("Runs"))
    {
        return testing::AssertionFailure() << "the texts " << QtStrings::toUtf8(read.title);
    }
    if (Gui::Test::readPlotSetup(widget).legendVisible ||
        Gui::Test::readAxisScale(*widget.yAxis()).scaleType != rocketplot::ScaleType::LINEAR)
    {
        return testing::AssertionFailure() << "a legend or a category axis";
    }
    // JFreeChart's ranges without data: [0, 1] with 5 % margins, neither below 0 (sticky zero).
    const rocketplot::Range x = widget.xAxis()->range();
    const rocketplot::Range y = widget.yAxis()->range();
    if (x.min != 0.0 || x.max != 1.05 || y.min != 0.0 || y.max != 1.05)
    {
        return testing::AssertionFailure() << "the ranges [" << x.min << ", " << x.max << "] x ["
                                           << y.min << ", " << y.max << "]";
    }
    return testing::AssertionSuccess();
}

// -------------------------------------------------------------------------------- histogram

TEST_F(MonteCarloMetricPlotTest, TheHistogramIsTheModelsBinsInTheHistogramColour)
{
    const MetricPlotUnderTest test(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    ASSERT_EQ(test.widget().series().size(), 1);
    const Gui::Test::BarsReadback bars = barsOf(test.plot());
    EXPECT_TRUE(areTheModelsBins(bars, modelOf(test.plot())));
    // StandardXYBarPainter: solid, no outline, touching; the bins given, not counted here.
    EXPECT_EQ(bars.fillOpacity, 1.0);
    EXPECT_FALSE(bars.outlineVisible);
    EXPECT_EQ(bars.barGap, 0.0);
    EXPECT_FALSE(bars.histogram);
    const Gui::Test::SeriesReadback series = metricSeriesOf(test.plot(), false);
    EXPECT_EQ(series.color, lightColor(Key::MONTE_CARLO_HISTOGRAM));
    // Unnamed: the legend lists the markers only.
    EXPECT_TRUE(series.name.isEmpty());
}

TEST_F(MonteCarloMetricPlotTest, TheBandAndTheMarkersAreJavasMarkersOverTheBars)
{
    const MetricPlotUnderTest        test(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    const MonteCarloMetricPlotModel& model = modelOf(test.plot());
    const std::vector<Gui::Test::ShadedSpanReadback> spans =
        Gui::Test::readShadedSpans(test.widget());
    ASSERT_EQ(spans.size(), 1U);
    EXPECT_EQ(spans[0],
              (Gui::Test::ShadedSpanReadback{.orientation = Qt::Vertical,
                                             .min         = model.p5(),
                                             .max         = model.p95(),
                                             .label       = {},
                                             .color       = lightColor(Key::MONTE_CARLO_INTERVAL),
                                             .opacity     = 0.8,
                                             .layer = rocketplot::AnnotationLayer::ABOVE_SERIES,
                                             .secondaryYAxis = false,
                                             .visible        = true,
                                             .legendName     = {}}));
    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(test.widget());
    ASSERT_EQ(read.lines.size(), 2U);
    EXPECT_EQ(read.lines[0], markerLine(115.0, lightColor(Key::MONTE_CARLO_NOMINAL),
                                        rocketplot::literalText(QStringLiteral("Nominal"))));
    EXPECT_EQ(read.lines[1], markerLine(model.mean(), lightColor(Key::MONTE_CARLO_MEAN),
                                        rocketplot::literalText(QStringLiteral("Mean"))));
    EXPECT_EQ(model.mean(), 112.0);
    EXPECT_TRUE(everyMarkerIsOverTheSeries(test.widget()));
}

TEST_F(MonteCarloMetricPlotTest, TheHistogramsTextsAndRangesAreTheModels)
{
    const MetricPlotUnderTest        test(apogeeModel(spreadApogees(), 95.0), PlotType::HISTOGRAM);
    const MonteCarloMetricPlotModel& model = modelOf(test.plot());
    const Gui::Test::PlotReadback    read  = Gui::Test::readPlot(test.widget());
    EXPECT_EQ(read.title,
              rocketplot::literalText(QStringLiteral("Monte Carlo histogram \u2014 Apogee")));
    EXPECT_EQ(read.subtitle, rocketplot::literalText(QStringLiteral(
                                 "Sustainer \u00b7 10 of 12 dispersed runs valid \u00b7 seed 42")));
    EXPECT_EQ(read.xAxis.label, rocketplot::literalText(QStringLiteral("Apogee (m)")));
    EXPECT_EQ(read.yAxis.label, rocketplot::literalText(QStringLiteral("Runs")));
    EXPECT_TRUE(read.xAxis.gridVisible);
    EXPECT_TRUE(read.yAxis.gridVisible);
    EXPECT_EQ(read.xAxis.autoscaleMargin, 0.0);
    EXPECT_EQ(read.yAxis.autoscaleMargin, 0.0);
    // The model's home ranges, shown (the nominal value of 95 m held: OpenRocket bug 159), the
    // count axis from 0.
    EXPECT_EQ(test.widget().xAxis()->range(), rangeOf(model.histogramDomainRange()));
    EXPECT_EQ(test.widget().yAxis()->range(), rangeOf(model.histogramCountRange()));
    EXPECT_LT(test.widget().xAxis()->range().min, 95.0);
    EXPECT_EQ(test.widget().yAxis()->range().min, 0.0);
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().yAxis()).scaleType,
              rocketplot::ScaleType::LINEAR);
}

// --------------------------------------------------------------------------------- box plot

// Port of MonteCarloMetricsPanelTest.testBoxPlotIsHorizontal: the box lies along the value axis
// at the bottom (PlotOrientation.HORIZONTAL, RectangleEdge.BOTTOM), at the branch's category.
TEST_F(MonteCarloMetricPlotTest, BoxPlotIsHorizontal)
{
    const MetricPlotUnderTest     test(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    const Gui::Test::BoxReadback  box  = boxOf(test.plot());
    const Gui::Test::PlotReadback read = Gui::Test::readPlot(test.widget());
    EXPECT_EQ(box.orientation, Qt::Horizontal);
    EXPECT_EQ(box.position, 0.0);
    // The value axis is x, at the bottom; the category axis y, unlabelled, without a grid.
    EXPECT_EQ(read.xAxis.label, rocketplot::literalText(QStringLiteral("Apogee (m)")));
    EXPECT_TRUE(read.xAxis.gridVisible);
    EXPECT_TRUE(read.yAxis.label.isEmpty());
    EXPECT_FALSE(read.yAxis.gridVisible);
    const Gui::Test::AxisScaleReadback y = Gui::Test::readAxisScale(*test.widget().yAxis());
    EXPECT_EQ(y.scaleType, rocketplot::ScaleType::CATEGORY);
    EXPECT_EQ(y.categories, QStringList{QStringLiteral("Sustainer")});
    EXPECT_EQ(read.title,
              rocketplot::literalText(QStringLiteral("Monte Carlo box plot \u2014 Apogee")));
    // The value axis' range is the model's (the whiskers' and the nominal value's), the category
    // axis one unit about the category.
    EXPECT_EQ(test.widget().xAxis()->range(), rangeOf(modelOf(test.plot()).boxValueRange()));
    EXPECT_EQ(test.widget().yAxis()->range(), (rocketplot::Range{.min = -0.5, .max = 0.5}));
}

// Port of MonteCarloMetricsPanelTest.testBoxPlotRendererIsNarrowAndThemeAware: the box 0.14 of the
// category axis across (setMaximumBarWidth(0.14)), whisker caps 0.8, filled, no mean, in the
// theme's colours (the outline and whiskers the histogram's, the fill MONTE_CARLO_BOX_FILL's alpha,
// the median MONTE_CARLO_MEDIAN).
TEST_F(MonteCarloMetricPlotTest, BoxPlotRendererIsNarrowAndThemeAware)
{
    const MetricPlotUnderTest    test(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    const Gui::Test::BoxReadback box = boxOf(test.plot());
    EXPECT_EQ(box.width, 0.14);
    EXPECT_EQ(box.whiskerCapRatio, 0.8);
    EXPECT_GT(box.fillOpacity, 0.0);
    EXPECT_EQ(box.fillOpacity, lightColor(Key::MONTE_CARLO_BOX_FILL).alpha() / 255.0);
    EXPECT_EQ(box.fillOpacity, 0x55 / 255.0);
    EXPECT_FALSE(box.meanVisible);
    EXPECT_TRUE(box.medianVisible);
    EXPECT_EQ(box.lineWidth, 1.8);
    EXPECT_EQ(box.medianColor, lightColor(Key::MONTE_CARLO_MEDIAN));
    EXPECT_EQ(metricSeriesOf(test.plot(), true).color, lightColor(Key::MONTE_CARLO_HISTOGRAM));
    {
        const Palette dark(Palette::dark());
        QCoreApplication::sendPostedEvents();
        const Gui::Test::BoxReadback darkBox = boxOf(test.plot());
        EXPECT_EQ(darkBox.fillOpacity, darkColor(Key::MONTE_CARLO_BOX_FILL).alpha() / 255.0);
        EXPECT_EQ(darkBox.medianColor, darkColor(Key::MONTE_CARLO_MEDIAN));
        EXPECT_EQ(metricSeriesOf(test.plot(), true).color, darkColor(Key::MONTE_CARLO_HISTOGRAM));
    }
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(boxOf(test.plot()).medianColor, lightColor(Key::MONTE_CARLO_MEDIAN));
}

TEST_F(MonteCarloMetricPlotTest, TheBoxIsJFreeChartsWithoutMeanAndOutliers)
{
    const MetricPlotUnderTest      test(apogeeModel(spreadApogees()), PlotType::BOX_PLOT);
    const BoxAndWhiskerStatistics& model = boxStatisticsOf(modelOf(test.plot()));
    // JFreeChart's quartiles of the ten values, filled in by hand.
    EXPECT_EQ(boxOf(test.plot()).statistics, (rocketplot::BoxStatistics{.lowerWhisker = 100.0,
                                                                        .q1           = 107.0,
                                                                        .median       = 110.5,
                                                                        .q3           = 116.0,
                                                                        .upperWhisker = 120.0,
                                                                        .mean     = std::nullopt,
                                                                        .outliers = {},
                                                                        .farOuts  = {}}));
    EXPECT_EQ(model.getOutliers().size(), 1U);
    EXPECT_EQ(boxOf(test.plot()).parts,
              (std::vector<rocketplot::BoxPart>{
                  rocketplot::BoxPart::LOWER_WHISKER, rocketplot::BoxPart::FIRST_QUARTILE,
                  rocketplot::BoxPart::MEDIAN, rocketplot::BoxPart::THIRD_QUARTILE,
                  rocketplot::BoxPart::UPPER_WHISKER}));
    // The markers: the mean alone, no nominal value; over the box.
    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(test.widget());
    ASSERT_EQ(read.lines.size(), 1U);
    EXPECT_EQ(read.lines[0], markerLine(112.0, lightColor(Key::MONTE_CARLO_MEAN),
                                        rocketplot::literalText(QStringLiteral("Mean"))));
    EXPECT_TRUE(Gui::Test::readShadedSpans(test.widget()).empty());
    EXPECT_EQ(test.plot().nominalLine(), nullptr);
}

// ------------------------------------------------------------------------------------ legend

// Port of MonteCarloMetricsPanelTest.testMetricMarkerLegendIdentifiesBothLines (its widget half):
// the legend names the nominal line, then the mean's, in both kinds of chart.
TEST_F(MonteCarloMetricPlotTest, MetricMarkerLegendIdentifiesBothLines)
{
    const MetricPlotUnderTest histogram(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    const QStringList         both{rocketplot::literalText(QStringLiteral("Nominal")),
                                   rocketplot::literalText(QStringLiteral("Mean"))};
    EXPECT_EQ(metricLegendNamesOf(histogram.widget()), both);
    const MetricPlotUnderTest boxPlot(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    EXPECT_EQ(metricLegendNamesOf(boxPlot.widget()), both);
    // Without a nominal value, the mean's entry alone, still shown.
    const MetricPlotUnderTest meanOnly(apogeeModel(spreadApogees()), PlotType::HISTOGRAM);
    EXPECT_EQ(metricLegendNamesOf(meanOnly.widget()),
              QStringList{rocketplot::literalText(QStringLiteral("Mean"))});
    EXPECT_TRUE(Gui::Test::readPlotSetup(meanOnly.widget()).legendVisible);
}

// Port of MonteCarloMetricsPanelTest.testMetricLegendIsInsetAtThePlotTopRight: no legend outside
// the plot (the chart's own legend is off), the markers' legend inside the plot area at its top
// right.
TEST_F(MonteCarloMetricPlotTest, MetricLegendIsInsetAtThePlotTopRight)
{
    MetricPlotUnderTest test(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    const Gui::Test::PlotSetupReadback setup = Gui::Test::readPlotSetup(test.widget());
    EXPECT_EQ(setup.legendAnchor, rocketplot::LegendAnchor::TOP_RIGHT);
    EXPECT_TRUE(setup.legendVisible);
    EXPECT_FALSE(setup.legendValuesVisible);

    test.show();
    static_cast<void>(test.widget().grab());
    const QRectF area   = test.widget().plotArea();
    const QRectF legend = test.widget().legendArea();
    ASSERT_FALSE(legend.isEmpty());
    EXPECT_TRUE(area.contains(legend));
    // In the top right corner: nearer the right edge than the left, the top than the bottom.
    EXPECT_LT(area.right() - legend.right(), legend.left() - area.left());
    EXPECT_LT(legend.top() - area.top(), area.bottom() - legend.bottom());
}

// ---------------------------------------------------------------------------- interaction

// Port of MonteCarloMetricsPanelTest.testMetricChartsDoNotRetainInteractiveZoomState: the chart
// takes no gesture and has no menu (configureChartInteraction()), the tool tips at once, and a new
// chart shows its home ranges whatever the view was.
TEST_F(MonteCarloMetricPlotTest, MetricChartsDoNotRetainInteractiveZoomState)
{
    MetricPlotUnderTest test(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    const Gui::Test::PlotSetupReadback setup = Gui::Test::readPlotSetup(test.widget());
    EXPECT_EQ(test.widget().inputBindings(), PlotInputBindings::none());
    EXPECT_EQ(setup.contextMenuPolicy, Qt::NoContextMenu);
    EXPECT_FALSE(setup.legendInteractive);
    EXPECT_TRUE(setup.crosshairEnabled);
    EXPECT_EQ(setup.crosshairMode, rocketplot::CrosshairMode::SNAP);

    // A view changed in code (no gesture can) goes with the next chart.
    test.widget().zoom(4.0);
    const rocketplot::Range zoomed = test.widget().xAxis()->range();
    test.plot().setChart(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    const rocketplot::Range home = test.widget().xAxis()->range();
    EXPECT_NE(home, zoomed);
    EXPECT_EQ(home, rangeOf(modelOf(test.plot()).histogramDomainRange()));
    EXPECT_TRUE(test.widget().xAxis()->autoscale());
    EXPECT_EQ(test.plot().objectName(), QStringLiteral("chartPanel"));
    EXPECT_EQ(test.widget().objectName(), QStringLiteral("chart"));
}

TEST_F(MonteCarloMetricPlotTest, AHistogramAfterABoxPlotHasNoCategoriesLeft)
{
    MetricPlotUnderTest test(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    test.plot().setChart(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    const Gui::Test::AxisScaleReadback y = Gui::Test::readAxisScale(*test.widget().yAxis());
    EXPECT_EQ(y.scaleType, rocketplot::ScaleType::LINEAR);
    EXPECT_TRUE(y.categories.isEmpty());
    EXPECT_TRUE(Gui::Test::readPlot(test.widget()).yAxis.gridVisible);
    EXPECT_EQ(test.plot().box(), nullptr);
    ASSERT_NE(test.plot().bars(), nullptr);
    EXPECT_EQ(test.widget().series().size(), 1);
    // The band and two lines of the histogram, nothing of the box plot.
    EXPECT_EQ(test.widget().annotations().size(), 3);
    EXPECT_EQ(test.plot().plotType(), PlotType::HISTOGRAM);
}

// ------------------------------------------------------------------------------ placeholder

TEST_F(MonteCarloMetricPlotTest, ThePlaceholderIsJavasEmptyChart)
{
    MetricPlotUnderTest test;
    EXPECT_TRUE(isThePlaceholder(test.plot(), QStringLiteral("No flight metric available")));
    EXPECT_FALSE(test.plot().model().has_value());

    // A chart, then the placeholder again.
    test.plot().setChart(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    EXPECT_TRUE(test.plot().hasChart());
    test.plot().showPlaceholder();
    EXPECT_TRUE(isThePlaceholder(test.plot(), QStringLiteral("No flight metric available")));
}

TEST_F(MonteCarloMetricPlotTest, AModelWithoutAChartShowsThePlaceholder)
{
    // A nominal value only: no valid dispersed value, so no chart.
    MetricPlotUnderTest test(apogeeModel({}, 115.0), PlotType::BOX_PLOT);
    EXPECT_TRUE(isThePlaceholder(test.plot(), QStringLiteral("No flight metric available")));
    ASSERT_TRUE(test.plot().model().has_value());
    EXPECT_FALSE(modelOf(test.plot()).hasChart());
}

TEST_F(MonteCarloMetricPlotTest, BinsTooNarrowForTheDoublesAreDrawnWithoutBars)
{
    // Two values one unit in the last place apart: five bins whose edges repeat (JFreeChart draws
    // them with no width; rocketplot refuses them).
    const double              value = 1000.0;
    const MetricPlotUnderTest test(apogeeModel({value, std::nextafter(value, 2000.0)}),
                                   PlotType::HISTOGRAM);
    ASSERT_TRUE(test.plot().hasChart());
    EXPECT_EQ(test.plot().bars(), nullptr);
    EXPECT_TRUE(test.widget().series().isEmpty());
    EXPECT_NE(test.plot().meanLine(), nullptr);
}

// ------------------------------------------------------------------------------------ texts

TEST_F(MonteCarloMetricPlotTest, TheTextsAreTheModelsEnglishTexts)
{
    const MonteCarloMetricPlotModel::Texts english;
    const MonteCarloMetricPlotModel::Texts texts = MonteCarloMetricPlot::texts();
    EXPECT_EQ(texts.metricLabels, english.metricLabels);
    EXPECT_EQ(texts.histogramTitle, english.histogramTitle);
    EXPECT_EQ(texts.boxPlotTitle, english.boxPlotTitle);
    EXPECT_EQ(texts.noMetric, english.noMetric);
    EXPECT_EQ(texts.frequency, english.frequency);
    EXPECT_EQ(texts.subtitle, english.subtitle);
    EXPECT_EQ(texts.nominal, english.nominal);
    EXPECT_EQ(texts.mean, english.mean);
    EXPECT_EQ(texts.median, english.median);
    EXPECT_EQ(texts.firstQuartile, english.firstQuartile);
    EXPECT_EQ(texts.thirdQuartile, english.thirdQuartile);
    EXPECT_EQ(texts.lowerWhisker, english.lowerWhisker);
    EXPECT_EQ(texts.upperWhisker, english.upperWhisker);
    EXPECT_EQ(texts.histogramToolTip, english.histogramToolTip);
    EXPECT_EQ(MonteCarloMetricPlot::metricLabel(MonteCarloMetric::MAXIMUM_MACH),
              QStringLiteral("Maximum Mach number"));
    EXPECT_EQ(MonteCarloMetricPlot::metricLabel(MonteCarloMetric::LANDING_VELOCITY),
              QStringLiteral("Landing velocity"));
}

// ---------------------------------------------------------------------------------- readout

TEST_F(MonteCarloMetricPlotTest, TheReadoutOfABarIsItsBinsToolTip)
{
    MetricPlotUnderTest test(apogeeModel(spreadApogees(), 115.0), PlotType::HISTOGRAM);
    test.show();
    const Gui::Test::CrosshairReadback crosshair =
        Gui::Test::moveCrosshairToPoint(test.widget(), 0, 1);
    EXPECT_EQ(crosshair, (Gui::Test::CrosshairReadback{.series = 0, .point = 1}));
    EXPECT_EQ(test.plot().readout(), QtStrings::fromUtf8(modelOf(test.plot()).histogramToolTip(1)));
    // The second of five bins of [100, 130]: 106 to 112 m, holding 107, 109, 110 and 111.
    EXPECT_EQ(test.plot().readout(), QStringLiteral("106\u2013112 m: 4 runs"));
}

TEST_F(MonteCarloMetricPlotTest, TheReadoutOfTheBoxsBodyIsTheBoxToolTip)
{
    MetricPlotUnderTest test(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    test.show();
    const QString tip = QtStrings::fromUtf8(modelOf(test.plot()).boxToolTip());
    EXPECT_TRUE(tip.startsWith(QStringLiteral("<html><b>Apogee \u2014 Sustainer</b><br>")));

    // On the median, inside the body.
    const Gui::Test::CrosshairReadback median =
        Gui::Test::moveCrosshairToPoint(test.widget(), 0, 2);
    EXPECT_EQ(median, (Gui::Test::CrosshairReadback{.series = 0, .point = 2}));
    EXPECT_EQ(test.plot().readout(), tip);
    // On the lower whisker's end, outside the body: none (Java's entity is the box).
    static_cast<void>(Gui::Test::moveCrosshairToPoint(test.widget(), 0, 0));
    EXPECT_TRUE(test.plot().readout().isEmpty());
    // Inside the body away from every point (rocketplot's box has no hover of its own: N24).
    const QPointF body = test.widget().mapFromData(QPointF(113.5, 0.05));
    EXPECT_EQ(Gui::Test::moveCrosshairTo(test.widget(), body), Gui::Test::CrosshairReadback{});
    EXPECT_EQ(test.plot().readout(), tip);
    // Above the box: none.
    const QPointF above = test.widget().mapFromData(QPointF(113.5, 0.35));
    EXPECT_EQ(Gui::Test::moveCrosshairTo(test.widget(), above), Gui::Test::CrosshairReadback{});
    EXPECT_TRUE(test.plot().readout().isEmpty());
}

TEST_F(MonteCarloMetricPlotTest, ThePlaceholderHasNoReadout)
{
    MetricPlotUnderTest test;
    test.show();
    const QPointF middle = test.widget().plotArea().center();
    static_cast<void>(Gui::Test::moveCrosshairTo(test.widget(), middle));
    EXPECT_TRUE(test.plot().readout().isEmpty());
}

// ----------------------------------------------------------------------------------- export

TEST_F(MonteCarloMetricPlotTest, AnImageIsTheShownChartScaledUp)
{
    Gui::Test::TestGuiServices    services;
    const QtRocket::Test::TempDir directory;
    MetricPlotUnderTest           test(apogeeModel(spreadApogees(), 115.0), PlotType::BOX_PLOT);
    test.show();
    const QSize shown = test.widget().size();
    ASSERT_EQ(test.plot().exportSize(), shown);
    const int scale = LandingDispersionPlotModel::exportScale(shown.width());

    services.prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = directory.resolve("metric"),
                                    .directory          = directory.path(),
                                    .saveSimulationData = std::nullopt,
                                    .selectedNameFilter = {}});
    const UserPrompts::SaveFileRequest request = PlotExport::pngRequest(
        services.services().preferences(), QStringLiteral("Export Monte Carlo plot"),
        QStringLiteral("metric.png"));
    EXPECT_TRUE(test.plot().exportImage(services.services(), request,
                                        QStringLiteral("Export failed"),
                                        QStringLiteral("Could not write: %1")));
    const Gui::Test::ImageReadback image =
        Gui::Test::readImageFile(directory.resolve("metric.png"));
    ASSERT_TRUE(image.valid) << QtStrings::toUtf8(image.error);
    EXPECT_EQ(image.format, QByteArray("png"));
    EXPECT_EQ(image.size, shown * scale);
    const auto dotsPerMeter =
        static_cast<int>(std::lround(PlotExport::kDevicePixelsPerInch * scale / 0.0254));
    EXPECT_EQ(image.image.dotsPerMeterX(), dotsPerMeter);
}

TEST_F(MonteCarloMetricPlotTest, AChartNeverShownIsExportedAtTheFallbackSize)
{
    const MetricPlotUnderTest test(apogeeModel(spreadApogees()), PlotType::HISTOGRAM);
    EXPECT_EQ(test.plot().exportSize(), QSize(800, 600));
}

}  // namespace

}  // namespace QtRocket::Gui
