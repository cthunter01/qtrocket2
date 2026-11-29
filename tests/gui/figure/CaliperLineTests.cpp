// Tests of figure/CaliperLine.h: what the vertical caliper line paints (no pixels: the records of
// a RecordingPaintDevice, every text position from the font's own metrics), its hit bounds and its
// colours in both themes. The first two tests port CaliperLineTest
// (swing/src/test/java/info/openrocket/swing/gui/figureelements/CaliperLineTest.java), both of
// its methods.

#include "QtRocket/gui/figure/CaliperLine.h"

#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPainterPath>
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

using CaliperLineTest = Test::GuiTest;
using Test::boundsOrEmpty;
using Test::javaStringBounds;
using Test::kTextPositionTolerance;
using Test::onlyRecord;
using Test::paintFigureElement;
using Test::pathFills;
using Test::pathPoints;
using Test::pointsNear;
using Test::probeFigureProjection;
using Test::RecordedPaint;
using Test::RecordingPaintDevice;
using Test::rectanglesNear;
using Test::ScopedApplicationPalette;
using Test::SortedPaint;
using Test::sortPaint;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// The visible rectangle of the probe's figure (1000 x 700) and the shifted viewport of
/// CaliperLineTest.paintsHandleInsideShiftedViewport.
const QRect kVisible(0, 0, 1000, 700);
const QRect kShiftedViewport(0, 125, 400, 200);

/// The caliper colours of the light theme (UITheme.java:519): the line, the handle's fill
/// (+50), its hovered fill (+50 more), and the border of a white text.
const QColor kLightCaliper(210, 31, 0);
const QColor kLightHandle(255, 81, 50);
const QColor kLightHoveredHandle(255, 131, 100);
const QColor kLightBorder(255, 255, 255, 180);

/// What @p line paints in @p visible with the world transform @p transform (pixels unless given).
[[nodiscard]] SortedPaint paintLine(CaliperLine& line, const QRect& visible,
                                    const QTransform& transform = QTransform())
{
    return sortPaint(paintFigureElement(line, transform, visible));
}

/// Whether the diamond's fill among @p fills covers a pixel centre in the 60 rows below
/// @p viewport's top, within 30 pixels of @p caliperX but more than 4 from it (the pixels
/// CaliperLineTest.paintsHandleInsideShiftedViewport scans for the handle), inside @p viewport.
[[nodiscard]] bool handlePainted(std::span<const RecordedPaint> fills, const QRect& viewport,
                                 int caliperX)
{
    constexpr int kRows      = 60;
    constexpr int kHalfWidth = 30;
    constexpr int kLineWidth = 4;
    for (const RecordedPaint& fill : fills)
    {
        const QPainterPath painted = fill.devicePath();
        for (int y = viewport.y(); y < viewport.y() + kRows; ++y)
        {
            for (int x = caliperX - kHalfWidth; x <= caliperX + kHalfWidth; ++x)
            {
                // Ignore the narrow vertical line and look for the diamond handle.
                const QPointF centre(x + 0.5, y + 0.5);
                if (std::abs(x - caliperX) > kLineWidth && painted.contains(centre) &&
                    QRectF(viewport).contains(centre))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

// Port of CaliperLineTest.handleTracksTopOfShiftedViewport.
TEST_F(CaliperLineTest, HandleTracksTopOfShiftedViewport)
{
    const CaliperLine line(200.0);
    const QTransform  transform;
    const QRect       initialViewport(0, 0, 800, 600);
    const QRect       shiftedViewport(0, 125, 800, 600);

    const QRectF initialBounds = boundsOrEmpty(line.handleBounds(transform, initialViewport));
    const QRectF shiftedBounds = boundsOrEmpty(line.handleBounds(transform, shiftedViewport));

    // Vertical scrolling must not change the handle's X position
    EXPECT_EQ(initialBounds.x(), shiftedBounds.x());
    // The handle must remain anchored to the viewport's top edge
    EXPECT_EQ(static_cast<double>(shiftedViewport.y() - initialViewport.y()),
              shiftedBounds.y() - initialBounds.y());
}

// Port of CaliperLineTest.paintsHandleInsideShiftedViewport: Java looks for the handle's pixels in
// an image painted with the viewport as the clip; here the diamond's fill is looked for at the
// centres of the same pixels.
TEST_F(CaliperLineTest, PaintsHandleInsideShiftedViewport)
{
    const int            caliperX = 200;
    CaliperLine          line(caliperX);
    const QRect          shiftedViewport(0, 125, 400, 200);
    RecordingPaintDevice image(QSize(400, 400));
    QPainter             graphics(&image);
    graphics.setClipRect(shiftedViewport);
    line.paint(graphics, 1.0, shiftedViewport);
    graphics.end();

    // The handle must be painted within the shifted viewport clip
    EXPECT_TRUE(handlePainted(pathFills(image.records()), shiftedViewport, caliperX));
}

TEST_F(CaliperLineTest, StartsWithJavasState)
{
    const CaliperLine line(0.25);
    EXPECT_EQ(line.x(), 0.25);
    EXPECT_EQ(line.dotsPerInch(), 96.0);
    EXPECT_FALSE(line.isHovered());
    EXPECT_FALSE(line.isIndicatorHovered());
    EXPECT_FALSE(line.isSnapMode());
    EXPECT_TRUE(line.handleLabel().isEmpty());
    EXPECT_EQ(line.siblingLine(), nullptr);
    EXPECT_FALSE(line.dragPositionLabel().has_value());
    EXPECT_EQ(CaliperLine::clickHint(), QStringLiteral("click"));
}

TEST_F(CaliperLineTest, RefusesAResolutionThatIsNoPositiveNumber)
{
    EXPECT_THROW(CaliperLine(0, 0), BugError);
    EXPECT_THROW(CaliperLine(0, -96), BugError);
    EXPECT_THROW(CaliperLine(0, kNaN), BugError);
    CaliperLine line(0, 120);
    EXPECT_THROW(line.setDotsPerInch(kInfinity), BugError);
    EXPECT_EQ(line.dotsPerInch(), 120.0);
}

TEST_F(CaliperLineTest, MapsItsPositionWithThePaintersTransform)
{
    // In the figure, the world transform is the projection (metres to pixels).
    CaliperLine      line(0.06381);
    const QTransform projection = probeFigureProjection();
    const double     expected   = 30 + (0.06381 * 2209.685);
    EXPECT_NEAR(line.screenX(projection), expected, 1e-9);

    const RecordedPaint drawn = onlyRecord(paintLine(line, kVisible, projection).lines);
    EXPECT_TRUE(drawn.transform.isIdentity());
    EXPECT_NEAR(drawn.path.elementAt(0).x, expected, 1e-9);
}

TEST_F(CaliperLineTest, PaintsTheLineFromTheVisibleTopToTheVisibleBottom)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(200);
    const RecordedPaint            drawn = onlyRecord(paintLine(line, kShiftedViewport).lines);
    EXPECT_EQ(QPointF(drawn.path.elementAt(0)), QPointF(200, 125));
    EXPECT_EQ(QPointF(drawn.path.elementAt(1)), QPointF(200, 325));
    EXPECT_EQ(drawn.pen.widthF(), 2.0);
    EXPECT_EQ(drawn.pen.capStyle(), Qt::RoundCap);
    EXPECT_EQ(drawn.pen.joinStyle(), Qt::RoundJoin);
    EXPECT_EQ(drawn.pen.color(), kLightCaliper);
    EXPECT_TRUE(drawn.antialiased);
}

TEST_F(CaliperLineTest, AHoveredLineIsWiderAndTheSnapCaliperHalfTransparent)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(200);
    line.setHovered(true);
    EXPECT_EQ(onlyRecord(paintLine(line, kVisible).lines).pen.widthF(), 4.0);
    line.setHovered(false);
    line.setSnapMode(true);
    const RecordedPaint snapped = onlyRecord(paintLine(line, kVisible).lines);
    EXPECT_EQ(snapped.pen.widthF(), 2.0);
    EXPECT_EQ(snapped.pen.color(), QColor(210, 31, 0, 128));
}

TEST_F(CaliperLineTest, DrawsTheDiamondWithItsTopTipAtTheVisibleTop)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(200);
    const SortedPaint              paint   = paintLine(line, kShiftedViewport);
    const RecordedPaint            diamond = onlyRecord(paint.fills);
    const RecordedPaint            border  = onlyRecord(paint.strokes);

    // The top tip, the right point, the bottom tip, the left point, closed.
    const std::vector<QPointF> expected{QPointF(200, 125), QPointF(214, 147), QPointF(200, 169),
                                        QPointF(186, 147), QPointF(200, 125)};
    EXPECT_EQ(pathPoints(diamond.devicePath()), expected);
    EXPECT_EQ(diamond.brush.color(), kLightHandle);
    EXPECT_TRUE(diamond.antialiased);
    EXPECT_EQ(border.path, diamond.path);
    EXPECT_EQ(border.pen.widthF(), 2.0);
    EXPECT_EQ(border.pen.capStyle(), Qt::RoundCap);
    EXPECT_EQ(border.pen.color(), kLightBorder);
    EXPECT_TRUE(paint.texts.empty());
}

TEST_F(CaliperLineTest, BrightensAHoveredHandleAndHalvesTheSnapCalipersAlphas)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(200);
    line.setHovered(true);
    EXPECT_EQ(onlyRecord(paintLine(line, kVisible).fills).brush.color(), kLightHoveredHandle);

    line.setSnapMode(true);
    EXPECT_EQ(onlyRecord(paintLine(line, kVisible).fills).brush.color(),
              QColor(255, 131, 100, 128));
    line.setHovered(false);
    const SortedPaint snapped = paintLine(line, kVisible);
    EXPECT_EQ(onlyRecord(snapped.fills).brush.color(), QColor(255, 81, 50, 128));
    // The border's alpha 180 halved (integer division).
    EXPECT_EQ(onlyRecord(snapped.strokes).pen.color(), QColor(255, 255, 255, 90));
}

TEST_F(CaliperLineTest, CentresTheHandleLabelInTheDiamond)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(200);
    line.setHandleLabel(QStringLiteral("1"));
    const RecordedPaint label = onlyRecord(paintLine(line, kShiftedViewport).texts);
    EXPECT_EQ(label.text, QStringLiteral("1"));
    EXPECT_TRUE(label.font.bold());
    EXPECT_EQ(label.font.pixelSize(), 16);
    // The fill (255, 81, 50) has the luminance 115.7: white text.
    EXPECT_EQ(label.pen.color(), QColor(Qt::white));
    const QSizeF bounds = javaStringBounds(label.font, label.text);
    EXPECT_TRUE(pointsNear(label.position,
                           QPointF(200 - (bounds.width() / 2), 125 + 22 + (bounds.height() / 4)),
                           kTextPositionTolerance));
}

TEST_F(CaliperLineTest, PaintsInTheDarkThemesColoursOnADarkPalette)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::dark());
    CaliperLine                    line(200);
    line.setHandleLabel(QStringLiteral("2"));
    const SortedPaint paint = paintLine(line, kVisible);
    EXPECT_EQ(onlyRecord(paint.lines).pen.color(), QColor(255, 150, 30));
    // The fill (255, 200, 80) has the luminance 203: black text, a dark border.
    EXPECT_EQ(onlyRecord(paint.fills).brush.color(), QColor(255, 200, 80));
    EXPECT_EQ(onlyRecord(paint.strokes).pen.color(), QColor(0, 0, 0, 180));
    EXPECT_EQ(onlyRecord(paint.texts).pen.color(), QColor(Qt::black));
}

TEST_F(CaliperLineTest, ShowsTheDragPositionInARoundedBoxBelowTheHandle)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(200);
    line.setDragPositionLabel(QStringLiteral("10 cm"));
    // The box keeps the handle's own fill in snap mode.
    line.setSnapMode(true);
    const SortedPaint paint = paintLine(line, kShiftedViewport);
    ASSERT_EQ(paint.fills.size(), 2U);
    ASSERT_EQ(paint.strokes.size(), 2U);

    const RecordedPaint text = onlyRecord(paint.texts);
    EXPECT_EQ(text.text, QStringLiteral("10 cm"));
    EXPECT_FALSE(text.font.bold());
    EXPECT_EQ(text.font.pixelSize(), 19);
    EXPECT_EQ(text.pen.color(), QColor(Qt::white));

    // 4 pixels of padding on each side and below, 5 pixels below the diamond's bottom tip (169).
    const QSizeF         bounds = javaStringBounds(text.font, text.text);
    const QRectF         expected(200 - ((bounds.width() + 8) / 2), 174, bounds.width() + 8,
                                  bounds.height() + 4);
    const RecordedPaint& box = paint.fills.at(1);
    EXPECT_TRUE(rectanglesNear(box.devicePath().boundingRect(), expected));
    EXPECT_EQ(box.brush.color(), kLightHandle);
    const RecordedPaint& boxBorder = paint.strokes.at(1);
    EXPECT_EQ(boxBorder.path, box.path);
    EXPECT_EQ(boxBorder.pen.widthF(), 1.0);
    EXPECT_EQ(boxBorder.pen.color(), QColor(255, 255, 255, 120));
    EXPECT_TRUE(pointsNear(text.position, QPointF(expected.x() + 4, 174 + (0.8 * bounds.height())),
                           kTextPositionTolerance));
}

TEST_F(CaliperLineTest, PointsToALineLeftOfTheViewFromTheLeftEdge)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(-100);
    line.setHandleLabel(QStringLiteral("1"));
    const SortedPaint paint = paintLine(line, kVisible);
    // The diamond (out of view), then the arrow: its tip at the edge, mid height, 20 pixels.
    ASSERT_EQ(paint.fills.size(), 2U);
    ASSERT_EQ(paint.strokes.size(), 2U);
    const RecordedPaint&       arrow = paint.fills.at(1);
    const std::vector<QPointF> expected{QPointF(0, 350), QPointF(20, 340), QPointF(20, 360),
                                        QPointF(0, 350)};
    EXPECT_EQ(pathPoints(arrow.devicePath()), expected);
    EXPECT_EQ(arrow.brush.color(), kLightCaliper);
    EXPECT_EQ(paint.strokes.at(1).pen.widthF(), 3.0);
    EXPECT_EQ(paint.strokes.at(1).pen.joinStyle(), Qt::RoundJoin);
    EXPECT_EQ(paint.strokes.at(1).pen.color(), kLightCaliper);

    // The handle's label, then the indicator's label and its hint 20 + 8 pixels from the edge.
    ASSERT_EQ(paint.texts.size(), 3U);
    const RecordedPaint& label = paint.texts.at(1);
    const RecordedPaint& hint  = paint.texts.at(2);
    EXPECT_EQ(label.text, QStringLiteral("1"));
    EXPECT_TRUE(label.font.bold());
    EXPECT_EQ(label.font.pixelSize(), 16);
    EXPECT_EQ(label.pen.color(), kLightCaliper);
    const double labelY = 350 + (javaStringBounds(label.font, label.text).height() / 4);
    EXPECT_TRUE(pointsNear(label.position, QPointF(28, labelY), kTextPositionTolerance));
    EXPECT_EQ(hint.text, QStringLiteral("click"));
    EXPECT_FALSE(hint.font.bold());
    EXPECT_EQ(hint.font.pixelSize(), 16);
    EXPECT_EQ(hint.pen.color(), QColor(210, 31, 0, 180));
    EXPECT_TRUE(pointsNear(hint.position,
                           QPointF(28, labelY + javaStringBounds(hint.font, hint.text).height()),
                           kTextPositionTolerance));
}

TEST_F(CaliperLineTest, PointsToALineRightOfTheViewFromTheRightEdge)
{
    CaliperLine line(1100);
    line.setHandleLabel(QStringLiteral("2"));
    const SortedPaint paint = paintLine(line, kVisible);
    ASSERT_EQ(paint.fills.size(), 2U);
    const std::vector<QPointF> expected{QPointF(1000, 350), QPointF(980, 340), QPointF(980, 360),
                                        QPointF(1000, 350)};
    EXPECT_EQ(pathPoints(paint.fills.at(1).devicePath()), expected);
    // The label and the hint end 20 + 8 pixels from the edge.
    ASSERT_EQ(paint.texts.size(), 3U);
    const RecordedPaint& label = paint.texts.at(1);
    const RecordedPaint& hint  = paint.texts.at(2);
    EXPECT_NEAR(label.position.x() + javaStringBounds(label.font, label.text).width(), 972, 1e-9);
    EXPECT_NEAR(hint.position.x() + javaStringBounds(hint.font, hint.text).width(), 972, 1e-9);
}

TEST_F(CaliperLineTest, ALineWithinFivePixelsOfTheViewIsInView)
{
    CaliperLine line(-5);
    EXPECT_EQ(paintLine(line, kVisible).fills.size(), 1U);
    EXPECT_FALSE(line.indicatorBounds(-5, kVisible, kNaN).has_value());
    EXPECT_FALSE(line.indicatorBounds(1005, kVisible, kNaN).has_value());
    line.setX(-5.5);
    EXPECT_EQ(paintLine(line, kVisible).fills.size(), 2U);
    EXPECT_TRUE(line.indicatorBounds(-5.5, kVisible, kNaN).has_value());
    EXPECT_TRUE(line.indicatorBounds(1005.5, kVisible, kNaN).has_value());
    EXPECT_FALSE(line.indicatorBounds(kNaN, kVisible, kNaN).has_value());
}

TEST_F(CaliperLineTest, MeasuresTheIndicatorAsJavaDoes)
{
    // CaliperBehaviourProbe: the indicator of line 1 out of view on the left of a 1000 x 700
    // view is (0, 330, 58 x 70).
    CaliperLine line(-100);
    line.setHandleLabel(QStringLiteral("1"));
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(-100, kVisible, kNaN)),
                               QRectF(0, 330, 58, 70)));
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(1100, kVisible, kNaN)),
                               QRectF(942, 330, 58, 70)));
    line.setHandleLabel(QString());
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(-100, kVisible, kNaN)),
                               QRectF(0, 330, 28, 40)));
}

TEST_F(CaliperLineTest, StacksTwoIndicatorsOffTheSameEdge)
{
    // CaliperBehaviourProbe: both lines left of the view, their indicators at y 213.3 and
    // 446.7 (a third and two thirds of 700, less 20).
    CaliperLine first(-100);
    CaliperLine second(-200);
    first.setHandleLabel(QStringLiteral("1"));
    second.setHandleLabel(QStringLiteral("2"));
    first.setSiblingLine(&second);
    second.setSiblingLine(&first);
    EXPECT_NEAR(boundsOrEmpty(first.indicatorBounds(-100, kVisible, -200)).y(), (700.0 / 3) - 20,
                1e-9);
    EXPECT_NEAR(boundsOrEmpty(second.indicatorBounds(-200, kVisible, -100)).y(), (1400.0 / 3) - 20,
                1e-9);
    // A sibling in view or off the other edge leaves the indicator in the middle.
    EXPECT_EQ(boundsOrEmpty(first.indicatorBounds(-100, kVisible, 500)).y(), 330.0);
    EXPECT_EQ(boundsOrEmpty(first.indicatorBounds(-100, kVisible, 1100)).y(), 330.0);

    // paint() takes the sibling's position from the sibling.
    const SortedPaint paint = paintLine(second, kVisible);
    ASSERT_EQ(paint.fills.size(), 2U);
    EXPECT_NEAR(paint.fills.at(1).devicePath().elementAt(0).y, 1400.0 / 3, 1e-9);
}

TEST_F(CaliperLineTest, BrightensAHoveredIndicatorAndDimsTheSnapCalipers)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    CaliperLine                    line(-100);
    line.setIndicatorHovered(true);
    SortedPaint paint = paintLine(line, kVisible);
    ASSERT_EQ(paint.fills.size(), 2U);
    EXPECT_EQ(paint.fills.at(1).brush.color(), QColor(255, 91, 60));

    line.setIndicatorHovered(false);
    line.setSnapMode(true);
    paint = paintLine(line, kVisible);
    ASSERT_EQ(paint.fills.size(), 2U);
    EXPECT_EQ(paint.fills.at(1).brush.color(), QColor(210, 31, 0, 128));
    EXPECT_EQ(onlyRecord(paint.texts).pen.color(), QColor(210, 31, 0, 100));
}

TEST_F(CaliperLineTest, HitsTheIndicatorWithJavasHalfOpenBounds)
{
    CaliperLine      line(-100);
    const QTransform pixels;
    line.setHandleLabel(QStringLiteral("1"));
    EXPECT_TRUE(line.isIndicatorHit(QPointF(0, 330), pixels, kVisible));
    EXPECT_TRUE(line.isIndicatorHit(QPointF(57.9, 399.9), pixels, kVisible));
    EXPECT_FALSE(line.isIndicatorHit(QPointF(58, 350), pixels, kVisible));
    EXPECT_FALSE(line.isIndicatorHit(QPointF(10, 400), pixels, kVisible));
    EXPECT_FALSE(line.isIndicatorHit(QPointF(-0.1, 350), pixels, kVisible));
    line.setX(10);
    EXPECT_FALSE(line.isIndicatorHit(QPointF(0, 330), pixels, kVisible));
}

TEST_F(CaliperLineTest, PadsTheHandlesHitBoundsByThreeTenthsOfItsHalfWidth)
{
    const CaliperLine line(200);
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.handleBounds(QTransform(), kShiftedViewport)),
                               QRectF(200 - 14 - 4.2, 125 - 4.2, 28 + 8.4, 44 + 8.4)));
    EXPECT_FALSE(CaliperLine(kNaN).handleBounds(QTransform(), kVisible).has_value());
    EXPECT_FALSE(CaliperLine(kInfinity).handleBounds(QTransform(), kVisible).has_value());
}

TEST_F(CaliperLineTest, IsNearTheLineWithinTenPixelsInsideTheVisibleHeight)
{
    const CaliperLine line(200);
    const QTransform  pixels;
    EXPECT_TRUE(line.isPointNearLine(210, 125, pixels, kShiftedViewport));
    EXPECT_TRUE(line.isPointNearLine(190, 325, pixels, kShiftedViewport));
    EXPECT_FALSE(line.isPointNearLine(210.5, 200, pixels, kShiftedViewport));
    EXPECT_FALSE(line.isPointNearLine(200, 124.5, pixels, kShiftedViewport));
    EXPECT_FALSE(line.isPointNearLine(200, 325.5, pixels, kShiftedViewport));
    EXPECT_FALSE(CaliperLine(kNaN).isPointNearLine(0, 200, pixels, kShiftedViewport));
}

TEST_F(CaliperLineTest, HitsTheHandleWithJavasHalfOpenBoundsOrTheLine)
{
    const CaliperLine line(200);
    const QTransform  pixels;
    const QRectF      bounds = boundsOrEmpty(line.handleBounds(pixels, kShiftedViewport));
    // Above the visible top only the handle counts; its right and bottom edges are outside.
    EXPECT_TRUE(line.isHandleOrLineHit(bounds.topLeft(), pixels, kShiftedViewport));
    EXPECT_FALSE(line.isHandleOrLineHit(QPointF(bounds.x() + bounds.width(), bounds.y()), pixels,
                                        kShiftedViewport));
    EXPECT_FALSE(line.isHandleOrLineHit(QPointF(bounds.x() - 0.01, 150), pixels, kShiftedViewport));
    // Below the handle, the line within 10 pixels.
    EXPECT_TRUE(line.isHandleOrLineHit(QPointF(209, 300), pixels, kShiftedViewport));
    EXPECT_FALSE(line.isHandleOrLineHit(QPointF(211, 300), pixels, kShiftedViewport));
}

TEST_F(CaliperLineTest, SizesFollowTheDotsPerInch)
{
    CaliperLine line(200, 192);
    line.setHandleLabel(QStringLiteral("1"));
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.handleBounds(QTransform(), kShiftedViewport)),
                               QRectF(200 - 28 - 8.4, 125 - 8.4, 56 + 16.8, 88 + 16.8)));
    EXPECT_TRUE(line.isPointNearLine(220, 200, QTransform(), kShiftedViewport));
    EXPECT_FALSE(line.isPointNearLine(220.5, 200, QTransform(), kShiftedViewport));
    EXPECT_TRUE(rectanglesNear(boundsOrEmpty(line.indicatorBounds(-100, kVisible, kNaN)),
                               QRectF(0, 320, 40 + 16 + 30, 40 + 20 + 30)));

    const SortedPaint paint = paintLine(line, kVisible);
    EXPECT_EQ(onlyRecord(paint.lines).pen.widthF(), 4.0);
    EXPECT_EQ(onlyRecord(paint.texts).font.pixelSize(), 32);
    // The handle's border is 2 pixels at any resolution (Java's BasicStroke(2.0f)).
    EXPECT_EQ(onlyRecord(paint.strokes).pen.widthF(), 2.0);
}

TEST_F(CaliperLineTest, PaintsNothingForAPositionThatIsNoNumber)
{
    CaliperLine line(kNaN);
    EXPECT_TRUE(paintFigureElement(line, QTransform(), kVisible).empty());
    line.setX(kInfinity);
    EXPECT_TRUE(paintFigureElement(line, QTransform(), kVisible).empty());
}

TEST_F(CaliperLineTest, DrawsOnlyTheIndicatorOfALineBeyondTheLargestDeviceCoordinate)
{
    CaliperLine line(-2.0e9);
    line.setHandleLabel(QStringLiteral("1"));
    line.setDragPositionLabel(QStringLiteral("1 km"));
    const SortedPaint paint = paintLine(line, kVisible);
    EXPECT_TRUE(paint.lines.empty());
    // The arrow, the indicator's label and its hint.
    EXPECT_EQ(paint.fills.size(), 1U);
    EXPECT_EQ(paint.texts.size(), 2U);
}

}  // namespace

}  // namespace QtRocket::Gui
