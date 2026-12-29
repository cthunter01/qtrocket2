#include "QtRocket/gui/print/MonteCarloReportChartPainter.h"

#include <algorithm>
#include <cstddef>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QLatin1Char>
#include <QLineF>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QStringView>
#include <Qt>
#include <QtTypes>

#include "QtRocket/gui/print/NumberAxisTicks.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PdfText.h"
#include "QtRocket/gui/print/PrintItemPainter.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/LineStyle.h"

namespace QtRocket::Gui
{

namespace
{

using Axis        = MonteCarloReportChartPainter::Axis;
using Chart       = MonteCarloReportChartPainter::Chart;
using Charts      = MonteCarloReportCharts;
using Font        = MonteCarloReportChartFont;
using Kind        = MonteCarloReportChart::Kind;
using Label       = MonteCarloReportChartPainter::Label;
using Layout      = MonteCarloReportChartPainter::Layout;
using LegendEntry = MonteCarloReportChartPainter::LegendEntry;
using PointShape  = MonteCarloReportSeriesStyle::PointShape;
using Range       = NumberAxisAutoRange::Range;

// JFreeChart 1.5.6's defaults, which OpenRocket leaves as they are, in pixels.

/// What the plot and its axes have around them (Plot.DEFAULT_INSETS).
constexpr double kPlotInsetAbove  = 4.0;
constexpr double kPlotInsetBeside = 8.0;
/// What a tick's label has above and below it, and beside it (Axis.DEFAULT_TICK_LABEL_INSETS). The
/// tick mark is within it.
constexpr double kTickLabelInsetAbove  = NumberAxisTicks::kLabelHeightMargin / 2.0;
constexpr double kTickLabelInsetBeside = NumberAxisTicks::kLabelWidthMargin / 2.0;
/// What an axis' label has around it (Axis.DEFAULT_AXIS_LABEL_INSETS).
constexpr double kAxisLabelInset = 3.0;
/// What the shape and the text of a legend's entry each have around them (LegendTitle's paddings),
/// and what is between two entries and two rows (FlowArrangement's gaps).
constexpr double kLegendPadding = 2.0;
constexpr double kLegendGap     = 2.0;
/// The most of the axes' and the plot's width a category's label takes
/// (CategoryLabelPositions.STANDARD, at the left).
constexpr double kCategoryLabelShare = 0.3;
/// The outline of a landing chart's shapes, in the shape's colour
/// (XYLineAndShapeRenderer.drawOutlines, AbstractRenderer.DEFAULT_OUTLINE_STROKE).
constexpr float kShapeOutlineWidth = 1.0F;
/// The lines of a histogram at the value 0 of its axes, black and solid
/// (ChartFactory.createHistogram() shows XYPlot's zero baselines, which no other chart of the
/// report has).
constexpr double kZeroLineWidth = 0.5;
/// The middle of the box plot's one category on its axis from 0 to 1.
constexpr double kCategoryMiddle = 0.5;
/// The smallest plot, in pixels.
constexpr double kSmallestPlot = 1.0;

[[nodiscard]] QColor inkOf(const Color& color)
{
    return ColorConversion::toQColor(color);
}

/// A solid line as JFreeChart's strokes are but for the plot's own, new BasicStroke(@p width).
[[nodiscard]] QPen lineOf(double width, const Color& color)
{
    return PrintItemPainter::penOf(PrintStroke(static_cast<float>(width)), color);
}

/// ellipseStroke(): the line of a landing series that is a line.
[[nodiscard]] QPen seriesLineOf(const MonteCarloReportSeriesStyle& style)
{
    std::vector<float> lengths;
    if (style.lineStyle != LineStyle::SOLID)
    {
        for (const double length : dashes(style.lineStyle))
        {
            lengths.push_back(static_cast<float>(length));
        }
    }
    return PrintItemPainter::penOf(
        PrintStroke(static_cast<float>(style.lineWidth), PrintStroke::Cap::BUTT,
                    PrintStroke::Join::BEVEL, 1.0F, std::move(lengths), 0.0F),
        style.color);
}

/// The colour of the line of the nominal value or of the mean.
[[nodiscard]] const Color& markerColor(MonteCarloMetricPlotModel::Marker marker)
{
    return marker == MonteCarloMetricPlotModel::Marker::NOMINAL ? MonteCarloReportColors::kNominal
                                                                : MonteCarloReportColors::kMean;
}

/// How wide the graphic of the legend's entry @p source of @p chart is.
[[nodiscard]] double legendGraphicWidth(const Chart& chart, std::size_t source)
{
    if (chart.landing() == nullptr)
    {
        return Charts::kMarkerLegendLineLength;
    }
    const MonteCarloReportSeriesStyle& style = Charts::kLandingSeriesStyles.at(source);
    return style.shape == PointShape::NONE ? Charts::kLandingLegendLineLength : style.size;
}

/// The texts of a chart's font.
class FontRuler
{
public:
    explicit FontRuler(const PdfFonts& fonts) : m_fonts(&fonts), m_text(fonts) { }

    [[nodiscard]] double width(const QString& text, const Font& font) const
    {
        return static_cast<double>(m_text.width(
            text, {.face = PdfFonts::Face::SANS, .size = static_cast<float>(font.size)}));
    }
    [[nodiscard]] double ascent(const Font& font) const
    {
        return m_fonts->ascent(PdfFonts::Face::SANS) * font.size;
    }
    [[nodiscard]] double descent(const Font& font) const
    {
        return m_fonts->descent(PdfFonts::Face::SANS) * font.size;
    }
    [[nodiscard]] double lineHeight(const Font& font) const { return ascent(font) + descent(font); }

    /// The length of the longest start of @p text that is at most @p width wide, whole characters
    /// alone.
    [[nodiscard]] qsizetype fittingLength(QStringView text, const Font& font, double width) const
    {
        qsizetype fitting = 0;
        for (qsizetype length = 1; length <= text.size(); ++length)
        {
            if (length < text.size() && text[length - 1].isHighSurrogate())
            {
                continue;
            }
            if (this->width(text.first(length).toString(), font) > width)
            {
                break;
            }
            fitting = length;
        }
        return fitting;
    }

    /// @p text in lines of at most @p width, broken at blanks, and inside a word that is wider
    /// than a line (TextUtils.createTextBlock()). None for a text of blanks.
    [[nodiscard]] std::vector<QString> linesOf(const QString& text, const Font& font,
                                               double width) const
    {
        std::vector<QString> lines;
        QString              line;
        for (QString word : text.split(QLatin1Char(' '), Qt::SkipEmptyParts))
        {
            const QString longer = line.isEmpty() ? word : line + QLatin1Char(' ') + word;
            if (this->width(longer, font) <= width)
            {
                line = longer;
                continue;
            }
            if (!line.isEmpty())
            {
                lines.push_back(line);
            }
            while (this->width(word, font) > width)
            {
                const qsizetype length = std::max<qsizetype>(fittingLength(word, font, width), 1);
                lines.push_back(word.first(length));
                word.remove(0, length);
            }
            line = word;
        }
        if (!line.isEmpty())
        {
            lines.push_back(line);
        }
        return lines;
    }

    /// @p text, or as many of its first characters as fit into @p width before "...".
    [[nodiscard]] QString shortened(const QString& text, const Font& font, double width) const
    {
        if (this->width(text, font) <= width)
        {
            return text;
        }
        const QString dots = QStringLiteral("...");
        return text.first(fittingLength(text, font, width - this->width(dots, font))) + dots;
    }

private:
    const PdfFonts* m_fonts;
    PdfText         m_text;
};

/// Lays a chart out (MonteCarloReportChartPainter::layoutOf()).
class ChartLayouter
{
public:
    ChartLayouter(const PdfFonts& fonts, const Chart& chart, QSizeF size)
      : m_ruler(fonts),
        m_chart(&chart),
        m_free(
            QPointF(Charts::kPaddingLeft, Charts::kPaddingTop),
            QPointF(size.width() - Charts::kPaddingRight, size.height() - Charts::kPaddingBottom))
    {
    }

    [[nodiscard]] Layout layout()
    {
        addTitle(m_chart->title(), Charts::kTitleFont);
        if (m_chart->metric() != nullptr && !m_chart->metric()->hasChart())
        {
            return std::move(m_layout);
        }
        addTitle(m_chart->subtitle(), Charts::kSubtitleFont);
        addLegend();
        addPlot();
        return std::move(m_layout);
    }

private:
    /// The lines of @p text below those at the top already, centred.
    void addTitle(const std::string& text, const Font& font)
    {
        for (const QString& line : m_ruler.linesOf(QtStrings::fromUtf8(text), font, m_free.width()))
        {
            const double width = m_ruler.width(line, font);
            m_layout.titles.push_back({.text  = line,
                                       .start = QPointF(m_free.center().x() - (width / 2.0),
                                                        m_free.top() + m_ruler.ascent(font)),
                                       .font  = font,
                                       .width = width});
            m_free.setTop(m_free.top() + m_ruler.lineHeight(font));
        }
    }

    /// The legend's entries, not yet placed.
    [[nodiscard]] std::vector<LegendEntry> legendEntries() const
    {
        std::vector<LegendEntry> entries;
        const auto               add = [&](std::size_t source, const std::string& name) {
            const QString text = QtStrings::fromUtf8(name);
            entries.push_back({.source = source,
                               .centre = {},
                               .label  = {.text  = text,
                                          .start = {},
                                          .font  = Charts::kLegendFont,
                                          .width = m_ruler.width(text, Charts::kLegendFont)}});
        };
        if (m_chart->landing() != nullptr)
        {
            const std::vector<LandingDispersionPlotModel::Series>& series =
                m_chart->landing()->series();
            for (std::size_t index = 0; index < series.size(); ++index)
            {
                if (series.at(index).visibleInLegend)
                {
                    add(index, series.at(index).name);
                }
            }
            return entries;
        }
        const std::vector<MonteCarloMetricPlotModel::LegendEntry> lines =
            m_chart->metric()->legend();
        for (std::size_t index = 0; index < lines.size(); ++index)
        {
            add(index, lines.at(index).name);
        }
        return entries;
    }

    /// How wide @p entry is: its graphic, then its text, each with its padding.
    [[nodiscard]] double widthOf(const LegendEntry& entry) const
    {
        return legendGraphicWidth(*m_chart, entry.source) + entry.label.width +
               (4.0 * kLegendPadding);
    }

    /// The legend's rows at the bottom, centred.
    void addLegend()
    {
        std::vector<LegendEntry>              entries = legendEntries();
        std::vector<std::vector<LegendEntry>> rows;
        double                                width = 0.0;
        for (LegendEntry& entry : entries)
        {
            const double wider = width + kLegendGap + widthOf(entry);
            if (rows.empty() || wider > m_free.width())
            {
                rows.emplace_back();
                width = widthOf(entry);
            }
            else
            {
                width = wider;
            }
            rows.back().push_back(std::move(entry));
        }
        const double rowHeight = m_ruler.lineHeight(Charts::kLegendFont) + (2.0 * kLegendPadding);
        for (std::size_t left = rows.size(); left > 0; --left)
        {
            const double top = m_free.bottom() - rowHeight;
            placeRow(rows.at(left - 1), top);
            m_free.setBottom(left > 1 ? top - kLegendGap : top);
        }
        for (std::vector<LegendEntry>& row : rows)
        {
            for (LegendEntry& entry : row)
            {
                m_layout.legend.push_back(std::move(entry));
            }
        }
    }

    /// Places @p row of the legend from @p top on.
    void placeRow(std::vector<LegendEntry>& row, double top) const
    {
        double width = -kLegendGap;
        for (const LegendEntry& entry : row)
        {
            width += kLegendGap + widthOf(entry);
        }
        double x = m_free.center().x() - (width / 2.0);
        for (LegendEntry& entry : row)
        {
            const double graphic = legendGraphicWidth(*m_chart, entry.source);
            const double middle =
                top + kLegendPadding + (m_ruler.lineHeight(Charts::kLegendFont) / 2.0);
            entry.centre      = QPointF(x + kLegendPadding + (graphic / 2.0), middle);
            entry.label.start = QPointF(x + graphic + (3.0 * kLegendPadding),
                                        top + kLegendPadding + m_ruler.ascent(Charts::kLegendFont));
            x += widthOf(entry) + kLegendGap;
        }
    }

    /// The room an axis' label @p label takes across the axis; none for an empty one.
    [[nodiscard]] double labelRoom(const std::string& label) const
    {
        return label.empty() ? 0.0
                             : m_ruler.lineHeight(Charts::kAxisLabelFont) + (2.0 * kAxisLabelInset);
    }

    /// The ticks of the vertical axis from @p range over @p height pixels.
    [[nodiscard]] NumberAxisTicks verticalTicks(const Range& range, double height) const
    {
        return NumberAxisTicks::vertical(range.lower, range.upper, height,
                                         m_ruler.lineHeight(Charts::kTickFont));
    }

    /// The widest of the labels of @p ticks.
    [[nodiscard]] double widestLabel(const NumberAxisTicks& ticks) const
    {
        double widest = 0.0;
        for (const NumberAxisTicks::Tick& tick : ticks.ticks())
        {
            widest =
                std::max(widest, m_ruler.width(QtStrings::fromUtf8(tick.label), Charts::kTickFont));
        }
        return widest;
    }

    /// The plot and its axes in what is left.
    void addPlot()
    {
        const QRectF area =
            m_free.adjusted(kPlotInsetBeside, kPlotInsetAbove, -kPlotInsetBeside, -kPlotInsetAbove);
        const Charts::Axis across = m_chart->horizontalAxis();
        const Charts::Axis up     = m_chart->verticalAxis();
        const double       tickRoom =
            m_ruler.lineHeight(Charts::kTickFont) + (2.0 * kTickLabelInsetAbove);
        // The plot with everything but the labels of the vertical axis' ticks.
        const QRectF widest(
            QPointF(area.left() + labelRoom(up.label) + (2.0 * kTickLabelInsetBeside) +
                        Charts::kAxisOffset,
                    area.top() + Charts::kAxisOffset),
            QPointF(area.right() - Charts::kAxisOffset,
                    area.bottom() - labelRoom(across.label) - tickRoom - Charts::kAxisOffset));
        if (widest.width() < kSmallestPlot || widest.height() < kSmallestPlot ||
            !across.range.has_value())
        {
            return;
        }
        const bool    isBoxPlot = !up.range.has_value();
        const QString category =
            isBoxPlot ? m_ruler.shortened(QtStrings::fromUtf8(m_chart->metric()->branchName()),
                                          Charts::kTickFont, kCategoryLabelShare * area.width())
                      : QString();
        const QRectF plot =
            isBoxPlot ? widest.adjusted(m_ruler.width(category, Charts::kTickFont), 0.0, 0.0, 0.0)
                      : plotBesideLabels(widest, *up.range);
        if (plot.width() < kSmallestPlot)
        {
            return;
        }
        m_layout.plot = plot;

        Range horizontal = *across.range;
        Range vertical   = up.range.value_or(Range{.lower = 0.0, .upper = 1.0});
        if (m_chart->landing() != nullptr)
        {
            const LandingDispersionPlotModel::Ranges fitted = fittedRanges(plot);
            horizontal                                      = fitted.x;
            vertical                                        = fitted.y;
        }
        m_layout.horizontal = {
            .range = horizontal, .start = plot.left(), .end = plot.right(), .ticks = {}};
        m_layout.vertical = {.range = vertical,
                             .start = isBoxPlot ? plot.top() : plot.bottom(),
                             .end   = isBoxPlot ? plot.bottom() : plot.top(),
                             .ticks = {}};
        addHorizontalTicks();
        if (isBoxPlot)
        {
            addVerticalTick(kCategoryMiddle, category);
        }
        else
        {
            const NumberAxisTicks chosen = verticalTicks(vertical, plot.height());
            for (const NumberAxisTicks::Tick& tick : chosen.ticks())
            {
                addVerticalTick(tick.value, QtStrings::fromUtf8(tick.label));
            }
        }
        addAxisLabels(across.label, up.label, area.left(),
                      plot.bottom() + Charts::kAxisOffset + tickRoom);
    }

    /// The ranges of the landing chart that fill @p plot with one scale.
    [[nodiscard]] LandingDispersionPlotModel::Ranges fittedRanges(const QRectF& plot) const
    {
        return m_chart->landing()->fittedRanges(plot.width() / plot.height());
    }

    /// What of @p widest is right of the labels of a vertical axis from @p range. A landing chart's
    /// axis shows more than @p range when the plot asks for it (fittedRanges()), and may need
    /// wider labels then ("-100" where @p range has "-5"): they get their room.
    [[nodiscard]] QRectF plotBesideLabels(const QRectF& widest, const Range& range) const
    {
        double labels = widestLabel(verticalTicks(range, widest.height()));
        QRectF plot   = widest.adjusted(labels, 0.0, 0.0, 0.0);
        while (m_chart->landing() != nullptr && plot.width() >= kSmallestPlot)
        {
            const double fitted = widestLabel(verticalTicks(fittedRanges(plot).y, widest.height()));
            if (fitted <= labels)
            {
                break;
            }
            labels = fitted;
            plot   = widest.adjusted(labels, 0.0, 0.0, 0.0);
        }
        return plot;
    }

    void addHorizontalTicks()
    {
        Axis&                 axis   = m_layout.horizontal;
        const NumberAxisTicks chosen = NumberAxisTicks::horizontal(
            axis.range.lower, axis.range.upper, axis.end - axis.start,
            [this](std::string_view text) {
                return m_ruler.width(QtStrings::fromUtf8(text), Charts::kTickFont);
            });
        const double baseline = m_layout.plot.bottom() + Charts::kAxisOffset +
                                kTickLabelInsetAbove + m_ruler.ascent(Charts::kTickFont);
        for (const NumberAxisTicks::Tick& tick : chosen.ticks())
        {
            const QString text  = QtStrings::fromUtf8(tick.label);
            const double  width = m_ruler.width(text, Charts::kTickFont);
            axis.ticks.push_back(tick.value);
            m_layout.tickLabels.push_back(
                {.text  = text,
                 .start = QPointF(axis.positionOf(tick.value) - (width / 2.0), baseline),
                 .font  = Charts::kTickFont,
                 .width = width});
        }
    }

    /// The tick of the vertical axis at @p value, its label @p text beside it.
    void addVerticalTick(double value, const QString& text)
    {
        Axis&        axis  = m_layout.vertical;
        const double width = m_ruler.width(text, Charts::kTickFont);
        axis.ticks.push_back(value);
        m_layout.tickLabels.push_back(
            {.text  = text,
             .start = QPointF(
                 m_layout.plot.left() - Charts::kAxisOffset - kTickLabelInsetBeside - width,
                 axis.positionOf(value) +
                     ((m_ruler.ascent(Charts::kTickFont) - m_ruler.descent(Charts::kTickFont)) /
                      2.0)),
             .font  = Charts::kTickFont,
             .width = width});
    }

    /// The axes' labels: @p across below @p top, @p up right of @p left, each at its axis' middle.
    void addAxisLabels(const std::string& across, const std::string& up, double left, double top)
    {
        const Font&   font   = Charts::kAxisLabelFont;
        const QPointF middle = m_layout.plot.center();
        const double  inset  = kAxisLabelInset + m_ruler.ascent(font);
        if (!across.empty())
        {
            const QString text  = QtStrings::fromUtf8(across);
            const double  width = m_ruler.width(text, font);
            m_layout.axisLabels.push_back(
                {.text  = text,
                 .start = QPointF(middle.x() - (width / 2.0), top + inset),
                 .font  = font,
                 .width = width});
        }
        if (!up.empty())
        {
            const QString text  = QtStrings::fromUtf8(up);
            const double  width = m_ruler.width(text, font);
            m_layout.axisLabels.push_back(
                {.text    = text,
                 .start   = QPointF(left + inset, middle.y() + (width / 2.0)),
                 .upwards = true,
                 .font    = font,
                 .width   = width});
        }
    }

    FontRuler    m_ruler;
    const Chart* m_chart;
    /// What the parts placed so far leave of the chart.
    QRectF m_free;
    Layout m_layout;
};

/// Whether @p axis shows the value 0.
[[nodiscard]] bool showsZero(const Axis& axis) noexcept
{
    return axis.range.lower <= 0.0 && axis.range.upper >= 0.0;
}

/// Paints the grid's lines: at the ticks of the horizontal axis, and unless @p chart is a box plot,
/// whose vertical axis has a category, of the vertical one. A histogram has its line at the value 0
/// over each axis' lines, and no line of the grid under the one of the vertical axis
/// (XYPlot.drawRangeGridlines(); drawDomainGridlines() draws it).
void paintGrid(QPainter& painter, const Chart& chart, const Layout& layout)
{
    constexpr auto kDash = static_cast<float>(Charts::kGridDash);
    const QPen     grid  = PrintItemPainter::penOf(
        PrintStroke(static_cast<float>(Charts::kGridLineWidth), PrintStroke::Cap::BUTT,
                    PrintStroke::Join::BEVEL, 1.0F, {kDash, kDash}, 0.0F),
        MonteCarloReportColors::kGrid);
    const QPen zero        = lineOf(kZeroLineWidth, Color::black());
    const bool isHistogram = chart.chart().kind == Kind::HISTOGRAM;
    const auto upright     = [&layout](double value) {
        const double x = layout.horizontal.positionOf(value);
        return QLineF(x, layout.plot.top(), x, layout.plot.bottom());
    };
    const auto level = [&layout](double value) {
        const double y = layout.vertical.positionOf(value);
        return QLineF(layout.plot.left(), y, layout.plot.right(), y);
    };

    painter.setPen(grid);
    for (const double tick : layout.horizontal.ticks)
    {
        painter.drawLine(upright(tick));
    }
    if (isHistogram && showsZero(layout.horizontal))
    {
        painter.setPen(zero);
        painter.drawLine(upright(0.0));
    }
    if (chart.isHorizontal())
    {
        return;
    }
    painter.setPen(grid);
    for (const double tick : layout.vertical.ticks)
    {
        if (!isHistogram || tick != 0.0)
        {
            painter.drawLine(level(tick));
        }
    }
    if (isHistogram && showsZero(layout.vertical))
    {
        painter.setPen(zero);
        painter.drawLine(level(0.0));
    }
}

/// Paints the axes' lines and tick marks.
void paintAxes(QPainter& painter, const Layout& layout)
{
    const QRectF& plot   = layout.plot;
    const double  bottom = plot.bottom() + Charts::kAxisOffset;
    const double  left   = plot.left() - Charts::kAxisOffset;
    painter.setPen(lineOf(Charts::kAxisLineWidth, MonteCarloReportColors::kText));
    painter.drawLine(QLineF(plot.left(), bottom, plot.right(), bottom));
    for (const double tick : layout.horizontal.ticks)
    {
        const double x = layout.horizontal.positionOf(tick);
        painter.drawLine(QLineF(x, bottom, x, bottom + Charts::kTickMarkLength));
    }
    painter.drawLine(QLineF(left, plot.top(), left, plot.bottom()));
    for (const double tick : layout.vertical.ticks)
    {
        const double y = layout.vertical.positionOf(tick);
        painter.drawLine(QLineF(left, y, left - Charts::kTickMarkLength, y));
    }
}

/// Paints a landing chart's point of @p style at @p centre; the pen and the brush are set.
void paintShape(QPainter& painter, const MonteCarloReportSeriesStyle& style, QPointF centre)
{
    const double radius = style.size / 2.0;
    const QRectF square(centre.x() - radius, centre.y() - radius, style.size, style.size);
    switch (style.shape)
    {
        case PointShape::NONE:
            break;
        case PointShape::CIRCLE:
            painter.drawEllipse(square);
            break;
        case PointShape::SQUARE:
            painter.drawRect(square);
            break;
        case PointShape::DIAMOND:
            painter.drawPolygon(QPolygonF{
                QPointF(centre.x(), square.top()), QPointF(square.right(), centre.y()),
                QPointF(centre.x(), square.bottom()), QPointF(square.left(), centre.y())});
            break;
    }
}

/// Sets the pen and the brush of the points of @p style: filled, and outlined in the same colour.
void setShapeInk(QPainter& painter, const MonteCarloReportSeriesStyle& style)
{
    painter.setPen(PrintItemPainter::penOf(PrintStroke(kShapeOutlineWidth), style.color));
    painter.setBrush(inkOf(style.color));
}

/// Paints the series of @p landing: the ellipses' lines, then the points of the others in their
/// order.
void paintLandings(QPainter& painter, const LandingDispersionPlotModel& landing,
                   const Layout& layout)
{
    const std::vector<LandingDispersionPlotModel::Series>& series = landing.series();
    const auto placeOf = [&layout](const LandingDispersionPlotModel::Point& point) {
        return QPointF(layout.horizontal.positionOf(point.x), layout.vertical.positionOf(point.y));
    };
    for (std::size_t index = 0; index < series.size(); ++index)
    {
        const MonteCarloReportSeriesStyle& style = Charts::kLandingSeriesStyles.at(index);
        if (style.shape != PointShape::NONE || series.at(index).points.empty())
        {
            continue;
        }
        QPolygonF line;
        for (const LandingDispersionPlotModel::Point& point : series.at(index).points)
        {
            line.append(placeOf(point));
        }
        painter.setPen(seriesLineOf(style));
        painter.setBrush(Qt::NoBrush);
        painter.drawPolyline(line);
    }
    for (std::size_t index = 0; index < series.size(); ++index)
    {
        const MonteCarloReportSeriesStyle& style = Charts::kLandingSeriesStyles.at(index);
        setShapeInk(painter, style);
        for (const LandingDispersionPlotModel::Point& point : series.at(index).points)
        {
            paintShape(painter, style, placeOf(point));
        }
    }
}

/// Paints the lines of the nominal value and of the mean across the plot.
void paintMarkers(QPainter& painter, const MonteCarloMetricPlotModel& metric, const Layout& layout)
{
    const auto paintLine = [&](double value, MonteCarloMetricPlotModel::Marker marker) {
        const double x = layout.horizontal.positionOf(value);
        painter.setPen(lineOf(Charts::kMarkerLineWidth, markerColor(marker)));
        painter.drawLine(QLineF(x, layout.plot.top(), x, layout.plot.bottom()));
    };
    if (metric.nominalMarker().has_value())
    {
        paintLine(*metric.nominalMarker(), MonteCarloMetricPlotModel::Marker::NOMINAL);
    }
    paintLine(metric.mean(), MonteCarloMetricPlotModel::Marker::MEAN);
}

/// Paints the bins of @p histogram and over them the 5 % to 95 % interval of @p metric.
void paintHistogram(QPainter& painter, const MonteCarloMetricPlotModel& metric,
                    const HistogramBins& histogram, const Layout& layout)
{
    const double floor = layout.vertical.positionOf(0.0);
    for (const HistogramBins::Bin& bin : histogram.bins())
    {
        if (bin.count == 0)
        {
            continue;
        }
        const QPointF corner(layout.horizontal.positionOf(bin.start),
                             layout.vertical.positionOf(static_cast<double>(bin.count)));
        painter.fillRect(QRectF(corner, QPointF(layout.horizontal.positionOf(bin.end), floor)),
                         inkOf(MonteCarloReportColors::kHistogram));
    }
    QColor interval = inkOf(MonteCarloReportColors::kInterval);
    interval.setAlphaF(interval.alphaF() * static_cast<float>(Charts::kIntervalOpacity));
    painter.fillRect(
        QRectF(QPointF(layout.horizontal.positionOf(metric.p5()), layout.plot.top()),
               QPointF(layout.horizontal.positionOf(metric.p95()), layout.plot.bottom())),
        interval);
}

/// Paints the box plot of @p box (BoxAndWhiskerRenderer.drawHorizontalItem()): the box, the
/// whiskers with their caps, the box's outline, the median.
void paintBox(QPainter& painter, const BoxAndWhiskerStatistics& box, const Layout& layout)
{
    const double middle = layout.vertical.positionOf(kCategoryMiddle);
    // The category has what the margins leave, the box no more than its most.
    const double share =
        std::min(1.0 - (2.0 * Charts::kBoxCategoryMargin), Charts::kBoxMaximumBarWidth);
    const double half   = layout.plot.height() * share / 2.0;
    const double cap    = half * Charts::kBoxWhiskerWidth;
    const double q1     = layout.horizontal.positionOf(box.getQ1());
    const double q3     = layout.horizontal.positionOf(box.getQ3());
    const double median = layout.horizontal.positionOf(box.getMedian());
    const double least  = layout.horizontal.positionOf(box.getMinRegularValue());
    const double most   = layout.horizontal.positionOf(box.getMaxRegularValue());
    const QRectF rect(QPointF(q1, middle - half), QPointF(q3, middle + half));

    painter.fillRect(rect, inkOf(MonteCarloReportColors::kBoxFill));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(lineOf(Charts::kBoxWhiskerLineWidth, MonteCarloReportColors::kHistogram));
    painter.drawLine(QLineF(q3, middle, most, middle));
    painter.drawLine(QLineF(most, middle - cap, most, middle + cap));
    painter.drawLine(QLineF(q1, middle, least, middle));
    painter.drawLine(QLineF(least, middle - cap, least, middle + cap));
    painter.setPen(lineOf(Charts::kBoxOutlineWidth, MonteCarloReportColors::kHistogram));
    painter.drawRect(rect);
    painter.setPen(lineOf(Charts::kBoxOutlineWidth, MonteCarloReportColors::kMedian));
    painter.drawLine(QLineF(median, middle - half, median, middle + half));
}

/// Paints what @p chart shows, cut off at the plot's rectangle.
void paintData(QPainter& painter, const Chart& chart, const Layout& layout)
{
    painter.save();
    painter.setClipRect(layout.plot, Qt::IntersectClip);
    if (chart.landing() != nullptr)
    {
        paintLandings(painter, *chart.landing(), layout);
    }
    else
    {
        const MonteCarloMetricPlotModel& metric = *chart.metric();
        // A metric that has a chart has both.
        const auto& box       = metric.box();
        const auto& histogram = metric.histogram();
        if (chart.isHorizontal() && box.has_value())
        {
            paintBox(painter, *box, layout);
        }
        if (!chart.isHorizontal() && histogram.has_value())
        {
            paintHistogram(painter, metric, *histogram, layout);
        }
        paintMarkers(painter, metric, layout);
    }
    painter.restore();
}

/// Paints the shape or the line of the legend's entry @p entry.
void paintLegendGraphic(QPainter& painter, const Chart& chart, const LegendEntry& entry)
{
    if (chart.landing() != nullptr)
    {
        const MonteCarloReportSeriesStyle& style = Charts::kLandingSeriesStyles.at(entry.source);
        if (style.shape != PointShape::NONE)
        {
            setShapeInk(painter, style);
            paintShape(painter, style, entry.centre);
            return;
        }
        painter.setPen(seriesLineOf(style));
    }
    else
    {
        painter.setPen(lineOf(Charts::kMarkerLineWidth,
                              markerColor(chart.metric()->legend().at(entry.source).marker)));
    }
    const QPointF half(legendGraphicWidth(chart, entry.source) / 2.0, 0.0);
    painter.drawLine(QLineF(entry.centre - half, entry.centre + half));
}

}  // namespace

MonteCarloReportChartPainter::MonteCarloReportChartPainter(const PdfFonts& fonts) noexcept
  : m_fonts(&fonts), m_text(fonts)
{
}

MonteCarloReportChartPainter::Layout MonteCarloReportChartPainter::layoutOf(const Chart& chart,
                                                                            QSizeF       size) const
{
    return ChartLayouter(*m_fonts, chart, size).layout();
}

void MonteCarloReportChartPainter::paint(QPainter& painter, const Chart& chart,
                                         const QRectF& bounds) const
{
    if (bounds.isEmpty())
    {
        return;
    }
    const double scale  = MonteCarloReportCharts::pointsPerPixel(bounds.width());
    const QSizeF size   = bounds.size() / scale;
    const Layout layout = layoutOf(chart, size);
    painter.save();
    painter.translate(bounds.topLeft());
    painter.scale(scale, scale);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setClipRect(QRectF(QPointF(0.0, 0.0), size), Qt::IntersectClip);
    painter.fillRect(QRectF(QPointF(0.0, 0.0), size), inkOf(MonteCarloReportColors::kBackground));
    if (!layout.plot.isNull())
    {
        paintGrid(painter, chart, layout);
        paintData(painter, chart, layout);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(
            lineOf(MonteCarloReportCharts::kPlotOutlineWidth, MonteCarloReportColors::kGrid));
        painter.drawRect(layout.plot);
        paintAxes(painter, layout);
    }
    for (const std::vector<Label>* const labels :
         {&layout.titles, &layout.axisLabels, &layout.tickLabels})
    {
        for (const Label& label : *labels)
        {
            paintLabel(painter, label);
        }
    }
    for (const LegendEntry& entry : layout.legend)
    {
        paintLegendGraphic(painter, chart, entry);
        paintLabel(painter, entry.label);
    }
    painter.restore();
}

void MonteCarloReportChartPainter::paintLabel(QPainter& painter, const Label& label) const
{
    m_text.draw(painter, label.start, label.upwards ? -std::numbers::pi / 2.0 : 0.0, label.text,
                {.face  = PdfFonts::Face::SANS,
                 .size  = static_cast<float>(label.font.size),
                 .bold  = label.font.bold,
                 .color = inkOf(MonteCarloReportColors::kText)});
}

}  // namespace QtRocket::Gui
