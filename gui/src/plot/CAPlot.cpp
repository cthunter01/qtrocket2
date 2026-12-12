#include "QtRocket/gui/plot/CAPlot.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QString>
#include <QWidget>
#include <Qt>

#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/ReferenceLine.h>

#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotColors.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/CAPlotModel.h"

namespace QtRocket::Gui
{

namespace
{

/// @p range as rocketplot's, nullopt when it has no data (NaN).
[[nodiscard]] std::optional<rocketplot::Range> rangeOf(const CAPlotModel::Range& range)
{
    const rocketplot::Range converted{.min = range.min, .max = range.max};
    if (!converted.isValid())
    {
        return std::nullopt;
    }
    return converted;
}

}  // namespace

CAPlot::CAPlot(const GuiServices& services, CAPlotModel model, bool showPoints, QWidget* parent)
  : DataPlot(services, showPoints, parent), m_model(std::move(model))
{
    build();
}

CAPlotModel::Translator CAPlot::translator()
{
    return [](std::string_view key, std::string_view englishText) {
        return QtStrings::toUtf8(translatedEnumText(key, englishText));
    };
}

QString CAPlot::toolTipText(std::size_t series, std::size_t point) const
{
    return QtStrings::fromUtf8(m_model.getToolTip(series, point).toHtml());
}

void CAPlot::build()
{
    setTitles(QtStrings::fromUtf8(m_model.getTitle()), QtStrings::fromUtf8(m_model.getSubtitle()));
    const std::array<CAPlotModel::YAxis, 2>& axes = m_model.getYAxes();
    setAxisLabels(QtStrings::fromUtf8(m_model.getDomainLabel()),
                  axes[0].hasSeries ? QtStrings::fromUtf8(axes[0].label) : QString(),
                  axes[1].hasSeries ? QtStrings::fromUtf8(axes[1].label) : QString());
    for (const CAPlotModel::Series& plotted : m_model.getSeries())
    {
        // config.getPlotDataColor(dataIdx), else Util.getPlotColor(cumulativeSeriesCount +
        // relativeIndex): the model's colour index.
        const QColor color = plotted.color.has_value() ? ColorConversion::toQColor(*plotted.color)
                                                       : PlotColors::plotColor(plotted.colorIndex);
        std::vector<double> x = plotted.x;
        std::vector<double> y = plotted.y;
        // A legend entry per series, told apart by its legend key (setLegendKey()).
        addSeries(std::move(x), std::move(y),
                  {.name        = QtStrings::fromUtf8(plotted.name),
                   .legendGroup = QtStrings::fromUtf8(plotted.legendKey),
                   .axis        = plotted.axis,
                   .color       = color,
                   .lineStyle   = plotted.lineStyle,
                   .shape       = kPointShape});
    }
    // Plot.PresetNumberAxis: the domain's and the y axes' ranges, on the axes with series.
    setHomeRanges(rangeOf(m_model.getDomainRange()),
                  axes[0].hasSeries ? rangeOf(axes[0].range) : std::nullopt,
                  axes[1].hasSeries ? rangeOf(axes[1].range) : std::nullopt);

    // plot.addDomainMarker(new ValueMarker(0)): as DataPlot's range marker, at x = 0. CAPlot never
    // draws events, which would clear it (SimulationPlot's drawDomainMarkers()).
    rocketplot::ReferenceLine* const zeroLine =
        plotWidget().addVerticalLine(CAPlotModel::kDomainMarker);
    zeroLine->setLineStyle(Qt::SolidLine);
    zeroLine->setLineWidth(kZeroLineWidth);
    QColor zeroColor = QColor::fromRgb(kZeroLineGrey, kZeroLineGrey, kZeroLineGrey);
    zeroColor.setAlphaF(static_cast<float>(kZeroLineAlpha));
    zeroLine->setColor(zeroColor);
}

}  // namespace QtRocket::Gui
