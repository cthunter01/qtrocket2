// Tests of figure/HorizontalCaliperLine.h: what the horizontal caliper line paints (no pixels: the
// records of a RecordingPaintDevice, every text position from the font's own metrics), its hit
// bounds, its drag label's bounds and its colours. The first two tests port
// HorizontalCaliperLineTest (swing/src/test/java/info/openrocket/swing/gui/figureelements/
// HorizontalCaliperLineTest.java), both of its methods.

#include "QtRocket/gui/figure/HorizontalCaliperLine.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include <QColor>
#include <QFont>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "FigureElementTestSupport.h"
#include "GuiTestSupport.h"
#include "QtRocket/util/BugError.h"
#include "RecordingPaintDevice.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using HorizontalCaliperLineTest = Test::GuiTest;
using Test::boundsOrEmpty;
using Test::javaStringBounds;
using Test::kTextPositionTolerance;
using Test::onlyRecord;
using Test::paintFigureElement;
using Test::pathPoints;
using Test::pointsNear;
using Test::RecordedPaint;
using Test::RecordingPaintDevice;
using Test::rectanglesNear;
using Test::ScopedApplicationPalette;
using Test::SortedPaint;
using Test::sortPaint;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The visible rectangle of the probe's figure (1000 x 700), and the viewport of
/// HorizontalCaliperLineTest.dragTooltipStaysInsideLeftEdgeOfViewport.
const QRect kVisible(0, 0, 1000, 700);
const QRect kViewport(75, 0, 250, 400);

/// The caliper colour and the handle's fill of the light theme (UITheme.java:519).
const QColor kLightCaliper(210, 31, 0);
const QColor kLightHandle(255, 81, 50);

/// What @p line paints in @p visible, the world transform the identity (positions in pixels).
[[nodiscard]] SortedPaint paintHorizontalLine(HorizontalCaliperLine& line, const QRect& visible)
{
    return sortPaint(paintFigureElement(line, QTransform(), visible));
}

// Port of HorizontalCaliperLineTest.handleTracksLeftEdgeOfShiftedViewport.
TEST_F(HorizontalCaliperLineTest, HandleTracksLeftEdgeOfShiftedViewport)
{
    const HorizontalCaliperLine line(200.0);
    const QTransform            transform;
    const QRect                 initialViewport(0, 0, 800, 600);
    const QRect                 shiftedViewport(125, 0, 800, 600);

    const QRectF initialBounds = boundsOrEmpty(line.handleBounds(transform, initialViewport));
    const QRectF shiftedBounds = boundsOrEmpty(line.handleBounds(transform, shiftedViewport));

    // The handle must remain anchored to the viewport's left edge
    EXPECT_EQ(static_cast<double>(shiftedViewport.x() - initialViewport.x()),
              shiftedBounds.x() - initialBounds.x());
    // Horizontal scrolling must not change the handle's Y position
    EXPECT_EQ(initialBounds.y(), shiftedBounds.y());
}

// Port of HorizontalCaliperLineTest.dragTooltipStaysInsideLeftEdgeOfViewport: the bounds measured
// in the UI font on a device like Java's image.
TEST_F(HorizontalCaliperLineTest, DragTooltipStaysInsideLeftEdgeOfViewport)
{
    HorizontalCaliperLine line(100.0);
    line.setDragPositionLabel(QStringLiteral("454 in"));
    const QRect                viewport(75, 0, 250, 400);
    const RecordingPaintDevice image(QSize(400, 400));
    const QRectF bounds = line.dragTooltipBounds(QFont(), &image, viewport.x() + 10, 100, viewport);

    // The tooltip must not extend beyond the viewport's left edge
    EXPECT_GE(bounds.left(), viewport.x());
    // The tooltip must not extend beyond the viewport's right edge
    EXPECT_LE(bounds.x() + bounds.width(), viewport.x() + viewport.width());
}

TEST_F(HorizontalCaliperLineTest, StartsWithJavasState)
{
    const HorizontalCaliperLine line(-0.05);
    EXPECT_EQ(line.y(), -0.05);
    EXPECT_EQ(line.dotsPerInch(), 96.0);
    EXPECT_FALSE(line.isHovered());
    EXPECT_FALSE(line.isIndicatorHovered());
    EXPECT_FALSE(line.isSnapMode());
    EXPECT_TRUE(line.handleLabel().isEmpty());
    EXPECT_EQ(line.siblingLine(), nullptr);
    EXPECT_FALSE(line.dragPositionLabel().has_value());
    EXPECT_EQ(HorizontalCaliperLine::clickHint(), QStringLiteral("click"));
    EXPECT_THROW(HorizontalCaliperLine(0, 0), BugError);
}

TEST_F(HorizontalCaliperLineTest, PaintsTheLineAcrossTheVisibleWidth)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    HorizontalCaliperLine          line(200);
    const RecordedPaint            drawn = onlyRecord(paintHorizontalLine(line, kViewport).lines);
    EXPECT_EQ(QPointF(drawn.path.elementAt(0)), QPointF(75, 200));
    EXPECT_EQ(QPointF(drawn.path.elementAt(1)), QPointF(325, 200));
    EXPECT_EQ(drawn.pen.widthF(), 2.0);
    EXPECT_EQ(drawn.pen.capStyle(), Qt::RoundCap);
    EXPECT_EQ(drawn.pen.color(), kLightCaliper);
    line.setHovered(true);
    line.setSnapMode(true);
    const RecordedPaint hovered = onlyRecord(paintHorizontalLine(line, kViewport).lines);
    EXPECT_EQ(hovered.pen.widthF(), 4.0);
    EXPECT_EQ(hovered.pen.color(), QColor(210, 31, 0, 128));
}

TEST_F(HorizontalCaliperLineTest, DrawsTheDiamondWithItsLeftTipAtTheVisibleLeftEdge)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    HorizontalCaliperLine          line(200);
    line.setHandleLabel(QStringLiteral("1"));
    const SortedPaint   paint   = paintHorizontalLine(line, kViewport);
    const RecordedPaint diamond = onlyRecord(paint.fills);

    // The left tip, the top point, the right tip, the bottom point, closed.
    const std::vector<QPointF> expected{QPointF(75, 200), QPointF(97, 186), QPointF(119, 200),
                                        QPointF(97, 214), QPointF(75, 200)};
    EXPECT_EQ(pathPoints(diamond.devicePath()), expected);
    EXPECT_EQ(diamond.brush.color(), kLightHandle);
    const RecordedPaint border = onlyRecord(paint.strokes);
    EXPECT_EQ(border.pen.widthF(), 2.0);
    EXPECT_EQ(border.pen.color(), QColor(255, 255, 255, 180));

    const RecordedPaint label = onlyRecord(paint.texts);
    EXPECT_EQ(label.text, QStringLiteral("1"));
    EXPECT_TRUE(label.font.bold());
    EXPECT_EQ(label.font.pixelSize(), 16);
    EXPECT_EQ(label.pen.color(), QColor(Qt::white));
    const QSizeF bounds = javaStringBounds(label.font, label.text);
    EXPECT_TRUE(pointsNear(label.position,
                           QPointF(97 - (bounds.width() / 2), 200 + (bounds.height() / 4)),
                           kTextPositionTolerance));
}

TEST_F(HorizontalCaliperLineTest, PaintsInTheDarkThemesColoursOnADarkPalette)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::dark());
    HorizontalCaliperLine          line(200);
    line.setSnapMode(true);
    const SortedPaint paint = paintHorizontalLine(line, kVisible);
    EXPECT_EQ(onlyRecord(paint.lines).pen.color(), QColor(255, 150, 30, 128));
    EXPECT_EQ(onlyRecord(paint.fills).brush.color(), QColor(255, 200, 80, 128));
    EXPECT_EQ(onlyRecord(paint.strokes).pen.color(), QColor(0, 0, 0, 90));
}

TEST_F(HorizontalCaliperLineTest, PaintsTheDragLabelInItsBoundsBelowTheHandle)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    HorizontalCaliperLine          line(200);
    line.setDragPositionLabel(QStringLiteral("454 in"));
    const SortedPaint paint = paintHorizontalLine(line, kViewport);
    ASSERT_EQ(paint.fills.size(), 2U);
    ASSERT_EQ(paint.strokes.size(), 2U);

    // Centred on the diamond (x 97), 5 pixels below its bottom point (214), moved right to keep
    // 2 pixels inside the viewport's left edge.
    const RecordedPaint text = onlyRecord(paint.texts);
    EXPECT_EQ(text.text, QStringLiteral("454 in"));
    EXPECT_FALSE(text.font.bold());
    EXPECT_EQ(text.font.pixelSize(), 19);
    EXPECT_EQ(text.pen.color(), QColor(Qt::white));
    const QSizeF bounds = javaStringBounds(text.font, text.text);
    const double width  = bounds.width() + 8;
    const QRectF expected(std::max(77.0, 97 - (width / 2)), 219, width, bounds.height() + 4);
    EXPECT_TRUE(rectanglesNear(line.dragTooltipBounds(QFont(), nullptr, 97, 214, kViewport),
                               expected, 1e-6));
    const RecordedPaint& box = paint.fills.at(1);
    EXPECT_TRUE(rectanglesNear(box.devicePath().boundingRect(), expected, 1e-6));
    EXPECT_EQ(box.brush.color(), kLightHandle);
    EXPECT_EQ(paint.strokes.at(1).pen.widthF(), 1.0);
    EXPECT_EQ(paint.strokes.at(1).pen.color(), QColor(255, 255, 255, 120));
    EXPECT_TRUE(pointsNear(text.position, QPointF(expected.x() + 4, 219 + (0.8 * bounds.height())),
                           kTextPositionTolerance));
}

TEST_F(HorizontalCaliperLineTest, KeepsTheDragLabelInsideBothEdgesTheLeftFirst)
{
    HorizontalCaliperLine line(200);
    line.setDragPositionLabel(QStringLiteral("10 cm"));
    const QRectF box = line.dragTooltipBounds(QFont(), nullptr, 500, 214, kViewport);
    // Past the right edge: moved left to end 2 pixels inside it.
    EXPECT_NEAR(box.x() + box.width(), 323, 1e-9);
    // A view narrower than the label: 2 pixels inside its left edge.
    const QRect narrow(75, 0, 10, 400);
    EXPECT_NEAR(line.dragTooltipBounds(QFont(), nullptr, 500, 214, narrow).x(), 77, 1e-9);
    // Room on both sides: centred.
    const QRectF centred = line.dragTooltipBounds(QFont(), nullptr, 200, 214, kViewport);
    EXPECT_NEAR(centred.x() + (centred.width() / 2), 200, 1e-9);
}

TEST_F(HorizontalCaliperLineTest, PointsToALineAboveTheViewFromTheTopEdge)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    HorizontalCaliperLine          line(-100);
    line.setHandleLabel(QStringLiteral("1"));
    const SortedPaint paint = paintHorizontalLine(line, kVisible);
    // The diamond (out of view), then the arrow: its tip at the edge, mid width, 20 pixels.
    ASSERT_EQ(paint.fills.size(), 2U);
    const std::vector<QPointF> expected{QPointF(500, 0), QPointF(490, 20), QPointF(510, 20),
                                        QPointF(500, 0)};
    EXPECT_EQ(pathPoints(paint.fills.at(1).devicePath()), expected);
    EXPECT_EQ(paint.fills.at(1).brush.color(), kLightCaliper);

    // The indicator's label 20 + 8 pixels and its height below the edge, the hint under it.
    ASSERT_EQ(paint.texts.size(), 3U);
    const RecordedPaint& label       = paint.texts.at(1);
    const RecordedPaint& hint        = paint.texts.at(2);
    const QSizeF         labelBounds = javaStringBounds(label.font, label.text);
    const QSizeF         hintBounds  = javaStringBounds(hint.font, hint.text);
    EXPECT_TRUE(pointsNear(label.position,
                           QPointF(500 - (labelBounds.width() / 2), 28 + labelBounds.height()),
                           kTextPositionTolerance));
    EXPECT_EQ(hint.text, QStringLiteral("click"));
    EXPECT_EQ(hint.pen.color(), QColor(210, 31, 0, 180));
    EXPECT_TRUE(pointsNear(hint.position,
                           QPointF(500 - (hintBounds.width() / 2),
                                   28 + hintBounds.height() + labelBounds.height() + 2),
                           kTextPositionTolerance));
}

TEST_F(HorizontalCaliperLineTest, PointsToALineBelowTheViewFromTheBottomEdge)
{
    HorizontalCaliperLine line(800);
    line.setHandleLabel(QStringLiteral("2"));
    const SortedPaint paint = paintHorizontalLine(line, kVisible);
    ASSERT_EQ(paint.fills.size(), 2U);
    const std::vector<QPointF> expected{QPointF(500, 700), QPointF(490, 680), QPointF(510, 680),
                                        QPointF(500, 700)};
    EXPECT_EQ(pathPoints(paint.fills.at(1).devicePath()), expected);
    ASSERT_EQ(paint.texts.size(), 3U);
    const RecordedPaint& label       = paint.texts.at(1);
    const QSizeF         labelBounds = javaStringBounds(label.font, label.text);
    EXPECT_NEAR(label.position.y(), 672, 1e-9);
    EXPECT_NEAR(paint.texts.at(2).position.y(), 672 - labelBounds.height() - 2, 1e-9);
}

TEST_F(HorizontalCaliperLineTest, MeasuresTheIndicatorAsJavaDoes)
{
    HorizontalCaliperLine line(-100);
    line.setHandleLabel(QStringLiteral("1"));
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(-100, kVisible, kNaN)),
                               QRectF(450, 0, 100, 58)));
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(800, kVisible, kNaN)),
                               QRectF(450, 642, 100, 58)));
    EXPECT_FALSE(line.indicatorBounds(-5, kVisible, kNaN).has_value());
    EXPECT_FALSE(line.indicatorBounds(705, kVisible, kNaN).has_value());
    line.setHandleLabel(QString());
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(-100, kVisible, kNaN)),
                               QRectF(480, 0, 40, 28)));
}

TEST_F(HorizontalCaliperLineTest, StacksTwoIndicatorsOffTheSameEdge)
{
    HorizontalCaliperLine first(-100);
    HorizontalCaliperLine second(-200);
    first.setHandleLabel(QStringLiteral("1"));
    second.setHandleLabel(QStringLiteral("2"));
    first.setSiblingLine(&second);
    second.setSiblingLine(&first);
    const QTransform pixels;
    // A third and two thirds of the width, less 20 + 30 for the arrow and the label.
    EXPECT_NEAR(boundsOrEmpty(first.indicatorBounds(-100, kVisible, -200)).x(), (1000.0 / 3) - 50,
                1e-9);
    EXPECT_NEAR(boundsOrEmpty(second.indicatorBounds(-200, kVisible, -100)).x(), (2000.0 / 3) - 50,
                1e-9);
    EXPECT_EQ(boundsOrEmpty(first.indicatorBounds(-100, kVisible, 800)).x(), 450.0);
    // The hit test takes the sibling from the sibling: (333.3 - 50, 0) is inside, (500, 10) is not.
    EXPECT_TRUE(first.isIndicatorHit(QPointF(290, 10), pixels, kVisible));
    EXPECT_FALSE(first.isIndicatorHit(QPointF(500, 10), pixels, kVisible));
}

TEST_F(HorizontalCaliperLineTest, PadsTheHandlesHitBoundsByThreeTenthsOfItsHalfHeight)
{
    const HorizontalCaliperLine line(200);
    const QTransform            pixels;
    const QRectF                bounds = boundsOrEmpty(line.handleBounds(pixels, kViewport));
    EXPECT_TRUE(rectanglesNear(bounds, QRectF(75 - 4.2, 186 - 4.2, 44 + 8.4, 28 + 8.4)));
    EXPECT_FALSE(HorizontalCaliperLine(kNaN).handleBounds(pixels, kViewport).has_value());

    // Java's half-open bounds, or the line within 10 pixels inside the visible width.
    EXPECT_TRUE(line.isHandleOrLineHit(bounds.topLeft(), pixels, kViewport));
    EXPECT_FALSE(line.isHandleOrLineHit(QPointF(bounds.x(), bounds.y() + bounds.height()), pixels,
                                        kViewport));
    EXPECT_TRUE(line.isPointNearLine(325, 210, pixels, kViewport));
    EXPECT_FALSE(line.isPointNearLine(325.5, 200, pixels, kViewport));
    EXPECT_FALSE(line.isPointNearLine(200, 210.5, pixels, kViewport));
    EXPECT_TRUE(line.isHandleOrLineHit(QPointF(300, 191), pixels, kViewport));
}

TEST_F(HorizontalCaliperLineTest, SizesFollowTheDotsPerInch)
{
    const HorizontalCaliperLine line(200, 192);
    const QTransform            pixels;
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.handleBounds(pixels, kViewport)),
                               QRectF(75 - 8.4, 172 - 8.4, 88 + 16.8, 56 + 16.8)));
    EXPECT_TRUE(line.isPointNearLine(200, 220, pixels, kViewport));
    EXPECT_FALSE(line.isPointNearLine(200, 220.5, pixels, kViewport));
}

TEST_F(HorizontalCaliperLineTest, PaintsNothingForAPositionThatIsNoNumber)
{
    HorizontalCaliperLine line(kNaN);
    EXPECT_TRUE(paintFigureElement(line, QTransform(), kVisible).empty());
}

}  // namespace

}  // namespace QtRocket::Gui
