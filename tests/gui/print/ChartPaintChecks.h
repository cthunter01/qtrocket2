#pragma once

// A painted chart of the Monte Carlo report (print/MonteCarloReportChartPainter) against what
// OpenRocket's chart holds (the goldens' MonteCarloReportChartRecord, read off its JFreeChart
// object): the texts, and every other call with its place and its look: the points, bars, boxes and
// lines of the data, the grid, the plot's outline, the axes with their ticks and the legend's
// shapes and lines. How JFreeChart lays a chart out is recorded nowhere, so the places are those
// the painter's layout gives the recorded values, its ticks and the legend's entries, and the
// layout is checked for itself: its texts are inside the box and none lies on another, and the
// ticks' labels are beside their ticks. Which ticks an axis has is NumberAxisTicks' (its tests),
// and that the layout is JFreeChart's no golden can say.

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
/// page, from what @p expected holds, empty for none; a chart without a plot or with a call too
/// many differs, too. In this order:
/// - the ground first, every call opaque and clipped to the box, and what shows the data to the
/// plot;
/// - the axes' ranges, OpenRocket's, or for a landing chart a metre as long to the north as to the
///   east;
/// - the title, the subtitle, the axes' labels, the ticks' (each beside its tick, with its value)
///   and the legend's texts, each at its place, and only the vertical axis' label turned;
/// - around the data: the dashed lines of the grid at the ticks, with the black lines at the value
///   0 of a histogram's axes; the plot's outline; the axes with their tick marks; the legend's
///   shapes and lines, each its series' or its marker's;
/// - the data: a landing chart's three ellipses, then the landings, the nominal landing, the mean
///   and the launch pad; the histogram's bars, the box plot's box, whiskers and median; the
///   interval and the lines of the values.
/// Of a line or an area its path is compared, point by point, its colours (an area's is solid), and
/// the line's width, dashes with where they begin, ends and corners (ChartPaintChecksTests.cpp
/// changes each of them).
[[nodiscard]] std::string chartPaintDifference(
    std::span<const RecordedPaint> records, const MonteCarloReportChartPainter::Chart& chart,
    const QRectF& bounds, const QtRocket::Test::MonteCarloReportChartRecord& expected);

}  // namespace QtRocket::Gui::Test
