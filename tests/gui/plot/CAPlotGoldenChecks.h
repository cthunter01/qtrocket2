#pragma once

// A drawn component analysis plot (plot/CAPlot over rocketplot, read back without pixels through
// plot/PlotReadback.h) against OpenRocket's component analysis plot of the same sweep and
// configuration: the core's component analysis plot goldens (tests/data/goldens/plots/
// ca-plots.json, read through tests/core/plot/CAPlotGoldens.h). What the chart's golden test
// (plot/ca_plot_chart_golden_tests.cpp: a few examples), the plot dialog's test of its default plot
// (dialogs/componentanalysis/CAPlotDialogTests.cpp) and the component analysis exit (run 4's
// ComponentAnalysisExitGolden: the dialog's plots of every example) compare:
// - the plot's model (CAPlot::model()) as the core's golden test compares it
//   (QtRocket::Test::compareCAPlotModel(): the automatic axes, the filled ranges, the texts, the
//   series, the legend and every tool tip of the table);
// - what the chart shows: the title and the subtitle, the axes' labels, the right axis shown only
//   for series on it, the axes' home ranges (rocketplot's Axis::setHomeRange()); each series' name,
//   axis, colour (PlotColors::plotColor() of its colour index: the configurations of the table
//   give no row a colour of its own), legend group (its legend key), solid line 1.5 pixels wide,
//   marker (the square while the points are shown) and points; the legend's entries (name, group,
//   series); the lines at x = 0 and y = 0 and no other annotation;
// - the readout: for each series, the first tool tip of the table whose point the crosshair snaps
//   to when the pointer is on it (where two series meet, the crosshair may take the other's:
//   that tool tip is then compared if the table has it, else the next one is tried), the plot's
//   readout text against the table's.
// Numbers within the table's tolerances (QtRocket::Test::kGoldenCAPlotRelative, with the
// absolute kGoldenCAPlotZeroFloor; NaN and the infinities exactly), texts exactly.

#include <cstddef>
#include <string>

#include "plot/CAPlotGoldens.h"

namespace QtRocket::Gui
{
class CAPlot;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// What differs between @p plot and OpenRocket's plot @p golden (see the file comment), one line
/// each, empty when nothing does; @p compared counts the values and texts compared. The plot is
/// laid out at a size of its own (resized, or in a dialog that is shown), and its readout hook
/// keeps tool tips off the screen (DataPlot::setReadoutHook(): QToolTip leaves a window behind,
/// which GuiTest refuses); the check moves its crosshair (through CAPlot::plotWidget()).
[[nodiscard]] std::string compareCAPlotChart(const CAPlot&                       plot,
                                             const QtRocket::Test::GoldenCAPlot& golden,
                                             std::size_t&                        compared);

}  // namespace QtRocket::Gui::Test
