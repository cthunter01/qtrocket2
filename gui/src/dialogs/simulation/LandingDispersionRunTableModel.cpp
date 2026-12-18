#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"

namespace QtRocket::Gui
{

namespace
{

/// Java's format(): new DecimalFormat("0.##").format(value).
[[nodiscard]] QString formatted(double value)
{
    static const DecimalFormat kFormat("0.##");
    return QtStrings::fromUtf8(kFormat.format(value));
}

}  // namespace

LandingDispersionRunTableModel::LandingDispersionRunTableModel(
    std::shared_ptr<const MonteCarloResult> result, const Unit& distanceUnit, QObject* parent)
  : QAbstractTableModel(parent), m_result(std::move(result)), m_distanceUnit(&distanceUnit)
{
    if (m_result == nullptr)
    {
        bug("LandingDispersionRunTableModel: no result");
    }
}

LandingDispersionRunTableModel::~LandingDispersionRunTableModel() = default;

void LandingDispersionRunTableModel::setBody(std::optional<LandingBody> body)
{
    // fireTableDataChanged().
    beginResetModel();
    m_body = std::move(body);
    endResetModel();
}

const MonteCarloRunResult& LandingDispersionRunTableModel::run(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        bug("LandingDispersionRunTableModel: no row " + std::to_string(row));
    }
    if (row == 0)
    {
        return m_result->getNominalResult();
    }
    return m_result->getRunResults().at(static_cast<std::size_t>(row) - 1);
}

QString LandingDispersionRunTableModel::columnToolTip(int column)
{
    switch (column)
    {
        case kRunColumn:
            //: LandingDispersionResultsDlg.col.run.ttip
            return tr("Nominal reference trajectory or dispersed-run number.");
        case kStatusColumn:
            //: LandingDispersionResultsDlg.col.status.ttip
            return tr(
                "Landing outcome for the selected body, including a failure reason when "
                "available.");
        case kEastColumn:
            //: LandingDispersionResultsDlg.col.east.ttip
            return tr("Landing displacement east of the launch pad; negative values are west.");
        case kNorthColumn:
            //: LandingDispersionResultsDlg.col.north.ttip
            return tr("Landing displacement north of the launch pad; negative values are south.");
        case kRangeColumn:
            //: LandingDispersionResultsDlg.col.range.ttip
            return tr("Horizontal distance from the launch pad to the landing point.");
        case kMaxAltitudeColumn:
            //: LandingDispersionResultsDlg.col.maxAltitude.ttip
            return tr("Maximum altitude reached during the run.");
        case kFlightTimeColumn:
            //: LandingDispersionResultsDlg.col.flightTime.ttip
            return tr("Total simulated flight time for the run.");
        default:
            return {};
    }
}

int LandingDispersionRunTableModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
    {
        return 0;
    }
    // The nominal trajectory, then every run.
    return static_cast<int>(m_result->getRunResults().size()) + 1;
}

int LandingDispersionRunTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant LandingDispersionRunTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.parent().isValid() || index.row() < 0 ||
        index.row() >= rowCount() || index.column() < 0 || index.column() >= kColumnCount)
    {
        return {};
    }
    const MonteCarloRunResult& trajectory = run(index.row());
    if (role == Qt::DisplayRole)
    {
        return textOf(trajectory, index.column());
    }
    if (role == kSortValueRole)
    {
        return sortValueOf(trajectory, index.column());
    }
    return {};
}

QVariant LandingDispersionRunTableModel::headerData(int section, Qt::Orientation orientation,
                                                    int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 ||
        section >= kColumnCount)
    {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    return columnName(section);
}

Qt::ItemFlags LandingDispersionRunTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    // Not editable (AbstractTableModel.isCellEditable()).
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemNeverHasChildren;
}

QString LandingDispersionRunTableModel::textOf(const MonteCarloRunResult& run, int column) const
{
    if (column == kRunColumn)
    {
        // RunNumberRenderer: the reference trajectory by name.
        const int number = run.sample().getRunNumber();
        if (number == 0)
        {
            //: LandingDispersionResultsDlg.run.nominal
            return tr("Nominal");
        }
        return QString::number(number);
    }
    if (column == kStatusColumn)
    {
        const std::optional<std::string> failure =
            m_body.has_value() ? run.getFailureMessage(m_body->bodyId()) : run.failureMessage();
        if (failure.has_value())
        {
            //: LandingDispersionResultsDlg.status.failed
            return tr("Failed: %1").arg(QtStrings::fromUtf8(*failure));
        }
        if (!m_body.has_value() || run.getLandingPoint(m_body->bodyId()) == nullptr)
        {
            //: LandingDispersionResultsDlg.status.noLanding
            return tr("No landing for body");
        }
        //: LandingDispersionResultsDlg.status.success
        return tr("Success");
    }
    const std::optional<double> number = numberOf(run, column);
    return number.has_value() ? formatted(*number) : QString();
}

QVariant LandingDispersionRunTableModel::sortValueOf(const MonteCarloRunResult& run,
                                                     int                        column) const
{
    if (column == kRunColumn)
    {
        return run.sample().getRunNumber();
    }
    if (sortsAsText(column))
    {
        return {};
    }
    // OpenRocket bug 157: the numbers sort by value, not by their formatted text.
    const std::optional<double> number = numberOf(run, column);
    return number.has_value() ? QVariant(*number) : QVariant();
}

std::optional<double> LandingDispersionRunTableModel::numberOf(const MonteCarloRunResult& run,
                                                               int column) const
{
    const LandingPoint* const point =
        m_body.has_value() ? run.getLandingPoint(m_body->bodyId()) : nullptr;
    switch (column)
    {
        case kEastColumn:
            return point == nullptr ? std::nullopt
                                    : std::optional(m_distanceUnit->toUnit(point->east()));
        case kNorthColumn:
            return point == nullptr ? std::nullopt
                                    : std::optional(m_distanceUnit->toUnit(point->north()));
        case kRangeColumn:
            return point == nullptr ? std::nullopt
                                    : std::optional(m_distanceUnit->toUnit(point->rangeFromPad()));
        case kMaxAltitudeColumn:
            return std::isfinite(run.maximumAltitude())
                       ? std::optional(m_distanceUnit->toUnit(run.maximumAltitude()))
                       : std::nullopt;
        case kFlightTimeColumn:
            return std::isfinite(run.flightTime()) ? std::optional(run.flightTime()) : std::nullopt;
        default:
            return std::nullopt;
    }
}

QString LandingDispersionRunTableModel::columnName(int column) const
{
    const QString unit = QtStrings::fromUtf8(m_distanceUnit->getUnit());
    switch (column)
    {
        case kRunColumn:
            //: LandingDispersionResultsDlg.col.run
            return tr("Run");
        case kStatusColumn:
            //: LandingDispersionResultsDlg.col.status
            return tr("Status");
        case kEastColumn:
            //: LandingDispersionResultsDlg.col.east
            return tr("East (%1)").arg(unit);
        case kNorthColumn:
            //: LandingDispersionResultsDlg.col.north
            return tr("North (%1)").arg(unit);
        case kRangeColumn:
            //: LandingDispersionResultsDlg.col.range
            return tr("Range (%1)").arg(unit);
        case kMaxAltitudeColumn:
            //: LandingDispersionResultsDlg.col.maxAltitude
            return tr("Max altitude (%1)").arg(unit);
        case kFlightTimeColumn:
            //: LandingDispersionResultsDlg.col.flightTime
            return tr("Flight time (s)");
        default:
            return {};
    }
}

}  // namespace QtRocket::Gui
