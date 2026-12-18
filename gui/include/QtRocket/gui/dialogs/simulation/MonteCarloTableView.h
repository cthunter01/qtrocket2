#pragma once

#include <optional>

#include <QObject>
#include <QString>

#include "QtRocket/gui/widgets/HeaderToolTipTable.h"

class QFocusEvent;
class QKeyEvent;
class QModelIndex;
class QMouseEvent;
class QTableView;

namespace QtRocket::Gui
{

/// A table of OpenRocket's Monte Carlo dialogs (swing gui/simulation/: the setup dialog's
/// parameter table, a plain JTable, without header tool tips; the results dialog's run table and
/// the metrics panel's table, HeaderToolTipTables), each a JTable that selects whole rows: a
/// HeaderToolTipTable (a JTable's header: its columns dragged into another order and resized, the
/// provider's tool tips, none from an empty provider) with the keys of a JTable:
/// - Enter and Shift+Enter (the keypad's too; nextRowCellDirection()) move to the next and the
///   previous cell (selectNextRowCell(): BasicTableUI's selectNextRowCell and
///   selectPreviousRowCell, bound in the table's own input map, which comes before the root pane's
///   default button) and are taken there, so that they never press the dialog's default button
///   ("Run analysis" of the setup dialog, Close of the results dialog); with other modifiers they
///   pass on; while a cell editor is open they are the editor's (an editor's Enter commits it, and
///   Java's text field editor takes the key as well);
/// - no type-ahead (keyboardSearch() does nothing): a key typed in a JTable only starts editing a
///   cell that can be edited (Qt's AnyKeyPressed edit trigger, where the table has it);
/// - the lead column (Java's column selection model's lead) is unset while there is no current
///   index (Qt's focus makes the first cell current when there is none: undone, as a JTable's
///   focus moves no lead) and after setRowSelection() (Java's setRowSelectionInterval(row, row),
///   which leads the rows only) until the current index changes, a cell is clicked or Enter moves;
///   Enter then goes to the first cell (selectNextRowCell from no lead column) and Shift+Enter to
///   the last.
class MonteCarloTableView final : public HeaderToolTipTable
{
    Q_OBJECT

public:
    /// A table of @p model (which may be null; it must outlive the table) whose header's tool tips
    /// @p provider gives (an empty provider gives none).
    using HeaderToolTipTable::HeaderToolTipTable;

    /// Java's setRowSelectionInterval(row, row): @p row selected alone and current (Qt's
    /// selectRow()), the lead column unset (see the class comment).
    void setRowSelection(int row);

    /// Whether the table has a lead column: a current index, and no setRowSelection() since the
    /// current index last changed, a cell was clicked or Enter moved.
    [[nodiscard]] bool hasLeadColumn() const;

    /// No type-ahead (see the class comment).
    void keyboardSearch(const QString& search) override;

    /// Whether @p event is JTable's selectNextRowCell key (true: Return or the keypad's Enter
    /// without a modifier, Java's VK_ENTER for both) or its selectPreviousRowCell key (false: the
    /// same with Shift); nullopt for any other key or other modifiers.
    [[nodiscard]] static std::optional<bool> nextRowCellDirection(const QKeyEvent& event);

    /// BasicTableUI's selectNextRowCell (@p forward) or selectPreviousRowCell on @p table, a table
    /// that selects whole rows (Java's row selection without column selection), from its lead
    /// cell (its current index; @p hasLeadColumn false: no lead column, Java's column lead -1, as
    /// after setRowSelectionInterval()) through its columns in their order on the screen:
    /// - with no row selected, or one row whose lead cell is in it: the cell below the lead in its
    ///   column (above it), from the last row to the first row of the next column (from the first
    ///   row to the last row of the column before), from the last cell to the first (and back),
    ///   its row then selected alone; without a lead column, the first cell (Shift+Enter: the
    ///   last);
    /// - otherwise (several rows selected, or one row and the lead in another or none): the lead
    ///   moves in the same way through the rows from the first selected one to the last, skipping
    ///   those not selected, the selection unchanged.
    /// The new lead cell is scrolled into view. An empty table (no row or no column) does nothing.
    static void selectNextRowCell(QTableView& table, bool forward, bool hasLeadColumn);

protected:
    /// Enter and Shift+Enter (see the class comment); the other keys as Qt's.
    void keyPressEvent(QKeyEvent* event) override;
    /// Qt's, without the first cell made current (see the class comment).
    void focusInEvent(QFocusEvent* event) override;
    /// Qt's; a click on a cell leads its column.
    void mousePressEvent(QMouseEvent* event) override;
    /// Qt's; the lead column follows the current index.
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override;

private:
    bool m_leadColumnUnset = false;
};

}  // namespace QtRocket::Gui
