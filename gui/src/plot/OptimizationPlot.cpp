#include "QtRocket/gui/plot/OptimizationPlot.h"

#include <cmath>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QGradientStops>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include <rocketplot/Axis.h>
#include <rocketplot/ColorScale.h>
#include <rocketplot/Legend.h>
#include <rocketplot/LineSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/RectAnnotation.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ScatterSeries.h>
#include <rocketplot/TextAnnotation.h>
#include <rocketplot/Theme.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotExport.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/gui/plot/PlotReadout.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/OptimizationText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/OptimizationPlotModel.h"

namespace QtRocket::Gui
{

namespace
{

/// A background of a lightness below this is dark (foregroundColor()).
constexpr float kDarkBackgroundLightness = 0.5F;

/// @p range as rocketplot's, nullopt when rocketplot cannot show it (DataPlot::showableRange()).
[[nodiscard]] std::optional<rocketplot::Range> homeRangeOf(
    const OptimizationPlotModel::Range& range)
{
    return DataPlot::showableRange(rocketplot::Range{.min = range.min, .max = range.max});
}

/// @p model's points' coordinates.
[[nodiscard]] std::pair<std::vector<double>, std::vector<double>> coordinatesOf(
    const std::vector<OptimizationPlotModel::Point>& points)
{
    std::vector<double> x;
    std::vector<double> y;
    x.reserve(points.size());
    y.reserve(points.size());
    for (const OptimizationPlotModel::Point& point : points)
    {
        x.push_back(point.x);
        y.push_back(point.y);
    }
    return {std::move(x), std::move(y)};
}

/// A limit's line: solid, kLineWidth wide, over the series (XYLineAnnotation's defaults: a 1
/// pixel stroke, plot annotations drawn over the data).
void styleLimit(rocketplot::ReferenceLine& line)
{
    line.setLineStyle(Qt::SolidLine);
    line.setLineWidth(OptimizationPlot::kLineWidth);
    line.setLayer(rocketplot::AnnotationLayer::ABOVE_SERIES);
}

}  // namespace

OptimizationPlot::OptimizationPlot(const GuiServices& services, OptimizationPlotModel model,
                                   QWidget* parent)
  : QWidget(parent),
    m_model(std::move(model)),
    m_plot(makeChild<rocketplot::PlotWidget>(this)),
    m_readout(makeChild<PlotReadout>(
        this, *m_plot, [this](const PlotReadout::Target& target) { return readoutText(target); }))
{
    // OptimizationPlotDialog's names: the ChartPanel "chart", the XYPlot "plot".
    setObjectName(QStringLiteral("chart"));
    m_plot->setObjectName(QStringLiteral("plot"));
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_plot);

    build();

    // A ChartPanel with its tool tips, box zoom, wheel and popup menu.
    m_plot->setInputBindings(PlotInputBindings::chartPanel());
    m_plot->setCrosshairMode(rocketplot::CrosshairMode::SNAP);
    m_plot->setCrosshairEnabled(true);
    PlotExport::install(*m_plot, services);

    applyForegroundColor();
    connect(m_plot, &rocketplot::PlotWidget::themeChanged, this,
            guarded([this] { applyForegroundColor(); }, QStringLiteral("Optimization plot theme")));
}

OptimizationPlot::~OptimizationPlot()
{
    // The plot, a child, goes after this object's members: nothing it signals while it goes may
    // reach them, through this object or the readout (whose texts are the model's).
    disconnect(m_plot, nullptr, this, nullptr);
    m_readout->stop();
}

OptimizationPlotModel::Translator OptimizationPlot::translator()
{
    return [](std::string_view key, std::string_view englishText) {
        return QtStrings::toUtf8(text(key, englishText));
    };
}

QString OptimizationPlot::text(std::string_view key, std::string_view englishText)
{
    using Model = OptimizationPlotModel;
    if (key == Model::kPlot1DTitleKey)
    {
        //: OptimizationPlotDialog.plot1d.title
        return tr("Optimization result");
    }
    if (key == Model::kPlot1DSeriesKey)
    {
        //: OptimizationPlotDialog.plot1d.series
        return tr("Optimization result");
    }
    if (key == Model::kPlot2DTitleKey)
    {
        //: OptimizationPlotDialog.plot2d.title
        return tr("Optimization path");
    }
    if (key == Model::kPlot2DPathKey)
    {
        //: OptimizationPlotDialog.plot2d.path
        return tr("Optimization path");
    }
    if (key == Model::kPlot2DEvaluationsKey)
    {
        //: OptimizationPlotDialog.plot2d.evals
        return tr("Evaluations");
    }
    if (key == Model::kStabilityKey)
    {
        //: OptimizationPlotDialog.plot.ttip.stability
        return tr("Stability:");
    }
    if (key == Model::kOptimumKey)
    {
        //: OptimizationPlotDialog.plot.label.optimum
        return tr("Optimum");
    }
    return OptimizationText::text(key, englishText);
}

QColor OptimizationPlot::foregroundColor(const rocketplot::Theme& theme)
{
    if (theme.background.lightnessF() < kDarkBackgroundLightness)
    {
        return theme.text;
    }
    return {Qt::black};
}

QSize OptimizationPlot::sizeHint() const
{
    return {kPreferredWidth, kPreferredHeight};
}

void OptimizationPlot::setReadoutHook(PlotReadout::Hook hook)
{
    m_readout->setHook(std::move(hook));
}

void OptimizationPlot::build()
{
    // XYPlot's datasets and series rendered in reverse order (DatasetRenderingOrder.REVERSE): the
    // first added on top.
    m_plot->setSeriesDrawOrder(rocketplot::SeriesDrawOrder::REVERSE);
    m_plot->setTitle(rocketplot::literalText(QtStrings::fromUtf8(m_model.getTitle())));
    m_plot->xAxis()->setLabel(rocketplot::literalText(QtStrings::fromUtf8(m_model.getXLabel())));
    m_plot->yAxis()->setLabel(rocketplot::literalText(QtStrings::fromUtf8(m_model.getYLabel())));
    m_plot->xAxis()->setGridVisible(true);
    m_plot->yAxis()->setGridVisible(true);
    // The home ranges are JFreeChart's ranges, its margins and zero rule included.
    m_plot->xAxis()->setAutoscaleMargin(0.0);
    m_plot->yAxis()->setAutoscaleMargin(0.0);
    m_plot->legend()->setVisible(m_model.hasLegend());
    m_plot->legend()->setAnchor(rocketplot::LegendAnchor::OUTSIDE_BOTTOM);
    m_plot->legend()->setValuesVisible(false);

    if (m_model.getDimension() == 1)
    {
        build1D();
    }
    else
    {
        build2D();
    }
    m_plot->xAxis()->setHomeRange(homeRangeOf(m_model.getXRange()));
    m_plot->yAxis()->setHomeRange(homeRangeOf(m_model.getYRange()));
    addOptimum();
}

void OptimizationPlot::build1D()
{
    // The optimization result: a line through hollow squares.
    auto [x, y] = coordinatesOf(m_model.getPoints());
    rocketplot::LineSeries* const result =
        m_plot->addLine(std::move(x), std::move(y),
                        rocketplot::literalText(QtStrings::fromUtf8(m_model.getSeriesName())));
    result->setColor(ColorConversion::toQColor(OptimizationPlotModel::kPathColor));
    result->setLineWidth(kLineWidth);
    result->setMarker(rocketplot::Marker::SQUARE);
    result->setMarkerSize(kResultMarkerSide / DataPlot::kRocketplotSquareScale);
    result->setMarkerFilled(false);
    result->setMarkerRingWidth(0.0);
    result->setMarkersAlwaysVisible(true);
    m_points = result;

    // Lines to show the optimization limits.
    const OptimizationPlotModel::Range& limits = m_model.getXLimits();
    rocketplot::ReferenceLine* const    lower  = m_plot->addVerticalLine(limits.min);
    rocketplot::ReferenceLine* const    upper  = m_plot->addVerticalLine(limits.max);
    styleLimit(*lower);
    styleLimit(*upper);
    m_lowerLimit = lower;
    m_upperLimit = upper;
}

void OptimizationPlot::build2D()
{
    // The optimization path, added first: first in the legend and drawn on top.
    auto [x, y] = coordinatesOf(m_model.getPoints());
    rocketplot::LineSeries* const path =
        m_plot->addLine(std::move(x), std::move(y),
                        rocketplot::literalText(QtStrings::fromUtf8(m_model.getSeriesName())));
    path->setColor(ColorConversion::toQColor(OptimizationPlotModel::kPathColor));
    path->setLineWidth(kLineWidth);
    path->setMarker(rocketplot::Marker::CIRCLE);
    path->setMarkerSize(kPathMarkerSize);
    path->setMarkerFilled(false);
    path->setMarkerRingWidth(0.0);
    path->setMarkersAlwaysVisible(true);
    m_points = path;

    // The evaluations, coloured by their values on the colour scale.
    std::vector<double> evaluationX;
    std::vector<double> evaluationY;
    std::vector<double> values;
    for (const OptimizationPlotModel::Evaluation& evaluation : m_model.getEvaluations())
    {
        evaluationX.push_back(evaluation.x);
        evaluationY.push_back(evaluation.y);
        values.push_back(evaluation.value);
    }
    rocketplot::ScatterSeries* const evaluations = m_plot->addScatter(
        std::move(evaluationX), std::move(evaluationY),
        rocketplot::literalText(QtStrings::fromUtf8(m_model.getEvaluationsName())));
    evaluations->setColor(QColor::fromRgba(kEvaluationsLegendColor));
    evaluations->setMarker(rocketplot::Marker::CIRCLE);
    evaluations->setMarkerSize(kEvaluationMarkerSize);
    evaluations->setMarkerRingWidth(0.0);
    evaluations->setColorValues(std::move(values));
    m_evaluations = evaluations;

    // The value scale (GradientScale, PaintScaleLegend).
    rocketplot::ColorScale* const scale = m_plot->colorScale();
    scale->setGradient(QGradientStops{{0.0, QColor::fromRgba(kMinimumColor)},
                                      {1.0, QColor::fromRgba(kMaximumColor)}});
    if (const std::optional<rocketplot::Range> range = homeRangeOf(m_model.getColorRange());
        range.has_value())
    {
        scale->setRange(*range);
    }
    scale->setLabel(rocketplot::literalText(QtStrings::fromUtf8(m_model.getColorLabel())));
    scale->setVisible(true);

    // The domain's rectangle.
    const OptimizationPlotModel::Range& xLimits = m_model.getXLimits();
    const OptimizationPlotModel::Range& yLimits = m_model.getYLimits();
    rocketplot::RectAnnotation* const   domain  = m_plot->addRect(
        QRectF(QPointF(xLimits.min, yLimits.min), QPointF(xLimits.max, yLimits.max)));
    domain->setLineStyle(Qt::SolidLine);
    domain->setLineWidth(kLineWidth);
    domain->setLayer(rocketplot::AnnotationLayer::ABOVE_SERIES);
    m_domain = domain;
}

void OptimizationPlot::addOptimum()
{
    const std::optional<OptimizationPlotModel::Optimum>& optimum = m_model.getOptimum();
    if (!optimum.has_value())
    {
        return;
    }
    const double                      angle = m_model.getOptimumAngle();
    rocketplot::TextAnnotation* const pointer =
        m_plot->addText(optimum->x, optimum->y,
                        rocketplot::literalText(QtStrings::fromUtf8(m_model.getOptimumLabel())));
    pointer->setOffset(QPointF(OptimizationPlotModel::kOptimumLabelDistance * std::cos(angle),
                               OptimizationPlotModel::kOptimumLabelDistance * std::sin(angle)));
    // TextAnchor.TOP_LEFT (1D) and BASELINE_LEFT (2D).
    pointer->setAlignment(m_model.getDimension() == 1 ? (Qt::AlignLeft | Qt::AlignTop)
                                                      : (Qt::AlignLeft | Qt::AlignBottom));
    pointer->setArrowVisible(true);
    pointer->setBackgroundVisible(false);
    m_optimum = pointer;
}

void OptimizationPlot::applyForegroundColor()
{
    const QColor color = foregroundColor(m_plot->theme());
    for (rocketplot::ReferenceLine* const line : {m_lowerLimit.data(), m_upperLimit.data()})
    {
        if (line != nullptr)
        {
            line->setColor(color);
        }
    }
    if (rocketplot::RectAnnotation* const domain = m_domain.data(); domain != nullptr)
    {
        domain->setColor(color);
    }
    if (m_evaluations.data() != nullptr)
    {
        m_plot->colorScale()->setNanColor(color);
    }
}

QString OptimizationPlot::readoutText(const PlotReadout::Target& target) const
{
    if (target.series == nullptr)
    {
        return {};
    }
    if (target.series == m_points.data() && target.point < m_model.getPoints().size())
    {
        return QtStrings::fromUtf8(m_model.getPoints()[target.point].toolTip);
    }
    if (target.series == m_evaluations.data() && target.point < m_model.getEvaluations().size())
    {
        return QtStrings::fromUtf8(m_model.getEvaluations()[target.point].toolTip);
    }
    return {};
}

}  // namespace QtRocket::Gui
