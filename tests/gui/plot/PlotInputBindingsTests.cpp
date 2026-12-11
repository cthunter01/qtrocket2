#include "QtRocket/gui/plot/PlotInputBindings.h"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#include <QApplication>
#include <QContextMenuEvent>
#include <QEvent>
#include <QMouseEvent>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QWheelEvent>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>
#include <rocketplot/Axis.h>
#include <rocketplot/InputBindings.h>
#include <rocketplot/Legend.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/plot/PlotReadout.h"
#include "plot/PlotReadback.h"

// OpenRocket has no JUnit test of its charts' mouse handling. The gestures expected are the table
// of PlotInputBindings.h: JFreeChart's ChartPanel as OpenRocket sets it up
// (ChartPanel.mousePressed() draws the zoom rectangle unless the pan modifier is held,
// MouseWheelHandler zooms both axes about the pointer), read from JFreeChart 1.5.6's classes, in
// rocketplot's gestures.

namespace QtRocket::Gui
{

namespace
{

using PlotInputBindingsTest = Gui::Test::GuiTest;
using rocketplot::Gesture;
using rocketplot::PlotAction;

constexpr int kPlotWidth  = 400;
constexpr int kPlotHeight = 300;
/// One notch of a mouse wheel, away from the user (QWheelEvent::angleDelta()).
constexpr int kWheelNotch = 120;

/// The action of @p gesture with the left button (or none, for the gestures without one) and
/// @p modifiers in @p bindings.
[[nodiscard]] PlotAction leftAction(const rocketplot::InputBindings& bindings, Gesture gesture,
                                    Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const bool withButton =
        gesture == Gesture::DRAG || gesture == Gesture::CLICK || gesture == Gesture::DOUBLE_CLICK;
    return bindings.action(gesture, withButton ? Qt::LeftButton : Qt::NoButton, modifiers);
}

/// Gives @p plot a line from (0, 0) to (10, 100) and its size.
void addLine(rocketplot::PlotWidget& plot)
{
    const std::vector<double> x{0.0, 2.0, 5.0, 10.0};
    const std::vector<double> y{0.0, 40.0, 70.0, 100.0};
    plot.addLine(x, y, rocketplot::literalText(QStringLiteral("Line")));
    plot.resize(kPlotWidth, kPlotHeight);
}

/// Sends @p widget a mouse event of @p type at @p position.
void sendMouse(QWidget& widget, QEvent::Type type, QPointF position, Qt::MouseButton button,
               Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers)
{
    QMouseEvent event(type, position, widget.mapToGlobal(position), button, buttons, modifiers);
    QApplication::sendEvent(&widget, &event);
}

/// Drags the left button over @p widget from @p from to @p to, holding @p modifiers.
void dragLeft(QWidget& widget, QPointF from, QPointF to,
              Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    sendMouse(widget, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, modifiers);
    sendMouse(widget, QEvent::MouseMove, (from + to) / 2.0, Qt::NoButton, Qt::LeftButton,
              modifiers);
    sendMouse(widget, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, modifiers);
    sendMouse(widget, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, modifiers);
}

/// Double-clicks the left button at @p position of @p widget.
void doubleClickLeft(QWidget& widget, QPointF position)
{
    sendMouse(widget, QEvent::MouseButtonPress, position, Qt::LeftButton, Qt::LeftButton,
              Qt::NoModifier);
    sendMouse(widget, QEvent::MouseButtonRelease, position, Qt::LeftButton, Qt::NoButton,
              Qt::NoModifier);
    sendMouse(widget, QEvent::MouseButtonDblClick, position, Qt::LeftButton, Qt::LeftButton,
              Qt::NoModifier);
    sendMouse(widget, QEvent::MouseButtonRelease, position, Qt::LeftButton, Qt::NoButton,
              Qt::NoModifier);
}

/// Turns a mouse wheel (not a trackpad) one notch away from the user at @p position of @p widget,
/// holding @p modifiers.
void turnWheel(QWidget& widget, QPointF position, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QWheelEvent event(position, widget.mapToGlobal(position), QPoint(), QPoint(0, kWheelNotch),
                      Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&widget, &event);
}

/// The point at the fractions @p x and @p y of @p area's width and height from its top left.
[[nodiscard]] QPointF pointIn(const QRectF& area, double x, double y)
{
    return {area.left() + (x * area.width()), area.top() + (y * area.height())};
}

/// A readout's text of @p target: the point's index, none elsewhere.
[[nodiscard]] QString pointText(const PlotReadout::Target& target)
{
    return target.series != nullptr ? QStringLiteral("point %1").arg(target.point) : QString();
}

/// A readout hook that keeps the last text it was given.
struct LastText
{
    void operator()(const QPoint& /*position*/, const QString& shown) const { *text = shown; }

    std::shared_ptr<QString> text = std::make_shared<QString>();
};

/// Whether no binding of @p bindings zooms to a box or takes the right button (which opens the
/// context menu where there is one).
[[nodiscard]] bool hasNoBoxZoomNorRightButton(const rocketplot::InputBindings& bindings)
{
    return std::ranges::none_of(
        bindings.bindings(), [](const rocketplot::InputBindings::Binding& binding) {
            return binding.action == PlotAction::BOX_ZOOM || binding.button == Qt::RightButton;
        });
}

/// Whether @p bindings pan with the left drag and zoom with the wheel whatever keys are held: every
/// combination of Shift, Ctrl, Alt and Meta (OpenRocket's landing chart tests none of them).
[[nodiscard]] testing::AssertionResult pansAndZoomsWithAnyKeys(
    const rocketplot::InputBindings& bindings)
{
    constexpr std::array<Qt::KeyboardModifier, 4> kKeys{Qt::ShiftModifier, Qt::ControlModifier,
                                                        Qt::AltModifier, Qt::MetaModifier};
    for (unsigned subset = 0; subset < 16U; ++subset)
    {
        Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        for (unsigned key = 0; key < kKeys.size(); ++key)
        {
            if ((subset & (1U << key)) != 0U)
            {
                modifiers |= kKeys.at(key);
            }
        }
        if (leftAction(bindings, Gesture::DRAG, modifiers) != PlotAction::PAN ||
            leftAction(bindings, Gesture::WHEEL, modifiers) != PlotAction::ZOOM)
        {
            return testing::AssertionFailure()
                   << "no pan or zoom with the modifiers " << modifiers.toInt();
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p inner lies inside @p outer and is narrower.
[[nodiscard]] bool isZoomedIn(rocketplot::Range inner, rocketplot::Range outer)
{
    return inner.min >= outer.min && inner.max <= outer.max && inner.span() < outer.span();
}

TEST_F(PlotInputBindingsTest, TheChartPanelsDragDrawsTheZoomBox)
{
    const rocketplot::InputBindings bindings = PlotInputBindings::chartPanel();
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG), PlotAction::BOX_ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ShiftModifier), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ControlModifier), PlotAction::NONE);
    EXPECT_EQ(leftAction(bindings, Gesture::DOUBLE_CLICK), PlotAction::RESET);
    EXPECT_EQ(leftAction(bindings, Gesture::CLICK), PlotAction::NONE);
    EXPECT_EQ(bindings.action(Gesture::CLICK, Qt::BackButton, Qt::NoModifier), PlotAction::BACK);
    EXPECT_EQ(bindings.action(Gesture::CLICK, Qt::ForwardButton, Qt::NoModifier),
              PlotAction::FORWARD);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL), PlotAction::ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL, Qt::ControlModifier), PlotAction::ZOOM_X);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL, Qt::ShiftModifier), PlotAction::ZOOM_Y);
    EXPECT_EQ(leftAction(bindings, Gesture::SCROLL), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::SCROLL, Qt::ControlModifier), PlotAction::ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::PINCH), PlotAction::ZOOM);
    // The right button stays free for the context menu.
    EXPECT_EQ(bindings.action(Gesture::DRAG, Qt::RightButton, Qt::NoModifier), PlotAction::NONE);
    EXPECT_EQ(bindings.action(Gesture::CLICK, Qt::RightButton, Qt::NoModifier), PlotAction::NONE);
    // rocketplot's defaults, nothing more.
    EXPECT_EQ(bindings.bindings().size(), rocketplot::InputBindings::defaults().bindings().size());
}

TEST_F(PlotInputBindingsTest, NoneBindsNothing)
{
    const rocketplot::InputBindings bindings = PlotInputBindings::none();
    EXPECT_TRUE(bindings.bindings().isEmpty());
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG), PlotAction::NONE);
    EXPECT_EQ(leftAction(bindings, Gesture::DOUBLE_CLICK), PlotAction::NONE);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL), PlotAction::NONE);
    EXPECT_EQ(leftAction(bindings, Gesture::PINCH), PlotAction::NONE);
}

TEST_F(PlotInputBindingsTest, ADragZoomsToTheBoxAndADoubleClickRestoresTheRanges)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setInputBindings(PlotInputBindings::chartPanel());
    const rocketplot::Range x    = plot.xAxis()->range();
    const rocketplot::Range y    = plot.yAxis()->range();
    const QRectF            area = plot.plotArea();

    dragLeft(plot, pointIn(area, 0.25, 0.25), pointIn(area, 0.75, 0.75));
    EXPECT_TRUE(isZoomedIn(plot.xAxis()->range(), x));
    EXPECT_TRUE(isZoomedIn(plot.yAxis()->range(), y));
    EXPECT_FALSE(plot.xAxis()->autoscale());
    EXPECT_FALSE(plot.yAxis()->autoscale());

    doubleClickLeft(plot, pointIn(area, 0.5, 0.5));
    EXPECT_TRUE(plot.xAxis()->autoscale());
    EXPECT_TRUE(plot.yAxis()->autoscale());
    EXPECT_EQ(plot.xAxis()->range().min, x.min);
    EXPECT_EQ(plot.xAxis()->range().max, x.max);
    EXPECT_EQ(plot.yAxis()->range().min, y.min);
    EXPECT_EQ(plot.yAxis()->range().max, y.max);
}

TEST_F(PlotInputBindingsTest, AShiftDragPans)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setInputBindings(PlotInputBindings::chartPanel());
    const rocketplot::Range x    = plot.xAxis()->range();
    const QRectF            area = plot.plotArea();

    // To the right: the view moves left, to smaller values, at the same scale.
    dragLeft(plot, pointIn(area, 0.25, 0.5), pointIn(area, 0.75, 0.5), Qt::ShiftModifier);
    const rocketplot::Range panned = plot.xAxis()->range();
    EXPECT_LT(panned.min, x.min);
    EXPECT_NEAR(panned.span(), x.span(), x.span() * 1e-9);
}

TEST_F(PlotInputBindingsTest, TheWheelZooms)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setInputBindings(PlotInputBindings::chartPanel());
    const rocketplot::Range x = plot.xAxis()->range();
    const rocketplot::Range y = plot.yAxis()->range();

    turnWheel(plot, pointIn(plot.plotArea(), 0.5, 0.5));
    EXPECT_TRUE(isZoomedIn(plot.xAxis()->range(), x));
    EXPECT_TRUE(isZoomedIn(plot.yAxis()->range(), y));
}

// SimulationChart: a ChartPanel whose plots pan (Plot.java: setDomainPannable(true),
// setRangePannable(true)) with its pan modifier, Ctrl; the plot dialog's help text names the
// gestures ("ctrl-left click drag to pan", "ctrl-mouse wheel to zoom x axis only").
TEST_F(PlotInputBindingsTest, TheSimulationChartPansWithCtrl)
{
    const rocketplot::InputBindings bindings = PlotInputBindings::simulationChart();
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ControlModifier), PlotAction::PAN);
    // The rest as chartPanel().
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG), PlotAction::BOX_ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ShiftModifier), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::DOUBLE_CLICK), PlotAction::RESET);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL), PlotAction::ZOOM);
    EXPECT_EQ(bindings.action(Gesture::DRAG, Qt::RightButton, Qt::NoModifier), PlotAction::NONE);
    EXPECT_EQ(bindings.bindings().size(), PlotInputBindings::chartPanel().bindings().size() + 1);
}

TEST_F(PlotInputBindingsTest, ACtrlDragPansASimulationChart)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setInputBindings(PlotInputBindings::simulationChart());
    const rocketplot::Range x    = plot.xAxis()->range();
    const QRectF            area = plot.plotArea();

    dragLeft(plot, pointIn(area, 0.25, 0.5), pointIn(area, 0.75, 0.5), Qt::ControlModifier);
    const rocketplot::Range panned = plot.xAxis()->range();
    EXPECT_LT(panned.min, x.min);
    EXPECT_NEAR(panned.span(), x.span(), x.span() * 1e-9);
}

// OpenRocket bug 47: SimulationChart's wheel handler tests the legacy modifiers against
// CTRL_DOWN_MASK, which never matches, so Ctrl and the wheel zoom both axes there.
TEST_F(PlotInputBindingsTest, CtrlAndTheWheelZoomTheXAxisAlone)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setInputBindings(PlotInputBindings::simulationChart());
    EXPECT_EQ(leftAction(plot.inputBindings(), Gesture::WHEEL, Qt::ControlModifier),
              PlotAction::ZOOM_X);
    const rocketplot::Range x = plot.xAxis()->range();
    const rocketplot::Range y = plot.yAxis()->range();

    turnWheel(plot, pointIn(plot.plotArea(), 0.5, 0.5), Qt::ControlModifier);
    EXPECT_TRUE(isZoomedIn(plot.xAxis()->range(), x));
    EXPECT_EQ(plot.yAxis()->range().min, y.min);
    EXPECT_EQ(plot.yAxis()->range().max, y.max);
}

TEST_F(PlotInputBindingsTest, APlotWithoutInteractionTakesNoGestureAndHasNoMenu)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setCrosshairEnabled(true);
    PlotInputBindings::setNoInteraction(plot);
    EXPECT_EQ(plot.inputBindings(), PlotInputBindings::none());
    EXPECT_EQ(plot.contextMenuPolicy(), Qt::NoContextMenu);
    EXPECT_FALSE(plot.legend()->isInteractive());
    EXPECT_FALSE(plot.isCrosshairEnabled());

    const rocketplot::Range x    = plot.xAxis()->range();
    const QRectF            area = plot.plotArea();
    dragLeft(plot, pointIn(area, 0.25, 0.25), pointIn(area, 0.75, 0.75));
    turnWheel(plot, pointIn(area, 0.5, 0.5));
    EXPECT_EQ(plot.xAxis()->range().min, x.min);
    EXPECT_EQ(plot.xAxis()->range().max, x.max);
    EXPECT_TRUE(plot.xAxis()->autoscale());

    const QPoint      middle = area.center().toPoint();
    QContextMenuEvent event(QContextMenuEvent::Mouse, middle, plot.mapToGlobal(middle));
    QApplication::sendEvent(&plot, &event);
    EXPECT_EQ(QApplication::activePopupWidget(), nullptr);
}

// Port of MonteCarloMetricsPanelTest.testMetricChartsDoNotRetainInteractiveZoomState, adapted:
// MonteCarloMetricsPanel.configureChartInteraction() on a fresh ChartPanel is setReadoutOnly() on a
// fresh plot. Its expectations: neither axis zooms (no drag, no box, no reset here either), the
// wheel does nothing, no popup menu, and the tool tips show at once (initial and reshow delays 0:
// the readout's text comes with the crosshair's first move onto a point, without a timer).
TEST_F(PlotInputBindingsTest, AReadoutOnlyPlotTakesNoGestureAndHasNoMenuButFollowsTheData)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setCrosshairEnabled(false);
    PlotInputBindings::setReadoutOnly(plot);
    EXPECT_EQ(plot.inputBindings(), PlotInputBindings::none());
    EXPECT_EQ(plot.contextMenuPolicy(), Qt::NoContextMenu);
    EXPECT_FALSE(plot.legend()->isInteractive());
    EXPECT_TRUE(plot.isCrosshairEnabled());
    EXPECT_EQ(plot.crosshairMode(), rocketplot::CrosshairMode::SNAP);

    const rocketplot::Range x    = plot.xAxis()->range();
    const rocketplot::Range y    = plot.yAxis()->range();
    const QRectF            area = plot.plotArea();
    dragLeft(plot, pointIn(area, 0.25, 0.25), pointIn(area, 0.75, 0.75));
    dragLeft(plot, pointIn(area, 0.25, 0.25), pointIn(area, 0.75, 0.75), Qt::ShiftModifier);
    turnWheel(plot, pointIn(area, 0.5, 0.5));
    doubleClickLeft(plot, pointIn(area, 0.5, 0.5));
    EXPECT_EQ(plot.xAxis()->range(), x);
    EXPECT_EQ(plot.yAxis()->range(), y);
    EXPECT_TRUE(plot.xAxis()->autoscale());
    EXPECT_FALSE(plot.canGoBack());

    const QPoint      middle = area.center().toPoint();
    QContextMenuEvent event(QContextMenuEvent::Mouse, middle, plot.mapToGlobal(middle));
    QApplication::sendEvent(&plot, &event);
    EXPECT_EQ(QApplication::activePopupWidget(), nullptr);

    // The crosshair goes to the point near the pointer, and the readout shows its text at once.
    const LastText shown;
    PlotReadout    readout(plot, pointText, nullptr);
    readout.setHook(shown);
    EXPECT_EQ(Gui::Test::moveCrosshairToPoint(plot, 0, 2, QPointF(2.0, 2.0)),
              (Gui::Test::CrosshairReadback{.series = 0, .point = 2}));
    EXPECT_EQ(*shown.text, QStringLiteral("point 2"));
}

// LandingDispersionResultsDialog.installChartMouseControls(): a left drag over the data area pans
// whatever keys are held, the wheel there zooms both axes; no zoom rectangle, no popup.
TEST_F(PlotInputBindingsTest, TheLandingChartPansWithTheLeftDragAndZoomsWithTheWheel)
{
    const rocketplot::InputBindings bindings = PlotInputBindings::landingChart();
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ShiftModifier), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ControlModifier), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL), PlotAction::ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL, Qt::ShiftModifier), PlotAction::ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL, Qt::ControlModifier), PlotAction::ZOOM);
    // Alt (Option on macOS), Meta (the Control key on macOS) and any two keys too.
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::AltModifier), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::WHEEL, Qt::MetaModifier), PlotAction::ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::DRAG, Qt::ControlModifier | Qt::ShiftModifier),
              PlotAction::PAN);
    EXPECT_TRUE(pansAndZoomsWithAnyKeys(bindings));
    // QtRocket's other charts' gestures besides.
    EXPECT_EQ(leftAction(bindings, Gesture::DOUBLE_CLICK), PlotAction::RESET);
    EXPECT_EQ(bindings.action(Gesture::CLICK, Qt::BackButton, Qt::NoModifier), PlotAction::BACK);
    EXPECT_EQ(bindings.action(Gesture::CLICK, Qt::ForwardButton, Qt::NoModifier),
              PlotAction::FORWARD);
    EXPECT_EQ(leftAction(bindings, Gesture::SCROLL), PlotAction::PAN);
    EXPECT_EQ(leftAction(bindings, Gesture::SCROLL, Qt::ControlModifier), PlotAction::ZOOM);
    EXPECT_EQ(leftAction(bindings, Gesture::PINCH), PlotAction::ZOOM);
    EXPECT_TRUE(hasNoBoxZoomNorRightButton(bindings));
}

TEST_F(PlotInputBindingsTest, ALandingChartPansAndZoomsToScaleWithoutAMenu)
{
    rocketplot::PlotWidget plot;
    addLine(plot);
    plot.setAspectRatio(1.0);
    PlotInputBindings::setLandingChart(plot);
    EXPECT_EQ(plot.inputBindings(), PlotInputBindings::landingChart());
    EXPECT_EQ(plot.contextMenuPolicy(), Qt::NoContextMenu);
    EXPECT_TRUE(plot.legend()->isInteractive());

    const rocketplot::Range x    = plot.xAxis()->range();
    const rocketplot::Range y    = plot.yAxis()->range();
    const QRectF            area = plot.plotArea();
    // A Shift drag pans too: no box zoom.
    dragLeft(plot, pointIn(area, 0.25, 0.25), pointIn(area, 0.75, 0.75), Qt::ShiftModifier);
    EXPECT_LT(plot.xAxis()->range().min, x.min);
    EXPECT_NEAR(plot.xAxis()->range().span(), x.span(), x.span() * 1e-9);
    EXPECT_NEAR(plot.yAxis()->range().span(), y.span(), y.span() * 1e-9);

    // Ctrl and the wheel zoom both axes, to scale.
    const rocketplot::Range panned = plot.xAxis()->range();
    const rocketplot::Range height = plot.yAxis()->range();
    turnWheel(plot, pointIn(plot.plotArea(), 0.5, 0.5), Qt::ControlModifier);
    EXPECT_LT(plot.xAxis()->range().span(), panned.span());
    EXPECT_LT(plot.yAxis()->range().span(), height.span());
    EXPECT_NEAR(plot.xAxis()->range().span() / panned.span(),
                plot.yAxis()->range().span() / height.span(), 1e-9);

    const QPoint      middle = area.center().toPoint();
    QContextMenuEvent event(QContextMenuEvent::Mouse, middle, plot.mapToGlobal(middle));
    QApplication::sendEvent(&plot, &event);
    EXPECT_EQ(QApplication::activePopupWidget(), nullptr);
}

}  // namespace

}  // namespace QtRocket::Gui
