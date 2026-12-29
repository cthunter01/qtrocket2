#pragma once

// A painted chart of the Monte Carlo report (print/MonteCarloReportChartPainter) against what
// OpenRocket's chart holds (the goldens' MonteCarloReportChartRecord, read off its JFreeChart
// object): the texts, every point, bar, box and line with its place and its look. How JFreeChart
// lays a chart out is recorded nowhere, so the places are those the painter's layout gives the
// recorded values, and the layout is checked for itself: its texts are inside the box and none
// lies on another.

#include <span>
#include <string>

#include <QRectF>
#include <QSizeF>

#include "QtRocket/gui/print/MonteCarloReportChartPainter.h"
#include "figure/RecordingPaintDevice.h"
#include "print/MonteCarloReportGoldens.h"

namespace QtRocket::Gui
{
class PdfFonts;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// How far a painted place of a chart may be from where its layout puts it, in points.
inline constexpr double kPaintedChartTolerance = 1e-6;

/// The place of @p label in a chart, in the raster's pixels: as wide as the text, and from the
/// font's ascent to its descent.
[[nodiscard]] QRectF chartLabelRect(const MonteCarloReportChartPainter::Label& label,
                                    const PdfFonts&                            fonts);

/// The first text of @p layout, a chart of @p size pixels, that is not inside the chart or lies on
/// another text, on the plot or on a graphic of the legend; empty for none. Of the ticks' labels
/// the digits count, not the whole line: in the corner of the axes the line of the lowest one may
/// reach into the row of the others. And the last one below the plot may run over the chart's
/// right side, where it is cut off, as JFreeChart's does (in the box plot of a metric that is the
/// same in every run, say, whose labels are long).
[[nodiscard]] std::string chartLayoutProblem(const MonteCarloReportChartPainter::Layout& layout,
                                             QSizeF size, const PdfFonts& fonts);

/// The first difference of @p records, everything painted of @p chart in the box @p bounds of the
/// page, from what @p expected holds: the ground first; every call clipped to the box and what
/// shows the data to the plot; the title, the subtitle, the axes' labels, the ticks' and the
/// legend, each text at its place; a landing chart's three ellipses, then the landings, the nominal
/// landing, the mean and the launch pad, a metre as long to the north as to the east; the
/// histogram's bars, the box plot's box, whiskers and median; the interval and the lines of the
/// values. Empty for none.
[[nodiscard]] std::string chartPaintDifference(
    std::span<const RecordedPaint> records, const MonteCarloReportChartPainter::Chart& chart,
    const QRectF& bounds, const QtRocket::Test::MonteCarloReportChartRecord& expected);

}  // namespace QtRocket::Gui::Test
