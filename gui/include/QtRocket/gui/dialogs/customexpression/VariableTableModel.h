#pragma once

#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

namespace QtRocket
{
class FlightDataType;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The table of the Variable Selector (OpenRocket's VariableTableModel, swing
/// gui/customexpression/): one row for each flight data type of a document, as
/// OpenRocketDocument::getFlightDataTypes() lists them when the model is made (Java: a copy of
/// doc.getFlightDataTypes() made by the constructor: the built-in types, then the custom
/// expressions' and the simulation extensions' types), with the columns
/// - "Name" (customExpression.Name): the type's name as the GUI shows it (flightDataTypeText());
/// - "Symbol" (customExpression.Symbol): its symbol, the text the selector inserts;
/// - "Units" (customExpression.Units): the SI unit of its unit group (getUnitGroup().getSIUnit()),
///   a zero-width space (U+200B) for a type without a unit, as Java's Unit.NOUNIT is named.
/// The cells are enabled and selectable, never editable. The model does not sort itself: the
/// selector's view sorts it (SelectorRowSorter, Java's row sorter).
///
/// The model holds the types (process-wide objects that are never destroyed, see
/// FlightDataType), not the document: it does not follow later changes of the document, as
/// Java's copy does not. Making it registers the types of the document's custom expressions
/// (getFlightDataTypes()): GUI thread only.
class VariableTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in Java's order.
    static constexpr int kNameColumn   = 0;
    static constexpr int kSymbolColumn = 1;
    static constexpr int kUnitsColumn  = 2;
    static constexpr int kColumnCount  = 3;

    /// The table of the flight data types of @p document now.
    explicit VariableTableModel(const OpenRocketDocument& document, QObject* parent = nullptr);
    ~VariableTableModel() override;
    VariableTableModel(const VariableTableModel&)            = delete;
    VariableTableModel& operator=(const VariableTableModel&) = delete;
    VariableTableModel(VariableTableModel&&)                 = delete;
    VariableTableModel& operator=(VariableTableModel&&)      = delete;

    /// The number of types, none under a valid parent.
    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    /// 3, none under a valid parent.
    [[nodiscard]] int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    /// cellText() for the display role (Java's getValueAt()); nothing else.
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    /// columnName() for the display role of a horizontal section; nothing for the vertical
    /// header (Java's table has none).
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;
    /// Enabled and selectable, never editable.
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

    /// The header of @p column: "Name", "Symbol" or "Units".
    /// @throws BugError for a column outside the table
    [[nodiscard]] static QString columnName(int column);

    /// The text the model row @p row shows in @p column (see the class comment).
    /// @throws BugError when @p row or @p column is outside the table
    [[nodiscard]] QString cellText(int row, int column) const;

    /// getSymbolAt(@p row): the symbol of the model row @p row, the text the selector inserts;
    /// the empty text for a row outside the table (VariableTableModelTest).
    [[nodiscard]] QString getSymbolAt(int row) const;

    /// The type of the model row @p row.
    /// @throws BugError when @p row is not a row of the table
    [[nodiscard]] const FlightDataType& typeAt(int row) const;

    /// The types, in the order of the rows.
    [[nodiscard]] const std::vector<const FlightDataType*>& types() const noexcept
    {
        return m_types;
    }

private:
    std::vector<const FlightDataType*> m_types;
};

}  // namespace QtRocket::Gui
