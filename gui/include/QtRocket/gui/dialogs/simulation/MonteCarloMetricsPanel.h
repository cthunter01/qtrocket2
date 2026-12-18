#pragma once

#include <memory>
#include <string>
#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"

class QComboBox;
class QLabel;

namespace QtRocket
{
class MonteCarloResult;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class MonteCarloMetricPlot;
class MonteCarloMetricTableModel;

/// OpenRocket's Monte Carlo metrics panel (swing gui/simulation/MonteCarloMetricsPanel.java), the
/// tab "Flight metrics" of the Monte Carlo results dialog (LandingDispersionResultsDialog): the
/// scalar flight metrics of a finished landing-dispersion analysis (a MonteCarloResult, shared with
/// the dialog, never changed), one metric of one flight branch at a time. Its objectName is
/// "metricsPanel" (the dialog's field). From the top, kPanelGap apart and from its edges
/// (BorderLayout(0, 8) with an empty border of 8):
/// - the header ("header"): "Flight branch:" ("branchLabel") and the branches' combo box
///   ("branchCombo", at least kBranchComboMinimumWidth wide, taking the space; the result's flight
///   branches in their order, by their names; disabled without any), "Plot:" ("plotTypeLabel") and
///   the kind of chart ("plotTypeCombo": "Histogram", "Box plot"; plotTypeText()), and
///   "Seed: <seed>" ("seedLabel");
/// - a split ("splitPane", kTableShare of a change of height to the table: setResizeWeight(0.34))
///   of the "Output summary" box ("tableScrollPane", at least kTableMinimumHeight high) around the
///   metrics table ("metricTable": a HeaderToolTipTable of MonteCarloMetricTableModel, its
///   header's tool tips the model's, one row selected at a time, rows selected whole, nothing
///   editable, no sorting; a MonteCarloTableView: Enter and Shift+Enter move to the next and the
///   previous cell, never pressing the results dialog's default button Close, and typed text
///   starts no search, as a JTable's keys; the metric column kMetricColumnWidth wide, the others
///   kColumnWidth (a TableColumn's default), the last filling the rest) and the chart (the
///   MonteCarloMetricPlot "chartPanel", plot(), at least MonteCarloMetricPlot::kMinimumWidth x
///   kMinimumHeight).
/// Choosing a branch (updateBranch()) shows its metrics in the table and selects the first
/// (setRowSelectionInterval(0, 0): no lead column, MonteCarloTableView::setRowSelection()), whose
/// chart then shows; selecting a row or choosing a kind of chart (updateChart()) shows the selected
/// metric's chart as that kind (MonteCarloMetricPlot::setChart()), or the placeholder without a
/// selected row or without a valid value of the metric (MonteCarloMetricPlot::showPlaceholder()).
/// The units are the default units of the metrics' groups when the branch is chosen.
///
/// The results dialog's "Export plot..." exports plot() named exportName() while this tab is shown.
///
/// Deviations from OpenRocket:
/// - Choosing the branch already shown changes nothing (Java's combo box fires its action again,
///   which selects the table's first row again).
/// - The table's columns start at their preferred widths, the last filling the rest (a JTable
///   shares its width among them: AUTO_RESIZE_SUBSEQUENT_COLUMNS); they can be resized and moved as
///   there. The split's first sizes are Qt's (a JSplitPane's divider starts at the table's
///   preferred height).
/// - The box and the split's handle are Qt's (a QGroupBox with its title for the titled border).
/// MonteCarloMetricPlot's deviations hold here too.
class MonteCarloMetricsPanel final : public QWidget
{
    Q_OBJECT

public:
    using PlotType = MonteCarloMetricPlotModel::PlotType;

    /// The panel's gaps: BorderLayout(0, 8) and its empty border of 8.
    static constexpr int kPanelGap = 8;
    /// The branch combo box's least width ("w 220::").
    static constexpr int kBranchComboMinimumWidth = 220;
    /// The metric column's preferred width (setPreferredWidth(175)), and the other columns' (the
    /// valid runs' setPreferredWidth(75), a TableColumn's default 75).
    static constexpr int kMetricColumnWidth = 175;
    static constexpr int kColumnWidth       = 75;
    /// The table box's least height (tableScrollPane.setMinimumSize(0, 150)).
    static constexpr int kTableMinimumHeight = 150;
    /// The share of a change of the split's height the table takes (setResizeWeight(0.34)), in
    /// hundredths: the stretch factors 34 and 66.
    static constexpr int kTableShare = 34;
    static constexpr int kChartShare = 66;

    /// The metrics of @p result (which must not be null) of the simulation @p simulationName, the
    /// first branch's first metric charted as a histogram.
    MonteCarloMetricsPanel(QString simulationName, std::shared_ptr<const MonteCarloResult> result,
                           QWidget* parent = nullptr);
    ~MonteCarloMetricsPanel() override;
    MonteCarloMetricsPanel(const MonteCarloMetricsPanel&)            = delete;
    MonteCarloMetricsPanel& operator=(const MonteCarloMetricsPanel&) = delete;
    MonteCarloMetricsPanel(MonteCarloMetricsPanel&&)                 = delete;
    MonteCarloMetricsPanel& operator=(MonteCarloMetricsPanel&&)      = delete;

    /// The text of the kind of chart @p type in the combo box (MetricPlotType.toString()):
    /// "Histogram", "Box plot".
    [[nodiscard]] static QString plotTypeText(PlotType type);

    /// The results shown.
    [[nodiscard]] const MonteCarloResult& monteCarloResult() const noexcept { return *m_result; }
    [[nodiscard]] const QString& simulationName() const noexcept { return m_simulationName; }

    /// The controls (see the class comment).
    [[nodiscard]] QComboBox&          branchCombo() const noexcept { return *m_branchCombo; }
    [[nodiscard]] QComboBox&          plotTypeCombo() const noexcept { return *m_plotTypeCombo; }
    [[nodiscard]] QLabel&             seedLabel() const noexcept { return *m_seed; }
    [[nodiscard]] HeaderToolTipTable& metricTable() const noexcept { return *m_table; }
    [[nodiscard]] MonteCarloMetricTableModel& tableModel() const noexcept { return *m_tableModel; }
    [[nodiscard]] MonteCarloMetricPlot&       plot() const noexcept { return *m_plot; }

    /// The flight branch chosen in the combo box; null for none.
    [[nodiscard]] const MonteCarloFlightBranch* selectedBranch() const;
    /// The kind of chart chosen.
    [[nodiscard]] PlotType plotType() const;
    /// The table's selected row (getSelectedRow(): the first selected); -1 for none.
    [[nodiscard]] int selectedRow() const;

    /// The name the chart is exported under (getExportName()): "<simulation>-<branch>-<metric in
    /// lower case>", "flight" without a branch, "metrics" without a selected row
    /// (MonteCarloMetricPlotModel::exportName()); not yet safe for a file.
    [[nodiscard]] std::string exportName() const;

private:
    /// The header: the branch, the kind of chart and the seed.
    [[nodiscard]] QWidget* makeHeader();
    /// The table's box.
    [[nodiscard]] QWidget* makeTablePanel(QWidget* parent);
    /// Shows the branch chosen (updateBranch()).
    void updateBranch();
    /// Shows the chart of the selected row (updateChart()).
    void updateChart();

    QString                                 m_simulationName;
    std::shared_ptr<const MonteCarloResult> m_result;
    std::vector<MonteCarloFlightBranch>     m_branches;
    // Set while updateBranch() selects the first row, which updates the chart once itself.
    bool m_selectingFirstRow = false;

    QComboBox*                               m_branchCombo   = nullptr;
    QComboBox*                               m_plotTypeCombo = nullptr;
    QLabel*                                  m_seed          = nullptr;
    MonteCarloMetricTableModel*              m_tableModel    = nullptr;
    MonteCarloTableView<HeaderToolTipTable>* m_table         = nullptr;
    MonteCarloMetricPlot*                    m_plot          = nullptr;
};

}  // namespace QtRocket::Gui
