#pragma once

#include <memory>
#include <span>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/plot/OptimizationPlotModel.h"

class QPushButton;
class QWidget;

namespace QtRocket
{
class OptimizableParameter;
class RocketComponent;
class SimulationModifier;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;
class OptimizationPlot;
class StyledLabel;
class WindowGeometry;

/// OpenRocket's OptimizationPlotDialog (swing
/// gui/dialogs/optimization/OptimizationPlotDialog.java): the window "Optimization results"
/// (title(), OptimizationPlotDialog.title) that the Rocket optimization dialog's "Plot path" opens
/// over itself, with the plot of the optimization's path and evaluations (OptimizationPlot of an
/// OptimizationPlotModel, plotModel()). From the top (MigLayout "fill"):
/// - the chart ("chart"), which takes the space ("span, grow"), at its preferred size when the
///   dialog opens (OptimizationPlot::sizeHint(): ChartPanel's 1024 x 768), kParagraphGap below it
///   ("wrap para");
/// - one row: the help text ("label", two points smaller: StyledLabel(-2)), QtRocket's own, which
///   describes the gestures of PlotInputBindings::chartPanel() (helpText()), and at the right end
///   Close ("close", button.close, "right").
///
/// Close, Escape and the window's close button close the dialog; Close is the default button,
/// which Enter presses wherever the focus is (GUIUtil.setDisposableDialogOptions(this, close)).
/// The dialog's size and place are remembered under kGeometryName (WindowGeometry: Java's
/// rememberWindowSize() and rememberWindowPosition() keep them by the dialog's class); without a
/// remembered size it opens at its contents' size, the chart at its preferred size (pack()).
///
/// Deviations from OpenRocket:
/// - The help text is QtRocket's (the user's decision U-M4-6): OpenRocket's
///   OptimizationPlotDialog.lbl.zoomInstructions ("Click and drag down+right to zoom in, up+left to
///   zoom out") describes JFreeChart's gestures; these are rocketplot's (a drag up and to the left
///   zooms in on that rectangle too, and a double click resets the view). It wraps.
/// - showPlot() makes the dialog modal to the whole application (APPLICATION_MODAL) and returns at
///   once, the dialog deleted when it is closed (as CAPlotDialog::showPlot(), the decision
///   O-M4-17); OpenRocket's "Plot path" waits in setVisible(true) until it is closed: the same
///   windows wait.
/// - Without a remembered place Qt centres the dialog over its parent's window (Java lets the
///   platform place it, setLocationByPlatform(true)); WindowGeometry's own differences.
/// OptimizationPlot's deviations hold here too.
class OptimizationPlotDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The dialog's objectName and the name its geometry is remembered under (WindowGeometry).
    static constexpr const char* kGeometryName = "OptimizationPlotDialog";
    /// MigLayout's paragraph gap ("wrap para") under the chart.
    static constexpr int kParagraphGap = 12;
    /// The help text's size, in points relative to the dialog's font (StyledLabel(text, -2)).
    static constexpr double kSmallTextSize = -2.0;

    /// The dialog of @p model's plot, asking its questions (the plot's export) through @p services,
    /// which must outlive it. Not shown yet.
    OptimizationPlotDialog(const GuiServices& services, OptimizationPlotModel model,
                           QWidget* parent = nullptr);

    /// The dialog's title: "Optimization results" (OptimizationPlotDialog.title).
    [[nodiscard]] static QString title();

    /// The help text under the chart: what the gestures of PlotInputBindings::chartPanel() do,
    /// worded as OpenRocket's PlotDialog.lbl.Chart words JFreeChart's (QtRocket's own text), the
    /// key of Qt::ControlModifier named by PlotDialog::controlKeyName().
    [[nodiscard]] static QString helpText();

    /// The model of the plot "Plot path" shows (Java's OptimizationPlotDialog constructor): of
    /// @p path and @p evaluations (the dialog's optimization path and evaluation history), the
    /// modifiers chosen (@p modifiers, one or two), the parameter optimized and the goal's unit
    /// (@p parameterUnit), the modifiers' components named as @p rocket (the working copy's rocket)
    /// names them, its texts translated as the GUI's (OptimizationPlot::translator()). Made on the
    /// GUI thread.
    /// @throws BugError as OptimizationPlotModel's constructor (other than one or two modifiers)
    [[nodiscard]] static OptimizationPlotModel plotModel(
        std::span<const OptimizationPoint>                   path,
        std::span<const FunctionEvaluationData>              evaluations,
        std::span<const std::shared_ptr<SimulationModifier>> modifiers,
        const OptimizableParameter& parameter, const Unit& parameterUnit,
        const RocketComponent& rocket);

    /// What "Plot path" does with the dialog (dialog.setVisible(true)): makes it as a child of
    /// @p parent (the Rocket optimization dialog: the plot dialog is a window of its own, placed
    /// over @p parent's window, and goes with @p parent), shows it modal to the application
    /// (APPLICATION_MODAL) and returns at once; the dialog is deleted once it is closed, however it
    /// is closed (DISPOSE_ON_CLOSE).
    static OptimizationPlotDialog& showPlot(const GuiServices&    services,
                                            OptimizationPlotModel model, QWidget& parent);

    /// The controls.
    [[nodiscard]] OptimizationPlot& plot() const noexcept { return *m_plot; }
    [[nodiscard]] StyledLabel&      helpLabel() const noexcept { return *m_help; }
    [[nodiscard]] QPushButton&      closeButton() const noexcept { return *m_close; }

private:
    OptimizationPlot* m_plot;
    StyledLabel*      m_help     = nullptr;
    QPushButton*      m_close    = nullptr;
    WindowGeometry*   m_geometry = nullptr;
};

}  // namespace QtRocket::Gui
