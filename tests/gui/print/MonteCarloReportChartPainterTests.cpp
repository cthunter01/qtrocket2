// The painter of the Monte Carlo report's charts (print/MonteCarloReportChartPainter) over results
// made by hand, on a recording device: what the goldens' charts (monte_carlo_report_pages_golden_
// tests.cpp) cannot show or show among other things. OpenRocket has no test of how its charts look;
// its JUnit test of what they hold is ported in the core (MonteCarloReportChartsTests.cpp).

#include "QtRocket/gui/print/MonteCarloReportChartPainter.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <iostream>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/print/PdfDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "ScopedApplicationPalette.h"
#include "figure/RecordingPaintDevice.h"
#include "print/ChartPaintChecks.h"
#include "print/MonteCarloReportTestSupport.h"
#include "print/PaintedItems.h"
#include "print/PrintPageChecks.h"

namespace QtRocket::Gui
{

namespace
{

using MonteCarloReportChartPainterTest = Gui::Test::GuiTest;

using Charts      = MonteCarloReportCharts;
using Chart       = MonteCarloReportCharts::Chart;
using Colors      = MonteCarloReportColors;
using Kind        = MonteCarloReportChart::Kind;
using Layout      = MonteCarloReportChartPainter::Layout;
using LegendEntry = MonteCarloReportChartPainter::LegendEntry;
using Gui::Test::RecordedPaint;
using Gui::Test::ScopedApplicationPalette;
using QtRocket::Test::handMadeLandingAt;
using QtRocket::Test::handMadeReportData;
using QtRocket::Test::handMadeResult;
using QtRocket::Test::HandMadeTrajectory;

constexpr QSizeF kA4(595, 842);
/// A chart's box on A4, 0.4 points a pixel, and its place.
constexpr QRectF kBox(17.5, 100, 560, 328);
constexpr double kScale = 0.4;
/// The raster of that box.
constexpr QSizeF kRaster(1400, 820);

/// The charts of the report of @p nominal and @p runs: the landing chart, then the apogee's
/// histogram and box plot.
[[nodiscard]] std::vector<Chart> chartsOf(const HandMadeTrajectory&              nominal,
                                          const std::vector<HandMadeTrajectory>& runs,
                                          std::string simulation = "Hand-made")
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    if (fonts == nullptr)
    {
        return {};
    }
    const MonteCarloReportData data =
        handMadeReportData(handMadeResult(nominal, runs), std::move(simulation));
    const Result<MonteCarloReportModel> model = MonteCarloReportModel::create(
        data, paperPageSize(PaperSize::A4), fonts->measurer(PdfFonts::Face::SERIF));
    if (!model.has_value())
    {
        ADD_FAILURE() << model.error().toString();
        return {};
    }
    return Charts::create(data, model->charts(), Charts::Units::defaults());
}

/// The chart of @p kind of @p charts, the first; fails the test when there is none.
[[nodiscard]] Chart chartOf(const std::vector<Chart>& charts, Kind kind)
{
    const auto found = std::ranges::find_if(
        charts, [kind](const Chart& chart) { return chart.chart().kind == kind; });
    if (found == charts.end())
    {
        ADD_FAILURE() << "no such chart";
        return {};
    }
    return *found;
}

/// Three landings beside the pad, whose apogees are 100, 104 and 110.
[[nodiscard]] std::vector<HandMadeTrajectory> threeRuns()
{
    return {handMadeLandingAt(10.0, 40.0, 100.0), handMadeLandingAt(25.0, 60.0, 104.0),
            handMadeLandingAt(-5.0, 90.0, 110.0)};
}

[[nodiscard]] Layout layoutOf(const Chart& chart, QSizeF size = kRaster)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    return fonts == nullptr ? Layout{} : MonteCarloReportChartPainter(*fonts).layoutOf(chart, size);
}

/// What @p chart is painted as in @p bounds.
[[nodiscard]] std::vector<RecordedPaint> painted(const Chart& chart, const QRectF& bounds = kBox)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    if (fonts == nullptr)
    {
        return {};
    }
    return Gui::Test::paintedOn(kA4, [&](QPainter& painter) {
        MonteCarloReportChartPainter(*fonts).paint(painter, chart, bounds);
    });
}

/// The records of @p records in the plot of @p layout, clipped to it: what shows the data.
[[nodiscard]] std::vector<RecordedPaint> dataOf(const std::vector<RecordedPaint>& records,
                                                const Layout& layout, const QRectF& bounds = kBox)
{
    const double scale = Charts::pointsPerPixel(bounds.width());
    const QRectF plot = QTransform(scale, 0, 0, scale, bounds.x(), bounds.y()).mapRect(layout.plot);
    std::vector<RecordedPaint> data;
    for (const RecordedPaint& record : records)
    {
        if (record.clip.has_value() &&
            std::abs(record.clip->boundingRect().width() - plot.width()) < 1e-6)
        {
            data.push_back(record);
        }
    }
    return data;
}

/// The colour a record is recognized by: its area's, or a line's.
[[nodiscard]] QColor inkOf(const RecordedPaint& record)
{
    return record.brush.style() == Qt::NoBrush ? record.pen.color() : record.brush.color();
}

/// The name of inkOf() in the notation "#aarrggbb".
[[nodiscard]] std::string nameOfInk(const RecordedPaint& record)
{
    return inkOf(record).name(QColor::HexArgb).toStdString();
}

/// The colours of @p records, each of a run of equal ones once (nameOfInk()).
[[nodiscard]] std::vector<std::string> colourRuns(const std::vector<RecordedPaint>& records)
{
    std::vector<std::string> runs;
    for (const RecordedPaint& record : records)
    {
        const std::string name = nameOfInk(record);
        if (runs.empty() || runs.back() != name)
        {
            runs.push_back(name);
        }
    }
    return runs;
}

[[nodiscard]] std::string nameOf(const Color& color)
{
    return ColorConversion::toQColor(color).name(QColor::HexArgb).toStdString();
}

/// The strings of the texts of @p layout.
[[nodiscard]] std::vector<std::string> stringsOf(
    const std::vector<MonteCarloReportChartPainter::Label>& labels)
{
    std::vector<std::string> strings;
    strings.reserve(labels.size());
    for (const MonteCarloReportChartPainter::Label& label : labels)
    {
        strings.push_back(label.text.toStdString());
    }
    return strings;
}

/// The records of @p records whose line is @p color's, no area.
[[nodiscard]] std::vector<RecordedPaint> linesIn(const std::vector<RecordedPaint>& records,
                                                 const Color&                      color)
{
    std::vector<RecordedPaint> lines;
    for (const RecordedPaint& record : records)
    {
        if (record.brush.style() == Qt::NoBrush && record.pen.style() != Qt::NoPen &&
            record.pen.color() == ColorConversion::toQColor(color))
        {
            lines.push_back(record);
        }
    }
    return lines;
}

/// Landings on a circle of @p radius metres about (@p east, @p north), evenly spread, so that the
/// pattern spreads alike in every direction.
[[nodiscard]] std::vector<HandMadeTrajectory> roundPattern(double east, double north, double radius)
{
    constexpr int                   kLandings = 12;
    std::vector<HandMadeTrajectory> runs;
    runs.reserve(kLandings);
    for (int index = 0; index < kLandings; ++index)
    {
        const double angle = 2.0 * std::numbers::pi * index / kLandings;
        runs.push_back(handMadeLandingAt(east + (radius * std::cos(angle)),
                                         north + (radius * std::sin(angle))));
    }
    return runs;
}

/// The records of @p records whose area is @p color's.
[[nodiscard]] std::vector<RecordedPaint> areasIn(const std::vector<RecordedPaint>& records,
                                                 const Color&                      color)
{
    std::vector<RecordedPaint> areas;
    for (const RecordedPaint& record : records)
    {
        if (record.brush.style() != Qt::NoBrush &&
            record.brush.color() == ColorConversion::toQColor(color))
        {
            areas.push_back(record);
        }
    }
    return areas;
}

/// The clip of @p record, null without one.
[[nodiscard]] QRectF clipOf(const RecordedPaint& record)
{
    return record.clip.has_value() ? record.clip->boundingRect() : QRectF();
}

/// Whether every one of @p records has a clip inside @p box, but for rounding.
[[nodiscard]] bool areClippedTo(const std::vector<RecordedPaint>& records, const QRectF& box)
{
    const QRectF around = box.adjusted(-1e-6, -1e-6, 1e-6, 1e-6);
    return std::ranges::all_of(records, [&](const RecordedPaint& record) {
        const QRectF clip = clipOf(record);
        return !clip.isNull() && around.contains(clip);
    });
}

/// Checks that the covariance ellipses of a round pattern about @p centre are round on the page,
/// painted in the box @p bounds, and as large as a metre of the axes makes them.
void checkRoundPattern(QPointF centre, const QRectF& bounds)
{
    const Chart  chart  = chartOf(chartsOf(handMadeLandingAt(centre.x(), centre.y()),
                                           roundPattern(centre.x(), centre.y(), 50.0)),
                                  Kind::LANDING);
    const double scale  = Charts::pointsPerPixel(bounds.width());
    const Layout layout = layoutOf(chart, bounds.size() / scale);
    const double metre =
        (layout.horizontal.positionOf(1.0) - layout.horizontal.positionOf(0.0)) * scale;
    const std::vector<RecordedPaint> ellipses =
        linesIn(dataOf(painted(chart, bounds), layout, bounds), Colors::kEllipse);
    ASSERT_EQ(ellipses.size(), 3U);
    double sigma = 1.0;
    for (const RecordedPaint& record : ellipses)
    {
        const QRectF extent = record.devicePath().boundingRect();
        EXPECT_NEAR(extent.width(), extent.height(), 1e-6);
        // A circle's points spread by radius / sqrt(2) along each axis, times sqrt(n / (n - 1)) in
        // a sample of n. The ellipse is a polygon of 96 corners, which may stand turned.
        const double size = 2.0 * sigma * metre * 50.0 * std::sqrt(12.0 / 11.0 / 2.0);
        EXPECT_LE(extent.width(), size + 1e-6);
        EXPECT_GE(extent.width(), (size * std::cos(std::numbers::pi / 96.0)) - 1e-6);
        sigma += 1.0;
    }
}

// OpenRocket bug 240: The report's landing chart is not drawn to scale.
TEST_F(MonteCarloReportChartPainterTest, ARoundPatternIsRoundOnThePage)
{
    // Beside the pad, far away on one side of it, in a wide box and in a narrow one.
    for (const QPointF centre : {QPointF(0, 0), QPointF(400, 30), QPointF(-20, 900)})
    {
        checkRoundPattern(centre, kBox);
        checkRoundPattern(centre, QRectF(20, 20, 200, 300));
    }
}

TEST_F(MonteCarloReportChartPainterTest, TheLabelsOfAWidenedAxisHaveTheirRoom)
{
    // Landings in a row to the east: the north axis has to show far more than they need, and its
    // labels, "-200", are wider than those of the 10 metres they need, "-4".
    const Chart chart =
        chartOf(chartsOf(handMadeLandingAt(400.0, 0.0),
                         {handMadeLandingAt(300.0, 1.0), handMadeLandingAt(500.0, -1.0),
                          handMadeLandingAt(700.0, 0.0)}),
                Kind::LANDING);
    const Layout                   layout = layoutOf(chart);
    const std::vector<std::string> labels = stringsOf(layout.tickLabels);
    EXPECT_NE(std::ranges::find(labels, "-200"), labels.end());
    ASSERT_EQ(layout.axisLabels.size(), 2U);
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    double left = layout.plot.left();
    for (const MonteCarloReportChartPainter::Label& label : layout.tickLabels)
    {
        left = std::min(left, label.start.x());
    }
    // JFreeChart's insets, of the tick's label and of the axis' label.
    EXPECT_NEAR(left - Gui::Test::chartLabelRect(layout.axisLabels.at(1), *fonts).right(), 7.0,
                1e-6);
}

// OpenRocket bug 263: The printed landing chart hides the mean, the nominal landing and the launch
// pad under the landings.
TEST_F(MonteCarloReportChartPainterTest, TheMeanTheNominalLandingAndThePadLieOnTheLandings)
{
    const Chart chart =
        chartOf(chartsOf(handMadeLandingAt(12.0, 55.0), threeRuns()), Kind::LANDING);
    const std::vector<RecordedPaint> data = dataOf(painted(chart), layoutOf(chart));
    EXPECT_EQ(colourRuns(data),
              (std::vector<std::string>{nameOf(Colors::kEllipse), nameOf(Colors::kLanding),
                                        nameOf(Colors::kNominal), nameOf(Colors::kMean),
                                        nameOf(Colors::kLaunchPad)}));
}

/// Checks that @p record is a landing's shape: a circle of 5 pixels, filled and outlined.
void checkLandingShape(const RecordedPaint& record)
{
    EXPECT_EQ(record.kind, RecordedPaint::Kind::ELLIPSE);
    EXPECT_NEAR(record.devicePath().boundingRect().width(), 5.0 * kScale, 1e-9);
    EXPECT_EQ(record.pen.color(), record.brush.color());
    EXPECT_EQ(record.pen.widthF(), 1.0);
}

TEST_F(MonteCarloReportChartPainterTest, EveryLandingIsAShapeOfItsOwn)
{
    // Two landings on one place darken each other: two shapes, each filled and outlined.
    const Chart chart =
        chartOf(chartsOf(handMadeLandingAt(0.0, 50.0),
                         {handMadeLandingAt(10.0, 40.0), handMadeLandingAt(10.0, 40.0),
                          handMadeLandingAt(-10.0, 60.0)}),
                Kind::LANDING);
    const Layout                     layout = layoutOf(chart);
    const std::vector<RecordedPaint> landings =
        areasIn(dataOf(painted(chart), layout), Colors::kLanding);
    ASSERT_EQ(landings.size(), 3U);
    for (const RecordedPaint& record : landings)
    {
        checkLandingShape(record);
    }
    const QPointF place(kBox.x() + (kScale * layout.horizontal.positionOf(10.0)),
                        kBox.y() + (kScale * layout.vertical.positionOf(40.0)));
    const auto    isThere = [&](const RecordedPaint& record) {
        const QPointF away = record.devicePath().boundingRect().center() - place;
        return away.manhattanLength() < 1e-6;
    };
    EXPECT_EQ(std::ranges::count_if(landings, isThere), 2);
}

/// Checks that the line of the nominal value 180 of @p chart, whose runs end at 110, is on the
/// plot.
void checkNominalLine(const Chart& chart)
{
    const Layout                     layout = layoutOf(chart);
    const std::vector<RecordedPaint> nominal =
        linesIn(dataOf(painted(chart), layout), Colors::kNominal);
    ASSERT_EQ(nominal.size(), 1U);
    const QRectF line = nominal.front().devicePath().boundingRect();
    EXPECT_NEAR(line.x(), kBox.x() + (kScale * layout.horizontal.positionOf(180.0)), 1e-6);
    EXPECT_LT(line.x(), kBox.x() + (kScale * layout.plot.right()));
    EXPECT_GT(line.x(), kBox.x() + (kScale * layout.horizontal.positionOf(110.0)));
    EXPECT_NEAR(line.height(), kScale * layout.plot.height(), 1e-6);
}

// OpenRocket bug 159 again: The Nominal line is off the report's histogram and box plot.
TEST_F(MonteCarloReportChartPainterTest, ANominalValueOutsideTheRunsIsOnThePlot)
{
    const std::vector<Chart> charts = chartsOf(handMadeLandingAt(0.0, 50.0, 180.0), threeRuns());
    checkNominalLine(chartOf(charts, Kind::HISTOGRAM));
    checkNominalLine(chartOf(charts, Kind::BOX_PLOT));
}

TEST_F(MonteCarloReportChartPainterTest, WithoutANominalValueTheMeansLineIsAlone)
{
    HandMadeTrajectory               nominal = QtRocket::Test::nothingObserved();
    const std::vector<Chart>         charts  = chartsOf(nominal, threeRuns());
    const Chart                      chart   = chartOf(charts, Kind::HISTOGRAM);
    const std::vector<RecordedPaint> data    = dataOf(painted(chart), layoutOf(chart));
    EXPECT_TRUE(linesIn(data, Colors::kNominal).empty());
    EXPECT_EQ(linesIn(data, Colors::kMean).size(), 1U);
    ASSERT_EQ(layoutOf(chart).legend.size(), 1U);
    EXPECT_EQ(layoutOf(chart).legend.front().label.text, QStringLiteral("Mean"));
    // The landing chart's nominal landing likewise.
    const Chart landing = chartOf(charts, Kind::LANDING);
    EXPECT_EQ(layoutOf(landing).legend.size(), 6U);
}

/// The lines of @p records in the notation of the probe number-axis-ticks: the width, and what
/// they all have, a square cap and a miter join, when it is so.
[[nodiscard]] std::vector<std::string> strokesOf(const std::vector<RecordedPaint>& records)
{
    std::vector<std::string> strokes;
    strokes.reserve(records.size());
    for (const RecordedPaint& record : records)
    {
        const bool isPlain = record.pen.style() == Qt::SolidLine &&
                             record.pen.capStyle() == Qt::SquareCap &&
                             record.pen.joinStyle() == Qt::SvgMiterJoin;
        strokes.push_back(std::format("{:.3f}{}", record.pen.widthF(), isPlain ? "" : " other"));
    }
    return strokes;
}

TEST_F(MonteCarloReportChartPainterTest, TheBoxPlotsLinesAreJFreeCharts)
{
    // The widths of the probe number-axis-ticks: "stroke item", the whiskers', 1.0, and "stroke
    // outline", the box's and the median's, 2.4, both with square caps and miter joins.
    const Chart chart =
        chartOf(chartsOf(handMadeLandingAt(0.0, 50.0, 105.0), threeRuns()), Kind::BOX_PLOT);
    const std::vector<RecordedPaint> data  = dataOf(painted(chart), layoutOf(chart));
    const std::vector<RecordedPaint> lines = linesIn(data, Colors::kHistogram);
    EXPECT_EQ(strokesOf(lines),
              (std::vector<std::string>{"1.000", "1.000", "1.000", "1.000", "2.400"}));
    EXPECT_EQ(lines.back().kind, RecordedPaint::Kind::RECT);
    EXPECT_EQ(strokesOf(linesIn(data, Colors::kMedian)), std::vector<std::string>{"2.400"});
    // The box under its lines, the values' lines over it.
    EXPECT_EQ(colourRuns(data),
              (std::vector<std::string>{nameOf(Colors::kBoxFill), nameOf(Colors::kHistogram),
                                        nameOf(Colors::kMedian), nameOf(Colors::kNominal),
                                        nameOf(Colors::kMean)}));
}

/// Whether @p record is a line of the grid.
[[nodiscard]] bool isGridLine(const RecordedPaint& record)
{
    return record.pen.color() == ColorConversion::toQColor(Colors::kGrid) &&
           record.pen.widthF() == 0.5 && record.pen.dashPattern() == QList<qreal>{4, 4};
}

/// Checks that the first calls of @p chart after its ground are the @p ticks lines of the grid,
/// that the data come next, and that the plot's outline, in the grid's colour, comes after them.
void checkGrid(const Chart& chart, std::size_t ticks)
{
    const std::vector<RecordedPaint> records = painted(chart);
    ASSERT_GT(records.size(), ticks + 1);
    const std::span<const RecordedPaint> all(records);
    EXPECT_TRUE(std::ranges::all_of(all.subspan(1, ticks), isGridLine));
    EXPECT_NE(inkOf(records.at(ticks + 1)), ColorConversion::toQColor(Colors::kGrid));
    const std::vector<RecordedPaint> grey = linesIn(records, Colors::kGrid);
    ASSERT_EQ(grey.size(), ticks + 1);
    EXPECT_EQ(grey.back().kind, RecordedPaint::Kind::RECT);
    EXPECT_EQ(grey.back().pen.style(), Qt::SolidLine);
}

TEST_F(MonteCarloReportChartPainterTest, TheGridLiesUnderTheDataAndABoxPlotsHasOneDirection)
{
    const std::vector<Chart> charts = chartsOf(handMadeLandingAt(0.0, 50.0, 105.0), threeRuns());
    for (const Kind kind : {Kind::LANDING, Kind::HISTOGRAM, Kind::BOX_PLOT})
    {
        const Chart  chart  = chartOf(charts, kind);
        const Layout layout = layoutOf(chart);
        std::size_t  up     = kind == Kind::BOX_PLOT ? 0 : layout.vertical.ticks.size();
        // A histogram's line at the count 0 is no line of the grid.
        up -= kind == Kind::HISTOGRAM ? 1 : 0;
        EXPECT_GT(layout.horizontal.ticks.size(), 1U);
        checkGrid(chart, layout.horizontal.ticks.size() + up);
    }
}

/// The black lines of @p chart, where they are on the page.
[[nodiscard]] std::vector<QRectF> blackLinesOf(const Chart& chart)
{
    std::vector<QRectF> places;
    for (const RecordedPaint& record : linesIn(painted(chart), Color::black()))
    {
        EXPECT_EQ(strokesOf({record}), std::vector<std::string>{"0.500"});
        places.push_back(record.devicePath().boundingRect());
    }
    return places;
}

// ChartFactory.createHistogram() turns on XYPlot's zero baselines, the report's other charts have
// none.
TEST_F(MonteCarloReportChartPainterTest, AHistogramHasBlackLinesAtTheValueZeroOfItsAxes)
{
    // Apogees from 100 to 110: the count's axis alone shows 0, at the plot's bottom.
    const Chart aboveZero =
        chartOf(chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns()), Kind::HISTOGRAM);
    ASSERT_EQ(blackLinesOf(aboveZero).size(), 1U);
    const QRectF bottom = blackLinesOf(aboveZero).front();
    const QRectF plot   = layoutOf(aboveZero).plot;
    EXPECT_NEAR(bottom.width(), kScale * plot.width(), 1e-6);
    EXPECT_NEAR(bottom.top(), kBox.y() + (kScale * plot.bottom()), 1e-6);
    EXPECT_EQ(bottom.height(), 0.0);

    // Apogees on both sides of 0.
    const std::vector<Chart> charts =
        chartsOf(handMadeLandingAt(10.0, 50.0, 1.0),
                 {handMadeLandingAt(10.0, 40.0, -5.0), handMadeLandingAt(25.0, 60.0, 2.0),
                  handMadeLandingAt(-5.0, 90.0, 10.0)});
    const Chart               around = chartOf(charts, Kind::HISTOGRAM);
    const std::vector<QRectF> lines  = blackLinesOf(around);
    ASSERT_EQ(lines.size(), 2U);
    EXPECT_NEAR(lines.front().left(),
                kBox.x() + (kScale * layoutOf(around).horizontal.positionOf(0.0)), 1e-6);
    EXPECT_NEAR(lines.front().height(), kScale * layoutOf(around).plot.height(), 1e-6);
    // Under the bars, one of which holds the value 0.
    const std::vector<RecordedPaint> records = painted(around);
    const auto firstBar = std::ranges::find(records, nameOf(Colors::kHistogram), nameOfInk);
    const auto lastBlack =
        std::ranges::find(records.rbegin(), records.rend(), nameOf(Color::black()), nameOfInk);
    EXPECT_TRUE(lastBlack.base() <= firstBar);
    EXPECT_TRUE(blackLinesOf(chartOf(charts, Kind::LANDING)).empty());
    EXPECT_TRUE(blackLinesOf(chartOf(charts, Kind::BOX_PLOT)).empty());
}

TEST_F(MonteCarloReportChartPainterTest, NothingLeavesTheBox)
{
    const std::vector<Chart> charts = chartsOf(handMadeLandingAt(0.0, 50.0, 105.0), threeRuns());
    const PdfFonts* const    fonts  = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    for (const Chart& chart : charts)
    {
        EXPECT_EQ(Gui::Test::chartLayoutProblem(layoutOf(chart), kRaster, *fonts), std::string{});
        const std::vector<RecordedPaint> records = painted(chart);
        EXPECT_FALSE(records.empty());
        EXPECT_TRUE(areClippedTo(records, kBox));
    }
}

/// What @p chart is painted as while the application has the palette @p palette.
[[nodiscard]] std::vector<RecordedPaint> paintedUnder(const QPalette& palette, const Chart& chart)
{
    const ScopedApplicationPalette scoped(palette);
    return painted(chart);
}

/// Whether @p record is no text in another font than PdfFonts' one of each face.
[[nodiscard]] bool isInAPdfFont(const RecordedPaint& record)
{
    return record.kind != RecordedPaint::Kind::TEXT ||
           (!record.font.bold() && record.font.pixelSize() == PdfFonts::kEmPixels);
}

TEST_F(MonteCarloReportChartPainterTest, TheColoursAndFontsAreThoseOfPaper)
{
    // Under a dark palette nothing changes, and no text is in a bold font.
    const std::vector<Chart> charts = chartsOf(handMadeLandingAt(0.0, 50.0, 105.0), threeRuns());
    for (const Chart& chart : charts)
    {
        const std::vector<RecordedPaint> light =
            paintedUnder(ScopedApplicationPalette::light(), chart);
        const std::vector<RecordedPaint> dark =
            paintedUnder(ScopedApplicationPalette::dark(), chart);
        EXPECT_EQ(Gui::Test::firstRecordDifference(dark, light), std::string{});
        EXPECT_TRUE(std::ranges::all_of(dark, isInAPdfFont));
    }
}

TEST_F(MonteCarloReportChartPainterTest, ValuesThatOverflowGiveTheTitleAlone)
{
    // A mean beyond the largest double: no flight gives it. OpenRocket fails to print the report.
    HandMadeTrajectory run   = handMadeLandingAt(0.0, 10.0, 1.7e308);
    const Chart        chart = chartOf(chartsOf(run, {run, run, run}), Kind::HISTOGRAM);
    ASSERT_NE(chart.metric(), nullptr);
    ASSERT_FALSE(chart.metric()->hasChart());
    const Layout layout = layoutOf(chart);
    EXPECT_TRUE(layout.plot.isNull());
    EXPECT_EQ(layout.titles.size(), 1U);
    EXPECT_TRUE(layout.axisLabels.empty() && layout.tickLabels.empty() && layout.legend.empty());
    const std::vector<RecordedPaint> records = painted(chart);
    // The ground, then the title and the line of its bold.
    ASSERT_EQ(records.size(), 3U);
    EXPECT_EQ(records.at(1).text.toStdString(), chart.title());
}

/// Whether @p line is in the middle of the raster, within its paddings.
[[nodiscard]] bool isCentredTitle(const MonteCarloReportChartPainter::Label& line)
{
    return line.width <= kRaster.width() - 32.0 &&
           std::abs(line.start.x() + (line.width / 2.0) - (kRaster.width() / 2.0)) < 1e-9;
}

TEST_F(MonteCarloReportChartPainterTest, ALongTitleIsBrokenAtBlanks)
{
    const std::string name =
        "A simulation whose name is so long that no line of the chart, wide as "
        "it is, can hold the title that has it in";
    const Chart chart =
        chartOf(chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns(), name), Kind::LANDING);
    const Layout layout = layoutOf(chart);
    // Two lines of the title, one of the subtitle.
    ASSERT_EQ(layout.titles.size(), 3U);
    EXPECT_EQ(layout.titles.at(0).text.toStdString() + " " + layout.titles.at(1).text.toStdString(),
              chart.title());
    EXPECT_TRUE(std::ranges::all_of(layout.titles, isCentredTitle));
    EXPECT_GT(layout.plot.top(),
              layoutOf(chartOf(chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns()), Kind::LANDING))
                  .plot.top());

    // A word wider than a line is broken inside.
    const std::string word(300, 'W');
    const Layout      broken =
        layoutOf(chartOf(chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns(), word), Kind::LANDING));
    std::string all;
    for (const std::string& line : stringsOf(broken.titles))
    {
        all += line;
    }
    EXPECT_NE(all.find(word), std::string::npos);
}

TEST_F(MonteCarloReportChartPainterTest, ALegendTooWideHasMoreRows)
{
    const Chart chart = chartOf(chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns()), Kind::LANDING);
    const Layout wide = layoutOf(chart, {2000, 820});
    ASSERT_EQ(wide.legend.size(), 7U);
    EXPECT_TRUE(std::ranges::all_of(wide.legend, [&](const LegendEntry& entry) {
        return entry.centre.y() == wide.legend.front().centre.y();
    }));
    const Layout narrow = layoutOf(chart, {500, 820});
    ASSERT_EQ(narrow.legend.size(), 7U);
    EXPECT_GT(narrow.legend.back().centre.y(), narrow.legend.front().centre.y());
    EXPECT_LT(narrow.plot.bottom(), narrow.legend.front().centre.y());
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    // Every entry is within the paddings.
    EXPECT_TRUE(std::ranges::all_of(narrow.legend, [&](const LegendEntry& entry) {
        const QRectF rect = Gui::Test::chartLabelRect(entry.label, *fonts);
        return entry.centre.x() >= 16.0 && rect.right() <= 484.0 && rect.bottom() <= 804.0;
    }));
}

TEST_F(MonteCarloReportChartPainterTest, ABoxTooSmallForAPlotHasNone)
{
    const std::vector<Chart> charts = chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns());
    EXPECT_TRUE(std::ranges::all_of(charts, [](const Chart& chart) {
        return layoutOf(chart, {1400, 100}).plot.isNull() &&
               layoutOf(chart, {60, 820}).plot.isNull();
    }));
    // Painted all the same, and nothing at all where there is no box.
    EXPECT_TRUE(std::ranges::none_of(charts, [](const Chart& chart) {
        return painted(chart, QRectF(10, 10, 560, 20)).empty();
    }));
    EXPECT_TRUE(std::ranges::all_of(
        charts, [](const Chart& chart) { return painted(chart, QRectF(10, 10, 0, 0)).empty(); }));
}

/// Paints @p chart with @p painter, which has a pen and a clip of its own, and checks that it has
/// them afterwards.
void paintWithOwnState(QPainter& painter, const PdfFonts& fonts, const Chart& chart)
{
    const QRectF half(0, 0, 300, 300);
    painter.setPen(QPen(Qt::red, 3));
    painter.setClipRect(half);
    MonteCarloReportChartPainter(fonts).paint(painter, chart, kBox);
    EXPECT_TRUE(painter.worldTransform().isIdentity());
    EXPECT_EQ(painter.pen(), QPen(Qt::red, 3));
    EXPECT_EQ(painter.clipPath().boundingRect(), half);
    EXPECT_FALSE(painter.testRenderHint(QPainter::Antialiasing));
}

TEST_F(MonteCarloReportChartPainterTest, ThePainterKeepsItsState)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const Chart chart = chartOf(chartsOf(handMadeLandingAt(0.0, 50.0), threeRuns()), Kind::LANDING);
    const std::vector<RecordedPaint> records = Gui::Test::paintedOn(
        kA4, [&](QPainter& painter) { paintWithOwnState(painter, *fonts, chart); });
    // The caller's clip cuts the chart's.
    EXPECT_FALSE(records.empty());
    EXPECT_TRUE(areClippedTo(records, QRectF(0, 0, 300, 300)));
}

/// Paints a landing chart of @p count landings into a PDF, prints how large it is and how long it
/// took.
void measureLandings(int count)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    std::vector<HandMadeTrajectory> runs;
    runs.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index)
    {
        const double angle  = 2.399963 * index;
        const double radius = 100.0 * std::sqrt(static_cast<double>(index) / count);
        runs.push_back(
            handMadeLandingAt(radius * std::cos(angle), 80.0 + (radius * std::sin(angle))));
    }
    const Chart chart = chartOf(chartsOf(handMadeLandingAt(0.0, 80.0), runs), Kind::LANDING);
    const auto  start = std::chrono::steady_clock::now();
    Result<std::unique_ptr<PdfDocument>> document =
        PdfDocument::create(paperPageSize(PaperSize::A4), QStringLiteral("Landings"));
    ASSERT_TRUE(document.has_value());
    ASSERT_TRUE((*document)->beginPage().has_value());
    MonteCarloReportChartPainter(*fonts).paint((*document)->painter(), chart, kBox);
    const Result<std::vector<std::byte>> pdf = (*document)->finish();
    const auto taken = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start);
    ASSERT_TRUE(pdf.has_value());
    std::cout << std::format("{} landings: {} bytes, {} ms\n", count, pdf->size(), taken.count());
}

// A measurement by hand: the size of a landing chart of many landings as vectors, and the time
// it takes, printed.
TEST_F(MonteCarloReportChartPainterTest, DISABLED_ALandingChartOf100000PointsAsAPdf)
{
    for (const int count : {1000, 10000, 100000})
    {
        measureLandings(count);
    }
}

}  // namespace

}  // namespace QtRocket::Gui
