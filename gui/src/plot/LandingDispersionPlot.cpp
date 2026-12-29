#include "QtRocket/gui/plot/LandingDispersionPlot.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QEvent>
#include <QList>
#include <QObject>
#include <QPalette>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include <rocketplot/Axis.h>
#include <rocketplot/Legend.h>
#include <rocketplot/LineSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ScatterSeries.h>
#include <rocketplot/Series.h>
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
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::Gui
{

namespace
{

using SeriesKind = LandingDispersionPlotModel::SeriesKind;

/// The series' kinds, in their order.
constexpr std::array kSeriesKinds{
    SeriesKind::LANDINGS,  SeriesKind::NOMINAL,   SeriesKind::MEAN,       SeriesKind::LAUNCH_PAD,
    SeriesKind::ONE_SIGMA, SeriesKind::TWO_SIGMA, SeriesKind::THREE_SIGMA};

/// Whether @p kind is drawn as a line (an ellipse) rather than as points.
[[nodiscard]] constexpr bool isEllipse(SeriesKind kind) noexcept
{
    return kind == SeriesKind::ONE_SIGMA || kind == SeriesKind::TWO_SIGMA ||
           kind == SeriesKind::THREE_SIGMA;
}

/// The ThemeColors key of the series @p kind (updateColors()).
[[nodiscard]] constexpr ThemeColors::Key colorKeyOf(SeriesKind kind) noexcept
{
    switch (kind)
    {
        case SeriesKind::LANDINGS:
            return ThemeColors::Key::MONTE_CARLO_LANDING;
        case SeriesKind::NOMINAL:
            return ThemeColors::Key::MONTE_CARLO_NOMINAL;
        case SeriesKind::MEAN:
            return ThemeColors::Key::MONTE_CARLO_MEAN;
        case SeriesKind::LAUNCH_PAD:
            return ThemeColors::Key::MONTE_CARLO_LAUNCH_PAD;
        case SeriesKind::ONE_SIGMA:
        case SeriesKind::TWO_SIGMA:
        case SeriesKind::THREE_SIGMA:
            break;
    }
    return ThemeColors::Key::MONTE_CARLO_ELLIPSE;
}

/// The marker of the point series @p kind and its rocketplot size (createPointShape()).
struct PointShape
{
    rocketplot::Marker marker = rocketplot::Marker::CIRCLE;
    double             size   = 0.0;
};

[[nodiscard]] PointShape pointShapeOf(SeriesKind kind) noexcept
{
    switch (kind)
    {
        case SeriesKind::NOMINAL:
            return {.marker = rocketplot::Marker::SQUARE,
                    .size   = LandingDispersionPlot::kNominalMarkerSide /
                              DataPlot::kRocketplotSquareScale};
        case SeriesKind::MEAN:
            return {.marker = rocketplot::Marker::CIRCLE,
                    .size   = LandingDispersionPlot::kMeanMarkerSize};
        case SeriesKind::LAUNCH_PAD:
            return {.marker = rocketplot::Marker::DIAMOND,
                    .size   = LandingDispersionPlot::kLaunchPadMarkerSize};
        case SeriesKind::LANDINGS:
        case SeriesKind::ONE_SIGMA:
        case SeriesKind::TWO_SIGMA:
        case SeriesKind::THREE_SIGMA:
            break;
    }
    return {.marker = rocketplot::Marker::CIRCLE,
            .size   = LandingDispersionPlot::kLandingMarkerSize};
}

/// @p series' points' coordinates.
[[nodiscard]] std::pair<std::vector<double>, std::vector<double>> coordinatesOf(
    const LandingDispersionPlotModel::Series& series)
{
    std::vector<double> x;
    std::vector<double> y;
    x.reserve(series.points.size());
    y.reserve(series.points.size());
    for (const LandingDispersionPlotModel::Point& point : series.points)
    {
        x.push_back(point.x);
        y.push_back(point.y);
    }
    return {std::move(x), std::move(y)};
}

/// The name rocketplot shows @p series under: its name while the legend lists it, else none (a
/// series without a name has no legend entry: setSeriesVisibleInLegend(false)).
[[nodiscard]] QString legendNameOf(const LandingDispersionPlotModel::Series& series)
{
    if (!series.visibleInLegend)
    {
        return {};
    }
    return rocketplot::literalText(QtStrings::fromUtf8(series.name));
}

/// @p range as rocketplot's, nullopt when rocketplot cannot show it.
[[nodiscard]] std::optional<rocketplot::Range> homeRangeOf(
    const LandingDispersionPlotModel::Range& range)
{
    return DataPlot::showableRange(rocketplot::Range{.min = range.lower, .max = range.upper});
}

/// A zero line: under the series, kZeroLineWidth wide, solid (XYPlot's zero baseline).
void styleZeroLine(rocketplot::ReferenceLine& line)
{
    line.setLineStyle(Qt::SolidLine);
    line.setLineWidth(LandingDispersionPlot::kZeroLineWidth);
    line.setLayer(rocketplot::AnnotationLayer::BELOW_SERIES);
}

/// The middle of @p range.
[[nodiscard]] double middleOf(const rocketplot::Range& range) noexcept
{
    return (range.min + range.max) / 2;
}

/// The range of @p span about @p center (setCenteredRange()).
[[nodiscard]] rocketplot::Range centeredRange(double center, double span) noexcept
{
    return {.min = center - (span / 2), .max = center + (span / 2)};
}

/// How many times a resize sets the ranges for the plot area they give (plotResized()).
constexpr int kResizeRounds = 4;

/// Whether @p size is that of a plot area that has been laid out.
[[nodiscard]] bool isLaidOut(const QSizeF& size) noexcept
{
    return size.width() > 0.0 && size.height() > 0.0;
}

}  // namespace

LandingDispersionPlot::LandingDispersionPlot(LandingDispersionPlotModel model, QWidget* parent)
  : QWidget(parent),
    m_model(std::move(model)),
    m_plot(makeChild<rocketplot::PlotWidget>(this)),
    m_readout(makeChild<PlotReadout>(
        this, *m_plot, [this](const PlotReadout::Target& target) { return readoutText(target); }))
{
    // The dialog's names: the ChartPanel "chartPanel", its JFreeChart "chart".
    setObjectName(QStringLiteral("chartPanel"));
    m_plot->setObjectName(QStringLiteral("chart"));
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_plot);

    // createChart(): an XY chart with its legend (at the bottom), tool tips and grids; the plot
    // area to scale (fitAxisRanges()).
    m_plot->xAxis()->setGridVisible(true);
    m_plot->yAxis()->setGridVisible(true);
    m_plot->xAxis()->setAutoscaleMargin(0.0);
    m_plot->yAxis()->setAutoscaleMargin(0.0);
    m_plot->setAspectRatio(1.0);
    m_plot->legend()->setAnchor(rocketplot::LegendAnchor::OUTSIDE_BOTTOM);
    m_plot->legend()->setValuesVisible(false);

    // The series in Java's order, the first drawn first (SeriesRenderingOrder.FORWARD), the
    // ellipses before the points: XYLineAndShapeRenderer draws every line in a pass before every
    // shape's.
    for (const SeriesKind kind : kSeriesKinds)
    {
        rocketplot::Series* series = nullptr;
        if (isEllipse(kind))
        {
            rocketplot::LineSeries* const line =
                m_plot->addLine(std::vector<double>{}, std::vector<double>{});
            line->setMarker(rocketplot::Marker::NONE);
            line->setLineWidth(kEllipseLineWidth);
            line->setCapStyle(Qt::FlatCap);
            const QList<qreal> dashes = dashPattern(kind);
            if (dashes.isEmpty())
            {
                line->setLineStyle(Qt::SolidLine);
            }
            else
            {
                line->setDashPattern(dashes);
            }
            line->setZValue(-1.0);
            series = line;
        }
        else
        {
            rocketplot::ScatterSeries* const scatter =
                m_plot->addScatter(std::vector<double>{}, std::vector<double>{});
            const PointShape shape = pointShapeOf(kind);
            scatter->setMarker(shape.marker);
            scatter->setMarkerSize(shape.size);
            scatter->setMarkerFilled(true);
            scatter->setMarkerRingWidth(0.0);
            series = scatter;
        }
        m_series.at(static_cast<std::size_t>(kind)) = series;
    }

    // The zero baselines of both axes.
    rocketplot::ReferenceLine* const zeroNorth = m_plot->addHorizontalLine(0.0);
    rocketplot::ReferenceLine* const zeroEast  = m_plot->addVerticalLine(0.0);
    styleZeroLine(*zeroNorth);
    styleZeroLine(*zeroEast);
    m_zeroNorth = zeroNorth;
    m_zeroEast  = zeroEast;

    // installChartMouseControls(): drag to pan, the wheel to zoom, no zoom box, no popup; the
    // readout's crosshair snaps to the points.
    PlotInputBindings::setLandingChart(*m_plot);
    m_plot->setCrosshairMode(rocketplot::CrosshairMode::SNAP);
    m_plot->setCrosshairEnabled(true);

    applyModel();
    applyThemeColors();
    connect(m_plot, &rocketplot::PlotWidget::themeChanged, this,
            guarded([this] { applyThemeColors(); }, QStringLiteral("Landing chart theme")));
    m_plot->installEventFilter(this);
}

LandingDispersionPlot::~LandingDispersionPlot()
{
    // The plot, a child, goes after this object's members: nothing it signals or sends while it
    // goes may reach them, through this object or the readout (whose texts are the model's).
    m_plot->removeEventFilter(this);
    disconnect(m_plot, nullptr, this, nullptr);
    m_readout->stop();
}

LandingDispersionPlotModel::Texts LandingDispersionPlot::texts()
{
    LandingDispersionPlotModel::Texts texts;
    //: LandingDispersionResultsDlg.chart.title
    texts.title = QtStrings::toUtf8(tr("Landing dispersion \u2014 %1"));
    //: LandingDispersionResultsDlg.chart.subtitle
    texts.subtitle =
        QtStrings::toUtf8(tr("%1 \u00b7 %2 of %3 dispersed runs landed \u00b7 seed %4"));
    //: LandingDispersionResultsDlg.chart.east
    texts.eastAxis = QtStrings::toUtf8(tr("East displacement (%1)"));
    //: LandingDispersionResultsDlg.chart.north
    texts.northAxis   = QtStrings::toUtf8(tr("North displacement (%1)"));
    texts.seriesNames = {//: LandingDispersionResultsDlg.series.landings
                         QtStrings::toUtf8(tr("Dispersed landings")),
                         //: LandingDispersionResultsDlg.series.nominal
                         QtStrings::toUtf8(tr("Nominal landing")),
                         //: LandingDispersionResultsDlg.series.mean
                         QtStrings::toUtf8(tr("Mean landing")),
                         //: LandingDispersionResultsDlg.series.pad
                         QtStrings::toUtf8(tr("Launch pad")),
                         //: LandingDispersionResultsDlg.series.oneSigma
                         QtStrings::toUtf8(tr("1\u03c3 covariance ellipse")),
                         //: LandingDispersionResultsDlg.series.twoSigma
                         QtStrings::toUtf8(tr("2\u03c3 covariance ellipse")),
                         //: LandingDispersionResultsDlg.series.threeSigma
                         QtStrings::toUtf8(tr("3\u03c3 covariance ellipse"))};
    return texts;
}

QList<qreal> LandingDispersionPlot::dashPattern(SeriesKind kind)
{
    switch (kind)
    {
        case SeriesKind::TWO_SIGMA:
            // LineStyle.DASHED.
            return {6.0, 4.0};
        case SeriesKind::THREE_SIGMA:
            // LineStyle.DASHDOT.
            return {8.0, 3.0, 2.0, 3.0};
        case SeriesKind::LANDINGS:
        case SeriesKind::NOMINAL:
        case SeriesKind::MEAN:
        case SeriesKind::LAUNCH_PAD:
        case SeriesKind::ONE_SIGMA:
            break;
    }
    return {};
}

void LandingDispersionPlot::setModel(LandingDispersionPlotModel model)
{
    m_model = std::move(model);
    applyModel();
    // chartFitPending = true; invokeLater(fitChartToData).
    m_fitPending = true;
    fitView();
    scheduleSettleFit();
    m_readout->refresh();
}

rocketplot::Series* LandingDispersionPlot::series(SeriesKind kind) const
{
    return m_series.at(static_cast<std::size_t>(kind)).data();
}

void LandingDispersionPlot::zoomIn()
{
    // zoomChart(0.8): the spans times 0.8, about their middles.
    m_plot->zoom(1.0 / kZoomStep);
    m_fitPending = false;
}

void LandingDispersionPlot::zoomOut()
{
    // zoomChart(1.25).
    m_plot->zoom(kZoomStep);
    m_fitPending = false;
}

void LandingDispersionPlot::fitAllLandings()
{
    fitView();
    // Where it has been shown, at once (the user's click); else once it is shown.
    m_fitPending = true;
    if (m_shown)
    {
        settleFit();
    }
}

QSize LandingDispersionPlot::exportSize() const
{
    // exportPanel.getWidth() > 0 ? getWidth() : FALLBACK_EXPORT_WIDTH, and the height alike: a
    // widget has a size before it is laid out, a panel none.
    const QSize shown = m_plot->size();
    return {m_shown && shown.width() > 0 ? shown.width() : kFallbackExportWidth,
            m_shown && shown.height() > 0 ? shown.height() : kFallbackExportHeight};
}

bool LandingDispersionPlot::exportImage(const GuiServices&                  services,
                                        const UserPrompts::SaveFileRequest& request,
                                        const QString& errorTitle, const QString& errorText)
{
    const QSize size = exportSize();
    // Scale the displayed layout to preserve its equal east/north axis scale.
    return PlotExport::exportPlot(*m_plot, services, request,
                                  {.options = PlotExport::scaledOptions(
                                       size, LandingDispersionPlotModel::exportScale(size.width())),
                                   .errorTitle = errorTitle,
                                   .errorText  = errorText});
}

QSize LandingDispersionPlot::sizeHint() const
{
    return {kPreferredWidth, kPreferredHeight};
}

void LandingDispersionPlot::setReadoutHook(PlotReadout::Hook hook)
{
    m_readout->setHook(std::move(hook));
}

bool LandingDispersionPlot::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_plot && event != nullptr)
    {
        if (event->type() == QEvent::Resize)
        {
            Guard::run([this] { plotResized(); }, QStringLiteral("Landing chart resize"));
        }
        else if (event->type() == QEvent::Show)
        {
            m_shown = true;
            scheduleSettleFit();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void LandingDispersionPlot::applyModel()
{
    for (const SeriesKind kind : kSeriesKinds)
    {
        rocketplot::Series* const shown = series(kind);
        if (shown == nullptr)
        {
            continue;
        }
        const LandingDispersionPlotModel::Series& modelSeries = m_model.series(kind);
        auto [x, y]                                           = coordinatesOf(modelSeries);
        shown->setData(std::move(x), std::move(y));
        shown->setName(legendNameOf(modelSeries));
    }
    m_plot->setTitle(rocketplot::literalText(QtStrings::fromUtf8(m_model.title())));
    m_plot->setSubtitle(rocketplot::literalText(QtStrings::fromUtf8(m_model.subtitle())));
    m_plot->xAxis()->setLabel(
        rocketplot::literalText(QtStrings::fromUtf8(m_model.eastAxisLabel())));
    m_plot->yAxis()->setLabel(
        rocketplot::literalText(QtStrings::fromUtf8(m_model.northAxisLabel())));
    const LandingDispersionPlotModel::Ranges home = m_model.homeRanges();
    m_plot->xAxis()->setHomeRange(homeRangeOf(home.x));
    m_plot->yAxis()->setHomeRange(homeRangeOf(home.y));
}

void LandingDispersionPlot::applyThemeColors()
{
    // updateColors(), read for the plot's palette: the theme the plot shows.
    const QPalette& palette = m_plot->palette();
    for (const SeriesKind kind : kSeriesKinds)
    {
        if (rocketplot::Series* const shown = series(kind); shown != nullptr)
        {
            shown->setColor(ThemeColors::color(colorKeyOf(kind), palette));
        }
    }
    // setDomainZeroBaselinePaint(textColor), setRangeZeroBaselinePaint(textColor).
    const QColor text = m_plot->theme().text;
    for (rocketplot::ReferenceLine* const line : {m_zeroEast.data(), m_zeroNorth.data()})
    {
        if (line != nullptr)
        {
            line->setColor(text);
        }
    }
}

void LandingDispersionPlot::fitView()
{
    // fitAxisRanges(): the home ranges, widened to the plot area's aspect by rocketplot.
    m_plot->resetView();
}

void LandingDispersionPlot::settleFit()
{
    const QSizeF area = m_plot->plotArea().size();
    if (!isLaidOut(area))
    {
        return;
    }
    m_lastPlotSize = area;
    m_fitPending   = false;
}

void LandingDispersionPlot::scheduleSettleFit()
{
    if (!m_shown || !m_fitPending || m_settleScheduled)
    {
        return;
    }
    // invokeLater(fitChartToData): once the layouts of the show have settled the plot's size.
    m_settleScheduled = true;
    QTimer::singleShot(0, this,
                       guarded(
                           [this] {
                               m_settleScheduled = false;
                               if (m_fitPending)
                               {
                                   settleFit();
                               }
                           },
                           QStringLiteral("Landing chart fit")));
}

void LandingDispersionPlot::plotResized()
{
    // Before the first show the plot fits the model's view at its size, as Java's pending fit.
    if (!m_shown)
    {
        return;
    }
    if (m_fitPending || !isLaidOut(m_lastPlotSize))
    {
        // The plot fits the model's view at every size until the fit is settled.
        scheduleSettleFit();
        return;
    }
    // handleChartResize(): keep one horizontal display pixel equal to one vertical display pixel
    // and the units per pixel the view had, about its middle. The ranges are read before the plot
    // lays itself out at the new size (which keeps the region shown, rocketplot's N8).
    const rocketplot::Range east  = m_plot->xAxis()->range();
    const rocketplot::Range north = m_plot->yAxis()->range();
    QSizeF                  area  = m_plot->plotArea().size();
    if (!isLaidOut(area))
    {
        return;
    }
    const double unitsPerPixel =
        MathUtil::javaMax((east.max - east.min) / m_lastPlotSize.width(),
                          (north.max - north.min) / m_lastPlotSize.height());
    const double eastMiddle  = middleOf(east);
    const double northMiddle = middleOf(north);
    // The plot area depends a little on the ranges (the width of their tick labels): the ranges
    // are set again for the plot area they give, until it holds (rocketplot's own aspect fit
    // would widen one of them otherwise).
    for (int round = 0; round < kResizeRounds; ++round)
    {
        m_plot->xAxis()->setRange(centeredRange(eastMiddle, unitsPerPixel * area.width()));
        m_plot->yAxis()->setRange(centeredRange(northMiddle, unitsPerPixel * area.height()));
        const QSizeF laidOut = m_plot->plotArea().size();
        if (laidOut == area)
        {
            break;
        }
        area = laidOut;
    }
    m_lastPlotSize = area;
}

QString LandingDispersionPlot::readoutText(const PlotReadout::Target& target) const
{
    if (target.series == nullptr)
    {
        return {};
    }
    for (const SeriesKind kind : kSeriesKinds)
    {
        if (target.series == series(kind))
        {
            if (target.point >= m_model.series(kind).points.size())
            {
                return {};
            }
            return QtStrings::fromUtf8(m_model.toolTip(kind, target.point));
        }
    }
    return {};
}

}  // namespace QtRocket::Gui
