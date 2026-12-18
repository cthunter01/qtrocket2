#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"

#include <cstddef>
#include <optional>
#include <string>

#include <QAbstractTableModel>
#include <QCoreApplication>
#include <QFont>
#include <QMetaType>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/dialogs/simulation/MonteCarloLabels.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The unit group of @p parameter's row (createParameterRows()).
[[nodiscard]] UnitGroupId unitGroupOf(MonteCarloParameter parameter)
{
    switch (parameter)
    {
        case MonteCarloParameter::WIND_SPEED:
            return UnitGroupId::WINDSPEED;
        case MonteCarloParameter::WIND_DIRECTION:
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
            return UnitGroupId::ANGLE;
        case MonteCarloParameter::AIR_DENSITY:
        case MonteCarloParameter::TOTAL_MASS:
        case MonteCarloParameter::AXIAL_DRAG:
        case MonteCarloParameter::NORMAL_FORCE:
        case MonteCarloParameter::THRUST:
        case MonteCarloParameter::RECOVERY_DRAG:
            return UnitGroupId::RELATIVE;
        case MonteCarloParameter::CG_AXIAL:
            return UnitGroupId::MOTOR_DIMENSIONS;
        case MonteCarloParameter::IGNITION_DELAY:
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            return UnitGroupId::SHORT_TIME;
    }
    QTROCKET_UNREACHABLE();
}

/// The texts of the rows (createParameterRows() and row(): the group's key and the parameter's
/// help).
class RowTexts
{
    Q_DECLARE_TR_FUNCTIONS(LandingDispersionParameterModel)

public:
    RowTexts() = delete;

    /// The name of @p parameter's group.
    [[nodiscard]] static QString group(MonteCarloParameter parameter)
    {
        switch (parameter)
        {
            case MonteCarloParameter::WIND_SPEED:
            case MonteCarloParameter::WIND_DIRECTION:
            case MonteCarloParameter::AIR_DENSITY:
                //: LandingDispersionDlg.group.weather
                return tr("Weather");
            case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
            case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
                //: LandingDispersionDlg.group.launcher
                return tr("Launcher");
            case MonteCarloParameter::TOTAL_MASS:
            case MonteCarloParameter::CG_AXIAL:
            case MonteCarloParameter::AXIAL_DRAG:
            case MonteCarloParameter::NORMAL_FORCE:
                //: LandingDispersionDlg.group.vehicle
                return tr("Vehicle");
            case MonteCarloParameter::THRUST:
            case MonteCarloParameter::IGNITION_DELAY:
                //: LandingDispersionDlg.group.propulsion
                return tr("Propulsion");
            case MonteCarloParameter::RECOVERY_DRAG:
            case MonteCarloParameter::DEPLOYMENT_DELAY:
                //: LandingDispersionDlg.group.recovery
                return tr("Recovery");
        }
        QTROCKET_UNREACHABLE();
    }

    /// The help of @p parameter.
    [[nodiscard]] static QString help(MonteCarloParameter parameter)
    {
        switch (parameter)
        {
            case MonteCarloParameter::WIND_SPEED:
                //: LandingDispersionDlg.parameter.windSpeed.help
                return tr(
                    "Adds a sampled offset to average wind speed, or to every level of a "
                    "multilevel wind profile. Negative resulting speeds are clamped to zero.");
            case MonteCarloParameter::WIND_DIRECTION:
                //: LandingDispersionDlg.parameter.windDirection.help
                return tr(
                    "Rotates the wind direction by a sampled angle at every modeled altitude.");
            case MonteCarloParameter::AIR_DENSITY:
                //: LandingDispersionDlg.parameter.airDensity.help
                return tr(
                    "Scales atmospheric density by adjusting pressure at the model temperature "
                    "throughout the trajectory.");
            case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
                //: LandingDispersionDlg.parameter.guideAngle.help
                return tr(
                    "Adds a sampled physical tilt error to the configured launch rod or rail "
                    "angle.");
            case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
                //: LandingDispersionDlg.parameter.guideDirection.help
                return tr(
                    "Adds a sampled azimuth alignment error after resolving any "
                    "launch-into-wind setting.");
            case MonteCarloParameter::TOTAL_MASS:
                //: LandingDispersionDlg.parameter.mass.help
                return tr(
                    "Scales vehicle mass and inertias during flight while retaining the "
                    "separately sampled center-of-gravity offset. The multiplier applies to "
                    "structure and propellant alike, so it does not model total-impulse "
                    "error; use the thrust parameter for that.");
            case MonteCarloParameter::CG_AXIAL:
                //: LandingDispersionDlg.parameter.axialCg.help
                return tr("Moves the vehicle center of gravity forward or aft along its axis.");
            case MonteCarloParameter::AXIAL_DRAG:
                //: LandingDispersionDlg.parameter.axialDrag.help
                return tr("Scales the aerodynamic axial-force coefficient during flight.");
            case MonteCarloParameter::NORMAL_FORCE:
                //: LandingDispersionDlg.parameter.normalForce.help
                return tr(
                    "Scales aerodynamic normal-force, pitching-moment, and damping-moment "
                    "coefficients together.");
            case MonteCarloParameter::THRUST:
                //: LandingDispersionDlg.parameter.thrust.help
                return tr("Scales the thrust generated by every active motor in the trajectory.");
            case MonteCarloParameter::IGNITION_DELAY:
                //: LandingDispersionDlg.parameter.ignitionDelay.help
                return tr(
                    "Shifts air-started and upper-stage motor ignitions earlier or later "
                    "without changing configured stage logic. The initial launch ignition is "
                    "not shifted, because moving it only translates the whole flight in time "
                    "and cannot disperse the landing point.");
            case MonteCarloParameter::RECOVERY_DRAG:
                //: LandingDispersionDlg.parameter.recoveryDrag.help
                return tr(
                    "Scales axial drag while a recovery device is deployed, approximating "
                    "uncertainty in its effective drag area. One multiplier covers every "
                    "deployed device, so a drogue and a main vary together.");
            case MonteCarloParameter::DEPLOYMENT_DELAY:
                //: LandingDispersionDlg.parameter.deploymentDelay.help
                return tr(
                    "Shifts recovery-device deployment events earlier or later without "
                    "changing their configured triggers. An event can never move into the "
                    "past, so for a deployment triggered at apogee with no configured delay "
                    "the negative half of the spread collapses onto apogee itself.");
        }
        QTROCKET_UNREACHABLE();
    }

    /// The header of @p column.
    [[nodiscard]] static QString header(int column)
    {
        switch (column)
        {
            case LandingDispersionParameterModel::kGroupColumn:
                //: LandingDispersionDlg.col.group
                return tr("Group");
            case LandingDispersionParameterModel::kParameterColumn:
                //: LandingDispersionDlg.col.parameter
                return tr("Parameter");
            case LandingDispersionParameterModel::kDistributionColumn:
                //: LandingDispersionDlg.col.distribution
                return tr("Distribution");
            case LandingDispersionParameterModel::kSpreadColumn:
                //: LandingDispersionDlg.col.spread
                return tr("Spread");
            case LandingDispersionParameterModel::kUnitColumn:
                //: LandingDispersionDlg.col.unit
                return tr("Unit");
            default:
                break;
        }
        return {};
    }
};

/// The row of @p parameter (Java's row()): its unit the group's default one of now.
[[nodiscard]] LandingDispersionParameterModel::Row makeRow(MonteCarloParameter parameter)
{
    const Unit&  unit = unitGroup(unitGroupOf(parameter)).getDefaultUnit();
    const double defaultSpread =
        unit.toUnit(LandingDispersionParameterModel::defaultSpread(parameter));
    return {.group                       = RowTexts::group(parameter),
            .name                        = MonteCarloLabels::parameter(parameter),
            .description                 = RowTexts::help(parameter),
            .parameter                   = parameter,
            .unit                        = QtStrings::unitSymbol(unit),
            .internalUnitsPerDisplayUnit = unit.getMultiplier(),
            .defaultSpread               = defaultSpread,
            .distribution                = MonteCarloDistribution::NORMAL,
            .spread                      = defaultSpread};
}

/// The distribution an int of the Qt::EditRole stands for; nullopt for none.
[[nodiscard]] std::optional<MonteCarloDistribution> distributionOf(int value)
{
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        if (static_cast<int>(distribution) == value)
        {
            return distribution;
        }
    }
    return std::nullopt;
}

}  // namespace

LandingDispersionParameterModel::LandingDispersionParameterModel(QObject* parent)
  : QAbstractTableModel(parent)
{
    m_rows.reserve(kRowCount);
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        m_rows.push_back(makeRow(parameter));
    }
}

LandingDispersionParameterModel::~LandingDispersionParameterModel() = default;

double LandingDispersionParameterModel::defaultSpread(MonteCarloParameter parameter) noexcept
{
    // createParameterRows(): the defaults in SI units.
    switch (parameter)
    {
        case MonteCarloParameter::WIND_SPEED:
            return 1;
        case MonteCarloParameter::WIND_DIRECTION:
            return MathUtil::javaToRadians(10);
        case MonteCarloParameter::AIR_DENSITY:
            return 0.02;
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
            return MathUtil::javaToRadians(1);
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
            return MathUtil::javaToRadians(5);
        case MonteCarloParameter::TOTAL_MASS:
            return 0.02;
        case MonteCarloParameter::CG_AXIAL:
            return 0.005;
        case MonteCarloParameter::AXIAL_DRAG:
        case MonteCarloParameter::NORMAL_FORCE:
            return 0.10;
        case MonteCarloParameter::THRUST:
            return 0.05;
        case MonteCarloParameter::IGNITION_DELAY:
            return 0.1;
        case MonteCarloParameter::RECOVERY_DRAG:
            return 0.15;
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            return 0.5;
    }
    return 0;
}

const LandingDispersionParameterModel::Row& LandingDispersionParameterModel::row(int row) const
{
    checkRow(row);
    return m_rows[static_cast<std::size_t>(row)];
}

bool LandingDispersionParameterModel::setDistribution(int row, MonteCarloDistribution distribution)
{
    checkRow(row);
    Row& target = m_rows[static_cast<std::size_t>(row)];
    if (!isDistributionAvailable(distribution, target.parameter))
    {
        return false;
    }
    target.distribution = distribution;
    // fireTableCellUpdated(rowIndex, columnIndex).
    const QModelIndex cell = index(row, kDistributionColumn);
    Q_EMIT dataChanged(cell, cell);
    return true;
}

void LandingDispersionParameterModel::setSpread(int row, double spread)
{
    checkRow(row);
    m_rows[static_cast<std::size_t>(row)].spread = spread;
    const QModelIndex cell                       = index(row, kSpreadColumn);
    Q_EMIT dataChanged(cell, cell);
}

void LandingDispersionParameterModel::setAllFixed()
{
    for (Row& row : m_rows)
    {
        row.spread = 0;
    }
    allRowsChanged();
}

void LandingDispersionParameterModel::setDefaultValues()
{
    for (Row& row : m_rows)
    {
        row.spread       = row.defaultSpread;
        row.distribution = MonteCarloDistribution::NORMAL;
    }
    allRowsChanged();
}

void LandingDispersionParameterModel::loadSettings(const MonteCarloSettings& settings)
{
    for (Row& row : m_rows)
    {
        const UncertaintySpec uncertainty = settings.getUncertainty(row.parameter);
        row.distribution                  = uncertainty.distribution();
        row.spread                        = uncertainty.spread() / row.internalUnitsPerDisplayUnit;
    }
    allRowsChanged();
}

int LandingDispersionParameterModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int LandingDispersionParameterModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant LandingDispersionParameterModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.parent().isValid() || index.row() < 0 ||
        index.row() >= rowCount() || index.column() < 0 || index.column() >= kColumnCount)
    {
        return {};
    }
    const Row& shown = m_rows[static_cast<std::size_t>(index.row())];
    if (role == kParameterRole)
    {
        return static_cast<int>(shown.parameter);
    }
    if (role == Qt::FontRole && index.column() == kGroupColumn)
    {
        // GroupTableRenderer: the table's font, bold.
        QFont font;
        font.setBold(true);
        return font;
    }
    if (role != Qt::DisplayRole && role != Qt::EditRole)
    {
        return {};
    }
    switch (index.column())
    {
        case kGroupColumn:
            return shown.group;
        case kParameterColumn:
            return shown.name;
        case kDistributionColumn:
            return role == Qt::EditRole
                       ? QVariant(static_cast<int>(shown.distribution))
                       : QVariant(MonteCarloLabels::distribution(shown.distribution));
        case kSpreadColumn:
            return role == Qt::EditRole ? QVariant(QtStrings::javaDoubleText(shown.spread))
                                        : QVariant(spreadText(shown.spread));
        case kUnitColumn:
            return shown.unit;
        default:
            break;
    }
    return {};
}

QVariant LandingDispersionParameterModel::headerData(int section, Qt::Orientation orientation,
                                                     int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 ||
        section >= kColumnCount)
    {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    return RowTexts::header(section);
}

Qt::ItemFlags LandingDispersionParameterModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (index.column() == kDistributionColumn || index.column() == kSpreadColumn)
    {
        flags |= Qt::ItemIsEditable;
    }
    return flags;
}

bool LandingDispersionParameterModel::setData(const QModelIndex& index, const QVariant& value,
                                              int role)
{
    if (role != Qt::EditRole || !index.isValid() || index.parent().isValid() || index.row() < 0 ||
        index.row() >= rowCount())
    {
        return false;
    }
    if (index.column() == kDistributionColumn)
    {
        bool                                        isInt        = false;
        const int                                   number       = value.toInt(&isInt);
        const std::optional<MonteCarloDistribution> distribution = distributionOf(number);
        return isInt && distribution.has_value() && setDistribution(index.row(), *distribution);
    }
    if (index.column() == kSpreadColumn)
    {
        std::optional<double> spread;
        if (value.typeId() == QMetaType::QString)
        {
            // JTable's number editor: new Double(text).
            spread = Strings::javaParseDouble(QtStrings::toUtf8(value.toString()));
        }
        else
        {
            bool         isNumber = false;
            const double number   = value.toDouble(&isNumber);
            if (isNumber)
            {
                spread = number;
            }
        }
        if (!spread.has_value())
        {
            return false;
        }
        setSpread(index.row(), *spread);
        return true;
    }
    return false;
}

QString LandingDispersionParameterModel::spreadText(double spread)
{
    static const DecimalFormat kFormat("0.####");
    return QtStrings::fromUtf8(kFormat.format(spread));
}

void LandingDispersionParameterModel::checkRow(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        bug("LandingDispersionParameterModel: no row " + std::to_string(row));
    }
}

void LandingDispersionParameterModel::allRowsChanged()
{
    if (m_rows.empty())
    {
        return;
    }
    Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, kColumnCount - 1));
}

}  // namespace QtRocket::Gui
