#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"

namespace QtRocket
{
class MonteCarloResult;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The "Output summary" table of OpenRocket's Monte Carlo metrics panel (swing
/// gui/simulation/MonteCarloMetricsPanel.java, its MetricTableModel): for the flight branch the
/// panel shows (setBranch(); none, Java's null branch, until it is given one), one row per metric
/// that the branch has a valid dispersed value or a finite nominal value of
/// (MonteCarloMetricPlotModel::tableMetrics(), in the metrics' order), each the chart model of that
/// metric (row(): MonteCarloMetricPlotModel of MonteCarloMetricPlotModel::inputOf(), in the
/// default unit of the metric's unit group when the branch is set, as Java reads it in
/// setBranch(), with the GUI's texts, MonteCarloMetricPlot::texts()). Its columns (kMetricColumn to
/// kValidColumn), their header texts and tool tips (columnToolTip(), the provider of the panel's
/// HeaderToolTipTable):
/// - "Metric": "<metric> (<unit>)" (the model's valueAxisLabel());
/// - "Nominal": the nominal trajectory's value, empty when it is not finite;
/// - "Mean", "Median", "Std. dev.", "P5", "P95": the statistics of the valid dispersed values
///   (MetricStatistics: the mean, the median, the sample standard deviation, the 5 % and 95 %
///   nearest-rank quantiles), empty without a valid value;
/// - "Valid runs": "<valid values> / <run count>" ("0 / <run count>" without one).
/// The numbers are DecimalFormat "0.###" of the value in the unit (Java's format()), of a value
/// finite in SI units.
///
/// A model of the panel's result (shared, never changed); nothing is editable, and it does not
/// sort (setAutoCreateRowSorter(false)).
class MonteCarloMetricTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in their order (MetricTableModel.COLUMN_KEYS: metric, nominal, mean, median,
    /// standardDeviation, p5, p95, valid).
    static constexpr int kMetricColumn            = 0;
    static constexpr int kNominalColumn           = 1;
    static constexpr int kMeanColumn              = 2;
    static constexpr int kMedianColumn            = 3;
    static constexpr int kStandardDeviationColumn = 4;
    static constexpr int kP5Column                = 5;
    static constexpr int kP95Column               = 6;
    static constexpr int kValidColumn             = 7;
    static constexpr int kColumnCount             = 8;

    /// The table of @p result (which must not be null) of the simulation @p simulationName (for
    /// the chart models' export names), without a branch.
    MonteCarloMetricTableModel(std::shared_ptr<const MonteCarloResult> result,
                               std::string simulationName, QObject* parent = nullptr);
    ~MonteCarloMetricTableModel() override;
    MonteCarloMetricTableModel(const MonteCarloMetricTableModel&)            = delete;
    MonteCarloMetricTableModel& operator=(const MonteCarloMetricTableModel&) = delete;
    MonteCarloMetricTableModel(MonteCarloMetricTableModel&&)                 = delete;
    MonteCarloMetricTableModel& operator=(MonteCarloMetricTableModel&&)      = delete;

    /// Shows the metrics of @p branch (nullopt: none, no rows), every row anew in the units of
    /// now (fireTableDataChanged(): a model reset).
    void setBranch(std::optional<MonteCarloFlightBranch> branch);
    /// The branch shown; nullopt for none.
    [[nodiscard]] const std::optional<MonteCarloFlightBranch>& branch() const noexcept
    {
        return m_branch;
    }

    /// The chart model of the row @p row (getRow()); null for a row outside the table (Java's
    /// null row, as for no selection, -1).
    [[nodiscard]] const MonteCarloMetricPlotModel* row(int row) const noexcept;

    /// The header text of @p column (getColumnName()), in the GUI's language; empty for a column
    /// outside the table. The printed Monte Carlo report heads its metric tables with these texts
    /// too (dialogs/print/PrintedReportTexts::monteCarloReport()).
    [[nodiscard]] static QString columnName(int column);

    /// The tool tip of the column @p column's header (getColumnToolTip()); empty for a column
    /// outside the table.
    [[nodiscard]] static QString columnToolTip(int column);

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int                role = Qt::DisplayRole) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role = Qt::DisplayRole) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

private:
    /// A row: the metric's chart model and the unit its numbers are shown in.
    struct MetricRow
    {
        MonteCarloMetricPlotModel model;
        const Unit*               unit = nullptr;
    };

    /// The text of the column @p column of @p row (getValueAt()).
    [[nodiscard]] QString textOf(const MetricRow& row, int column) const;

    std::shared_ptr<const MonteCarloResult> m_result;
    std::string                             m_simulationName;
    std::optional<MonteCarloFlightBranch>   m_branch;
    std::vector<MetricRow>                  m_rows;
};

}  // namespace QtRocket::Gui
