#pragma once

// Whole printed pages, as PrintPagePainter paints them (paintedPages()), against what they are to
// show: a template page against its print plan, a report's page against OpenRocket's own of the
// golden families. Each comparison takes the records of one painted page and gives the first
// difference as a text, empty for none. For the golden suites of the area print and for whoever
// prints a design another way.

#include <memory>
#include <span>
#include <string>
#include <vector>

#include <QTransform>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "figure/RecordingPaintDevice.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PrintReportGoldens.h"

namespace QtRocket::Gui
{
class PdfFonts;
class PrintPagePainter;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The fonts of the printed pages, or null after a failure of the current test.
[[nodiscard]] const PdfFonts* printedFonts();

/// The example @p file of data/examples, settled (loadSettledPrintDesign()), or null after a
/// failure of the current test.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> settledExample(const std::string& file);

/// The pages of @p plan as @p painter paints them: the records of each (paintedOn() a page of the
/// plan's size).
[[nodiscard]] std::vector<std::vector<RecordedPaint>> paintedPages(const TemplatePrintPlan& plan,
                                                                   const PrintPagePainter& painter);

/// The first difference of the drawing calls @p records from @p expected, exactly: the kinds, the
/// paths and texts, the pens, brushes, fonts, clips, pictures and transforms. For two paintings of
/// one thing.
[[nodiscard]] std::string firstRecordDifference(std::span<const RecordedPaint> records,
                                                std::span<const RecordedPaint> expected);

/// The first difference of @p records from @p plain moved by @p move, which keeps shapes (a
/// preview's scale and its place): what each call draws, where it lands within a millionth of a
/// point and how wide its line is there.
[[nodiscard]] std::string movedRecordDifference(std::span<const RecordedPaint> records,
                                                std::span<const RecordedPaint> plain,
                                                const QTransform&              move);

/// How far a coordinate of the design report's painted figure may be from OpenRocket's, in points:
/// the golden's doubles are written in full, and the metres' last bits are 1000 times as large on
/// the page.
inline constexpr double kPaintedFigureTolerance = 1e-6;

/// The first difference of @p records from the page @p page of @p plan, a page of templates: the
/// drawing calls of every placement (TemplatePrintPlan::drawingOf()) in turn, each under the clip
/// of its placement alone (clipOf(): a tile's crop, none on another page), and nothing else.
[[nodiscard]] std::string templatePageDifference(std::span<const RecordedPaint> records,
                                                 const TemplatePrintPlan&       plan,
                                                 const TemplatePrintPlan::Page& page);

/// The first difference of @p records from OpenRocket's page @p expected of a design report or a
/// parts detail (the family print-report), nowhere clipped:
/// - the texts, lines and boxes that are painted, by printReportPageDifferences(): each text's
///   string, start, size, boldness and colour, each border line;
/// - an icon is a picture without loss, in its box, and the light theme's large icon file of the
///   component, pixel for pixel;
/// - the design report's figure is painted once, into the box the page has for it; with @p figure,
///   the case's figure record, its drawing calls are OpenRocket's when the record holds them
///   (PrintReportFigure::drawing): the components' outlines, each one's pen, dashes, colour and
///   path, then the motors, then the CP's caret and the CG's. Which of two outlines comes first is
///   chance in OpenRocket where both have one display order, so they are compared in any order
///   (the core's RocketFigureGeometryTests has the display orders). The white ground under
///   OpenRocket's figure, its lines of alpha 0 and its shapes without a length are not painted.
[[nodiscard]] std::string reportPageDifference(
    std::span<const RecordedPaint> records, const QtRocket::Test::PrintReportPage& expected,
    const QtRocket::Test::PrintReportFigure* figure = nullptr);

/// The first difference of @p records from @p expected, a page of OpenRocket's Monte Carlo report
/// (the goldens' MonteCarloReportCaseData): the texts and the tables' lines as
/// reportPageDifference() compares them, and in each of the page's chart boxes the chart of its
/// index, of @p charts as the report has them, painted as chartPaintDifference() asks for the
/// index' record of @p chartRecords. Nothing of a chart is outside its box.
[[nodiscard]] std::string monteCarloReportPageDifference(
    std::span<const RecordedPaint> records, const QtRocket::Test::PrintReportPage& expected,
    std::span<const MonteCarloReportCharts::Chart>               charts,
    std::span<const QtRocket::Test::MonteCarloReportChartRecord> chartRecords);

}  // namespace QtRocket::Gui::Test
