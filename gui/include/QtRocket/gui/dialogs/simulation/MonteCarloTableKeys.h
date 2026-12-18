#pragma once

#include <optional>

class QKeyEvent;
class QTableView;

namespace QtRocket::Gui
{

/// JTable's Enter and Shift+Enter for the tables of OpenRocket's Monte Carlo dialogs (swing
/// gui/simulation/: the setup dialog's parameter table, the results dialog's run table and the
/// metrics panel's table, each a JTable that selects whole rows; MonteCarloTableView uses it):
/// BasicTableUI binds ENTER to selectNextRowCell and shift ENTER to selectPreviousRowCell in the
/// table's own input map, which comes before the root pane's default button, so that Enter in
/// these tables moves to another cell and never presses the dialog's default button ("Run
/// analysis" of the setup dialog, Close of the results dialog).
class MonteCarloTableKeys
{
public:
    MonteCarloTableKeys() = delete;

    /// Whether @p event is JTable's selectNextRowCell key (true: Return or the keypad's Enter
    /// without a modifier, Java's VK_ENTER for both) or its selectPreviousRowCell key (false: the
    /// same with Shift); nullopt for any other key or other modifiers.
    [[nodiscard]] static std::optional<bool> nextRowCellDirection(const QKeyEvent& event);

    /// BasicTableUI's selectNextRowCell (@p forward) or selectPreviousRowCell on @p table, a table
    /// that selects whole rows (Java's row selection without column selection), from its lead
    /// cell (its current index; @p hasLeadColumn false: no lead column, Java's column lead -1, as
    /// after setRowSelectionInterval()) through its columns in their order on the screen:
    /// - with no row selected, or one row whose lead cell is in it (or a lead in no row): the cell
    ///   below the lead in its column (above it), from the last row to the first row of the next
    ///   column (from the first row to the last row of the column before), from the last cell to
    ///   the first (and back), its row then selected alone; without a lead column, the first cell
    ///   (Shift+Enter: the last);
    /// - otherwise (several rows selected, or one row and the lead in another): the lead moves in
    ///   the same way through the rows from the first selected one to the last, skipping those not
    ///   selected, the selection unchanged.
    /// The new lead cell is scrolled into view. An empty table (no row or no column) does nothing.
    static void selectNextRowCell(QTableView& table, bool forward, bool hasLeadColumn);
};

}  // namespace QtRocket::Gui
