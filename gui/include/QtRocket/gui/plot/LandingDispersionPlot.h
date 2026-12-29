#pragma once

#include <array>

#include <QList>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QWidget>
#include <QtTypes>

#include <rocketplot/PlotWidget.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/Series.h>

#include "QtRocket/gui/plot/PlotReadout.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"

class QEvent;

namespace QtRocket::Gui
{

class GuiServices;

/// The chart of OpenRocket's Monte Carlo landing dispersion (swing
/// gui/simulation/LandingDispersionResultsDialog.java: its JFreeChart chart and ChartPanel,
/// createChart(), createChartPanel(), createRenderer(), applyChartTheme(), the chart's mouse
/// controls, zoomChart(), fitChartToData(), handleChartResize() and the plot's export): the core's
/// LandingDispersionPlotModel of one landing body (or none) drawn to scale on a rocketplot
/// PlotWidget that fills this widget (plotWidget(), objectName "chart", Java's JFreeChart; this
/// widget is "chartPanel", Java's ChartPanel). The Monte Carlo results dialog
/// (dialogs/simulation/LandingDispersionResultsDialog) shows it and gives it the model of the body
/// its combo box chooses (setModel(), Java's updateChart()).
///
/// What it draws, as the model has it (see LandingDispersionPlotModel for the computing), in
/// Java's series order, each series over the ones before it (SeriesRenderingOrder.FORWARD), but the
/// ellipses under all the points: JFreeChart draws every series' line first and every series'
/// points then (the comment in OpenRocket's source wants the ellipses on top):
/// - the dispersed landings: filled circles kLandingMarkerSize pixels across in
///   MONTE_CARLO_LANDING;
/// - the nominal landing: a filled square kNominalMarkerSide pixels across in MONTE_CARLO_NOMINAL;
/// - the mean landing: a filled circle kMeanMarkerSize pixels across in MONTE_CARLO_MEAN;
/// - the launch pad (0, 0): a filled diamond kLaunchPadMarkerSize pixels across in
///   MONTE_CARLO_LAUNCH_PAD;
/// - the 1, 2 and 3 sigma covariance ellipses: lines through their 97 points in the order of the
///   perimeter, kEllipseLineWidth wide with flat caps, solid, dashed {6, 4} and dash-dotted
///   {8, 3, 2, 3} (Java's LineStyle.DASHED and DASHDOT: dashPattern()), all three in
///   MONTE_CARLO_ELLIPSE;
/// - the zero lines of both axes under the series (XYPlot's zero baselines: 0.5 pixel wide, in the
///   theme's text colour);
/// - the model's title, subtitle and axis labels; the grids; a legend under the plot of the series
///   the model lists (Series::visibleInLegend; the others are unnamed: rocketplot leaves a series
///   without a name out of the legend), without values.
/// The markers have no ring (JFreeChart draws none). The colours are the MONTE_CARLO_* keys of
/// ThemeColors for the plot's palette, read again whenever the plot's theme changes (Java's theme
/// listener, refreshChartThemes()): a palette change between light and dark changes them.
///
/// The view (fitAxisRanges(), "Fit all landings"): the axes show the model's homeRanges() with an
/// aspect ratio of 1 and no margins of their own, so that rocketplot widens the axis too narrow
/// for the plot area about its middle, which is Java's fit (LandingDispersionPlotModel::
/// fittedRanges()). fitAllLandings() and a double click go back to it (resetView()); zoomIn() and
/// zoomOut() zoom both axes about the middle of the view by 1 / kZoomStep and kZoomStep (Java's
/// zoomChart(0.8) and zoomChart(1.25)). A resize keeps the metres per pixel and the middle of the
/// view (handleChartResize()), once the chart has been fitted where it is shown (Java's
/// chartFitPending): rocketplot's own aspect rule would keep the region shown instead (its N8),
/// which this widget works around by setting both ranges about their middles at the former units
/// per pixel when the plot is resized (an event filter on the plot, before the plot's own resize
/// handling; the ranges set again while the new tick labels change the plot area). The fit is
/// pending, and the plot fits the model's view at whatever size it gets, until the turn of the
/// event loop after the plot is shown (Java's invokeLater(fitChartToData): the layouts that show
/// a dialog resize the chart more than once), and again after setModel() until that turn;
/// fitAllLandings() where the plot is shown settles it at once.
///
/// The gestures are the landing chart's (PlotInputBindings::setLandingChart(): a left drag pans,
/// the wheel zooms, no box zoom, no context menu). The readout (PlotReadout) shows the model's
/// tool tip of the point the snapping crosshair is on (Java's StandardXYToolTipGenerator, every
/// series' points), none elsewhere.
///
/// Deliberate differences (the user's decisions U-M3-6a, U-M3-6b and U-M4-6, as DataPlot's): the
/// look is rocketplot's (fonts, the light or dark palette, the plot area's background and grid
/// colours, the chart's border, the legend's swatches, round line joins; OpenRocket's
/// MONTE_CARLO_PLOT_BACKGROUND and MONTE_CARLO_GRID are not used); the wheel zooms about the
/// pointer by rocketplot's step (OpenRocket: about the middle by 1.15 a notch, rocketplot's N25);
/// pointing at a legend entry brings its series forward and a click hides or shows it (OpenRocket
/// enlarges the series' shapes or widens its ellipse 2.5 times); a double click fits all landings;
/// the crosshair draws its lines and axis tags where OpenRocket shows only the tool tip.
///
/// The plot holds the model (values and texts); nothing here refers to the result or the design.
class LandingDispersionPlot final : public QWidget
{
    Q_OBJECT

public:
    using SeriesKind = LandingDispersionPlotModel::SeriesKind;

    /// The dispersed landings' circles, pixels across (createPointShape(0): 5).
    static constexpr double kLandingMarkerSize = 5.0;
    /// The nominal landing's square, pixels across (createPointShape(1): 10); rocketplot's SQUARE
    /// of the size kNominalMarkerSide / DataPlot::kRocketplotSquareScale.
    static constexpr double kNominalMarkerSide = 10.0;
    /// The mean landing's circle, pixels across (createPointShape(2): 10).
    static constexpr double kMeanMarkerSize = 10.0;
    /// The launch pad's diamond, pixels between opposite corners (createDiamond(12)).
    static constexpr double kLaunchPadMarkerSize = 12.0;
    /// The ellipses' stroke (ELLIPSE_WIDTH).
    static constexpr double kEllipseLineWidth = 1.8;
    /// The zero lines' stroke (XYPlot's zero baseline stroke).
    static constexpr double kZeroLineWidth = 0.5;
    /// The zoom buttons' factor on the spans: Zoom in multiplies them by it, Zoom out divides them
    /// by it (zoomChart(0.8), zoomChart(1.25)).
    static constexpr double kZoomStep = 0.8;
    /// ChartPanel's preferred size in the dialog (setPreferredSize(540, 420)): sizeHint().
    static constexpr int kPreferredWidth  = 540;
    static constexpr int kPreferredHeight = 420;
    /// The size an image is laid out in while the chart has never been shown (Java's
    /// FALLBACK_EXPORT_WIDTH and FALLBACK_EXPORT_HEIGHT for a panel without a size).
    static constexpr int kFallbackExportWidth  = 800;
    static constexpr int kFallbackExportHeight = 600;

    /// The chart of @p model, not yet shown.
    explicit LandingDispersionPlot(LandingDispersionPlotModel model, QWidget* parent = nullptr);
    ~LandingDispersionPlot() override;
    LandingDispersionPlot(const LandingDispersionPlot&)            = delete;
    LandingDispersionPlot& operator=(const LandingDispersionPlot&) = delete;
    LandingDispersionPlot(LandingDispersionPlot&&)                 = delete;
    LandingDispersionPlot& operator=(LandingDispersionPlot&&)      = delete;

    /// The chart's texts, the GUI's tr() of messages.properties' LandingDispersionResultsDlg
    /// chart and series texts (the model's Texts, with Qt's placeholders).
    [[nodiscard]] static LandingDispersionPlotModel::Texts texts();

    /// The dashes of the ellipse of @p kind, in pixels whatever the line's width: none (solid) for
    /// ONE_SIGMA, {6, 4} for TWO_SIGMA (LineStyle.DASHED), {8, 3, 2, 3} for THREE_SIGMA
    /// (LineStyle.DASHDOT); none for the point series.
    [[nodiscard]] static QList<qreal> dashPattern(SeriesKind kind);

    /// What the chart shows.
    [[nodiscard]] const LandingDispersionPlotModel& model() const noexcept { return m_model; }
    /// Shows @p model instead (Java's updateChart()): its series, texts and view, the view fitted
    /// to it (where the chart is shown; else when it is shown).
    void setModel(LandingDispersionPlotModel model);

    /// The plot, for plot/ and the tests; the areas after plot/ never name it.
    [[nodiscard]] rocketplot::PlotWidget& plotWidget() const noexcept { return *m_plot; }
    /// The plot's series of @p kind (one per kind, in SeriesKind's order); null once removed.
    [[nodiscard]] rocketplot::Series* series(SeriesKind kind) const;

    /// Zoom in: both spans times kZoomStep about the middle of the view.
    void zoomIn();
    /// Zoom out: both spans divided by kZoomStep about the middle of the view.
    void zoomOut();
    /// "Fit all landings": the model's view at the plot's size (fitChartToData()).
    void fitAllLandings();

    /// The size an image of the chart is laid out in (the chart's size where it has been shown,
    /// else kFallbackExportWidth x kFallbackExportHeight, as Java's export takes the panel's size
    /// or the fallback).
    [[nodiscard]] QSize exportSize() const;
    /// Exports the chart as OpenRocket's "Export plot..." does (exportPlot()): asks @p request
    /// through @p services' prompts (PlotExport::exportPlot() with an ImageExport) and writes a PNG
    /// image laid out at exportSize() and LandingDispersionPlotModel::exportScale() of its width
    /// times as sharp (ChartUtils.writeScaledChartAsPNG()), showing @p errorTitle and @p errorText
    /// ("%1": the file) when it cannot. Whether the file was written.
    bool exportImage(const GuiServices& services, const UserPrompts::SaveFileRequest& request,
                     const QString& errorTitle, const QString& errorText);

    /// ChartPanel's preferred size (kPreferredWidth x kPreferredHeight).
    [[nodiscard]] QSize sizeHint() const override;

    /// The readout's tool tip from now on: @p hook, or, for an empty one, QToolTip (the default).
    /// Tests give a recorder, so that no tool tip window is left behind.
    void setReadoutHook(PlotReadout::Hook hook);
    /// The readout's text now: the tool tip of the point the crosshair is on, empty while it is on
    /// none.
    [[nodiscard]] const QString& readout() const noexcept { return m_readout->text(); }

    /// The plot's resize (the units per pixel kept, before the plot's own handling) and show (the
    /// pending fit).
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /// Gives the series the model's points and names, the plot its texts and home ranges.
    void applyModel();
    /// Gives the series and the zero lines the theme's colours now.
    void applyThemeColors();
    /// The view of the model at the plot's size: autoscale to the home ranges (resetView()).
    void fitView();
    /// Records the plot area of the view now as the one a resize keeps the units per pixel of,
    /// once the plot area has a size (Java's fitChartToData() bookkeeping).
    void settleFit();
    /// settleFit() in the next turn of the event loop, while the fit is pending and the plot has
    /// been shown (Java's invokeLater(): the layouts that show the plot resize it more than once).
    void scheduleSettleFit();
    /// A resize of the plot (handleChartResize()).
    void plotResized();
    /// The model's tool tip of the point the crosshair is on; none elsewhere.
    [[nodiscard]] QString readoutText(const PlotReadout::Target& target) const;

    // The fit's state first: the children made below may send events.
    QSizeF m_lastPlotSize;
    bool   m_fitPending      = true;
    bool   m_shown           = false;
    bool   m_settleScheduled = false;

    LandingDispersionPlotModel                                                         m_model;
    rocketplot::PlotWidget*                                                            m_plot;
    std::array<QPointer<rocketplot::Series>, LandingDispersionPlotModel::kSeriesCount> m_series;
    QPointer<rocketplot::ReferenceLine>                                                m_zeroEast;
    QPointer<rocketplot::ReferenceLine>                                                m_zeroNorth;
    PlotReadout*                                                                       m_readout;
};

}  // namespace QtRocket::Gui
