#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"

namespace QtRocket::Gui
{

namespace
{

/// The probabilities of the P5 and P95 columns.
constexpr double kP5  = 0.05;
constexpr double kP95 = 0.95;

/// Java's format(unit, value): new DecimalFormat("0.###") of the value in @p unit, empty for a
/// value that is not finite.
[[nodiscard]] QString formatted(const Unit& unit, double value)
{
    static const DecimalFormat kFormat("0.###");
    if (!std::isfinite(value))
    {
        return {};
    }
    return QtStrings::fromUtf8(kFormat.format(unit.toUnit(value)));
}

}  // namespace

MonteCarloMetricTableModel::MonteCarloMetricTableModel(
    std::shared_ptr<const MonteCarloResult> result, std::string simulationName, QObject* parent)
  : QAbstractTableModel(parent),
    m_result(std::move(result)),
    m_simulationName(std::move(simulationName))
{
    if (m_result == nullptr)
    {
        bug("MonteCarloMetricTableModel: no result");
    }
}

MonteCarloMetricTableModel::~MonteCarloMetricTableModel() = default;

void MonteCarloMetricTableModel::setBranch(std::optional<MonteCarloFlightBranch> branch)
{
    // setBranch(): the rows of the metrics the branch has, then fireTableDataChanged().
    beginResetModel();
    m_branch = std::move(branch);
    m_rows.clear();
    if (m_branch.has_value())
    {
        const MonteCarloMetricPlotModel::Texts texts = MonteCarloMetricPlot::texts();
        for (const MonteCarloMetric metric :
             MonteCarloMetricPlotModel::tableMetrics(*m_result, m_branch->branchId()))
        {
            const Unit& unit = unitGroup(monteCarloMetricUnitGroup(metric)).getDefaultUnit();
            m_rows.push_back({.model = MonteCarloMetricPlotModel(
                                  MonteCarloMetricPlotModel::inputOf(*m_result, *m_branch, metric,
                                                                     m_simulationName),
                                  unit, texts),
                              .unit = &unit});
        }
    }
    endResetModel();
}

const MonteCarloMetricPlotModel* MonteCarloMetricTableModel::row(int row) const noexcept
{
    if (row < 0 || static_cast<std::size_t>(row) >= m_rows.size())
    {
        return nullptr;
    }
    return &m_rows[static_cast<std::size_t>(row)].model;
}

QString MonteCarloMetricTableModel::columnToolTip(int column)
{
    switch (column)
    {
        case kMetricColumn:
            //: LandingDispersionResultsDlg.metrics.col.metric.ttip
            return tr("Flight output being summarized; its display unit is shown beside its name.");
        case kNominalColumn:
            //: LandingDispersionResultsDlg.metrics.col.nominal.ttip
            return tr("Value from the unmodified reference simulation.");
        case kMeanColumn:
            //: LandingDispersionResultsDlg.metrics.col.mean.ttip
            return tr("Arithmetic mean across valid dispersed runs.");
        case kMedianColumn:
            //: LandingDispersionResultsDlg.metrics.col.median.ttip
            return tr("Middle value across valid dispersed runs.");
        case kStandardDeviationColumn:
            //: LandingDispersionResultsDlg.metrics.col.standardDeviation.ttip
            return tr("Sample standard deviation across valid dispersed runs.");
        case kP5Column:
            //: LandingDispersionResultsDlg.metrics.col.p5.ttip
            return tr(
                "5th percentile; about 5% of valid dispersed runs are at or below this value.");
        case kP95Column:
            //: LandingDispersionResultsDlg.metrics.col.p95.ttip
            return tr(
                "95th percentile; about 95% of valid dispersed runs are at or below this value.");
        case kValidColumn:
            //: LandingDispersionResultsDlg.metrics.col.valid.ttip
            return tr(
                "Dispersed runs with a finite value for this metric, out of all configured runs.");
        default:
            return {};
    }
}

int MonteCarloMetricTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int MonteCarloMetricTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant MonteCarloMetricTableModel::data(const QModelIndex& index, int role) const
{
    if (role != Qt::DisplayRole || !index.isValid() || index.parent().isValid() ||
        index.row() < 0 || static_cast<std::size_t>(index.row()) >= m_rows.size() ||
        index.column() < 0 || index.column() >= kColumnCount)
    {
        return {};
    }
    return textOf(m_rows[static_cast<std::size_t>(index.row())], index.column());
}

QVariant MonteCarloMetricTableModel::headerData(int section, Qt::Orientation orientation,
                                                int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section >= 0 &&
        section < kColumnCount)
    {
        return columnName(section);
    }
    return QAbstractTableModel::headerData(section, orientation, role);
}

Qt::ItemFlags MonteCarloMetricTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    // AbstractTableModel.isCellEditable(): false.
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QString MonteCarloMetricTableModel::textOf(const MetricRow& row, int column) const
{
    const Unit&                            unit       = *row.unit;
    const std::optional<MetricStatistics>& statistics = row.model.statistics();
    const int                              runCount   = m_result->getSettings().getRunCount();
    switch (column)
    {
        case kMetricColumn:
            return QtStrings::fromUtf8(row.model.valueAxisLabel());
        case kNominalColumn:
            return formatted(unit, row.model.nominal());
        case kValidColumn:
            return QStringLiteral("%1 / %2")
                .arg(statistics.has_value() ? statistics->getSampleCount() : 0)
                .arg(runCount);
        default:
            break;
    }
    if (!statistics.has_value())
    {
        return {};
    }
    switch (column)
    {
        case kMeanColumn:
            return formatted(unit, statistics->getMean());
        case kMedianColumn:
            return formatted(unit, statistics->getMedian());
        case kStandardDeviationColumn:
            return formatted(unit, statistics->getStandardDeviation());
        case kP5Column:
            return formatted(unit, statistics->getQuantile(kP5));
        case kP95Column:
            return formatted(unit, statistics->getQuantile(kP95));
        default:
            return {};
    }
}

QString MonteCarloMetricTableModel::columnName(int column)
{
    switch (column)
    {
        case kMetricColumn:
            //: LandingDispersionResultsDlg.metrics.col.metric
            return tr("Metric");
        case kNominalColumn:
            //: LandingDispersionResultsDlg.metrics.col.nominal
            return tr("Nominal");
        case kMeanColumn:
            //: LandingDispersionResultsDlg.metrics.col.mean
            return tr("Mean");
        case kMedianColumn:
            //: LandingDispersionResultsDlg.metrics.col.median
            return tr("Median");
        case kStandardDeviationColumn:
            //: LandingDispersionResultsDlg.metrics.col.standardDeviation
            return tr("Std. dev.");
        case kP5Column:
            //: LandingDispersionResultsDlg.metrics.col.p5
            return tr("P5");
        case kP95Column:
            //: LandingDispersionResultsDlg.metrics.col.p95
            return tr("P95");
        case kValidColumn:
            //: LandingDispersionResultsDlg.metrics.col.valid
            return tr("Valid runs");
        default:
            return {};
    }
}

}  // namespace QtRocket::Gui
