#pragma once

#include <string_view>

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QRgb>
#include <QSize>
#include <QString>
#include <QWidget>

#include <rocketplot/LineSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/RectAnnotation.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ScatterSeries.h>
#include <rocketplot/TextAnnotation.h>
#include <rocketplot/Theme.h>

#include "QtRocket/gui/plot/PlotReadout.h"
#include "QtRocket/plot/OptimizationPlotModel.h"

namespace QtRocket::Gui
{

class GuiServices;

/// The chart of OpenRocket's optimization plot (swing gui/dialogs/optimization/
/// OptimizationPlotDialog.java: the ChartPanel of its create1DPlot() and create2DPlot(), a plain
/// JFreeChart XY chart, no Plot.java): the core's OptimizationPlotModel of an optimization's path
/// and evaluations drawn on a rocketplot PlotWidget that fills this widget (plotWidget(),
/// objectName "plot"; this widget is "chart", the dialog's ChartPanel). The optimization plot
/// dialog (dialogs/optimization/OptimizationPlotDialog) shows it.
///
/// What it draws, as the model has it (see OptimizationPlotModel for the computing):
/// - The model's title and axis labels; the axes' grids; the model's x and y ranges as the axes'
///   home ranges (shown at first and after a reset, exactly: the axes add no margin of their
///   own).
/// - One modifier: the result (pointSeries(), the model's points sorted by x) as a line of
///   kPathColor, kLineWidth wide, through hollow squares of kResultMarkerSide pixels at every
///   point (XYLineAndShapeRenderer's first shape, unfilled); the limits as two vertical lines
///   across the plot (XYLineAnnotation, kLineWidth wide, foregroundColor()); no legend.
/// - Two modifiers: the path (pointSeries(), "Optimization path") as a line of kPathColor through
///   hollow circles of kPathMarkerSize pixels (the evaluations' shape), drawn over the evaluations
///   (evaluationSeries(), "Evaluations"), circles of kEvaluationMarkerSize pixels filled in the
///   colour of their value on the plot's colour scale: a gradient from blue (the range's minimum)
///   to red (its maximum) over the model's colour range, the values beyond it in the colour of the
///   end they are past, a NaN (outside the domain) in foregroundColor(); the scale's key at the
///   right, labelled as the model says; the domain's rectangle (XYBoxAnnotation, kLineWidth wide,
///   foregroundColor()); a legend under the plot of the path and the evaluations, in that order
///   (the path added first and drawn on top: SeriesDrawOrder::REVERSE, JFreeChart's REVERSE
///   rendering order), the evaluations' entry in JFreeChart's first series colour
///   (kEvaluationsLegendColor; OpenRocket's legend item is the renderer's default, unrelated to the
///   scale).
/// - The optimum, when the model has one: "Optimum" (the model's label) over the series, in the
///   theme's text colour, kOptimumLabelDistance pixels from the point at the model's angle
///   (XYPointerAnnotation's label at its base radius and label offset), its top left corner there
///   in 1D (TextAnchor.TOP_LEFT), its bottom left corner in 2D (BASELINE_LEFT), with an arrow to
///   the point and no box behind it.
/// - The readout (PlotReadout): the model's tool tip of the point under the crosshair, of the
///   result, the path or the evaluations (Java's CustomXYToolTipGenerators); none elsewhere.
///
/// The gestures are a ChartPanel's (PlotInputBindings::chartPanel(): box zoom, the wheel, the
/// context menu with QtRocket's export, PlotExport::install()).
///
/// Deliberate differences (the user's decisions U-M3-6a and U-M4-6, as DataPlot's): the look is
/// rocketplot's (fonts, the light or dark palette, the plot area's background, the markers'
/// outlines, the legend's swatches; OpenRocket's chart is light grey around a white plot area);
/// the lines, the rectangle and the evaluations outside the domain are black (OpenRocket's) on a
/// light plot and in the theme's text colour on a dark one (foregroundColor()), so that they show;
/// rocketplot's arrow runs from the label to the point (JFreeChart's from 30 to 10 pixels from the
/// point); a click on a legend entry hides or shows its series; the colour of a value is
/// rocketplot's interpolation of the gradient (OpenRocket's GradientScale rounds through floats:
/// OptimizationPlotModel::colorOf(), at most a step of a channel apart); a value beyond the scale
/// takes the colour of its end, as in OpenRocket.
///
/// The plot holds the model (values and texts); nothing here refers to the design or the
/// optimization.
class OptimizationPlot final : public QWidget
{
    Q_OBJECT

public:
    /// The renderers' stroke: the lines, the limits and the rectangle.
    static constexpr double kLineWidth = 1.0;
    /// The 1D result's markers: squares this many pixels across (rocketplot's SQUARE of size
    /// kResultMarkerSide / DataPlot::kRocketplotSquareScale).
    static constexpr double kResultMarkerSide = 6.0;
    /// The 2D path's and evaluations' markers: circles this many pixels across (XYShapeRenderer's
    /// Ellipse2D(-5, -5, 10, 10)).
    static constexpr double kPathMarkerSize       = 10.0;
    static constexpr double kEvaluationMarkerSize = 10.0;
    /// ChartPanel's preferred size, DEFAULT_WIDTH x DEFAULT_HEIGHT (sizeHint()).
    static constexpr int kPreferredWidth  = 1024;
    static constexpr int kPreferredHeight = 768;
    /// The colour scale's ends: blue at the minimum, red at the maximum (GradientScale).
    static constexpr QRgb kMinimumColor = 0xff0000ff;
    static constexpr QRgb kMaximumColor = 0xffff0000;
    /// The evaluations' legend colour: JFreeChart's first series paint (0xFF, 0x55, 0x55).
    static constexpr QRgb kEvaluationsLegendColor = 0xffff5555;

    /// The plot of @p model, its export asking through @p services (which must outlive it).
    OptimizationPlot(const GuiServices& services, OptimizationPlotModel model,
                     QWidget* parent = nullptr);
    ~OptimizationPlot() override;
    OptimizationPlot(const OptimizationPlot&)            = delete;
    OptimizationPlot& operator=(const OptimizationPlot&) = delete;
    OptimizationPlot(OptimizationPlot&&)                 = delete;
    OptimizationPlot& operator=(OptimizationPlot&&)      = delete;

    /// The GUI's translator of the model's texts (text()), as UTF-8.
    [[nodiscard]] static OptimizationPlotModel::Translator translator();
    /// The text of the model's key @p key, whose English text is @p englishText: the plot's own
    /// texts (OptimizationPlotDialog.*) through tr(), the modifiers' and parameters' names through
    /// OptimizationText::text().
    [[nodiscard]] static QString text(std::string_view key, std::string_view englishText);

    /// The colour of the limits, the domain's rectangle and the evaluations outside the domain on a
    /// plot of @p theme: black (OpenRocket's) on a light background, the theme's text colour on a
    /// dark one (a background of a lightness below one half).
    [[nodiscard]] static QColor foregroundColor(const rocketplot::Theme& theme);

    /// What the plot shows.
    [[nodiscard]] const OptimizationPlotModel& model() const noexcept { return m_model; }
    /// The plot, for plot/ and the tests; the areas after plot/ never name it.
    [[nodiscard]] rocketplot::PlotWidget& plotWidget() const noexcept { return *m_plot; }
    /// The result (1D) or the path (2D); null once removed through its legend entry's menu
    /// (rocketplot's Remove).
    [[nodiscard]] rocketplot::LineSeries* pointSeries() const noexcept { return m_points.data(); }
    /// The evaluations (2D); null in 1D and once removed.
    [[nodiscard]] rocketplot::ScatterSeries* evaluationSeries() const noexcept
    {
        return m_evaluations.data();
    }

    /// ChartPanel's preferred size (kPreferredWidth x kPreferredHeight): the size the dialog's
    /// chart opens with.
    [[nodiscard]] QSize sizeHint() const override;

    /// The readout's tool tip from now on: @p hook, or, for an empty one, QToolTip (the default).
    /// Tests give a recorder, so that no tool tip window is left behind.
    void setReadoutHook(PlotReadout::Hook hook);
    /// The readout's text now: the tool tip of the point the crosshair is on, empty while it is on
    /// none.
    [[nodiscard]] const QString& readout() const noexcept { return m_readout->text(); }

private:
    /// Adds the model's titles, series, ranges, colour scale and annotations.
    void build();
    /// The 1D result and its limits.
    void build1D();
    /// The 2D path, evaluations, colour scale and rectangle.
    void build2D();
    /// The optimum's pointer.
    void addOptimum();
    /// Gives the limits, the rectangle and the scale's NaN colour foregroundColor() of the plot's
    /// theme now.
    void applyForegroundColor();
    /// The model's tool tip of the point the crosshair is on; none elsewhere.
    [[nodiscard]] QString readoutText(const PlotReadout::Target& target) const;

    OptimizationPlotModel                m_model;
    rocketplot::PlotWidget*              m_plot;
    QPointer<rocketplot::LineSeries>     m_points;
    QPointer<rocketplot::ScatterSeries>  m_evaluations;
    QPointer<rocketplot::ReferenceLine>  m_lowerLimit;
    QPointer<rocketplot::ReferenceLine>  m_upperLimit;
    QPointer<rocketplot::RectAnnotation> m_domain;
    QPointer<rocketplot::TextAnnotation> m_optimum;
    PlotReadout*                         m_readout;
};

}  // namespace QtRocket::Gui
