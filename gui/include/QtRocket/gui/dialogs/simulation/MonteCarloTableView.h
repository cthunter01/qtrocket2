#pragma once

#include <optional>

#include <QAbstractItemView>
#include <QFocusEvent>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QModelIndex>
#include <QMouseEvent>
#include <QString>
#include <Qt>

#include "QtRocket/gui/dialogs/simulation/MonteCarloTableKeys.h"

namespace QtRocket::Gui
{

/// A table of OpenRocket's Monte Carlo dialogs (the setup dialog's parameter table over a
/// QTableView, the results dialog's run table and the metrics panel's table over a
/// HeaderToolTipTable: @p Table) with the keys of their JTables:
/// - Enter and Shift+Enter (the keypad's too) move to the next and the previous cell
///   (MonteCarloTableKeys::selectNextRowCell()) and are taken there, so that they never press the
///   dialog's default button (a JTable's ENTER binding comes before the root pane's); with other
///   modifiers they pass on; while a cell editor is open they are the editor's (Qt's way: an
///   editor's Enter commits it, and Java's text field editor takes the key as well);
/// - no type-ahead (keyboardSearch() does nothing): a key typed in a JTable only starts editing
///   a cell that can be edited (Qt's AnyKeyPressed edit trigger, where the table has it);
/// - the lead column (Java's column selection model's lead) is unset while there is no current
///   index (Qt's focus makes the first cell current when there is none: undone, as a JTable's
///   focus moves no lead) and after setRowSelection() (Java's setRowSelectionInterval(row, row),
///   which leads the rows only) until the current index changes, a cell is clicked or Enter moves;
///   Enter then goes to the first cell (selectNextRowCell from no lead column) and Shift+Enter to
///   the last.
template <class Table>
class MonteCarloTableView final : public Table
{
public:
    using Table::Table;

    /// Java's setRowSelectionInterval(row, row): @p row selected alone and current (Qt's
    /// selectRow()), the lead column unset (see the class comment).
    void setRowSelection(int row)
    {
        this->selectRow(row);
        m_leadColumnUnset = true;
    }

    /// Whether the table has a lead column: a current index, and no setRowSelection() since it
    /// last changed or a cell was clicked.
    [[nodiscard]] bool hasLeadColumn() const
    {
        return this->currentIndex().isValid() && !m_leadColumnUnset;
    }

    /// No type-ahead (see the class comment).
    void keyboardSearch(const QString& /*search*/) override { }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if (this->state() != QAbstractItemView::EditingState)
        {
            if (const std::optional<bool> forward =
                    MonteCarloTableKeys::nextRowCellDirection(*event);
                forward.has_value())
            {
                MonteCarloTableKeys::selectNextRowCell(*this, *forward, hasLeadColumn());
                // The move leads a column, also when it stays in the current cell.
                m_leadColumnUnset = false;
                event->accept();
                return;
            }
        }
        Table::keyPressEvent(event);
    }

    void focusInEvent(QFocusEvent* event) override
    {
        const bool hadCurrent = this->currentIndex().isValid();
        Table::focusInEvent(event);
        if (!hadCurrent && this->currentIndex().isValid())
        {
            this->selectionModel()->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        // A click on a cell leads its row and its column (JTable's changeSelection()).
        if (event->button() == Qt::LeftButton &&
            this->indexAt(event->position().toPoint()).isValid())
        {
            m_leadColumnUnset = false;
        }
        Table::mousePressEvent(event);
    }

    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override
    {
        Table::currentChanged(current, previous);
        m_leadColumnUnset = false;
    }

private:
    bool m_leadColumnUnset = false;
};

}  // namespace QtRocket::Gui
