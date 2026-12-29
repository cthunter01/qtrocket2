// The painter of the printed pages' drawing calls (print/PrintItemPainter) on a recording device:
// java.awt.BasicStroke as a QPen, the winding rules, the places of the aligned and turned texts,
// the fixed texts, and what leaves no mark. The drawings of OpenRocket's templates are in
// print_item_paint_golden_tests.cpp.

#include "QtRocket/gui/print/PrintItemPainter.h"

#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/gui/figure/RocketFigurePainter.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PaintedItems.h"

namespace QtRocket::Gui
{

namespace
{

using PrintItemPainterTest = Gui::Test::GuiTest;
using Cap                  = PrintStroke::Cap;
using Join                 = PrintStroke::Join;
using HorizontalAlignment  = PrintItem::HorizontalAlignment;
using VerticalAlignment    = PrintItem::VerticalAlignment;
using Gui::Test::kPaintedTolerance;
using Gui::Test::PaintedText;
using Gui::Test::RecordedPaint;
using Gui::Test::RecordingPaintDevice;

constexpr QSizeF kPage(612, 792);
constexpr double kPi       = std::numbers::pi;
constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// The fonts, or null after a failure.
[[nodiscard]] const PdfFonts* pdfFonts()
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return nullptr;
    }
    return &*fonts;
}

/// The records of @p items on a page, each text in one.
[[nodiscard]] std::vector<RecordedPaint> painted(std::span<const PrintItem> items)
{
    const PdfFonts* const fonts = pdfFonts();
    if (fonts == nullptr)
    {
        return {};
    }
    return Gui::Test::paintedOn(
        kPage, [&](QPainter& painter) { PrintItemPainter(*fonts).paint(painter, items); });
}

[[nodiscard]] std::vector<RecordedPaint> painted(const PrintItem& item)
{
    return painted(std::span(&item, 1));
}

/// The only record of @p item, or an empty one after a failure.
[[nodiscard]] RecordedPaint paintedRecord(const PrintItem& item)
{
    const std::vector<RecordedPaint> records = painted(item);
    if (records.size() != 1)
    {
        ADD_FAILURE() << records.size() << " records of " << ::testing::PrintToString(item);
        return {};
    }
    return records.front();
}

/// The text of @p item on the page, or an empty one after a failure.
[[nodiscard]] PaintedText paintedText(const PrintItem& item)
{
    const std::optional<PaintedText> text = Gui::Test::paintedTextOf(painted(item));
    if (!text.has_value())
    {
        ADD_FAILURE() << "no text of " << ::testing::PrintToString(item);
    }
    return text.value_or(PaintedText{});
}

/// A corner: (10, 10), (50, 10), (50, 40).
[[nodiscard]] FigurePath corner()
{
    FigurePath path;
    path.moveTo(10, 10);
    path.lineTo(50, 10);
    path.lineTo(50, 40);
    return path;
}

/// The pen the corner is stroked with by @p stroke.
[[nodiscard]] QPen paintedPen(const PrintStroke& stroke)
{
    return paintedRecord(PrintItem::stroke(corner(), stroke, Color::black())).pen;
}

TEST_F(PrintItemPainterTest, DrawsStrokesFillsAndTexts)
{
    EXPECT_TRUE(PrintItemPainter::draws(PrintItem::Kind::STROKE));
    EXPECT_TRUE(PrintItemPainter::draws(PrintItem::Kind::FILL));
    EXPECT_TRUE(PrintItemPainter::draws(PrintItem::Kind::TEXT));
    EXPECT_FALSE(PrintItemPainter::draws(PrintItem::Kind::FIGURE));
    EXPECT_FALSE(PrintItemPainter::draws(PrintItem::Kind::CHART));
    EXPECT_FALSE(PrintItemPainter::draws(PrintItem::Kind::ICON));
}

TEST_F(PrintItemPainterTest, AStrokeIsItsPathWithItsPen)
{
    const PrintItem     item   = PrintItem::stroke(corner(), PrintStroke::thin(), Color(1, 2, 3));
    const RecordedPaint record = paintedRecord(item);
    EXPECT_EQ(record.kind, RecordedPaint::Kind::PATH);
    EXPECT_EQ(record.brush.style(), Qt::NoBrush);
    EXPECT_TRUE(record.antialiased);
    EXPECT_EQ(record.pen.color(), QColor(1, 2, 3));
    EXPECT_EQ(record.pen.style(), Qt::SolidLine);
    EXPECT_EQ(record.pen.widthF(), 1.0);
    EXPECT_FALSE(record.pen.isCosmetic());
    EXPECT_EQ(Gui::Test::paintedPathDifference(record, corner()), "");
    EXPECT_EQ(record.devicePath().controlPointRect(), QRectF(10, 10, 40, 30));
}

TEST_F(PrintItemPainterTest, ThePenHasJavasCapsJoinsAndMiterLimit)
{
    const std::array caps{std::pair{Cap::BUTT, Qt::FlatCap}, std::pair{Cap::ROUND, Qt::RoundCap},
                          std::pair{Cap::SQUARE, Qt::SquareCap}};
    for (const auto& [cap, expected] : caps)
    {
        EXPECT_EQ(paintedPen(PrintStroke(1.0F, cap, Join::MITER)).capStyle(), expected);
    }
    // Java bevels a corner beyond the miter limit, as SVG does; Qt::MiterJoin cuts its tip.
    const std::array joins{std::pair{Join::MITER, Qt::SvgMiterJoin},
                           std::pair{Join::ROUND, Qt::RoundJoin},
                           std::pair{Join::BEVEL, Qt::BevelJoin}};
    for (const auto& [join, expected] : joins)
    {
        EXPECT_EQ(paintedPen(PrintStroke(1.0F, Cap::BUTT, join)).joinStyle(), expected);
    }
    EXPECT_EQ(paintedPen(PrintStroke::thin()).miterLimit(), 10.0);
    EXPECT_EQ(paintedPen(PrintStroke(1.0F, Cap::BUTT, Join::MITER, 2.5F)).miterLimit(), 2.5);
}

/// Expects @p stroke's dashes to be @p pattern (in widths of the pen), from @p offset on.
void expectDashes(const PrintStroke& stroke, const QList<qreal>& pattern, double offset = 0.0)
{
    const QPen pen = paintedPen(stroke);
    EXPECT_EQ(pen.style(), Qt::CustomDashLine);
    ASSERT_EQ(pen.dashPattern().size(), pattern.size());
    for (qsizetype index = 0; index < pattern.size(); ++index)
    {
        EXPECT_DOUBLE_EQ(pen.dashPattern().at(index), pattern.at(index)) << index;
    }
    EXPECT_DOUBLE_EQ(pen.dashOffset(), offset);
}

/// A stroke @p width wide with @p dashes from @p phase on, with butt caps and miter joins.
[[nodiscard]] PrintStroke dashed(float width, std::vector<float> dashes, float phase = 0.0F)
{
    return {width, Cap::BUTT, Join::MITER, 10.0F, std::move(dashes), phase};
}

TEST_F(PrintItemPainterTest, TheDashesAreMeasuredInWidthsOfThePen)
{
    expectDashes(dashed(1.0F, {10.0F, 10.0F}), {10, 10});
    constexpr auto kWidth = static_cast<double>(0.7F);
    expectDashes(dashed(0.7F, {4.0F, 6.0F}), {4 / kWidth, 6 / kWidth});
    expectDashes(dashed(2.0F, {4.0F, 6.0F}, 3.0F), {2, 3}, 1.5);
    // An odd array: Java goes on with the dashes as gaps.
    expectDashes(dashed(1.0F, {4.0F}), {4, 4});
    expectDashes(dashed(0.5F, {1.0F, 2.0F, 3.0F}, 1.0F), {2, 4, 6, 2, 4, 6}, 2.0);
}

TEST_F(PrintItemPainterTest, TheWidth0IsTheThinnestLine)
{
    const QPen solid = paintedPen(PrintStroke(0.0F));
    EXPECT_EQ(solid.widthF(), 0.0);
    EXPECT_EQ(solid.style(), Qt::SolidLine);
    // Qt takes the width as 1 for the dashes.
    expectDashes(dashed(0.0F, {4.0F, 6.0F}, 3.0F), {4, 6}, 3.0);
    EXPECT_EQ(paintedPen(dashed(0.0F, {4.0F})).widthF(), 0.0);
}

/// Two squares in one path, the inner one in the same direction, of @p rule.
[[nodiscard]] FigurePath nestedSquares(WindingRule rule)
{
    FigurePath path(FigurePath::Precision::DOUBLE, rule);
    for (const double inset : {0.0, 10.0})
    {
        path.moveTo(inset, inset);
        path.lineTo(40 - inset, inset);
        path.lineTo(40 - inset, 40 - inset);
        path.lineTo(inset, 40 - inset);
        path.closePath();
    }
    return path;
}

TEST_F(PrintItemPainterTest, AFillGoesByThePathsWindingRule)
{
    const RecordedPaint nonZero =
        paintedRecord(PrintItem::fill(nestedSquares(WindingRule::NON_ZERO), Color(192, 192, 192)));
    EXPECT_EQ(nonZero.kind, RecordedPaint::Kind::PATH);
    EXPECT_EQ(nonZero.pen.style(), Qt::NoPen);
    EXPECT_EQ(nonZero.brush.style(), Qt::SolidPattern);
    EXPECT_EQ(nonZero.brush.color(), QColor(192, 192, 192));
    EXPECT_TRUE(nonZero.antialiased);
    EXPECT_EQ(nonZero.path.fillRule(), Qt::WindingFill);
    EXPECT_TRUE(nonZero.path.contains(QPointF(20, 20)));

    const RecordedPaint evenOdd =
        paintedRecord(PrintItem::fill(nestedSquares(WindingRule::EVEN_ODD), Color::black()));
    EXPECT_EQ(evenOdd.path.fillRule(), Qt::OddEvenFill);
    EXPECT_FALSE(evenOdd.path.contains(QPointF(20, 20)));
    EXPECT_TRUE(evenOdd.path.contains(QPointF(5, 5)));
}

TEST_F(PrintItemPainterTest, ColoursKeepTheirAlpha)
{
    const Color  color(10, 20, 30, 40);
    const QColor expected(10, 20, 30, 40);
    EXPECT_EQ(paintedRecord(PrintItem::stroke(corner(), PrintStroke::thin(), color)).pen.color(),
              expected);
    EXPECT_EQ(paintedRecord(PrintItem::fill(corner(), color)).brush.color(), expected);
    EXPECT_EQ(paintedRecord(PrintItem::verbatimText("a", {10, 10}, 12.0F, color)).pen.color(),
              expected);
}

TEST_F(PrintItemPainterTest, EverySegmentIsDrawn)
{
    FigurePath path(FigurePath::Precision::DOUBLE, WindingRule::NON_ZERO);
    path.moveTo(0, 0);
    path.lineTo(10, 0);
    path.quadTo(20, 0, 20, 10);
    path.curveTo(20, 20, 10, 20, 5, 15);
    path.closePath();
    path.moveTo(30, 30);
    path.lineTo(40, 40);
    const QPainterPath qtPath = PrintItemPainter::pathOf(path);
    ASSERT_EQ(qtPath.elementCount(), 11);
    EXPECT_EQ(qtPath.elementAt(2).type, QPainterPath::CurveToElement);
    EXPECT_EQ(qtPath.elementAt(5).type, QPainterPath::CurveToElement);
    EXPECT_EQ(QPointF(qtPath.elementAt(8)), QPointF(0, 0));
    EXPECT_EQ(qtPath.elementAt(9).type, QPainterPath::MoveToElement);
    EXPECT_EQ(QPointF(qtPath.elementAt(10)), QPointF(40, 40));
    EXPECT_EQ(
        Gui::Test::paintedPathDifference(
            paintedRecord(PrintItem::stroke(path, PrintStroke::thin(), Color::black())), path),
        "");
}

/// A line from (0, 0) to (@p x, 10).
[[nodiscard]] FigurePath lineTo(double x)
{
    FigurePath path;
    path.moveTo(0, 0);
    path.lineTo(x, 10);
    return path;
}

TEST_F(PrintItemPainterTest, APathQtMustNotSeeDrawsNothing)
{
    // Qt would warn, which fails a test.
    for (const double x :
         {kNaN, kInfinity, -kInfinity, 2 * RocketFigurePainter::kMaxDeviceCoordinate})
    {
        EXPECT_TRUE(PrintItemPainter::pathOf(lineTo(x)).isEmpty()) << x;
        EXPECT_TRUE(
            painted(PrintItem::stroke(lineTo(x), PrintStroke::thin(), Color::black())).empty())
            << x;
        EXPECT_TRUE(painted(PrintItem::fill(lineTo(x), Color::black())).empty()) << x;
    }
    EXPECT_FALSE(PrintItemPainter::pathOf(lineTo(1000)).isEmpty());
}

TEST_F(PrintItemPainterTest, AStrokeWithoutALengthLeavesNoMark)
{
    FigurePath point;
    point.moveTo(10, 10);
    point.lineTo(10, 10);
    EXPECT_TRUE(painted(PrintItem::stroke(point, PrintStroke::thin(), Color::black())).empty());
    point.closePath();
    EXPECT_TRUE(painted(PrintItem::stroke(point, PrintStroke::thin(), Color::black())).empty());
    EXPECT_TRUE(
        painted(PrintItem::stroke(FigurePath(), PrintStroke::thin(), Color::black())).empty());
}

TEST_F(PrintItemPainterTest, ATextIsInTheFaceOfItsFont)
{
    const PaintedText name =
        paintedText(PrintItem::verbatimText("Fins", {30, 40}, 12, Color(1, 2, 3)));
    EXPECT_EQ(name.string, QStringLiteral("Fins"));
    EXPECT_EQ(name.face, PdfFonts::Face::SANS);
    EXPECT_FALSE(name.bold);
    EXPECT_NEAR(name.size, 12, kPaintedTolerance);

    const PrintItem heading =
        PrintItem::reportText("Motors", {36, 50}, 9, true, Color::black(), 40);
    const PaintedText text = paintedText(heading);
    EXPECT_EQ(text.string, QStringLiteral("Motors"));
    EXPECT_EQ(text.face, PdfFonts::Face::SERIF);
    EXPECT_TRUE(text.bold);
    EXPECT_NEAR(text.boldStrokeWidth, 0.3, kPaintedTolerance);
    EXPECT_NEAR(text.size, 9, kPaintedTolerance);
    EXPECT_NEAR(text.start.x(), 36, kPaintedTolerance);
    EXPECT_NEAR(text.start.y(), 50, kPaintedTolerance);
}

/// The text "Front" at (150, 1000) with the alignments @p horizontal and @p vertical, turned by
/// @p rotation.
[[nodiscard]] PrintItem front(HorizontalAlignment horizontal, VerticalAlignment vertical,
                              double rotation = 0.0)
{
    return PrintItem::text(PrintItem::Text::FIN_MARKING_GUIDE_FRONT, {150, 1000}, 12.0F,
                           Color::black())
        .aligned(horizontal, vertical)
        .rotated(rotation);
}

/// Expects the text of @p item to start at @p start, turned as the item.
void expectStart(const PrintItem& item, QPointF start)
{
    const PaintedText text = paintedText(item);
    EXPECT_NEAR(text.start.x(), start.x(), kPaintedTolerance);
    EXPECT_NEAR(text.start.y(), start.y(), kPaintedTolerance);
    EXPECT_NEAR(text.rotation, item.rotation(), kPaintedTolerance);
}

/// How wide "Front" is at 12 points as Java's FontMetrics would say it, an int.
[[nodiscard]] double frontWidth()
{
    const PdfFonts* const fonts = pdfFonts();
    if (fonts == nullptr)
    {
        return kNaN;
    }
    return std::round(static_cast<double>(fonts->textWidth(PdfFonts::Face::SANS, "Front", 12.0F)));
}

/// Half the height of a line of 12 points as Java's FontMetrics would say it, an int.
[[nodiscard]] double halfLine()
{
    const PdfFonts* const fonts = pdfFonts();
    if (fonts == nullptr)
    {
        return kNaN;
    }
    const double ascent  = fonts->ascent(PdfFonts::Face::SANS);
    const double descent = fonts->descent(PdfFonts::Face::SANS);
    const double half    = std::floor((std::ceil(ascent * 12) + std::ceil(descent * 12)) / 2);
    if (std::abs(ascent - 0.928) < 0.01 && std::abs(descent - 0.236) < 0.01)
    {
        // Where Qt reads the ascent and the descent as it does on Linux: 12 up and 3 down.
        EXPECT_EQ(half, 7);
    }
    return half;
}

TEST_F(PrintItemPainterTest, ATextIsAlignedByTheFontsMetrics)
{
    const double width = frontWidth();
    const double half  = halfLine();
    // As java.awt.Graphics2D draws the fin marking guide's "Front" in its own font: about 30 wide.
    EXPECT_GT(width, 20);
    EXPECT_LT(width, 45);
    expectStart(front(HorizontalAlignment::LEFT, VerticalAlignment::BASELINE), {150, 1000});
    expectStart(front(HorizontalAlignment::RIGHT, VerticalAlignment::BASELINE),
                {150 - width, 1000});
    expectStart(front(HorizontalAlignment::LEFT, VerticalAlignment::HALF_LINE_BELOW),
                {150, 1000 + half});
    expectStart(front(HorizontalAlignment::RIGHT, VerticalAlignment::HALF_LINE_BELOW),
                {150 - width, 1000 + half});
}

TEST_F(PrintItemPainterTest, TheAlignmentTurnsWithTheText)
{
    const double width = frontWidth();
    const double half  = halfLine();
    // Turned by 90 degrees clockwise, left is up and below is left.
    expectStart(front(HorizontalAlignment::LEFT, VerticalAlignment::BASELINE, kPi / 2),
                {150, 1000});
    expectStart(front(HorizontalAlignment::RIGHT, VerticalAlignment::BASELINE, kPi / 2),
                {150, 1000 - width});
    expectStart(front(HorizontalAlignment::LEFT, VerticalAlignment::HALF_LINE_BELOW, kPi / 2),
                {150 - half, 1000});
    expectStart(front(HorizontalAlignment::RIGHT, VerticalAlignment::HALF_LINE_BELOW, kPi / 2),
                {150 - half, 1000 - width});
}

TEST_F(PrintItemPainterTest, AnAlignedReportTextGoesByItsOwnFont)
{
    // No report has one: the layout places its texts itself.
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    const PrintItem item = PrintItem::reportText("Motors", {200, 50}, 9, false, Color::black(), 40)
                               .aligned(HorizontalAlignment::RIGHT, VerticalAlignment::BASELINE);
    expectStart(item, {200 - std::round(static_cast<double>(
                                 fonts->textWidth(PdfFonts::Face::SERIF, "Motors", 9.0F))),
                       50});
}

/// What the fixed text @p text shows.
[[nodiscard]] QString fixedText(PrintItem::Text text)
{
    return PrintItemPainter::textOf(PrintItem::text(text, {0, 0}, 12.0F, Color::black()));
}

TEST_F(PrintItemPainterTest, TheFixedTextsAreOpenRockets)
{
    EXPECT_EQ(fixedText(PrintItem::Text::FIN_MARKING_GUIDE_FRONT), QStringLiteral("Front"));
    EXPECT_EQ(fixedText(PrintItem::Text::RULE_IN_CM), QStringLiteral("in  cm"));
    EXPECT_EQ(fixedText(PrintItem::Text::RULE_CM), QStringLiteral("cm"));
    EXPECT_EQ(fixedText(PrintItem::Text::RULE_IN), QStringLiteral("in"));
    // A component's name, as it is; nothing for what is no text.
    EXPECT_EQ(PrintItemPainter::textOf(
                  PrintItem::verbatimText("Fl\u00fcgel", {0, 0}, 12.0F, Color::black())),
              QStringLiteral("Fl\u00fcgel"));
    EXPECT_EQ(PrintItemPainter::textOf(PrintItem::fill(corner(), Color::black())), QString());
}

TEST_F(PrintItemPainterTest, APictureIsNotItsBusiness)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    const PrintItemPainter painter(*fonts);
    RecordingPaintDevice   device(QSize(100, 100));
    QPainter               qpainter(&device);
    const Rectangle2D      bounds{.x = 1, .y = 2, .width = 3, .height = 4};
    EXPECT_THROW(painter.paint(qpainter, PrintItem::box(PrintItem::Kind::FIGURE, bounds, 0)),
                 BugError);
    EXPECT_THROW(painter.paint(qpainter, PrintItem::box(PrintItem::Kind::CHART, bounds, 0)),
                 BugError);
    EXPECT_THROW(painter.paint(qpainter, PrintItem::icon(bounds, ComponentKind::BODY_TUBE)),
                 BugError);
    qpainter.end();
    EXPECT_TRUE(device.records().empty());
}

TEST_F(PrintItemPainterTest, ItemsAreDrawnInOrderInPoints)
{
    const std::vector<PrintItem> items{
        PrintItem::fill(corner(), Color(200, 200, 200)),
        PrintItem::stroke(corner(), dashed(0.7F, {4.0F, 6.0F}), Color::black()),
        PrintItem::reportText("Motors", {36, 50}, 9, true, Color::black(), 40),
        front(HorizontalAlignment::RIGHT, VerticalAlignment::HALF_LINE_BELOW, -0.05),
    };
    const std::vector<RecordedPaint> records = painted(items);
    // The bold text is two.
    EXPECT_EQ(records.size(), 5U);
    EXPECT_EQ(Gui::Test::paintedItemsDifference(records, items), "");
}

TEST_F(PrintItemPainterTest, OnAPdfsPageTheLinesAreInPointsToo)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    RecordingPaintDevice device(QSize(100, 100));
    QPainter             painter(&device);
    const QTransform     points = QTransform::fromScale(1200.0 / 72, 1200.0 / 72);
    painter.setWorldTransform(points);
    painter.setPen(QColor(1, 2, 3));
    painter.setBrush(QColor(4, 5, 6));
    PrintItemPainter(*fonts).paint(
        painter, PrintItem::stroke(corner(), dashed(0.7F, {4.0F, 6.0F}), Color::black()));
    // The painter is as it was.
    EXPECT_EQ(painter.worldTransform(), points);
    EXPECT_EQ(painter.pen().color(), QColor(1, 2, 3));
    EXPECT_EQ(painter.brush().color(), QColor(4, 5, 6));
    EXPECT_FALSE(painter.testRenderHint(QPainter::Antialiasing));
    painter.end();

    ASSERT_EQ(device.records().size(), 1U);
    const RecordedPaint& record = device.records().front();
    EXPECT_EQ(record.transform, points);
    EXPECT_FALSE(record.pen.isCosmetic());
    const double width = record.pen.widthF() * record.transform.m11();
    EXPECT_NEAR(width, 0.7 * 1200 / 72, kPaintedTolerance);
    EXPECT_NEAR(record.pen.dashPattern().front() * width, 4.0 * 1200 / 72, kPaintedTolerance);
    EXPECT_EQ(record.devicePath().controlPointRect(), points.mapRect(QRectF(10, 10, 40, 30)));
}

}  // namespace

}  // namespace QtRocket::Gui
