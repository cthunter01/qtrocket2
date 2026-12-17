#include "QtRocket/gui/dialogs/customexpression/VariableTableModel.h"

#include <cstddef>
#include <string>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

VariableTableModel::VariableTableModel(const OpenRocketDocument& document, QObject* parent)
  : QAbstractTableModel(parent), m_types(document.getFlightDataTypes())
{
}

VariableTableModel::~VariableTableModel() = default;

int VariableTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_types.size());
}

int VariableTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant VariableTableModel::data(const QModelIndex& index, int role) const
{
    if (role != Qt::DisplayRole || !index.isValid() || index.parent().isValid() ||
        index.row() < 0 || index.row() >= rowCount() || index.column() < 0 ||
        index.column() >= kColumnCount)
    {
        return {};
    }
    return cellText(index.row(), index.column());
}

QVariant VariableTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 ||
        section >= kColumnCount)
    {
        return {};
    }
    return columnName(section);
}

Qt::ItemFlags VariableTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QString VariableTableModel::columnName(int column)
{
    switch (column)
    {
        case kNameColumn:
            //: customExpression.Name
            return tr("Name");
        case kSymbolColumn:
            //: customExpression.Symbol
            return tr("Symbol");
        case kUnitsColumn:
            //: customExpression.Units
            return tr("Units");
        default:
            bug("VariableTableModel: the column " + std::to_string(column) +
                " is not one of the table's");
    }
}

QString VariableTableModel::cellText(int row, int column) const
{
    const FlightDataType& type = typeAt(row);
    switch (column)
    {
        case kNameColumn:
            return flightDataTypeText(type);
        case kSymbolColumn:
            return QtStrings::fromUtf8(type.getSymbol());
        case kUnitsColumn:
            // Java: getUnitGroup().getSIUnit().toString(), the unit's name.
            return QtStrings::fromUtf8(type.getUnitGroup().getSIUnit().getUnit());
        default:
            bug("VariableTableModel: the column " + std::to_string(column) +
                " is not one of the table's");
    }
}

QString VariableTableModel::getSymbolAt(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        return {};
    }
    return QtStrings::fromUtf8(typeAt(row).getSymbol());
}

const FlightDataType& VariableTableModel::typeAt(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        bug("VariableTableModel: the row " + std::to_string(row) + " is not one of the table's");
    }
    return *m_types.at(static_cast<std::size_t>(row));
}

}  // namespace QtRocket::Gui
