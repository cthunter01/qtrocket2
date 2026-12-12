#pragma once

#include <QObject>
#include <QString>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/gui/dialogs/plot/PlotDialog.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"

class QWidget;

namespace QtRocket
{
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CAPlot;
class GuiServices;

/// OpenRocket's CAPlotDialog (swing gui/dialogs/componentanalysis/CAPlotDialog.java): the plot
/// dialog (PlotDialog) of a component analysis' parameter sweep, which the Plot / Export tab of the
/// component analysis dialog opens with its Plot button (CAPlotPanel.doPlot(): a sweep of the
/// parameter chosen, then CAPlotDialog.create() of it and of the tab's plot configuration),
/// titled "Component Analysis Plot" (plotTitle(), CAPlotPanel.lbl.PlotTitle), its chart a CAPlot
/// of the same title (plotModel()). It adds nothing to PlotDialog's controls: OpenRocket's
/// CAPlotDialog overrides none of PlotDialog's hooks (no warning, no "Show errors", no stage box).
///
/// "Show data points" marks the points (Plot.setShowPoints()) and "Show events" does nothing to
/// the plot, as in OpenRocket: the component analysis plot has no events (CAPlot does not override
/// Plot.setShowEvents(), which does nothing), yet CAPlotDialog.create() reads the preference
/// "Show events" (ShowPlotEvents, true by default) as the simulation plot's dialog does, and
/// PlotDialog shows the box checked as it says and stores what the user clicks (shared with the
/// simulation plots). "Show data points" opens as the preference ShowPlotPoints says (false by
/// default). The size and place are remembered under kGeometryName (Java: the class).
///
/// Deviations from OpenRocket:
/// - showPlot() makes the dialog a child of the component analysis dialog, window-modal to it, and
///   returns at once, the dialog deleted when it is closed (as SimulationPlotDialog::showPlot(),
///   the decision O-M4-17); OpenRocket's Plot button shows it DOCUMENT_MODAL with the component
///   analysis dialog as its owner and waits until it is closed (setVisible(true)): the same
///   windows wait, and here the plot goes with the component analysis dialog.
/// - The plot is of one sweep (CAPlotModel's deviation): Java's CAPlotDialog.create() takes a list
///   of branches, of which the Plot / Export tab gives one.
/// PlotDialog's own deviations (its help text, its zoom beyond the home ranges, ...) hold here too.
class CAPlotDialog final : public PlotDialog
{
    Q_OBJECT

public:
    /// The dialog's objectName and the name its geometry is remembered under (WindowGeometry).
    static constexpr const char* kGeometryName = "CAPlotDialog";

    /// The dialog of @p model's plot, titled with the model's title (JDialog(parent, name): the
    /// dialog's title is its plot's), asking its questions through @p services, which must
    /// outlive it. Not shown yet.
    CAPlotDialog(const GuiServices& services, CAPlotModel model, QWidget* parent = nullptr);

    /// The title of the dialog and its plot (CAPlotPanel.doPlot()'s
    /// trans.get("CAPlotPanel.lbl.PlotTitle")): "Component Analysis Plot".
    [[nodiscard]] static QString plotTitle();

    /// The model of the plot the Plot / Export tab shows (CAPlotDialog.create()'s CAPlot): titled
    /// plotTitle(), of @p sweep (CAParameterSweep's) as @p configuration says, the chosen
    /// components named as @p root (the design's rocket) names them, its texts translated as the
    /// GUI's (CAPlot::translator()). Made on the GUI thread right after the sweep, while the
    /// design is as it was swept.
    /// @throws BugError as CAPlotModel's constructor
    [[nodiscard]] static CAPlotModel plotModel(CADataBranch           sweep,
                                               CAPlotConfiguration    configuration,
                                               const RocketComponent& root);

    /// What the Plot button does with the dialog (doPlot(parent).setVisible(true)): makes it as a
    /// child of @p parent (the component analysis dialog: the plot dialog is a window of its own,
    /// placed over @p parent's window, and goes with @p parent), opens it modal to @p parent's
    /// window (QDialog::open(): DOCUMENT_MODAL) and returns at once; the dialog is deleted once it
    /// is closed, however it is closed (DISPOSE_ON_CLOSE).
    static CAPlotDialog& showPlot(const GuiServices& services, CAPlotModel model, QWidget& parent);

    /// The chart (PlotDialog::chart(), "chartPanel").
    [[nodiscard]] CAPlot& plot() const noexcept { return *m_plot; }

private:
    CAPlot* m_plot;
};

}  // namespace QtRocket::Gui
