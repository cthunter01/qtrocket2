#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include <QColor>
#include <QObject>
#include <QPalette>
#include <QShowEvent>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include <rocketplot/Axis.h>
#include <rocketplot/BarSeries.h>
#include <rocketplot/BoxSeries.h>
#include <rocketplot/BoxStatistics.h>
#include <rocketplot/Legend.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ShadedSpan.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotExport.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/gui/plot/PlotReadout.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

namespace QtRocket::Gui
{

namespace
{

using PlotType = MonteCarloMetricPlotModel::PlotType;
using Key      = ThemeColors::Key;

/// The position of the box plot's one category, at which its box stands.
constexpr double kCategoryPosition = 0.0;

/// @p range as rocketplot's, nullopt when rocketplot cannot show it.
[[nodiscard]] std::optional<rocketplot::Range> homeRangeOf(
    const MonteCarloMetricPlotModel::Range& range)
{
    return DataPlot::showableRange(rocketplot::Range{.min = range.lower, .max = range.upper});
}

/// The edges of @p bins (the first bin's start, then every bin's end) and their counts; nullopt
/// when rocketplot cannot draw them: edges that are not finite and increasing (bins narrower than
/// the doubles tell apart).
struct Bars
{
    std::vector<double> edges;
    std::vector<double> heights;
};

[[nodiscard]] std::optional<Bars> barsOf(const HistogramBins& bins)
{
    const std::vector<HistogramBins::Bin>& binList = bins.bins();
    if (binList.empty())
    {
        return std::nullopt;
    }
    Bars bars;
    bars.edges.reserve(binList.size() + 1);
    bars.heights.reserve(binList.size());
    bars.edges.push_back(binList.front().start);
    for (const HistogramBins::Bin& bin : binList)
    {
        if (!std::isfinite(bin.end) || !(bin.end > bars.edges.back()))
        {
            return std::nullopt;
        }
        bars.edges.push_back(bin.end);
        bars.heights.push_back(static_cast<double>(bin.count));
    }
    if (!std::isfinite(bars.edges.front()))
    {
        return std::nullopt;
    }
    return bars;
}

/// The box rocketplot draws of @p statistics: JFreeChart's whiskers (the regular extremes), its
/// quartiles and median, no mean and no outliers (Java's horizontal box draws neither); nullopt
/// when rocketplot would refuse them (not finite or not in order).
[[nodiscard]] std::optional<rocketplot::BoxStatistics> boxStatisticsOf(
    const BoxAndWhiskerStatistics& statistics)
{
    rocketplot::BoxStatistics box{.lowerWhisker = statistics.getMinRegularValue(),
                                  .q1           = statistics.getQ1(),
                                  .median       = statistics.getMedian(),
                                  .q3           = statistics.getQ3(),
                                  .upperWhisker = statistics.getMaxRegularValue(),
                                  .mean         = std::nullopt,
                                  .outliers     = {},
                                  .farOuts      = {}};
    const bool                finite  = std::isfinite(box.lowerWhisker) && std::isfinite(box.q1) &&
                                        std::isfinite(box.median) && std::isfinite(box.q3) &&
                                        std::isfinite(box.upperWhisker);
    const bool                ordered = box.lowerWhisker <= box.q1 && box.q1 <= box.median &&
                                        box.median <= box.q3 && box.q3 <= box.upperWhisker;
    if (!finite || !ordered)
    {
        return std::nullopt;
    }
    return box;
}

/// The alpha of @p color from 0 to 1, of its 8-bit alpha (Java's Color.getAlpha() / 255).
[[nodiscard]] double alphaOf(const QColor& color)
{
    return static_cast<double>(color.alpha()) / 255.0;
}

/// A marker's line: solid, kMarkerLineWidth wide, over the series (ValueMarker with
/// MARKER_STROKE on Layer.FOREGROUND), its legend entry @p legendName.
void styleMarkerLine(rocketplot::ReferenceLine& line, const QString& legendName)
{
    line.setLineStyle(Qt::SolidLine);
    line.setLineWidth(MonteCarloMetricPlot::kMarkerLineWidth);
    line.setLayer(rocketplot::AnnotationLayer::ABOVE_SERIES);
    line.setLegendName(rocketplot::literalText(legendName));
}

}  // namespace

MonteCarloMetricPlot::MonteCarloMetricPlot(QWidget* parent)
  : QWidget(parent),
    m_plot(makeChild<rocketplot::PlotWidget>(this)),
    m_readout(makeChild<PlotReadout>(
        this, *m_plot, [this](const PlotReadout::Target& target) { return readoutText(target); }))
{
    // The panel's names: the ChartPanel "chartPanel", its JFreeChart "chart".
    setObjectName(QStringLiteral("chartPanel"));
    m_plot->setObjectName(QStringLiteral("chart"));
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_plot);

    // The ranges are the home ranges, shown as they are; the inset legend at the top right,
    // without values (createInsetLegend(), createTopRightLegendAnnotation()).
    m_plot->xAxis()->setAutoscaleMargin(0.0);
    m_plot->yAxis()->setAutoscaleMargin(0.0);
    m_plot->legend()->setAnchor(rocketplot::LegendAnchor::TOP_RIGHT);
    m_plot->legend()->setValuesVisible(false);
    // configureChartInteraction(): no zoom, no wheel, no popup; the tool tips at once.
    PlotInputBindings::setReadoutOnly(*m_plot);

    showPlaceholder();
    connect(m_plot, &rocketplot::PlotWidget::themeChanged, this,
            guarded([this] { applyThemeColors(); }, QStringLiteral("Metric chart theme")));
}

MonteCarloMetricPlot::~MonteCarloMetricPlot()
{
    // The plot, a child, goes after this object's members: nothing it signals while it goes may
    // reach them, through this object or the readout (whose texts are the model's).
    disconnect(m_plot, nullptr, this, nullptr);
    m_readout->stop();
}

MonteCarloMetricPlotModel::Texts MonteCarloMetricPlot::texts()
{
    MonteCarloMetricPlotModel::Texts texts;
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        texts.metricLabels.at(ordinal(metric)) = QtStrings::toUtf8(metricLabel(metric));
    }
    //: LandingDispersionResultsDlg.metrics.chartTitle.histogram
    texts.histogramTitle = QtStrings::toUtf8(tr("Monte Carlo histogram \u2014 %1"));
    //: LandingDispersionResultsDlg.metrics.chartTitle.boxPlot
    texts.boxPlotTitle = QtStrings::toUtf8(tr("Monte Carlo box plot \u2014 %1"));
    //: LandingDispersionResultsDlg.metrics.noMetric
    texts.noMetric = QtStrings::toUtf8(tr("No flight metric available"));
    //: LandingDispersionResultsDlg.metrics.frequency
    texts.frequency = QtStrings::toUtf8(tr("Runs"));
    //: LandingDispersionResultsDlg.metrics.subtitle
    texts.subtitle =
        QtStrings::toUtf8(tr("%1 \u00b7 %2 of %3 dispersed runs valid \u00b7 seed %4"));
    //: LandingDispersionResultsDlg.metrics.nominal
    texts.nominal = QtStrings::toUtf8(tr("Nominal"));
    //: LandingDispersionResultsDlg.metrics.mean
    texts.mean = QtStrings::toUtf8(tr("Mean"));
    //: LandingDispersionResultsDlg.metrics.col.median
    texts.median = QtStrings::toUtf8(tr("Median"));
    //: LandingDispersionResultsDlg.metrics.q1
    texts.firstQuartile = QtStrings::toUtf8(tr("First quartile"));
    //: LandingDispersionResultsDlg.metrics.q3
    texts.thirdQuartile = QtStrings::toUtf8(tr("Third quartile"));
    //: LandingDispersionResultsDlg.metrics.lowerWhisker
    texts.lowerWhisker = QtStrings::toUtf8(tr("Lower whisker"));
    //: LandingDispersionResultsDlg.metrics.upperWhisker
    texts.upperWhisker = QtStrings::toUtf8(tr("Upper whisker"));
    //: LandingDispersionResultsDlg.metrics.histogram.ttip
    texts.histogramToolTip = QtStrings::toUtf8(tr("%1\u2013%2 %3: %4 runs"));
    return texts;
}

QString MonteCarloMetricPlot::metricLabel(MonteCarloMetric metric)
{
    // MonteCarloLabels.metricKey().
    switch (metric)
    {
        case MonteCarloMetric::APOGEE_ALTITUDE:
            //: simpanel.col.Apogee
            return tr("Apogee");
        case MonteCarloMetric::MAXIMUM_VELOCITY:
            //: MaximumVelocityParameter.name
            return tr("Maximum velocity");
        case MonteCarloMetric::MAXIMUM_MACH:
            //: LandingDispersionResultsDlg.metric.maximum_mach
            return tr("Maximum Mach number");
        case MonteCarloMetric::MAXIMUM_ACCELERATION:
            //: MaximumAccelerationParameter.name
            return tr("Maximum acceleration");
        case MonteCarloMetric::TIME_TO_APOGEE:
            //: simpanel.col.Timetoapogee
            return tr("Time to apogee");
        case MonteCarloMetric::FLIGHT_TIME:
            //: simpanel.col.Flighttime
            return tr("Flight time");
        case MonteCarloMetric::LANDING_VELOCITY:
            break;
    }
    //: LandingDispersionResultsDlg.metric.landing_velocity
    return tr("Landing velocity");
}

void MonteCarloMetricPlot::showPlaceholder()
{
    // createChart(): an empty histogram, "No flight metric available", no x label, "Runs".
    clearChart();
    m_model.reset();
    m_type = PlotType::HISTOGRAM;
    configureAxes(PlotType::HISTOGRAM, {});
    // The axes' automatic ranges without data (ValueAxis' default auto range with the margins).
    m_plot->xAxis()->setHomeRange(homeRangeOf(
        NumberAxisAutoRange::autoRange(std::nullopt, NumberAxisAutoRange::histogramDomainAxis())));
    m_plot->yAxis()->setHomeRange(homeRangeOf(
        NumberAxisAutoRange::autoRange(std::nullopt, NumberAxisAutoRange::histogramCountAxis())));
    const MonteCarloMetricPlotModel::Texts placeholderTexts = texts();
    finishChart(QtStrings::fromUtf8(placeholderTexts.noMetric), {}, {},
                QtStrings::fromUtf8(placeholderTexts.frequency), false);
}

void MonteCarloMetricPlot::setChart(MonteCarloMetricPlotModel model, PlotType type)
{
    if (!model.hasChart())
    {
        // A row without statistics: the placeholder, titled by the model's texts.
        const QString title  = QtStrings::fromUtf8(model.title(type));
        const QString yLabel = QtStrings::fromUtf8(model.countAxisLabel());
        showPlaceholder();
        m_model = std::move(model);
        m_type  = type;
        m_plot->setTitle(rocketplot::literalText(title));
        m_plot->yAxis()->setLabel(rocketplot::literalText(yLabel));
        return;
    }
    clearChart();
    m_model = std::move(model);
    m_type  = type;
    if (type == PlotType::BOX_PLOT)
    {
        buildBoxPlot(*m_model);
    }
    else
    {
        buildHistogram(*m_model);
    }
}

bool MonteCarloMetricPlot::hasChart() const noexcept
{
    return m_model.has_value() && m_model->hasChart();
}

QSize MonteCarloMetricPlot::exportSize() const
{
    // exportPanel.getWidth() > 0 ? getWidth() : FALLBACK_EXPORT_WIDTH, and the height alike: a
    // widget has a size before it is laid out, a panel none.
    const QSize shown = m_plot->size();
    return {m_shown && shown.width() > 0 ? shown.width() : kFallbackExportWidth,
            m_shown && shown.height() > 0 ? shown.height() : kFallbackExportHeight};
}

bool MonteCarloMetricPlot::exportImage(const GuiServices&                  services,
                                       const UserPrompts::SaveFileRequest& request,
                                       const QString& errorTitle, const QString& errorText)
{
    const QSize size = exportSize();
    return PlotExport::exportPlot(*m_plot, services, request,
                                  {.options = PlotExport::scaledOptions(
                                       size, LandingDispersionPlotModel::exportScale(size.width())),
                                   .errorTitle = errorTitle,
                                   .errorText  = errorText});
}

void MonteCarloMetricPlot::setReadoutHook(PlotReadout::Hook hook)
{
    m_readout->setHook(std::move(hook));
}

void MonteCarloMetricPlot::showEvent(QShowEvent* event)
{
    m_shown = true;
    QWidget::showEvent(event);
}

void MonteCarloMetricPlot::clearChart()
{
    m_plot->clearAnnotations();
    m_plot->clearSeries();
}

void MonteCarloMetricPlot::configureAxes(PlotType type, const QString& category)
{
    rocketplot::Axis& x = *m_plot->xAxis();
    rocketplot::Axis& y = *m_plot->yAxis();
    // An XYPlot's grids both (createHistogram(), createChart()); a CategoryPlot's of its values
    // only (createBoxAndWhiskerChart(): no domain grid lines).
    x.setGridVisible(true);
    if (type == PlotType::BOX_PLOT)
    {
        // The category axis' one category: the branch, named as it is (a tick label is plain
        // text).
        y.setCategories(QStringList{category});
        y.setScaleType(rocketplot::ScaleType::CATEGORY);
        y.setGridVisible(false);
    }
    else
    {
        y.setScaleType(rocketplot::ScaleType::LINEAR);
        y.setCategories({});
        y.setGridVisible(true);
    }
}

void MonteCarloMetricPlot::buildHistogram(const MonteCarloMetricPlotModel& model)
{
    configureAxes(PlotType::HISTOGRAM, {});
    // The bins as JFreeChart has them, solid and touching, unnamed (no legend entry).
    if (const std::optional<HistogramBins>& bins = model.histogram(); bins.has_value())
    {
        if (std::optional<Bars> bars = barsOf(*bins); bars.has_value())
        {
            rocketplot::BarSeries* const series =
                m_plot->addBars(std::move(bars->edges), std::move(bars->heights));
            series->setFillOpacity(1.0);
            series->setOutlineVisible(false);
            series->setBarGap(0.0);
            m_bars = series;
        }
    }
    // The 5 % to 95 % band (IntervalMarker), over the bars as JFreeChart's markers are.
    rocketplot::ShadedSpan* const interval = m_plot->addVerticalSpan(model.p5(), model.p95());
    interval->setOpacity(kIntervalOpacity);
    interval->setLayer(rocketplot::AnnotationLayer::ABOVE_SERIES);
    m_interval = interval;
    addMarkers(model);

    m_plot->xAxis()->setHomeRange(homeRangeOf(model.histogramDomainRange()));
    m_plot->yAxis()->setHomeRange(homeRangeOf(model.histogramCountRange()));
    finishChart(QtStrings::fromUtf8(model.title(PlotType::HISTOGRAM)),
                QtStrings::fromUtf8(model.subtitle()), QtStrings::fromUtf8(model.valueAxisLabel()),
                QtStrings::fromUtf8(model.countAxisLabel()), true);
}

void MonteCarloMetricPlot::buildBoxPlot(const MonteCarloMetricPlotModel& model)
{
    configureAxes(PlotType::BOX_PLOT, QtStrings::fromUtf8(model.branchName()));
    // configureBoxRenderer(): narrow, filled, no mean, the median shown; lying along x.
    if (const std::optional<BoxAndWhiskerStatistics>& statistics = model.box();
        statistics.has_value())
    {
        if (const std::optional<rocketplot::BoxStatistics> numbers = boxStatisticsOf(*statistics);
            numbers.has_value())
        {
            rocketplot::BoxSeries* const series = m_plot->addBox(*numbers, kCategoryPosition);
            series->setOrientation(Qt::Horizontal);
            series->setWidth(kBoxWidth * 2.0 * kCategoryHalfRange);
            series->setLineWidth(kBoxLineWidth);
            series->setMedianVisible(true);
            series->setMeanVisible(false);
            series->setWhiskerCapRatio(kWhiskerCapRatio);
            series->setMarker(rocketplot::Marker::NONE);
            m_box = series;
        }
    }
    addMarkers(model);

    m_plot->xAxis()->setHomeRange(homeRangeOf(model.boxValueRange()));
    m_plot->yAxis()->setHomeRange(rocketplot::Range{.min = kCategoryPosition - kCategoryHalfRange,
                                                    .max = kCategoryPosition + kCategoryHalfRange});
    // createBoxAndWhiskerChart(title, "", metricAxisLabel(row), ...): the category axis unlabelled.
    finishChart(QtStrings::fromUtf8(model.title(PlotType::BOX_PLOT)),
                QtStrings::fromUtf8(model.subtitle()), QtStrings::fromUtf8(model.valueAxisLabel()),
                {}, true);
}

void MonteCarloMetricPlot::addMarkers(const MonteCarloMetricPlotModel& model)
{
    // createMarkerLegendItems(): the nominal value's entry when it has a marker, then the mean's.
    const std::vector<MonteCarloMetricPlotModel::LegendEntry> legend = model.legend();
    for (const MonteCarloMetricPlotModel::LegendEntry& entry : legend)
    {
        const bool nominal = entry.marker == MonteCarloMetricPlotModel::Marker::NOMINAL;
        const std::optional<double> value =
            nominal ? model.nominalMarker() : std::optional<double>(model.mean());
        if (!value.has_value())
        {
            continue;
        }
        rocketplot::ReferenceLine* const line = m_plot->addVerticalLine(*value);
        styleMarkerLine(*line, QtStrings::fromUtf8(entry.name));
        if (nominal)
        {
            m_nominal = line;
        }
        else
        {
            m_mean = line;
        }
    }
}

void MonteCarloMetricPlot::finishChart(const QString& title, const QString& subtitle,
                                       const QString& xLabel, const QString& yLabel,
                                       bool legendShown)
{
    m_plot->setTitle(rocketplot::literalText(title));
    m_plot->setSubtitle(rocketplot::literalText(subtitle));
    m_plot->xAxis()->setLabel(rocketplot::literalText(xLabel));
    m_plot->yAxis()->setLabel(rocketplot::literalText(yLabel));
    // The inset legend of the markers, even of the mean alone (setFixedLegendItems()); the
    // placeholder has none.
    m_plot->legend()->setVisible(legendShown);
    applyThemeColors();
    // A new chart: its home ranges, whatever the view was.
    m_plot->resetView();
    m_readout->refresh();
}

void MonteCarloMetricPlot::applyThemeColors()
{
    // updateColors(), read for the plot's palette: the theme the plot shows.
    const QPalette& palette   = m_plot->palette();
    const QColor    histogram = ThemeColors::color(Key::MONTE_CARLO_HISTOGRAM, palette);
    if (rocketplot::BarSeries* const bars = m_bars.data(); bars != nullptr)
    {
        bars->setColor(histogram);
    }
    if (rocketplot::BoxSeries* const box = m_box.data(); box != nullptr)
    {
        // The outline and the whiskers in the histogram's colour, the fill in MONTE_CARLO_BOX_FILL
        // (the histogram's colour at an alpha of its own in both themes), the median in
        // MONTE_CARLO_MEDIAN (the renderer's artifact paint).
        box->setColor(histogram);
        box->setFillOpacity(alphaOf(ThemeColors::color(Key::MONTE_CARLO_BOX_FILL, palette)));
        box->setMedianColor(ThemeColors::color(Key::MONTE_CARLO_MEDIAN, palette));
    }
    if (rocketplot::ShadedSpan* const interval = m_interval.data(); interval != nullptr)
    {
        interval->setColor(ThemeColors::color(Key::MONTE_CARLO_INTERVAL, palette));
    }
    if (rocketplot::ReferenceLine* const nominal = m_nominal.data(); nominal != nullptr)
    {
        nominal->setColor(ThemeColors::color(Key::MONTE_CARLO_NOMINAL, palette));
    }
    if (rocketplot::ReferenceLine* const mean = m_mean.data(); mean != nullptr)
    {
        mean->setColor(ThemeColors::color(Key::MONTE_CARLO_MEAN, palette));
    }
}

QString MonteCarloMetricPlot::readoutText(const PlotReadout::Target& target) const
{
    if (!m_model.has_value() || !m_model->hasChart())
    {
        return {};
    }
    const MonteCarloMetricPlotModel& model = *m_model;
    if (m_type == PlotType::HISTOGRAM)
    {
        // The bar the crosshair is on (XYBarRenderer's tool tip generator).
        const std::optional<HistogramBins>& bins = model.histogram();
        if (target.series == nullptr || target.series != m_bars.data() || !bins.has_value() ||
            target.point >= bins->bins().size())
        {
            return {};
        }
        return QtStrings::fromUtf8(model.histogramToolTip(target.point));
    }
    // The box's body (BoxAndWhiskerRenderer's entity: the rectangle from the first to the third
    // quartile across the box), wherever the crosshair is in it.
    const std::optional<BoxAndWhiskerStatistics>& box = model.box();
    if (m_box.isNull() || !box.has_value())
    {
        return {};
    }
    const double low   = std::fmin(box->getQ1(), box->getQ3());
    const double high  = std::fmax(box->getQ1(), box->getQ3());
    const double half  = kBoxWidth * kCategoryHalfRange;
    const double along = target.position.x();
    const double cross = target.position.y() - kCategoryPosition;
    if (along < low || along > high || cross < -half || cross > half)
    {
        return {};
    }
    return QtStrings::fromUtf8(model.boxToolTip());
}

}  // namespace QtRocket::Gui
