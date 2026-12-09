// Tests of figure/CaliperManager.h: the design view's calipers over "A simple model rocket" fitted
// to 1000 x 700 pixels, against the M5 scout's CaliperBehaviourProbe (its transcript behaviour.txt,
// pinned here by hand: OpenRocket's CaliperManager called as RocketPanel calls it), with the mouse
// sent to the figure (FigureMouse) and given to the manager as OpenRocket's RocketPanel gives it
// (CaliperMouseRouter); and the manager's own rules: the view states, the figure's elements and
// overlay, the rocket's and the figure's changes, the hints, OpenRocket bug 88. No Java test
// covers CaliperManager. The pins of the gui-pins family "calipers" are compared through the
// manager in caliper_manager_golden_tests.cpp.

#include "QtRocket/gui/figure/CaliperManager.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QRegion>
#include <QSignalSpy>
#include <QString>
#include <QTransform>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/SnapModeInfo.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "figure/CaliperManagerTestSupport.h"
#include "figure/DesignPinSupport.h"
#include "figure/FigureMouse.h"
#include "figure/FigureTestSupport.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui
{

namespace
{

using CaliperManagerTest = Test::GuiTest;
using Test::CaliperTestFigure;
using Test::clickAt;
using Test::sendMouse;
using InfoMessage = CaliperManager::InfoMessage;
using Overlay     = CaliperManager::Overlay;

constexpr std::string_view kSimpleRocket = "A simple model rocket.ork";

/// The relative tolerance of a position the probe printed: the positions come from the bounding
/// box and the fitted scale, whose last bits may differ where a fin's sin or cos went in.
constexpr double kPositionTolerance = 1e-12;

[[nodiscard]] bool nearProbe(double actual, double expected)
{
    return QtRocket::Test::figureValueNear(actual, expected, kPositionTolerance);
}

/// The texts @p figure paints (the overlay's and the calipers' labels: the rocket draws none).
[[nodiscard]] std::vector<std::string> caliperFigureTexts(RocketFigure& figure)
{
    Test::RecordingPaintDevice device(figure.size());
    figure.render(&device, QPoint(), QRegion(figure.rect()), QWidget::RenderFlags());
    std::vector<std::string> texts;
    for (const Test::RecordedPaint& record : Test::joinTextRuns(device.records()))
    {
        if (record.kind == Test::RecordedPaint::Kind::TEXT)
        {
            texts.push_back(QtStrings::toUtf8(record.text));
        }
    }
    return texts;
}

[[nodiscard]] bool paints(RocketFigure& figure, std::string_view text)
{
    return std::ranges::any_of(caliperFigureTexts(figure),
                               [text](const std::string& painted) { return painted == text; });
}

/// A press of the left button at @p pixel of the test figure's figure, with the button held.
bool pressAt(const CaliperTestFigure& test, QPoint pixel)
{
    return sendMouse(test.figure(), QEvent::MouseButtonPress, pixel, Qt::LeftButton,
                     Qt::LeftButton);
}

/// A move to @p pixel with the left button held, and Shift when @p shift.
void dragTo(const CaliperTestFigure& test, QPoint pixel, bool shift = false)
{
    sendMouse(test.figure(), QEvent::MouseMove, pixel, Qt::NoButton, Qt::LeftButton,
              shift ? Qt::ShiftModifier : Qt::NoModifier);
}

void releaseAt(const CaliperTestFigure& test, QPoint pixel)
{
    sendMouse(test.figure(), QEvent::MouseButtonRelease, pixel, Qt::LeftButton, Qt::NoButton);
}

/// A move without a button to @p pixel.
void hoverAt(const CaliperTestFigure& test, QPoint pixel)
{
    sendMouse(test.figure(), QEvent::MouseMove, pixel, Qt::NoButton, Qt::NoButton);
}

/// The pixel x of the vertical line @p caliper now.
[[nodiscard]] int lineX(const CaliperTestFigure& test, int caliper)
{
    const CaliperManager& calipers = test.calipers();
    return static_cast<int>(
        std::lround(calipers.caliperLine(caliper).screenX(calipers.modelToScreenTransform())));
}

/// A step of the probe's drag at y = 300: where the mouse went, the line's position, the snapped
/// target ("<component>/<description>" or "none") and the drag label.
struct DragStep
{
    int         x;
    double      position;
    std::string target;
    std::string label;
};

/// The probe's drag of line 1 with Snap on (behaviour.txt, "drag snap"). Where two targets are
/// equally near, QtRocket's answer is the first in tree order (U-M5-7 (10)): the nose cone's aft
/// end where OpenRocket's HashMap gave the body tube's left edge at the same 0.1 m, and the nose
/// cone's aft shoulder where it gave the shock cord's left edge at the same 0.1 + 0.02 m. The
/// steps to x = 231 and 270 are not the probe's but Java's rule at the first pixels inside the 20
/// pixels on each side of 0.1 m (250.97: 19.97 and 19.03 pixels away, where the probe's 230 and
/// 271 are 20.97 and 20.03 away), so that the tolerance is pinned between 19.97 and 20.03.
const std::vector<DragStep>& snappedDragSteps()
{
    static const std::vector<DragStep> kSteps{
        {.x = 200, .position = 0.07693404255319147, .target = "none", .label = "7.69 cm"},
        {.x = 230, .position = 0.09051063829787233, .target = "none", .label = "9.05 cm"},
        {.x = 231, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 238, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 240, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 245, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 250, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 258, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 262, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 270, .position = 0.1, .target = "Nose cone/Aft end", .label = "10 cm"},
        {.x = 271, .position = 0.10906531914893615, .target = "none", .label = "10.9 cm"},
        {.x        = 300,
         .position = 0.12000000000000001,
         .target   = "Nose cone/Aft shoulder right",
         .label    = "12 cm"},
    };
    return kSteps;
}

/// Drags line 1 through @p steps at y = 300 and checks each step.
void expectDragSteps(const CaliperTestFigure& test, const std::vector<DragStep>& steps)
{
    const CaliperManager& calipers = test.calipers();
    for (const DragStep& step : steps)
    {
        SCOPED_TRACE(step.x);
        dragTo(test, QPoint(step.x, 300));
        EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), step.position))
            << calipers.caliperPosition(1);
        EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), step.target);
        EXPECT_EQ(calipers.caliperLine(1).dragPositionLabel().value_or(QString()),
                  QtStrings::fromUtf8(step.label));
    }
}

/// The probe's horizontal drag of line 1 at x = 500 (behaviour.txt, "hdrag"): the launch lug's
/// top edge, then, where the nose cone's aft end, the body tube's top edge and the fin's root
/// point tie at 0.0125 m, the first in tree order (the nose cone's; OpenRocket's HashMap gave the
/// fin set's), then the parachute's bottom edge.
const std::vector<DragStep>& horizontalDragSteps()
{
    static const std::vector<DragStep> kSteps{
        {.x = 300, .position = 0.01862829720958907, .target = "Launch lug/Top edge", .label = ""},
        {.x = 315, .position = 0.01862829720958907, .target = "Launch lug/Top edge", .label = ""},
        {.x = 322, .position = 0.0125, .target = "Nose cone/Aft end top", .label = ""},
        {.x        = 330,
         .position = 0.009000000000000001,
         .target   = "Parachute/Bottom edge",
         .label    = ""},
    };
    return kSteps;
}

void expectHorizontalDragSteps(const CaliperTestFigure& test)
{
    const CaliperManager& calipers = test.calipers();
    for (const DragStep& step : horizontalDragSteps())
    {
        SCOPED_TRACE(step.x);
        dragTo(test, QPoint(500, step.x));
        EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), step.position))
            << calipers.caliperPosition(1);
        EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), step.target);
    }
}

// ---------------------------------------------------------------------------------------------
// The probe's transcript (behaviour.txt)

// Off at first, VERTICAL, Snap on, its lines at 15 % and 85 % of the rocket's length (loaded when
// the manager is made, as RocketPanel's constructor loads them); turned on, the hint is the
// snap's and the distance 29.8 cm. The figure is the probe's: 1000 x 700, the origin at (30, 350),
// 2209.685 pixels per metre.
TEST_F(CaliperManagerTest, StartsOffWithItsLinesAtFifteenAndEightyFivePercentOfTheLength)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    EXPECT_FALSE(calipers.isEnabled());
    EXPECT_TRUE(calipers.isSnapEnabled());
    EXPECT_EQ(calipers.mode(), CaliperMode::VERTICAL);
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.06380999999999999));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(2), 0.36158999999999997));
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::DEFAULT);
    EXPECT_EQ(calipers.overlay(), Overlay::ROCKET_INFO);

    calipers.setEnabled(true);
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_SNAP);
    EXPECT_TRUE(nearProbe(calipers.currentDistanceBinding()->value(), 0.29778));
    EXPECT_EQ(calipers.currentDistanceBinding()->getCurrentUnit().getUnit(), "cm");
    EXPECT_EQ(calipers.currentDistanceBinding()->text(), "29.8");

    EXPECT_EQ(test.figure().visibleRect(), QRect(0, 0, 1000, 700));
    EXPECT_EQ(test.figure().subjectOrigin(), QPoint(30, 350));
    EXPECT_TRUE(nearProbe(test.figure().absoluteScale(), 2209.685002350729));
    EXPECT_EQ(lineX(test, 1), 171);
    EXPECT_EQ(lineX(test, 2), 829);
}

// The hover flags follow the mouse (3 pixels from line 1: hovered; 30: not); the handles are
// found at their pixels; a press on line 1 starts its drag, the hint the snapping drag's.
TEST_F(CaliperManagerTest, HoversFindsTheHandlesAndStartsADragAsTheProbe)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);

    hoverAt(test, QPoint(174, 400));
    EXPECT_TRUE(calipers.caliperLine(1).isHovered());
    EXPECT_FALSE(calipers.caliperLine(2).isHovered());
    EXPECT_TRUE(calipers.isAnyLineHovered());
    hoverAt(test, QPoint(201, 400));
    EXPECT_FALSE(calipers.caliperLine(1).isHovered());
    EXPECT_FALSE(calipers.isAnyLineHovered());

    EXPECT_EQ(calipers.handleClickedAt(QPointF(171, 22)), 1);
    EXPECT_EQ(calipers.handleClickedAt(QPointF(171, 300)), 0);
    EXPECT_EQ(calipers.handleClickedAt(QPointF(829, 10)), 2);

    EXPECT_TRUE(pressAt(test, QPoint(171, 300)));
    EXPECT_TRUE(calipers.isDragging());
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_DRAGGING_SNAP);
    releaseAt(test, QPoint(171, 300));
    EXPECT_FALSE(calipers.isDragging());
}

// With Snap on, a drag snaps to the nearest target within 20 pixels in x (the probe's 238 to 262
// to the 0.1 m of the nose cone's aft end, 230 and 271 free; 231 and 270 snap), shows the
// position under the handle; the release clears the target and the label and gives back the
// snap's hint.
TEST_F(CaliperManagerTest, ADragWithSnapOnSnapsWithinTwentyPixelsAsTheProbe)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    ASSERT_TRUE(pressAt(test, QPoint(171, 300)));
    expectDragSteps(test, snappedDragSteps());
    releaseAt(test, QPoint(300, 300));
    EXPECT_FALSE(calipers.isDragging());
    EXPECT_FALSE(calipers.shiftDragSnappedTarget().has_value());
    EXPECT_FALSE(calipers.caliperLine(1).dragPositionLabel().has_value());
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_SNAP);
    // The targets of a drag are not kept.
    EXPECT_TRUE(calipers.currentSnapTargets().empty());
}

// With Snap off the drag is free unless Shift is held; the hints are the free drag's.
TEST_F(CaliperManagerTest, ADragWithSnapOffSnapsOnlyWithShift)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.setSnapEnabled(false);
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_DRAGGING);
    ASSERT_TRUE(pressAt(test, QPoint(171, 300)));
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_DRAGGING);

    dragTo(test, QPoint(248, 300));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.09865659574468083));
    EXPECT_FALSE(calipers.shiftDragSnappedTarget().has_value());
    dragTo(test, QPoint(248, 300), true);
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);
    EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), "Nose cone/Aft end");
    dragTo(test, QPoint(245, 300));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.09729893617021275));
    EXPECT_FALSE(calipers.shiftDragSnappedTarget().has_value());
    dragTo(test, QPoint(245, 300), true);
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);
    releaseAt(test, QPoint(245, 300));
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_DRAGGING);
}

// Snap mode for caliper 2: the targets of the mode with the CG and CP (35; the probe's 33 had no
// RocketPanel to give it the CG and CP), the hover finds the fin's trailing tip corner up to 7
// pixels away, not 8, and the click puts caliper 2 there and leaves snap mode; a click on empty
// space only leaves it.
TEST_F(CaliperManagerTest, SnapModeHoversWithinEightPixelsAndAClickSnapsTheCaliper)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.setCaliperPosition(1, 0.1);
    const QSignalSpy snapMode(&calipers, &CaliperManager::snapModeChanged);

    calipers.enterSnapMode(2);
    EXPECT_TRUE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.activeSnapCaliper(), 2);
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::SNAP_MODE);
    EXPECT_EQ(calipers.currentSnapTargets().size(), 35U);
    ASSERT_EQ(snapMode.count(), 1);
    EXPECT_TRUE(snapMode.at(0).at(0).toBool());

    hoverAt(test, QPoint(970, 256));
    EXPECT_EQ(test.targetName(calipers.hoveredSnapTarget()), "Trapezoidal fin set/Fin point 2");
    hoverAt(test, QPoint(978, 256));
    EXPECT_FALSE(calipers.hoveredSnapTarget().has_value());
    hoverAt(test, QPoint(977, 256));
    EXPECT_EQ(test.targetName(calipers.hoveredSnapTarget()), "Trapezoidal fin set/Fin point 2");

    // A press does nothing in snap mode: the click snaps.
    EXPECT_TRUE(pressAt(test, QPoint(970, 256)));
    EXPECT_FALSE(calipers.isDragging());
    releaseAt(test, QPoint(970, 256));
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_FALSE(calipers.activeSnapCaliper().has_value());
    EXPECT_EQ(calipers.caliperPosition(2), 0.42539999999999994);
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_SNAP);
    EXPECT_TRUE(nearProbe(calipers.currentDistanceBinding()->value(), 0.3253999999999999));
    EXPECT_TRUE(calipers.currentSnapTargets().empty());
    ASSERT_EQ(snapMode.count(), 2);
    EXPECT_FALSE(snapMode.at(1).at(0).toBool());

    calipers.enterSnapMode(1);
    clickAt(test.figure(), QPoint(600, 600));
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);
}

// OpenRocket bug 88: turning the calipers off in snap mode leaves it (Java's stayed: the overlay
// kept the snap instruction and the next click was taken by snap mode); the hint is the default.
TEST_F(CaliperManagerTest, TurningTheCalipersOffLeavesSnapModeBug88)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.enterSnapMode(1);
    EXPECT_EQ(calipers.overlay(), Overlay::SNAP_MODE_INFO);
    calipers.setEnabled(false);
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::DEFAULT);
    EXPECT_EQ(calipers.overlay(), Overlay::ROCKET_INFO);
    EXPECT_FALSE(calipers.handleSnapModeMouseClicked(QPointF(250, 350)));
    EXPECT_TRUE(paints(test.figure(), test.rocket().getName()));
}

// The design view's switches to 3D and back (CaliperManager.onSwitchTo3D(), onSwitchTo2D(),
// Milestone 6): the calipers off in 3D (snap mode ended) and on again in 2D, at their positions,
// when they were on; left off when they were off; a second switch to 2D changes nothing.
TEST_F(CaliperManagerTest, TheSwitchesTo3DTurnTheCalipersOffAndBackOn)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    EXPECT_FALSE(calipers.wasEnabledBefore3D());
    calipers.setEnabled(true);
    calipers.setCaliperPosition(2, 0.25);
    calipers.enterSnapMode(1);
    calipers.onSwitchTo3D();
    EXPECT_FALSE(calipers.isEnabled());
    EXPECT_TRUE(calipers.wasEnabledBefore3D());
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::DEFAULT);
    EXPECT_FALSE(paints(test.figure(), "1"));
    calipers.onSwitchTo2D();
    EXPECT_TRUE(calipers.isEnabled());
    EXPECT_FALSE(calipers.wasEnabledBefore3D());
    EXPECT_EQ(calipers.caliperPosition(2), 0.25);
    EXPECT_TRUE(paints(test.figure(), "1"));
    calipers.onSwitchTo2D();
    EXPECT_TRUE(calipers.isEnabled());

    calipers.setEnabled(false);
    calipers.onSwitchTo3D();
    EXPECT_FALSE(calipers.wasEnabledBefore3D());
    calipers.onSwitchTo2D();
    EXPECT_FALSE(calipers.isEnabled());
}

// A line out of view has an indicator at the edge (the probe's bounds); a click there brings it
// back 5 % of the visible width from the edge, or a margin beside its sibling when that is there.
TEST_F(CaliperManagerTest, AClickOnAnOutOfViewIndicatorBringsItsLineBackAsTheProbe)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.setCaliperPosition(2, 0.42539999999999994);
    calipers.setCaliperPosition(1, -1.0);
    const QTransform transform = calipers.modelToScreenTransform();
    const QRect      visible   = test.figure().visibleRect();
    const auto       bounds =
        calipers.caliperLine(1).indicatorBounds(calipers.caliperLine(1).screenX(transform), visible,
                                                calipers.caliperLine(2).screenX(transform));
    EXPECT_EQ(bounds, QRectF(0, 330, 58, 70));
    EXPECT_TRUE(calipers.isPressingIndicator(QPointF(29, 365)));
    hoverAt(test, QPoint(29, 365));
    EXPECT_TRUE(calipers.caliperLine(1).isIndicatorHovered());
    EXPECT_TRUE(calipers.isAnyLineHovered());

    clickAt(test.figure(), QPoint(29, 365));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.009051063829787234));

    calipers.setCaliperPosition(1, -1.0);
    calipers.setCaliperPosition(2, -2.0);
    const QTransform both = calipers.modelToScreenTransform();
    EXPECT_EQ(
        calipers.caliperLine(1).indicatorBounds(calipers.caliperLine(1).screenX(both), visible,
                                                calipers.caliperLine(2).screenX(both)),
        QRectF(0, (700.0 / 3) - 20, 58, 70));
    clickAt(test.figure(), QPoint(29, 250));
    // Line 2's indicator is alone at its edge now, at mid height.
    clickAt(test.figure(), QPoint(29, 365));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.009051063829787234));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(2), 0.031678723404255316));
}

// The horizontal calipers at +-span.y / 2 with their distance; a drag at x = 500 snaps in y alone.
TEST_F(CaliperManagerTest, TheHorizontalCalipersDragAsTheProbe)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.setMode(CaliperMode::HORIZONTAL);
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.032308012701892215));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(2), -0.032308012701892215));
    EXPECT_TRUE(nearProbe(calipers.currentDistanceBinding()->value(), 0.06461602540378443));
    EXPECT_EQ(calipers.currentDistanceBinding(), calipers.distanceBinding(CaliperMode::HORIZONTAL));
    const QTransform transform = calipers.modelToScreenTransform();
    EXPECT_TRUE(nearProbe(calipers.horizontalCaliperLine(1).screenY(transform), 278.6094688768719));

    ASSERT_TRUE(pressAt(test, QPoint(500, 279)));
    expectHorizontalDragSteps(test);
    releaseAt(test, QPoint(500, 330));
}

// The side and top views share their positions, the back view has its own, initialised at
// +-span.y / 2; the manager follows the figure's view.
TEST_F(CaliperManagerTest, TheSideAndTopViewsShareThePositionsAndTheBackViewHasItsOwn)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.setCaliperPosition(1, 0.009051063829787234);
    calipers.setCaliperPosition(2, 0.031678723404255316);

    test.figure().setView(FigureView::BACK);
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), -0.032308012701892215));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(2), 0.032308012701892215));
    calipers.setCaliperPosition(1, 0.005);

    test.figure().setView(FigureView::TOP);
    EXPECT_EQ(calipers.caliperPosition(1), 0.009051063829787234);
    EXPECT_EQ(calipers.caliperPosition(2), 0.031678723404255316);
    EXPECT_TRUE(nearProbe(calipers.currentDistanceBinding()->value(), 0.022627659574468082));

    test.figure().setView(FigureView::BACK);
    EXPECT_EQ(calipers.caliperPosition(1), 0.005);
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(2), 0.032308012701892215));
    calipers.setMode(CaliperMode::HORIZONTAL);
    // The back view's horizontal lines at +-span.z / 2 (Java swaps the spans so).
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(1), 0.03680607966083864));
    EXPECT_TRUE(nearProbe(calipers.caliperPosition(2), -0.03680607966083864));
}

// A design without components starts at 0 and 0.2 m, +-0.05 m, and +-0.1 m in the back view.
TEST_F(CaliperManagerTest, ADesignWithoutComponentsStartsAtZeroAndTwentyCentimetres)
{
    const CaliperTestFigure test("new", "design");
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    EXPECT_EQ(calipers.caliperPosition(1), 0.0);
    EXPECT_EQ(calipers.caliperPosition(2), 0.2);
    calipers.setMode(CaliperMode::HORIZONTAL);
    EXPECT_EQ(calipers.caliperPosition(1), 0.05);
    EXPECT_EQ(calipers.caliperPosition(2), -0.05);
    test.figure().setView(FigureView::BACK);
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);
    EXPECT_EQ(calipers.caliperPosition(2), -0.1);
    calipers.setMode(CaliperMode::VERTICAL);
    EXPECT_EQ(calipers.caliperPosition(1), -0.1);
    EXPECT_EQ(calipers.caliperPosition(2), 0.1);
}

// ---------------------------------------------------------------------------------------------
// The figure, the rocket and the rest

// The mode's lines are top extras of the figure while the calipers are on (their labels painted),
// the overlay gives way to the snap instruction in snap mode and to nothing while a line is
// dragged, and comes back after.
TEST_F(CaliperManagerTest, ShowsItsLinesAndSwapsTheOverlayInSnapModeAndWhileDragging)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager&   calipers = test.calipers();
    const std::string name     = test.rocket().getName();
    EXPECT_TRUE(paints(test.figure(), name));
    EXPECT_FALSE(paints(test.figure(), "1"));

    calipers.setEnabled(true);
    EXPECT_TRUE(paints(test.figure(), "1"));
    EXPECT_TRUE(paints(test.figure(), "2"));
    EXPECT_TRUE(paints(test.figure(), name));

    calipers.enterSnapMode(2);
    EXPECT_EQ(calipers.overlay(), Overlay::SNAP_MODE_INFO);
    EXPECT_EQ(calipers.snapModeInfo().caliperNumber(), 2);
    EXPECT_TRUE(paints(test.figure(), QtStrings::toUtf8(calipers.snapModeInfo().message())));
    EXPECT_FALSE(paints(test.figure(), name));
    calipers.exitSnapMode();
    EXPECT_EQ(calipers.overlay(), Overlay::ROCKET_INFO);
    EXPECT_TRUE(paints(test.figure(), name));

    ASSERT_TRUE(pressAt(test, QPoint(171, 300)));
    dragTo(test, QPoint(200, 300));
    EXPECT_EQ(calipers.overlay(), Overlay::NONE);
    EXPECT_FALSE(paints(test.figure(), name));
    EXPECT_TRUE(paints(test.figure(), "7.69 cm"));
    releaseAt(test, QPoint(200, 300));
    EXPECT_EQ(calipers.overlay(), Overlay::ROCKET_INFO);
    EXPECT_TRUE(paints(test.figure(), name));

    calipers.setEnabled(false);
    EXPECT_FALSE(paints(test.figure(), "1"));
}

// Any change of the rocket ends snap mode (a renamed component, a removed one, an undo); a drag
// goes on through them, over the rocket as it is, its snapped target a value that names its
// component by id.
TEST_F(CaliperManagerTest, SnapModeEndsAtAChangeOfTheRocketAndADragGoesOnThroughIt)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager&     calipers = test.calipers();
    OpenRocketDocument* document = test.design().document.get();
    ASSERT_NE(document, nullptr);
    calipers.setEnabled(true);

    calipers.enterSnapMode(1);
    hoverAt(test, QPoint(970, 256));
    ASSERT_TRUE(calipers.hoveredSnapTarget().has_value());
    RocketComponent* const shockCord = &Gui::Test::componentNamed(test.rocket(), "Shock cord");
    ASSERT_EQ(shockCord->getName(), "Shock cord");
    shockCord->setName("Cord");
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_FALSE(calipers.hoveredSnapTarget().has_value());
    EXPECT_EQ(calipers.infoMessage(), InfoMessage::CALIPER_SNAP);

    // A drag snapped to the cord's aft end; the cord is removed (a TREE event) during the drag.
    document->addUndoPosition("Remove the cord");
    ASSERT_TRUE(pressAt(test, QPoint(171, 300)));
    dragTo(test, QPoint(410, 300));
    EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), "Cord/Right edge");
    RocketComponent* parent = shockCord->getParent();
    ASSERT_NE(parent, nullptr);
    static_cast<void>(parent->removeChild(shockCord));
    EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), "?/Right edge");
    EXPECT_TRUE(calipers.isDragging());
    dragTo(test, QPoint(411, 300));
    EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), "Parachute/Right edge");

    // An undo (UNDO: every component replaced) during the drag and in snap mode.
    document->undo();
    dragTo(test, QPoint(410, 300));
    EXPECT_EQ(test.targetName(calipers.shiftDragSnappedTarget()), "Cord/Right edge");
    releaseAt(test, QPoint(410, 300));
    calipers.enterSnapMode(2);
    document->redo();
    EXPECT_FALSE(calipers.isSnapModeActive());
}

// A change of the figure (its rotation) computes the targets of snap mode again; a new
// computation of the CG and CP too. The CG and CP are the last targets, where the carets stand.
TEST_F(CaliperManagerTest, TheSnapTargetsFollowTheFigureAndEndWithTheCgAndCpOfTheCarets)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    calipers.enterSnapMode(1);
    const std::vector<CaliperSnapTarget> targets = calipers.currentSnapTargets();
    ASSERT_GE(targets.size(), 2U);
    const CaliperSnapTarget& cg = targets.at(targets.size() - 2);
    const CaliperSnapTarget& cp = targets.back();
    EXPECT_EQ(cg.getDescription(), "Center of Gravity");
    EXPECT_EQ(cp.getDescription(), "Center of Pressure");
    EXPECT_EQ(cg.getComponentId(), test.rocket().getId());
    EXPECT_EQ(cg.getPosition().x, test.physics().cgCaret().x());
    EXPECT_EQ(cg.getPosition().y, test.physics().cgCaret().y());
    EXPECT_EQ(cp.getPosition().x, test.physics().cpCaret().x());
    EXPECT_EQ(cp.getPosition().y, test.physics().cpCaret().y());

    test.figure().setRotation(0.5);
    EXPECT_TRUE(calipers.isSnapModeActive());
    const std::vector<CaliperSnapTarget>& rotated = calipers.currentSnapTargets();
    ASSERT_EQ(rotated.size(), targets.size());
    EXPECT_EQ(rotated.back().getPosition().x, test.physics().cpCaret().x());
    EXPECT_EQ(rotated.at(rotated.size() - 2).getPosition().y, test.physics().cgCaret().y());
    EXPECT_NE(rotated.at(rotated.size() - 2).getPosition().y, cg.getPosition().y);

    // The back view has no CG and CP.
    test.figure().setView(FigureView::BACK);
    ASSERT_FALSE(calipers.currentSnapTargets().empty());
    EXPECT_NE(calipers.currentSnapTargets().back().getDescription(), "Center of Pressure");
}

// The mode switch leaves snap mode and gives the unit selector the mode's binding; each mode's
// distance has its own unit, which the drag label shows.
TEST_F(CaliperManagerTest, TheModeSwitchLeavesSnapModeAndGivesTheSelectorItsBinding)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    calipers.setEnabled(true);
    QWidget ribbon;
    auto*   selector = makeChild<UnitSelector>(&ribbon, calipers.currentDistanceBinding());
    calipers.setUnitSelector(selector);
    EXPECT_EQ(calipers.unitSelector(), selector);
    const Unit* mm = calipers.currentDistanceBinding()->getUnitGroup().getUnit("mm");
    ASSERT_NE(mm, nullptr);
    selector->setSelectedUnit(*mm);
    EXPECT_EQ(calipers.currentDistanceBinding()->getCurrentUnit().getUnit(), "mm");

    ASSERT_TRUE(pressAt(test, QPoint(171, 300)));
    dragTo(test, QPoint(250, 300));
    EXPECT_EQ(calipers.caliperLine(1).dragPositionLabel().value_or(QString()),
              QStringLiteral("100 mm"));
    releaseAt(test, QPoint(250, 300));

    calipers.enterSnapMode(1);
    calipers.setMode(CaliperMode::HORIZONTAL);
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_EQ(selector->binding(), calipers.distanceBinding(CaliperMode::HORIZONTAL));
    EXPECT_EQ(selector->getSelectedUnit().getUnit(), "cm");
    calipers.setMode(CaliperMode::BOTH);
    EXPECT_EQ(calipers.mode(), CaliperMode::HORIZONTAL);
    calipers.setMode(CaliperMode::VERTICAL);
    EXPECT_EQ(selector->getSelectedUnit().getUnit(), "mm");
}

// The hints are messages.properties' texts.
TEST_F(CaliperManagerTest, TheHintsAreOpenRocketsTexts)
{
    EXPECT_EQ(CaliperManager::infoMessageText(InfoMessage::DEFAULT),
              QStringLiteral("<html>Click to select &nbsp;&nbsp; Shift+click to select other "
                             "&nbsp;&nbsp; Double-click to edit &nbsp;&nbsp; Click+drag to move"));
    EXPECT_EQ(CaliperManager::infoMessageText(InfoMessage::CALIPER_DRAGGING),
              QStringLiteral(
                  "<html>Click+drag to move caliper &nbsp;&nbsp; Shift+click+drag to snap move"));
    EXPECT_EQ(CaliperManager::infoMessageText(InfoMessage::CALIPER_SNAP),
              QStringLiteral("<html>Snap active \u2014 Click+drag to snap caliper to geometry"));
    EXPECT_EQ(CaliperManager::infoMessageText(InfoMessage::CALIPER_DRAGGING_SNAP),
              QStringLiteral("<html>Snap-moving caliper to nearest geometry"));
    EXPECT_EQ(CaliperManager::infoMessageText(InfoMessage::SNAP_MODE),
              QStringLiteral("<html>Select edge or point to snap to &nbsp;&nbsp; Press Escape or "
                             "click empty space to exit"));
}

// Leaving the figure clears the hover flags; nothing hovers while the calipers are off.
TEST_F(CaliperManagerTest, LeavingTheFigureClearsTheHover)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    CaliperManager& calipers = test.calipers();
    hoverAt(test, QPoint(171, 400));
    EXPECT_FALSE(calipers.isAnyLineHovered());
    EXPECT_FALSE(pressAt(test, QPoint(171, 400)));
    releaseAt(test, QPoint(171, 400));
    calipers.setEnabled(true);
    hoverAt(test, QPoint(171, 400));
    EXPECT_TRUE(calipers.isAnyLineHovered());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(&test.figure(), &leave);
    EXPECT_FALSE(calipers.isAnyLineHovered());
}

// The manager refuses a physics of another figure, being a child of its figure and caliper
// numbers other than 1 and 2; turned off, it ends a drag.
TEST_F(CaliperManagerTest, RefusesWhatItCannotTakeAndEndsADragWhenTurnedOff)
{
    const CaliperTestFigure test("example", kSimpleRocket);
    ASSERT_TRUE(test.isReady());
    const InMemoryPreferences preferences;
    RocketFigure              other(test.rocket(), preferences, 96.0, nullptr);
    EXPECT_THROW({ const CaliperManager refused(other, test.physics()); }, BugError);
    EXPECT_THROW(
        { const CaliperManager refused(test.figure(), test.physics(), &test.figure()); }, BugError);
    CaliperManager& calipers = test.calipers();
    EXPECT_THROW(calipers.enterSnapMode(3), BugError);
    EXPECT_THROW(static_cast<void>(calipers.caliperPosition(0)), BugError);
    EXPECT_THROW(calipers.setCaliperPosition(3, 0.1), BugError);
    EXPECT_FALSE(calipers.isSnapModeActive());

    calipers.setEnabled(true);
    ASSERT_TRUE(pressAt(test, QPoint(171, 300)));
    dragTo(test, QPoint(250, 300));
    calipers.setEnabled(false);
    EXPECT_FALSE(calipers.isDragging());
    EXPECT_FALSE(calipers.caliperLine(1).dragPositionLabel().has_value());
    EXPECT_FALSE(calipers.handleMouseDragged(QPointF(260, 300), false));
    releaseAt(test, QPoint(260, 300));
}

// Destroyed, the manager takes its lines back and gives the figure its overlay back; once the
// figure is gone, it does nothing.
TEST_F(CaliperManagerTest, TakesItsElementsBackAndOutlivesItsFigure)
{
    const QtRocket::Test::PinnedDesign design =
        QtRocket::Test::loadPinnedDesign("example", kSimpleRocket);
    ASSERT_TRUE(design.isLoaded());
    const InMemoryPreferences preferences;
    auto figure = std::make_unique<RocketFigure>(design.rocket(), preferences, 96.0, nullptr);
    figure->resize(1000, 700);
    DesignPhysics physics(*figure, preferences);
    auto          calipers = std::make_unique<CaliperManager>(*figure, physics);
    calipers->setEnabled(true);
    calipers->enterSnapMode(1);
    EXPECT_FALSE(paints(*figure, design.rocket().getName()));
    calipers.reset();
    EXPECT_TRUE(paints(*figure, design.rocket().getName()));
    EXPECT_FALSE(paints(*figure, "1"));

    calipers = std::make_unique<CaliperManager>(*figure, physics);
    calipers->setEnabled(true);
    figure.reset();
    EXPECT_FALSE(calipers->handleMousePressed(QPointF(171, 300)));
    calipers->setCaliperPosition(1, 0.2);
    calipers->enterSnapMode(1);
    EXPECT_TRUE(calipers->currentSnapTargets().empty());
    calipers->setEnabled(false);
}

}  // namespace

}  // namespace QtRocket::Gui
