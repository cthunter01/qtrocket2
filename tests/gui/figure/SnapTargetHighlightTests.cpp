// Tests of figure/SnapTargetHighlight.h: the highlight of a point target and of a line target in
// each view's plane (no pixels: the records of a RecordingPaintDevice). No JUnit test covers
// SnapTargetHighlight.

#include "QtRocket/gui/figure/SnapTargetHighlight.h"

#include <limits>
#include <vector>

#include <QColor>
#include <QPainterPath>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "FigureElementTestSupport.h"
#include "GuiTestSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"
#include "RecordingPaintDevice.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using SnapTargetHighlightTest = Test::GuiTest;
using Test::onlyRecord;
using Test::paintFigureElement;
using Test::pathFills;
using Test::pathStrokes;
using Test::pointsNear;
using Test::probeFigureProjection;
using Test::RecordedPaint;
using Test::recordsOfKind;
using Test::rectanglesNear;
using Test::ScopedApplicationPalette;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

const QRect kVisible(0, 0, 1000, 700);
const Uuid  kComponent(1, 2);

/// The snap highlight colour of the light theme (UITheme.java:524).
const QColor kLightHighlight(255, 41, 98);

/// What @p highlight paints in the probe's figure (probeFigureProjection()).
[[nodiscard]] std::vector<RecordedPaint> paintHighlight(SnapTargetHighlight& highlight)
{
    return paintFigureElement(highlight, probeFigureProjection(), kVisible, 2209.685);
}

TEST_F(SnapTargetHighlightTest, KeepsItsTargetAndView)
{
    const CaliperSnapTarget   target(Coordinate(0.1, 0.2, 0.3), CaliperMode::BOTH, kComponent,
                                     "Fin point 1");
    const SnapTargetHighlight highlight(target, FigureView::BACK);
    EXPECT_EQ(highlight.target().getPosition(), Coordinate(0.1, 0.2, 0.3));
    EXPECT_EQ(highlight.target().getComponentId(), kComponent);
    EXPECT_EQ(highlight.view(), FigureView::BACK);
}

TEST_F(SnapTargetHighlightTest, DrawsAPointAsADiscWithABorder)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    SnapTargetHighlight            highlight(
        CaliperSnapTarget(Coordinate(0.1, 0.01, 0.5), CaliperMode::BOTH, kComponent, "Fin point 0"),
        FigureView::SIDE);
    const std::vector<RecordedPaint> records = paintHighlight(highlight);
    ASSERT_EQ(records.size(), 2U);

    // (x, y) in the side view, mapped by the projection: a disc of 6 pixels.
    const QPointF       centre(30 + (0.1 * 2209.685), 350 - (0.01 * 2209.685));
    const RecordedPaint disc = onlyRecord(pathFills(records));
    EXPECT_TRUE(disc.transform.isIdentity());
    EXPECT_TRUE(disc.antialiased);
    EXPECT_TRUE(rectanglesNear(disc.devicePath().boundingRect(),
                               QRectF(centre.x() - 6, centre.y() - 6, 12, 12), 1e-6));
    EXPECT_EQ(disc.brush.color(), kLightHighlight);
    const RecordedPaint border = onlyRecord(pathStrokes(records));
    EXPECT_EQ(border.path, disc.path);
    EXPECT_EQ(border.pen.widthF(), 6.0);
    EXPECT_EQ(border.pen.capStyle(), Qt::RoundCap);
    EXPECT_EQ(border.pen.joinStyle(), Qt::RoundJoin);
    EXPECT_EQ(border.pen.color(), kLightHighlight);
}

TEST_F(SnapTargetHighlightTest, MapsTheBackViewsZToTheRight)
{
    SnapTargetHighlight highlight(CaliperSnapTarget(Coordinate(0.4, 0.01, -0.02), CaliperMode::BOTH,
                                                    kComponent, "Outer circle left"),
                                  FigureView::BACK);
    const RecordedPaint disc = onlyRecord(pathFills(paintHighlight(highlight)));
    EXPECT_TRUE(pointsNear(disc.devicePath().boundingRect().center(),
                           QPointF(30 - (0.02 * 2209.685), 350 - (0.01 * 2209.685)), 1e-6));
}

TEST_F(SnapTargetHighlightTest, DrawsALineSixPixelsWideWithRoundCaps)
{
    const ScopedApplicationPalette palette(ScopedApplicationPalette::dark());
    SnapTargetHighlight            highlight(
        CaliperSnapTarget(Coordinate(0.1, -0.0125, 0), Coordinate(0.1, 0.0125, 0),
                          CaliperMode::VERTICAL, kComponent, "Left edge"),
        FigureView::TOP);
    const std::vector<RecordedPaint> records = paintHighlight(highlight);
    const RecordedPaint line = onlyRecord(recordsOfKind(records, RecordedPaint::Kind::LINE));
    EXPECT_EQ(records.size(), 1U);
    EXPECT_TRUE(line.transform.isIdentity());
    EXPECT_TRUE(pointsNear(QPointF(line.path.elementAt(0)),
                           QPointF(30 + (0.1 * 2209.685), 350 + (0.0125 * 2209.685)), 1e-6));
    EXPECT_TRUE(pointsNear(QPointF(line.path.elementAt(1)),
                           QPointF(30 + (0.1 * 2209.685), 350 - (0.0125 * 2209.685)), 1e-6));
    EXPECT_EQ(line.pen.widthF(), 6.0);
    EXPECT_EQ(line.pen.capStyle(), Qt::RoundCap);
    // The dark theme's highlight (UITheme.java:920).
    EXPECT_EQ(line.pen.color(), QColor(255, 85, 232));
}

TEST_F(SnapTargetHighlightTest, PaintsNothingWhereQtWouldBeGivenNoNumber)
{
    SnapTargetHighlight point(
        CaliperSnapTarget(Coordinate(kNaN, 0, 0), CaliperMode::BOTH, kComponent, "Point"),
        FigureView::SIDE);
    EXPECT_TRUE(paintHighlight(point).empty());
    // Java checks only a line's x coordinates; QtRocket hands Qt no NaN at all.
    SnapTargetHighlight line(CaliperSnapTarget(Coordinate(0, 0, 0), Coordinate(0, kNaN, 0),
                                               CaliperMode::VERTICAL, kComponent, "Edge"),
                             FigureView::SIDE);
    EXPECT_TRUE(paintHighlight(line).empty());
    SnapTargetHighlight distant(
        CaliperSnapTarget(Coordinate(1e9, 0, 0), CaliperMode::BOTH, kComponent, "Far"),
        FigureView::SIDE);
    EXPECT_TRUE(paintHighlight(distant).empty());
}

}  // namespace

}  // namespace QtRocket::Gui
