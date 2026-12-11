#pragma once

#include <rocketplot/InputBindings.h>
#include <rocketplot/PlotWidget.h>

namespace QtRocket::Gui
{

/// The pointer gestures of QtRocket's plots, as rocketplot's InputBindings
/// (PlotWidget::setInputBindings()). OpenRocket's charts are JFreeChart ChartPanels; rocketplot's
/// gestures take the place of their mouse handling (the user's decision U-M3-6b, a documented
/// difference), arranged so that what a ChartPanel does with a gesture, the plot does too:
///
/// Each gesture, with what chartPanel() binds it to and what OpenRocket's ChartPanel does with it:
/// - Left drag: BOX_ZOOM; ChartPanel: the zoom rectangle.
/// - Shift + left drag: PAN; ChartPanel: the zoom rectangle.
/// - Ctrl + left drag: nothing; ChartPanel: nothing (a pan, which its plots refuse); in the
///   simulation plots a pan (simulationChart()).
/// - Double-click (left): RESET (autoscale, or the axes' home ranges where they have them);
///   ChartPanel: nothing (the popup's Auto Range).
/// - Back / forward mouse button: BACK / FORWARD; ChartPanel: nothing.
/// - Wheel: ZOOM about the pointer; ChartPanel: zoom about the pointer.
/// - Ctrl + wheel, Shift + wheel: ZOOM_X, ZOOM_Y; ChartPanel: zoom about the pointer (both axes).
/// - Trackpad scroll: PAN; ChartPanel: zoom (Java delivers it as the wheel).
/// - Ctrl + trackpad scroll: ZOOM; ChartPanel: zoom.
/// - Pinch: ZOOM; ChartPanel: nothing.
///
/// A ChartPanel restores the automatic ranges after a drag up and to the left, ignores a zoom
/// rectangle narrower than 10 pixels and zooms with the wheel only over the data area; rocketplot
/// zooms to any rectangle dragged out (a thin one along one axis), zooms one axis with the wheel
/// over it, and a double-click restores the ranges. The right button opens the context
/// menu, as it opens a ChartPanel's popup: rocketplot's menu (Back, Forward, Reset view, the
/// crosshair, Copy image) with QtRocket's Export... (PlotExport) instead of JFreeChart's Copy,
/// Save as PNG and Zoom In / Zoom Out / Auto Range submenus. Where OpenRocket's chart has none of
/// this (MotorInformationPanel's preview: no zoom, no wheel, no popup), setNoInteraction(); where
/// it has only its tool tips (Milestone 7's Monte Carlo metric charts), setReadoutOnly(); the
/// Monte Carlo landing chart, which OpenRocket pans and zooms itself, setLandingChart().
class PlotInputBindings
{
public:
    PlotInputBindings() = delete;

    /// The gestures of an interactive chart (a ChartPanel with zooming and the wheel on: the
    /// thrust-curve dialog, Milestone 4's plot dialog): the list above, which is
    /// rocketplot::InputBindings::defaults() with the left drag and the Shift + left drag swapped.
    [[nodiscard]] static rocketplot::InputBindings chartPanel();

    /// The gestures of the simulation plots (OpenRocket's SimulationChart, a ChartPanel whose
    /// plots can be panned, Plot.java's setDomainPannable() and setRangePannable()): chartPanel()
    /// with Ctrl + left drag bound to PAN, which pans a ChartPanel (its pan mask, Ctrl; the plot
    /// dialog's help text: "ctrl-left click drag to pan"). Ctrl + wheel zooms the x axis alone, as
    /// that help text says ("ctrl-mouse wheel to zoom x axis only") and SimulationChart does not:
    /// its wheel handler tests the legacy modifiers against CTRL_DOWN_MASK, which never matches,
    /// so Ctrl + wheel zooms both axes there (OpenRocket bug 47, fixed: rocketplot's ZOOM_X, as
    /// in chartPanel()). SimulationChart's right drag, a zoom that follows the pointer, has no
    /// rocketplot action (rocketplot's N19): the right button opens the context menu, as in the
    /// other charts. OpenRocket refuses to pan or zoom out beyond the ranges its axis fitting
    /// computed (Plot.PresetNumberAxis); rocketplot has no such limit (its N17), so here the view
    /// can go beyond them, and Reset view comes back to them (the axes' home ranges,
    /// DataPlot::setHomeRanges()).
    [[nodiscard]] static rocketplot::InputBindings simulationChart();

    /// No gesture does anything (rocketplot::InputBindings with no binding).
    [[nodiscard]] static rocketplot::InputBindings none();

    /// Makes @p plot one the pointer does nothing to (OpenRocket's ChartPanel without zooming,
    /// mouse wheel, popup menu or tool tips, as MotorInformationPanel's preview): none(), no
    /// context menu (Qt::NoContextMenu), a legend that takes no clicks (Legend::setInteractive())
    /// and no crosshair.
    static void setNoInteraction(rocketplot::PlotWidget& plot);

    /// Makes @p plot one the pointer only reads (OpenRocket's ChartPanel with its tool tips and
    /// nothing else: MonteCarloMetricsPanel.configureChartInteraction() turns off the mouse zoom,
    /// the wheel and the popup menu, and a ChartPanel takes no other gesture): none(), no context
    /// menu (Qt::NoContextMenu), a legend that takes no clicks, and the crosshair on and snapping
    /// to the data (CrosshairMode::SNAP), which a readout (PlotReadout) follows for the tool
    /// tips. setNoInteraction() turns the crosshair, and with it the tool tips, off. The view
    /// stays at its ranges: no gesture zooms, pans or resets it, so a chart shown anew shows its
    /// home ranges (OpenRocket's charts keep no zoom).
    static void setReadoutOnly(rocketplot::PlotWidget& plot);

    /// The gestures of the Monte Carlo landing chart (LandingDispersionResultsDialog
    /// .installChartMouseControls(), "simple map-like chart interaction"): a ChartPanel without
    /// its own zoom, wheel or popup (createChartPanel()), whose left drag over the data area pans
    /// (whatever keys are held) and whose wheel there zooms both axes by 1.15 to the power of the
    /// wheel's turn, about the middle of the view. Here:
    /// - Left drag, whatever keys are held (every combination of Shift, Ctrl, Alt and Meta, which
    ///   rocketplot matches exactly): PAN (no box zoom, which "can distort a geographic scatter
    ///   plot").
    /// - Wheel, whatever keys are held: ZOOM, both axes (the plot keeps its aspect
    ///   ratio, which makes every zoom zoom both), about the pointer: rocketplot zooms about the
    ///   pointer where OpenRocket zooms about the middle of the view (rocketplot's N25, a gesture
    ///   difference), by rocketplot's step for a notch.
    /// - Double-click (left): RESET, the home ranges (the chart's "Fit all landings"); OpenRocket:
    ///   nothing.
    /// - Back / forward mouse button: BACK / FORWARD; OpenRocket: nothing.
    /// - Trackpad scroll: PAN, Ctrl + trackpad scroll and a pinch: ZOOM, as in the other charts
    ///   (Java delivers a trackpad's scroll as the wheel: a zoom).
    /// Over an axis a gesture acts on that axis alone, where OpenRocket's acts only over the data
    /// area; with a fixed aspect ratio rocketplot zooms both axes either way.
    [[nodiscard]] static rocketplot::InputBindings landingChart();

    /// Makes @p plot the landing chart's: landingChart() and no context menu (the chart's popup
    /// menu is null: no rocketplot menu, nor a legend entry's, whose own menu goes with it). The
    /// legend stays interactive (a click hides or shows an entry's series, pointing at it brings
    /// them forward: rocketplot's, in place of OpenRocket's highlight of the series under the
    /// pointer's legend entry), and the crosshair is left as the plot has it (the readout's).
    static void setLandingChart(rocketplot::PlotWidget& plot);
};

}  // namespace QtRocket::Gui
