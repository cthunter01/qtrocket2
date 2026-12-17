#pragma once

#include <string_view>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

namespace QtRocket::Gui
{

/// The table of the Operator Selector (OpenRocket's OperatorTableModel, swing
/// gui/customexpression/): one row for each entry of CustomExpressionFunctions::
/// availableOperators() (Java's Functions.AVAILABLE_OPERATORS), in its order (the TreeMap's: "%",
/// "*", "+", "-", "/", "^", then "abs()" to "var([:])"), with the columns
/// - "Operator" (customExpression.Operator): the text the selector inserts ("mean([:])");
/// - "Description" (customExpression.Description): the entry's description (description(), the
///   text of its messages.properties key "Operator.<x>", translated when the model is made, as
///   Java's table holds the texts Functions translated when it was loaded).
/// The tool tip of a Description cell is its description wrapped at 60 characters
/// (wrapDescription(): OperatorSelector.java:66-80, whose mouse listener gives the table the
/// wrapped description of the cell under the mouse in column 1, and none elsewhere); an Operator
/// cell has none. The cells are enabled and selectable, never editable. The model does not sort
/// itself: the selector's view sorts it (SelectorRowSorter, Java's row sorter).
///
/// Deviation from OpenRocket: the tool tip is plain text, its lines broken by '\n' where Java's
/// HTML text has "<br>" (and starts each wrapped part with "<html>", which Swing's renderer
/// ignores inside a text): see wrapDescription().
class OperatorTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in Java's order.
    static constexpr int kOperatorColumn    = 0;
    static constexpr int kDescriptionColumn = 1;
    static constexpr int kColumnCount       = 2;

    /// The width the selector wraps a description's tool tip at (OperatorSelector.java:74).
    static constexpr int kToolTipWidth = 60;

    /// The table of the 37 operators.
    explicit OperatorTableModel(QObject* parent = nullptr);
    ~OperatorTableModel() override;
    OperatorTableModel(const OperatorTableModel&)            = delete;
    OperatorTableModel& operator=(const OperatorTableModel&) = delete;
    OperatorTableModel(OperatorTableModel&&)                 = delete;
    OperatorTableModel& operator=(OperatorTableModel&&)      = delete;

    /// The number of operators (Java: Functions.AVAILABLE_OPERATORS.size()), none under a valid
    /// parent.
    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    /// 2, none under a valid parent.
    [[nodiscard]] int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    /// The operator or its description for the display role (Java's getValueAt()), the wrapped
    /// description for the tool tip role of a Description cell; nothing else.
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    /// columnName() for the display role of a horizontal section; nothing for the vertical
    /// header (Java's table has none).
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;
    /// Enabled and selectable, never editable.
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

    /// The header of @p column: "Operator" or "Description".
    /// @throws BugError for a column outside the table
    [[nodiscard]] static QString columnName(int column);

    /// getOperatorAt(@p row): the operator of the model row @p row, the text the selector inserts.
    /// @throws BugError when @p row is not a row of the table (Java: an
    ///         ArrayIndexOutOfBoundsException)
    [[nodiscard]] QString getOperatorAt(int row) const;

    /// The description of the model row @p row.
    /// @throws BugError when @p row is not a row of the table
    [[nodiscard]] QString getDescriptionAt(int row) const;

    /// The description of an operator by its key, CustomExpressionFunctions::Operator::
    /// descriptionKey ("Operator.mean"): the English text of messages.properties ("The
    /// arithmetic mean of a given range") through tr().
    /// @throws BugError for a key that is none of the 37
    [[nodiscard]] static QString description(std::string_view key);

    /// OperatorSelector.wrap(@p text, @p width) (OperatorSelector.java:173-181) as plain text:
    /// @p text trimmed as Java's String.trim() trims (every char up to U+0020 at either end);
    /// as it is when shorter than @p width chars; else, when a line end is among its first
    /// @p width chars, its first line trimmed, a blank line ("\n\n") and the wrap of the rest;
    /// else the text up to the last space, tab or hyphen at or before the char @p width (the
    /// break, which starts the rest), trimmed, a '\n' and the wrap of the rest. Lengths and
    /// positions count UTF-16 chars, as Java's do.
    ///
    /// Deviations from OpenRocket: a line break is '\n' where Java's text has "<br>", and the
    /// text has no "<html>" in front of a wrapped part (Java's starts each wrapped part with
    /// it, a tag Swing's HTML renderer does not show where it repeats inside a text): the tool
    /// tip shows the same lines as plain text. A text without a space, tab or hyphen within its
    /// first @p width + 1 chars, or whose only one is its first char, is broken after its first
    /// @p width chars; Java's throws StringIndexOutOfBoundsException for the first and recurses
    /// without end for the second (the probe expression-builder; no description of the 37 meets
    /// either).
    [[nodiscard]] static QString wrapDescription(const QString& text, int width = kToolTipWidth);

private:
    /// A BugError unless @p row is a row of the table.
    void checkRow(int row) const;

    /// The descriptions, in the order of the rows (translated when the model was made).
    std::vector<QString> m_descriptions;
};

}  // namespace QtRocket::Gui
