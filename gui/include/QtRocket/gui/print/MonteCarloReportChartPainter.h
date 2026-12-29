#pragma once

#include <cstddef>
#include <vector>

#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>

#include "QtRocket/gui/print/PdfText.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/print/MonteCarloReportCharts.h"

class QPainter;

namespace QtRocket::Gui
{

class PdfFonts;

/// Paints the charts of the Monte Carlo report (the core's MonteCarloReportCharts) as vectors into
/// their boxes on the page, a CHART item each: the landing dispersion chart of a landing body, the
/// histogram and the box plot of a metric. OpenRocket (Swing gui/print/MonteCarloReportCharts.java,
/// whose charts the report prints as pictures of 1400 by 820 pixels) lets JFreeChart 1.5.6 draw
/// them; the layout here is JFreeChart's by its rules, in the same pixels, with the fonts of
/// PdfFonts. The model has computed everything a chart shows, and its header has the sizes and the
/// colours.
///
/// The parts of a chart, from the outside in: its padding, the title and the subtitle at the top,
/// the legend at the bottom, then the plot between its axes. The axes' lines stand
/// MonteCarloReportCharts::kAxisOffset outside the plot's rectangle, the ticks (NumberAxisTicks)
/// with their labels outside the lines, then the axes' labels, the left one reading upwards.
///
/// What is drawn, in this order: the grid, in a histogram with a black line at the value 0 of each
/// axis that shows it (JFreeChart's zero baselines), the data under the plot's clip, the plot's
/// outline, the axes, the texts and the legend.
///
/// OpenRocket bug 240: The report's landing chart is not drawn to scale. The painter's half of the
/// fix (MonteCarloReportCharts has the other): the ranges of a landing chart are
/// LandingDispersionPlotModel::fittedRanges() of the plot rectangle that is painted, so that a
/// metre is as long to the north as to the east and a round landing pattern is round on the page.
///
/// OpenRocket bug 263: The printed landing chart hides the mean, the nominal landing and the
/// launch pad under the landings. MonteCarloReportCharts.java sets no order for the series, so
/// JFreeChart draws the last one first and the landings over everything, while the results dialog
/// asks for the order FORWARD (LandingDispersionResultsDialog.java:462). Here a printed chart has
/// the dialog's order: the landings, over them the nominal landing, the mean and the launch pad.
/// The three ellipses come before all of them: JFreeChart draws every series' line first and
/// every series' points then, so OpenRocket's dialog shows the ellipses under the points, too
/// (the comment in its source wants them on top).
///
/// Each landing is a shape of its own, so that the translucent points of landings close to each
/// other add up. A chart of a hundred thousand landings is a hundred thousand shapes.
///
/// Deviation from OpenRocket: a chart whose texts leave no room for a plot has none, and the name
/// of the box plot's category is cut to the characters that fit before its "..."; JFreeChart, which
/// shortens it by three characters, can still print one that runs over the box.
class MonteCarloReportChartPainter
{
public:
    using Chart = MonteCarloReportCharts::Chart;

    /// A text of a chart. The places of a layout are in the raster's pixels, from the chart's top
    /// left corner.
    struct Label
    {
        QString text;
        /// The start of its baseline.
        QPointF start;
        /// Whether it reads upwards, turned a quarter to the left.
        bool                      upwards{false};
        MonteCarloReportChartFont font;
        double                    width{0.0};
    };

    /// An axis: which place a value has. The box plot's category axis is an axis from 0 to 1, from
    /// the top down, whose one tick is the category's middle.
    struct Axis
    {
        NumberAxisAutoRange::Range range;
        /// Where the range's ends are: a pixel's x on the horizontal axis, its y on the vertical
        /// one.
        double start{0.0};
        double end{0.0};
        /// The values of the ticks.
        std::vector<double> ticks;

        [[nodiscard]] double positionOf(double value) const noexcept
        {
            return start + ((value - range.lower) / (range.upper - range.lower) * (end - start));
        }
    };

    /// An entry of the legend.
    struct LegendEntry
    {
        /// What it stands for: the index of a landing chart's series
        /// (LandingDispersionPlotModel::series()), or of the line in
        /// MonteCarloMetricPlotModel::legend().
        std::size_t source{0};
        /// The middle of its shape or line.
        QPointF centre;
        Label   label;
    };

    /// Where the parts of a chart are.
    struct Layout
    {
        /// The plot's rectangle, which the axes' ranges fill; null for a chart without one: the
        /// placeholder of a metric without a chart (MonteCarloMetricPlotModel::hasChart()), and a
        /// chart whose texts leave no room.
        QRectF plot;
        Axis   horizontal;
        Axis   vertical;
        /// The title's and the subtitle's lines, the axes' labels and the ticks'.
        std::vector<Label>       titles;
        std::vector<Label>       axisLabels;
        std::vector<Label>       tickLabels;
        std::vector<LegendEntry> legend;
    };

    /// A painter whose texts are in @p fonts (which must outlive it: PdfFonts::instance()).
    explicit MonteCarloReportChartPainter(const PdfFonts& fonts) noexcept;

    /// The layout of @p chart in a box of @p size pixels of the raster: MonteCarloReportCharts::
    /// kRasterWidth wide, and as high as the box on the page is.
    [[nodiscard]] Layout layoutOf(const Chart& chart, QSizeF size) const;

    /// Paints @p chart into the box @p bounds of the page. Nothing is painted outside it, and
    /// nothing at all into an empty one. The painter's state is restored afterwards.
    void paint(QPainter& painter, const Chart& chart, const QRectF& bounds) const;

private:
    void paintLabel(QPainter& painter, const Label& label) const;

    const PdfFonts* m_fonts;
    PdfText         m_text;
};

}  // namespace QtRocket::Gui
