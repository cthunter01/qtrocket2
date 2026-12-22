#pragma once

#include <cstddef>

#include <QObject>
#include <QString>

#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/plot/CAPlotModel.h"

class QWidget;

namespace QtRocket::Gui
{

class GuiServices;

/// The chart of OpenRocket's component analysis plot (swing gui/dialogs/componentanalysis/
/// CAPlot.java with its base gui/plot/Plot.java): the core's CAPlotModel of a parameter sweep and a
/// plot configuration, drawn on a DataPlot. The component analysis plot dialog
/// (dialogs/componentanalysis/CAPlotDialog) shows it, as OpenRocket's CAPlotDialog shows its
/// CAPlot.
///
/// What it draws, as the model has it (see CAPlotModel for the computing, and DataPlot for the
/// chart):
/// - Titled with the model's title (the Plot / Export tab's "Component Analysis Plot"), the
///   configuration's name below without its HTML (the preset's "Total CD vs. Mach number"); the x
///   axis labelled "<type> (<unit>)" (getDomainLabel(): the Mach number has no unit shown), each y
///   axis with the names of its rows' types joined by "; " (YAxis::label); the right one only when
///   a series is on it.
/// - The series (getSeries(): axis by axis, row by row, component by component), named as
///   OpenRocket's ("Total CD (A simple model rocket)"), each with a legend entry of its own, whose
///   legend group is the series' legend key ("<row>:<component>", CAPlot's setLegendKey():
///   components need not have distinct names, so two of one name have two entries, each standing
///   for its own series), in the row's colour (its own, else PlotColors::plotColor() of the
///   series' colour index), in the row's line style, and with JFreeChart's first point shape, the
///   6 x 6 square, while the points are shown (kPointShape: Plot's renderer takes
///   DEFAULT_SHAPE_SEQUENCE[series % branch count], and the component analysis plot has one
///   branch).
/// - The home ranges: the domain's (getDomainRange(): the x values with JFreeChart's half unit on
///   either side) and the y axes' filled ranges (YAxis::range of an axis with series).
/// - Lines across the plot at x = 0 and at y = 0 on the left axis (Plot's ValueMarker(0) on the
///   domain and on the range: JFreeChart's grey 0.5 pixel line, opacity 0.8, over the series).
///   DataPlot draws the one at y = 0, this plot the one at x = 0, which stays: a simulation plot's
///   events clear it, and the component analysis plot draws no events.
/// - The readout (DataPlot): the model's tool tip of the point under the crosshair
///   (CAPlotModel::getToolTip(): the series' name, the type's name with its HTML as OpenRocket's
///   tool tip has it, the value in the row's unit and the domain's value; no time).
/// - No events: "Show events" (DataPlot::setShowEvents()) does nothing, as Plot.setShowEvents()
///   does for CAPlot, which does not override it.
///
/// A value that is infinite (the roll damping coefficient at Mach 0 of a design with tube fins)
/// is a gap in its series' line, as rocketplot leaves one at every point with an infinite
/// coordinate, and the crosshair does not stop there; the axis spans the finite values
/// (CAPlotConfiguration's fix of the infinite extremes, OpenRocket bug 171, a crash found while
/// porting: OpenRocket's axis becomes infinite there and JFreeChart refuses to draw the chart).
///
/// Deliberate differences: DataPlot's (the user's decisions U-M3-6a and U-M4-6). In particular a
/// click on a legend entry hides or shows its series, and pointing at it brings that series
/// forward (OpenRocket: hovering or clicking an entry draws its series three times as wide,
/// SimulationChart.applyLegendHighlight()).
///
/// The plot holds the model, which holds a copy of the sweep, of the configuration and of the
/// components' names: nothing here refers to the design, which may change or lose those
/// components once the plot is made (the plot shows the design as it was swept).
class CAPlot : public DataPlot
{
    Q_OBJECT

public:
    /// The point shape of every series (DataPlot::pointShape() of the first branch): the square.
    static constexpr std::size_t kPointShape = 0;

    /// The plot of @p model, asking its questions through @p services (which must outlive it), its
    /// points marked as @p showPoints says (the preference "Show data points").
    CAPlot(const GuiServices& services, CAPlotModel model, bool showPoints,
           QWidget* parent = nullptr);

    /// The GUI's translator of the model's texts: translatedEnumText() of the key and the English
    /// text, as UTF-8 (the names of the data types and of the preset as the GUI shows them
    /// elsewhere).
    [[nodiscard]] static CAPlotModel::Translator translator();

    /// What the plot shows.
    [[nodiscard]] const CAPlotModel& model() const noexcept { return m_model; }

protected:
    /// The model's tool tip of point @p point of series @p series (Java's tool tip generator).
    [[nodiscard]] QString toolTipText(std::size_t series, std::size_t point) const override;

private:
    /// Adds the model's series, axis labels, home ranges and the line at x = 0.
    void build();

    CAPlotModel m_model;
};

}  // namespace QtRocket::Gui
