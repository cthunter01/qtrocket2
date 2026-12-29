#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using Model = MonteCarloReportTableModel;

/// Whether @p simulation has landing-dispersion settings.
[[nodiscard]] bool isConfigured(const Simulation& simulation)
{
    return simulation.getLandingDispersionSettings().has_value();
}

/// The run count of @p simulation's settings, as Java's Integer.toString() writes it; empty
/// without settings.
[[nodiscard]] QString runsText(const Simulation& simulation)
{
    const std::optional<MonteCarloSettings>& settings = simulation.getLandingDispersionSettings();
    return settings.has_value() ? QString::number(settings->getRunCount()) : QString();
}

/// The name of the column @p column.
[[nodiscard]] QString columnName(int column)
{
    switch (column)
    {
        case Model::kIncludeColumn:
            //: printdlg.monteCarlo.col.include
            return Model::tr("Include");
        case Model::kSimulationColumn:
            //: printdlg.monteCarlo.col.simulation
            return Model::tr("Simulation");
        case Model::kConfigurationColumn:
            //: printdlg.monteCarlo.col.configuration
            return Model::tr("Flight configuration");
        case Model::kRunsColumn:
            //: printdlg.monteCarlo.col.runs
            return Model::tr("Runs");
        case Model::kStatusColumn:
            //: printdlg.monteCarlo.col.status
            return Model::tr("Result status");
        default:
            break;
    }
    return {};
}

/// Java's status(): what there is of @p simulation's analysis in @p cache.
[[nodiscard]] QString statusText(const Simulation&               simulation,
                                 LandingDispersionAnalysisCache& cache)
{
    if (!isConfigured(simulation))
    {
        //: printdlg.monteCarlo.status.notConfigured
        return Model::tr("Not configured");
    }
    if (cache.get(simulation, simulation.getLandingDispersionSettings()) == nullptr)
    {
        //: printdlg.monteCarlo.status.runRequired
        return Model::tr("Must be run");
    }
    //: printdlg.monteCarlo.status.cached
    return Model::tr("Cached");
}

}  // namespace

MonteCarloReportTableModel::MonteCarloReportTableModel(
    std::vector<std::shared_ptr<Simulation>> simulations, LandingDispersionAnalysisCache& cache,
    const Preferences& preferences, QObject* parent)
  : QAbstractTableModel(parent), m_cache(&cache), m_preferences(&preferences)
{
    m_rows.reserve(simulations.size());
    for (std::shared_ptr<Simulation>& simulation : simulations)
    {
        QTROCKET_ASSERT(simulation != nullptr);
        const bool configured = isConfigured(*simulation);
        m_rows.push_back({.simulation    = std::move(simulation),
                          .ticked        = configured,
                          .wasConfigured = configured});
    }
}

MonteCarloReportTableModel::~MonteCarloReportTableModel() = default;

std::vector<std::shared_ptr<Simulation>> MonteCarloReportTableModel::selectedSimulations() const
{
    std::vector<std::shared_ptr<Simulation>> selected;
    for (const Row& row : m_rows)
    {
        if (row.ticked && isConfigured(*row.simulation))
        {
            selected.push_back(row.simulation);
        }
    }
    return selected;
}

const std::shared_ptr<Simulation>& MonteCarloReportTableModel::simulationAt(int row) const
{
    QTROCKET_ASSERT(row >= 0 && row < rowCount());
    return m_rows[static_cast<std::size_t>(row)].simulation;
}

void MonteCarloReportTableModel::configurationChanged(const Simulation& simulation)
{
    const auto found = std::ranges::find_if(
        m_rows, [&simulation](const Row& row) { return row.simulation.get() == &simulation; });
    if (found == m_rows.end())
    {
        return;
    }
    const bool configured = isConfigured(simulation);
    if (configured && !found->wasConfigured)
    {
        found->ticked = true;
    }
    found->wasConfigured = configured;
    // fireTableRowsUpdated(index, index).
    const int row = static_cast<int>(std::ranges::distance(m_rows.begin(), found));
    Q_EMIT dataChanged(index(row, 0), index(row, kColumnCount - 1));
}

void MonteCarloReportTableModel::refresh()
{
    if (!m_rows.empty())
    {
        Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, kColumnCount - 1));
    }
}

int MonteCarloReportTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int MonteCarloReportTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant MonteCarloReportTableModel::data(const QModelIndex& index, int role) const
{
    const Row* const row = rowOf(index);
    if (row == nullptr)
    {
        return {};
    }
    const Simulation& simulation = *row->simulation;
    if (index.column() == kIncludeColumn)
    {
        return role == Qt::CheckStateRole
                   ? QVariant(static_cast<int>(row->ticked ? Qt::Checked : Qt::Unchecked))
                   : QVariant();
    }
    if (index.column() == kRunsColumn && role == Qt::TextAlignmentRole)
    {
        return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
    }
    if (role != Qt::DisplayRole)
    {
        return {};
    }
    switch (index.column())
    {
        case kSimulationColumn:
            return QtStrings::fromUtf8(simulation.getName());
        case kConfigurationColumn:
            return QtStrings::fromUtf8(simulation.getActiveConfiguration().getName(*m_preferences));
        case kRunsColumn:
            return runsText(simulation);
        case kStatusColumn:
            return statusText(simulation, *m_cache);
        default:
            break;
    }
    return {};
}

QVariant MonteCarloReportTableModel::headerData(int section, Qt::Orientation orientation,
                                                int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 ||
        section >= kColumnCount)
    {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    return columnName(section);
}

Qt::ItemFlags MonteCarloReportTableModel::flags(const QModelIndex& index) const
{
    if (rowOf(index) == nullptr)
    {
        return Qt::NoItemFlags;
    }
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (index.column() == kIncludeColumn)
    {
        flags |= Qt::ItemIsUserCheckable;
    }
    return flags;
}

bool MonteCarloReportTableModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (rowOf(index) == nullptr || index.column() != kIncludeColumn || role != Qt::CheckStateRole)
    {
        return false;
    }
    Row&       row    = m_rows[static_cast<std::size_t>(index.row())];
    const bool ticked = value.toInt() == static_cast<int>(Qt::Checked);
    if (ticked && !isConfigured(*row.simulation))
    {
        // Java shows the setup dialog from in here (configurationHandler.accept()).
        Q_EMIT configurationRequested(index.row());
        return false;
    }
    row.ticked = ticked;
    // fireTableCellUpdated(rowIndex, columnIndex).
    Q_EMIT dataChanged(index, index, {Qt::CheckStateRole});
    return true;
}

const MonteCarloReportTableModel::Row* MonteCarloReportTableModel::rowOf(
    const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != this || index.row() >= rowCount() ||
        index.column() >= kColumnCount)
    {
        return nullptr;
    }
    return &m_rows[static_cast<std::size_t>(index.row())];
}

}  // namespace QtRocket::Gui
