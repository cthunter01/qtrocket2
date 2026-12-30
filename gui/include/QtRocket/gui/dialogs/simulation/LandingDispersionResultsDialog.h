#pragma once

#include <memory>
#include <vector>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/simulation/montecarlo/LandingBody.h"

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QWidget;

namespace QtRocket
{
class LandingDispersionPlotModel;
class MonteCarloResult;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;
class HeaderToolTipTable;
class LandingDispersionPlot;
class LandingDispersionRunTableModel;
class LandingDispersionRunTableSorter;
class MonteCarloMetricsPanel;

/// OpenRocket's Monte Carlo results dialog (swing
/// gui/simulation/LandingDispersionResultsDialog.java): the window "Monte Carlo results -
/// <simulation>" (title()) over a finished landing-dispersion analysis (a MonteCarloResult, shared
/// with whoever keeps it, never changed), APPLICATION_MODAL, kWidth x kHeight and at least
/// kMinimumWidth x kMinimumHeight, centred over its parent. From the top (BorderLayout):
/// - the tabs ("resultTabs"; resultTabs()): the tab "Landing dispersion" (kLandingTab, below) and
///   the tab "Flight metrics" (kMetricsTab: the MonteCarloMetricsPanel "metricsPanel",
///   metricsPanel(), of the same result and simulation);
/// - the button row, kButtonRowMargin from the sides: the analysis' runtime ("runtimeLabel",
///   "Analysis runtime: <seconds, one decimal> s", its tool tip naming the run count), which takes
///   the space; "Export plot..." ("exportPlotButton", exportPlot()); "Export all runs as CSV..."
///   ("exportRunsButton", with its tool tip; exportCsv()); Close ("closeButton", the default
///   button, as are Escape and the window's close button: the dialog is finished).
///
/// The tab "Landing dispersion" ("landingPanel", kPanelGap apart and from its edges):
/// - the header: "Landing body:" and the bodies' combo box ("bodyCombo", at least
///   kBodyComboMinimumWidth wide, taking the space; the result's landing bodies in their order,
///   by their branch names; disabled without any) and "Seed: <seed>" ("seedLabel");
/// - a split ("splitPane", kChartShare of a change of width to the chart) of the chart and its
///   controls ("chartContainer", at least kChartMinimumWidth x kChartMinimumHeight: the
///   LandingDispersionPlot "chartPanel", plot(), and under it, kChartGap apart, "Drag to pan; use
///   the mouse wheel or buttons to zoom." with the buttons Zoom in ("zoomIn"), Fit all landings
///   ("fit") and Zoom out ("zoomOut"), icons with tool tips that take no focus) and the
///   "Dispersion summary" box ("summaryPanel", at least kSummaryMinimumWidth x
///   kSummaryMinimumHeight) around the summary ("summaryArea": summaryText(), read-only, in the
///   fixed-width system font at the dialog's size, wrapped at words, scrolled to its start);
/// - the "Trajectory outcomes" box ("runScrollPane", at least kRunsMinimumHeight high) around the
///   run table ("runTable": a HeaderToolTipTable of LandingDispersionRunTableModel, its header's
///   tool tips the model's, sorted by a LandingDispersionRunTableSorter (OpenRocket bug 157: the
///   numbers by value), rows selected whole, nothing editable, nothing selected at first; a
///   MonteCarloTableView: Enter and Shift+Enter move to the next and the previous cell, never
///   pressing the default button Close, and typed text starts no search, as a JTable's keys).
/// Choosing a body (updateSelectedBody()) shows that body's chart (LandingDispersionPlot::
/// setModel() of LandingDispersionPlotModel::inputOf() in the distance unit's default unit, as the
/// dialog was made), its summary and its table; without a body, the chart of none, the summary
/// "No simulated body reached a recorded ground-hit event. ..." and the table of no body.
///
/// The exports, asked through the services' prompts with this dialog as their parent:
/// - exportPlot(): the shown tab's chart ("Export Monte Carlo plot", the PNG filter alone, in the
///   default directory, proposing LandingDispersionPlotModel::safeFileName() of the chart's
///   exportName() with ".png"; LandingDispersionPlot::exportImage(): ".png" forced, an existing
///   file only after the overwrite question, the image laid out at the chart's size and
///   exportScale() of its width times as sharp; a failure "Export failed" with "Could not write
///   the Monte Carlo plot: <file>"). While the metrics tab is shown, its chart instead
///   (MonteCarloMetricPlot::exportImage()), proposing safeFileName() of the metrics panel's
///   exportName() with ".png".
/// - exportCsv(): "Export Monte Carlo runs", the CSV filter alone, in the default directory,
///   proposing safeFileName(<simulation>) + "-monte-carlo.csv"; ".csv" forced
///   (FileNames::forceExtension()), an existing file only after the overwrite question
///   (FileHelper.confirmWrite()), then LandingDispersionCsvExport::write() of the result to it; a
///   failure "Export failed" with "Could not write the Monte Carlo CSV: <reason>". Neither stores
///   the default directory, as OpenRocket's.
///
/// The chart follows the palette (its colours read again at a theme change); the texts are fixed
/// when the dialog is made, in the units of that moment (Java takes the distance unit once).
///
/// Deviations from OpenRocket:
/// - showResults() shows the dialog and returns at once, the dialog deleted when it is closed
///   (DISPOSE_ON_CLOSE); OpenRocket's setVisible(true) waits until it is closed (the same windows
///   wait: it is modal to the application).
/// - The run table's columns start at Qt's default width, the last filling the rest (a JTable
///   shares its width among them: AUTO_RESIZE_SUBSEQUENT_COLUMNS); they can be resized and moved as
///   there.
/// - Choosing the body already shown changes nothing (Java's combo box fires its action again,
///   which fits the chart's view again).
/// - The chart and summary panels are Qt's: the chart has no border of its own, the boxes are
///   QGroupBoxes with their titles, and the split's handle is Qt's.
/// - The plot export's error message names the file but not the system's reason (PlotExport's
///   ImageExport); the CSV's names QtRocket's reason (LandingDispersionCsvExport's error).
/// LandingDispersionPlot's deviations hold here too.
class LandingDispersionResultsDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The dialog's objectName.
    static constexpr const char* kObjectName = "LandingDispersionResultsDialog";
    /// setSize(900, 680) and setMinimumSize(700, 520).
    static constexpr int kWidth         = 900;
    static constexpr int kHeight        = 680;
    static constexpr int kMinimumWidth  = 700;
    static constexpr int kMinimumHeight = 520;
    /// The tabs' indices: the landing tab first, the metrics tab second.
    static constexpr int kLandingTab = 0;
    static constexpr int kMetricsTab = 1;
    /// The landing tab's gaps: BorderLayout(0, 8) and its empty border of 8.
    static constexpr int kPanelGap = 8;
    /// The chart's gap to its controls (BorderLayout(0, 4)).
    static constexpr int kChartGap = 4;
    /// The button row's margins at the sides (createEmptyBorder(0, 10, 0, 10)) and the dialog's
    /// under it (createEmptyBorder(0, 0, 10, 0)).
    static constexpr int kButtonRowMargin = 10;
    /// The body combo box's least width ("w 220::").
    static constexpr int kBodyComboMinimumWidth = 220;
    /// The chart container's and the summary panel's least sizes.
    static constexpr int kChartMinimumWidth    = 320;
    static constexpr int kChartMinimumHeight   = 220;
    static constexpr int kSummaryMinimumWidth  = 240;
    static constexpr int kSummaryMinimumHeight = 200;
    /// The share of a change of the split's width the chart takes (setResizeWeight(0.7)), in
    /// tenths: the stretch factors 7 and 3.
    static constexpr int kChartShare   = 7;
    static constexpr int kSummaryShare = 3;
    /// The run table's least height (runScrollPane.setMinimumSize(0, 120)).
    static constexpr int kRunsMinimumHeight = 120;
    /// The summary's empty border (createEmptyBorder(6, 6, 6, 6)).
    static constexpr int kSummaryMargin = 6;

    /// The results of @p result (which must not be null) of the simulation @p simulationName,
    /// asking its questions through @p services (which must outlive it). Not shown yet.
    LandingDispersionResultsDialog(const GuiServices& services, QString simulationName,
                                   std::shared_ptr<const MonteCarloResult> result,
                                   QWidget*                                parent = nullptr);
    ~LandingDispersionResultsDialog() override;
    LandingDispersionResultsDialog(const LandingDispersionResultsDialog&)            = delete;
    LandingDispersionResultsDialog& operator=(const LandingDispersionResultsDialog&) = delete;
    LandingDispersionResultsDialog(LandingDispersionResultsDialog&&)                 = delete;
    LandingDispersionResultsDialog& operator=(LandingDispersionResultsDialog&&)      = delete;

    /// What OpenRocket's new LandingDispersionResultsDialog(owner, name, result).setVisible(true)
    /// does, for the setup dialog (run 4's N2) and the cached result: makes the dialog as a child
    /// of @p parent (the design's window: the dialog is a window of its own, centred over it, and
    /// goes with it), shows it modal to the application and returns at once; the dialog is deleted
    /// once it is closed, however it is closed. Call it from a turn of the event loop of its own (a
    /// zero-time QTimer), never inside an executor callback.
    static LandingDispersionResultsDialog& showResults(
        const GuiServices& services, QString simulationName,
        std::shared_ptr<const MonteCarloResult> result, QWidget& parent);

    /// "Monte Carlo results (em dash) <simulation>" (LandingDispersionResultsDlg.title).
    [[nodiscard]] static QString title(const QString& simulationName);

    /// The dispersion summary of @p model's body (updateSummary(): the body's name, underlined;
    /// the dispersed landings of the run count and the body's missing or failed landings in
    /// @p result; the nominal landing or that there is none; without statistics, that no run
    /// landed; else the mean landing and its bearing, the empirical R50, R90 and R95 about the
    /// mean, the three ellipses' full axes and their bearing and the ellipses' help), every
    /// distance in @p distanceUnit, every number DecimalFormat "0.##", the bearings in degrees
    /// (Math.toDegrees()). Without a body: "No simulated body reached a recorded ground-hit event.
    /// Inspect the run-status table and input ranges." (msg.noLandings).
    [[nodiscard]] static QString summaryText(const LandingDispersionPlotModel& model,
                                             const MonteCarloResult&           result,
                                             const Unit&                       distanceUnit);

    /// "No dispersed run produced a landing for this body." (msg.noSuccessfulLandings), in the
    /// GUI's language: the summary's of a body without statistics, and the printed Monte Carlo
    /// report's (dialogs/print/PrintedReportTexts::monteCarloReport()).
    [[nodiscard]] static QString noSuccessfulLandingsText();

    /// The results shown.
    [[nodiscard]] const MonteCarloResult& monteCarloResult() const noexcept { return *m_result; }
    [[nodiscard]] const QString& simulationName() const noexcept { return m_simulationName; }

    /// The controls (see the class comment).
    [[nodiscard]] QTabWidget&            resultTabs() const noexcept { return *m_tabs; }
    [[nodiscard]] QComboBox&             bodyCombo() const noexcept { return *m_bodyCombo; }
    [[nodiscard]] QLabel&                seedLabel() const noexcept { return *m_seed; }
    [[nodiscard]] LandingDispersionPlot& plot() const noexcept { return *m_plot; }
    [[nodiscard]] QPushButton&           zoomInButton() const noexcept { return *m_zoomIn; }
    [[nodiscard]] QPushButton&           fitButton() const noexcept { return *m_fit; }
    [[nodiscard]] QPushButton&           zoomOutButton() const noexcept { return *m_zoomOut; }
    [[nodiscard]] QPlainTextEdit&        summaryArea() const noexcept { return *m_summary; }
    [[nodiscard]] HeaderToolTipTable&    runTable() const noexcept { return *m_runTable; }
    [[nodiscard]] LandingDispersionRunTableModel&  runModel() const noexcept { return *m_runModel; }
    [[nodiscard]] LandingDispersionRunTableSorter& runSorter() const noexcept
    {
        return *m_runSorter;
    }
    [[nodiscard]] QLabel&      runtimeLabel() const noexcept { return *m_runtime; }
    [[nodiscard]] QPushButton& exportPlotButton() const noexcept { return *m_exportPlot; }
    [[nodiscard]] QPushButton& exportRunsButton() const noexcept { return *m_exportRuns; }
    [[nodiscard]] QPushButton& closeButton() const noexcept { return *m_close; }
    [[nodiscard]] MonteCarloMetricsPanel& metricsPanel() const noexcept { return *m_metrics; }

    /// The landing body chosen in the combo box; null for none.
    [[nodiscard]] const LandingBody* selectedBody() const;

    /// "Export plot...": exports the shown tab's chart (see the class comment). Whether a file was
    /// written.
    bool exportPlot();
    /// "Export all runs as CSV...": exports every run of the result (see the class comment).
    /// Whether the file was written.
    bool exportCsv();

private:
    /// The landing tab.
    [[nodiscard]] QWidget* makeLandingPanel();
    /// The header of the landing tab: the body and the seed.
    [[nodiscard]] QWidget* makeHeader(QWidget* parent);
    /// The chart with its controls.
    [[nodiscard]] QWidget* makeChartContainer(QWidget* parent);
    /// The summary's box.
    [[nodiscard]] QWidget* makeSummaryPanel(QWidget* parent);
    /// The run table's box.
    [[nodiscard]] QWidget* makeRunPanel(QWidget* parent);
    /// The button row.
    [[nodiscard]] QWidget* makeButtons();
    /// The chart's model of @p body (null for none).
    [[nodiscard]] LandingDispersionPlotModel modelOf(const LandingBody* body) const;
    /// Shows the body chosen (updateSelectedBody()).
    void updateSelectedBody();

    const GuiServices*                      m_services;
    QString                                 m_simulationName;
    std::shared_ptr<const MonteCarloResult> m_result;
    const Unit*                             m_distanceUnit;
    std::vector<LandingBody>                m_bodies;

    QTabWidget*                      m_tabs       = nullptr;
    QComboBox*                       m_bodyCombo  = nullptr;
    QLabel*                          m_seed       = nullptr;
    LandingDispersionPlot*           m_plot       = nullptr;
    QPushButton*                     m_zoomIn     = nullptr;
    QPushButton*                     m_fit        = nullptr;
    QPushButton*                     m_zoomOut    = nullptr;
    QPlainTextEdit*                  m_summary    = nullptr;
    LandingDispersionRunTableModel*  m_runModel   = nullptr;
    LandingDispersionRunTableSorter* m_runSorter  = nullptr;
    HeaderToolTipTable*              m_runTable   = nullptr;
    QLabel*                          m_runtime    = nullptr;
    QPushButton*                     m_exportPlot = nullptr;
    QPushButton*                     m_exportRuns = nullptr;
    QPushButton*                     m_close      = nullptr;
    MonteCarloMetricsPanel*          m_metrics    = nullptr;
};

}  // namespace QtRocket::Gui
