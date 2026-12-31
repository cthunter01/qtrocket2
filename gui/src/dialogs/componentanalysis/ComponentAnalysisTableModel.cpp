#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

using Table = ComponentAnalysisTableModel::Table;

/// The text of a CP or CNa: empty when the force analysis could not give it (bug 135).
[[nodiscard]] QString optionalText(const std::optional<double>& value, const Unit& unit)
{
    return value.has_value() ? ComponentAnalysisTableModel::numberText(unit.toUnit(*value))
                             : QString();
}

/// "<name> (<unit>)" (Java: the column name with the unit's symbol).
[[nodiscard]] QString withUnit(const QString& name, const Unit& unit)
{
    return name + QStringLiteral(" (") + QtStrings::fromUtf8(unit.getUnit()) + QStringLiteral(")");
}

/// The number of columns of @p table.
[[nodiscard]] int columnCountOf(Table table)
{
    constexpr int kStabilityColumns = 6;
    constexpr int kDragColumns      = 6;
    constexpr int kRollColumns      = 4;
    switch (table)
    {
        case Table::STABILITY:
            return kStabilityColumns;
        case Table::DRAG:
            return kDragColumns;
        case Table::ROLL:
            return kRollColumns;
    }
    return 0;
}

/// The drag table's column of the per-instance CD (Java's "column == 4") and of the total CD
/// ("column == 5").
constexpr int kPerInstanceColumn = 4;
constexpr int kTotalColumn       = 5;

/// The drag table's text of @p cd: the value and its share of the reference CD (Java's
/// DragCellRenderer.formatDouble(): String.format(cdFormatted + "  (%.0f%%)", 100 * cd /
/// totalCD), rounded half up).
[[nodiscard]] QString dragText(double cd, const ComponentAnalysisTables& tables)
{
    return ComponentAnalysisTableModel::numberText(cd) + QStringLiteral("  (") +
           QtStrings::fromUtf8(Strings::formatFixed(tables.dragShare(cd), 0)) +
           QStringLiteral("%)");
}

/// Java's MathUtil.clamp(float, float, float) (MathUtil::clamp() takes doubles).
[[nodiscard]] float clampFloat(float x, float min, float max) noexcept
{
    if (x < min)
    {
        return min;
    }
    if (x > max)
    {
        return max;
    }
    return x;
}

}  // namespace

ComponentAnalysisTableModel::ComponentAnalysisTableModel(Table table, QObject* parent)
  : QAbstractTableModel(parent),
    m_table(table),
    m_massUnit(&unitGroup(UnitGroupId::MASS).getDefaultUnit()),
    m_lengthUnit(&unitGroup(UnitGroupId::LENGTH).getDefaultUnit())
{
    switch (table)
    {
        case Table::STABILITY:
            m_headers = {
                //: ComponentAnalysisGeneralTab.TabStability.Col.Component
                tr("Component"),
                //: ComponentAnalysisGeneralTab.TabStability.Col.EachMass
                withUnit(tr("Instance Mass"), *m_massUnit),
                //: ComponentAnalysisGeneralTab.TabStability.Col.AllMass
                withUnit(tr("Aggregate Mass"), *m_massUnit),
                //: ComponentAnalysisGeneralTab.TabStability.Col.CG
                withUnit(tr("Aggregate CG Location"), *m_lengthUnit),
                //: ComponentAnalysisGeneralTab.TabStability.Col.CP
                withUnit(tr("CP"), *m_lengthUnit),
                //: Not translated in OpenRocket (ComponentAnalysisGeneralPanel.java): the
                //: Stability table's CNa column, CN with the subscript alpha
                tr("<html>C<sub>N<sub>\u03B1</sub></sub>"),
            };
            m_headerToolTips = {
                //: ComponentAnalysisGeneralTab.TabStability.Col.Component.ttip
                tr("The component, motor, stage, or rocket total represented by this row."),
                //: ComponentAnalysisGeneralTab.TabStability.Col.EachMass.ttip
                tr("Launch mass of one component, motor, or assembly instance. Assembly values "
                   "include "
                   "descendants, motors, and propellant."),
                //: ComponentAnalysisGeneralTab.TabStability.Col.AllMass.ttip
                tr("Combined launch mass of all active instances represented by this row. Assembly "
                   "values include descendants, motors, and propellant."),
                //: ComponentAnalysisGeneralTab.TabStability.Col.CG.ttip
                tr("Center of gravity of the aggregate mass, measured along the rocket axis from "
                   "the "
                   "rocket reference point."),
                //: ComponentAnalysisGeneralTab.TabStability.Col.CP.ttip
                tr("Center of pressure of the component or assembly aggregate, measured along the "
                   "rocket axis from the rocket reference point."),
                //: ComponentAnalysisGeneralTab.TabStability.Col.CNa.ttip
                tr("Normal-force coefficient derivative of the component or assembly aggregate."),
            };
            break;
        case Table::DRAG:
            m_headers = {
                //: ComponentAnalysisGeneralTab.dragTableModel.Col.Component
                tr("Component"),
                //: ComponentAnalysisGeneralTab.dragTableModel.Col.Pressure
                tr("<html>Pressure C<sub>D</sub>"),
                //: ComponentAnalysisGeneralTab.dragTableModel.Col.Base
                tr("<html>Base C<sub>D</sub>"),
                //: ComponentAnalysisGeneralTab.dragTableModel.Col.friction
                tr("<html>Friction C<sub>D</sub>"),
                //: ComponentAnalysisGeneralTab.dragTableModel.Col.perInstance
                tr("<html>Per instance C<sub>D</sub>"),
                //: ComponentAnalysisGeneralTab.dragTableModel.Col.total
                tr("<html>Total C<sub>D</sub>"),
            };
            break;
        case Table::ROLL:
            m_headers = {
                //: ComponentAnalysisGeneralTab.rollTableModel.Col.component
                tr("Component"),
                //: ComponentAnalysisGeneralTab.rollTableModel.Col.rollforc
                tr("Roll forcing coefficient"),
                //: ComponentAnalysisGeneralTab.rollTableModel.Col.rolldamp
                tr("Roll damping coefficient"),
                //: ComponentAnalysisGeneralTab.rollTableModel.Col.total
                tr("<html>Total C<sub>l</sub>"),
            };
            break;
    }
}

ComponentAnalysisTableModel::~ComponentAnalysisTableModel() = default;

QString ComponentAnalysisTableModel::numberText(double value)
{
    static const DecimalFormat kFormat("0.###");
    return QtStrings::fromUtf8(kFormat.format(value));
}

std::optional<QColor> ComponentAnalysisTableModel::dragHeatColor(double cd)
{
    // DragCellRenderer, in float as Java computes it: r = (float) (cd / 1.5).
    constexpr double kHotCd = 1.5;
    const double     ratio  = cd / kHotCd;
    if (!(std::abs(ratio) <= static_cast<double>(std::numeric_limits<float>::max())))
    {
        // Not finite, or no finite float (Java's infinity).
        return std::nullopt;
    }
    constexpr float kMaxHue    = 0.3333F;
    constexpr float kHotSat    = 0.8F;
    constexpr float kColdSat   = 0.1F;
    const auto      r          = static_cast<float>(ratio);
    const float     hue        = clampFloat(kMaxHue * (1 - (2.0F * r)), 0.0F, kMaxHue);
    const float     saturation = clampFloat((kHotSat * r) + (kColdSat * (1 - r)), 0.0F, 1.0F);
    if (!std::isfinite(hue) || !std::isfinite(saturation))
    {
        return std::nullopt;
    }
    return QColor::fromHsvF(hue, saturation, 1.0F);
}

std::vector<ComponentAnalysisTableModel::Row> ComponentAnalysisTableModel::stabilityRowsOf(
    const ComponentAnalysisTables& tables) const
{
    std::vector<Row> rows;
    rows.reserve(tables.stabilityRows().size());
    for (const ComponentAnalysisTables::StabilityRow& source : tables.stabilityRows())
    {
        Row row;
        row.component = source.component;
        row.texts     = {numberText(m_massUnit->toUnit(source.eachMass)),
                         numberText(m_massUnit->toUnit(source.aggregateMass)),
                         numberText(m_lengthUnit->toUnit(source.cg)),
                         optionalText(source.cp, *m_lengthUnit),
                         // NOUNIT.toUnit(cna)
                         source.cna.has_value() ? numberText(*source.cna) : QString()};
        row.heat.resize(static_cast<std::size_t>(row.texts.size()));
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<ComponentAnalysisTableModel::Row> ComponentAnalysisTableModel::dragRowsOf(
    const ComponentAnalysisTables& tables)
{
    std::vector<Row> rows;
    rows.reserve(tables.dragRows().size());
    for (const ComponentAnalysisTables::DragRow& source : tables.dragRows())
    {
        Row row;
        row.component = source.component;
        // The per-instance CD shows its value alone, and nothing on the first row (striped).
        const QString perInstance = rows.empty() ? QString() : numberText(source.perInstanceCD);
        row.texts = {dragText(source.pressureCD, tables), dragText(source.baseCD, tables),
                     dragText(source.frictionCD, tables), perInstance,
                     dragText(source.totalCD, tables)};
        row.heat  = {dragHeatColor(source.pressureCD), dragHeatColor(source.baseCD),
                     dragHeatColor(source.frictionCD),
                     rows.empty() ? std::nullopt : dragHeatColor(source.perInstanceCD),
                     dragHeatColor(source.totalCD)};
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<ComponentAnalysisTableModel::Row> ComponentAnalysisTableModel::rollRowsOf(
    const ComponentAnalysisTables& tables)
{
    std::vector<Row> rows;
    rows.reserve(tables.rollRows().size());
    for (const ComponentAnalysisTables::RollRow& source : tables.rollRows())
    {
        Row row;
        row.component = source.component;
        row.texts     = {numberText(source.rollForcing), numberText(source.rollDamping),
                         numberText(source.totalRoll)};
        row.heat.resize(static_cast<std::size_t>(row.texts.size()));
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<ComponentAnalysisTableModel::Row> ComponentAnalysisTableModel::rowsOf(
    const ComponentAnalysisTables& tables) const
{
    switch (m_table)
    {
        case Table::STABILITY:
            return stabilityRowsOf(tables);
        case Table::DRAG:
            return dragRowsOf(tables);
        case Table::ROLL:
            return rollRowsOf(tables);
    }
    return {};
}

void ComponentAnalysisTableModel::setTables(const ComponentAnalysisTables& tables)
{
    std::vector<Row> rows     = rowsOf(tables);
    const int        oldCount = static_cast<int>(m_rows.size());
    const int        newCount = static_cast<int>(rows.size());
    const int        kept     = std::min(oldCount, newCount);

    // The rows both have first (changed in place: the panel clears the views' selection) ...
    for (int row = 0; row < kept; ++row)
    {
        m_rows[static_cast<std::size_t>(row)] = rows[static_cast<std::size_t>(row)];
    }
    if (kept > 0)
    {
        Q_EMIT dataChanged(index(0, 0), index(kept - 1, columnCount() - 1));
    }
    // ... then the rest, at the end.
    if (newCount < oldCount)
    {
        beginRemoveRows(QModelIndex(), newCount, oldCount - 1);
        m_rows.resize(static_cast<std::size_t>(newCount));
        endRemoveRows();
    }
    else if (newCount > oldCount)
    {
        beginInsertRows(QModelIndex(), oldCount, newCount - 1);
        for (auto row = static_cast<std::size_t>(oldCount); row < rows.size(); ++row)
        {
            m_rows.push_back(std::move(rows[row]));
        }
        endInsertRows();
    }
}

std::optional<Uuid> ComponentAnalysisTableModel::componentIdAt(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        return std::nullopt;
    }
    return m_rows[static_cast<std::size_t>(row)].component.componentId;
}

int ComponentAnalysisTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int ComponentAnalysisTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : columnCountOf(m_table);
}

QString ComponentAnalysisTableModel::componentCellToolTip(const QVariant& value, int column)
{
    return column == 0 && value.isValid() ? value.toString() : QString();
}

QString ComponentAnalysisTableModel::componentText(const Row& row)
{
    if (row.component.isRocket())
    {
        //: ComponentAnalysisGeneralTab.TOTAL
        return tr("Total (Rocket)");
    }
    return QtStrings::fromUtf8(row.component.name);
}

QVariant ComponentAnalysisTableModel::componentData(const Row& row, int role)
{
    switch (role)
    {
        case Qt::DisplayRole:
            return componentText(row);
        case Qt::ToolTipRole:
        {
            const QString tip = componentCellToolTip(componentText(row), 0);
            return tip.isNull() ? QVariant() : QVariant(QtStrings::plainToolTip(tip));
        }
        case Qt::DecorationRole:
            // ComponentIcons.getSmallIcon(component): a mass component's type's; none for the
            // rocket (no icon of its kind) and a motor (no component).
            if (row.component.massComponentType.has_value())
            {
                return ComponentIcons::smallMassTypeIcon(*row.component.massComponentType);
            }
            if (row.component.kind.has_value() && !row.component.isRocket())
            {
                return ComponentIcons::smallIcon(*row.component.kind);
            }
            return {};
        case kHierarchyDepthRole:
            return row.component.hierarchyDepth;
        default:
            return {};
    }
}

bool ComponentAnalysisTableModel::isBold(int row, int column) const
{
    switch (m_table)
    {
        case Table::STABILITY:
            // StabilityCellRenderer: the first row.
            return row == 0;
        case Table::DRAG:
            // DragCellRenderer: the rocket's row and the total CD.
            return m_rows[static_cast<std::size_t>(row)].component.isRocket() ||
                   column == kTotalColumn;
        case Table::ROLL:
            return false;
    }
    return false;
}

QVariant ComponentAnalysisTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= rowCount() || index.column() >= columnCount())
    {
        return {};
    }
    const Row& row = m_rows[static_cast<std::size_t>(index.row())];
    if (role == kComponentIdRole)
    {
        return row.component.componentId.has_value()
                   ? QtStrings::fromUtf8(row.component.componentId->toString())
                   : QString();
    }
    if (role == Qt::FontRole)
    {
        if (!isBold(index.row(), index.column()))
        {
            return {};
        }
        QFont bold;
        bold.setBold(true);
        return bold;
    }
    if (index.column() == 0)
    {
        return componentData(row, role);
    }
    const int  column = index.column() - 1;
    const auto place  = static_cast<std::size_t>(column);
    switch (role)
    {
        case Qt::DisplayRole:
            return row.texts.at(column);
        case Qt::BackgroundRole:
            if (const std::optional<QColor>& heat = row.heat.at(place); heat.has_value())
            {
                return *heat;
            }
            return {};
        case Qt::ForegroundRole:
            // Java's heat map draws its text in black.
            if (row.heat.at(place).has_value())
            {
                return QColor(Qt::black);
            }
            return {};
        case kStripedRole:
            return m_table == Table::DRAG && index.row() == 0 &&
                   index.column() == kPerInstanceColumn;
        default:
            return {};
    }
}

QVariant ComponentAnalysisTableModel::headerData(int section, Qt::Orientation orientation,
                                                 int role) const
{
    if (orientation != Qt::Horizontal || section < 0 || section >= columnCount())
    {
        return {};
    }
    switch (role)
    {
        case Qt::DisplayRole:
            return m_headers.at(section);
        case Qt::ToolTipRole:
            // Only the Stability table's header shows tool tips (Java's ColumnTable).
            if (section < m_headerToolTips.size())
            {
                return m_headerToolTips.at(section);
            }
            return {};
        default:
            return {};
    }
}

}  // namespace QtRocket::Gui
