#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"

#include <algorithm>
#include <optional>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QFocusEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QModelIndex>
#include <QModelIndexList>
#include <QMouseEvent>
#include <QPointF>
#include <QString>
#include <QTableView>
#include <Qt>

#include "QtRocket/gui/widgets/HeaderToolTipTable.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether the row @p row (of @p rows under @p root) is selected; false outside the table.
[[nodiscard]] bool isSelectedRow(const QItemSelectionModel& selection, const QModelIndex& root,
                                 int rows, int row)
{
    return row >= 0 && row < rows && selection.isRowSelected(row, root);
}

/// The lead cell of BasicTableUI's moveWithinSelectedRange() (its row, and its column in the
/// order on the screen) and the range it moves through, of a table with row selection only: the
/// columns 0 to maxX, the rows minY to maxY.
struct CellWalk
{
    int  row             = -1;
    int  column          = -1;
    int  minY            = 0;
    int  maxY            = -1;
    int  maxX            = -1;
    bool stayInSelection = false;

    /// calcNextPos() down (@p step 1) or up (-1) the columns.
    void step(int step)
    {
        row += step;
        if (row > maxY)
        {
            row    = minY;
            column = column + 1 > maxX ? 0 : column + 1;
        }
        else if (row < minY)
        {
            row    = maxY;
            column = column - 1 < 0 ? maxX : column - 1;
        }
    }
};

/// The walk of selectNextRowCell (@p forward) or selectPreviousRowCell from @p table's lead
/// (@p hasLeadColumn: see MonteCarloTableView::selectNextRowCell()), a table of @p rows and
/// @p columns, both at least 1.
[[nodiscard]] CellWalk startWalk(const QTableView& table, int rows, int columns, bool forward,
                                 bool hasLeadColumn)
{
    const QItemSelectionModel& selection = *table.selectionModel();
    const QModelIndex          root      = table.rootIndex();
    const QModelIndex          lead      = table.currentIndex();
    CellWalk                   walk;
    walk.row = lead.isValid() ? lead.row() : -1;
    walk.column =
        lead.isValid() && hasLeadColumn ? table.horizontalHeader()->visualIndex(lead.column()) : -1;
    walk.maxX = columns - 1;
    // The selected rows, from the first to the last.
    const QModelIndexList selected = selection.selectedRows();
    walk.minY                      = rows;
    for (const QModelIndex& index : selected)
    {
        walk.minY = std::min(walk.minY, index.row());
        walk.maxY = std::max(walk.maxY, index.row());
    }
    // Nothing selected, or one row and the lead in it: through the whole table.
    walk.stayInSelection = !selected.isEmpty() && (selected.size() != 1 ||
                                                   !isSelectedRow(selection, root, rows, walk.row));
    if (!walk.stayInSelection)
    {
        walk.minY = 0;
        walk.maxY = rows - 1;
    }
    // "the algorithm below isn't prepared to deal with -1 lead/anchor".
    if (walk.column == -1)
    {
        walk.column = forward ? 0 : walk.maxX;
        walk.row    = forward ? -1 : walk.maxY + 1;
    }
    // "In cases where the lead is not within the search range, we need to bring it within one
    // cell for the search to work properly."
    walk.row    = std::clamp(walk.row, walk.minY - 1, walk.maxY + 1);
    walk.column = std::clamp(walk.column, -1, walk.maxX + 1);
    return walk;
}

}  // namespace

void MonteCarloTableView::setRowSelection(int row)
{
    selectRow(row);
    m_leadColumnUnset = true;
}

bool MonteCarloTableView::hasLeadColumn() const
{
    return currentIndex().isValid() && !m_leadColumnUnset;
}

void MonteCarloTableView::keyboardSearch(const QString& /*search*/) { }

std::optional<bool> MonteCarloTableView::nextRowCellDirection(const QKeyEvent& event)
{
    if (event.key() != Qt::Key_Return && event.key() != Qt::Key_Enter)
    {
        return std::nullopt;
    }
    const Qt::KeyboardModifiers modifiers = event.modifiers() & ~Qt::KeypadModifier;
    if (modifiers == Qt::NoModifier)
    {
        return true;
    }
    if (modifiers == Qt::ShiftModifier)
    {
        return false;
    }
    return std::nullopt;
}

void MonteCarloTableView::selectNextRowCell(QTableView& table, bool forward, bool hasLeadColumn)
{
    const QAbstractItemModel* const model     = table.model();
    QItemSelectionModel* const      selection = table.selectionModel();
    if (model == nullptr || selection == nullptr)
    {
        return;
    }
    const QModelIndex root    = table.rootIndex();
    const int         rows    = model->rowCount(root);
    const int         columns = model->columnCount(root);
    if (rows <= 0 || columns <= 0)
    {
        // "bail - don't try to move selection on an empty table".
        return;
    }
    CellWalk  walk = startWalk(table, rows, columns, forward, hasLeadColumn);
    const int step = forward ? 1 : -1;
    // The next position, looping until a selected row when staying in the selection.
    walk.step(step);
    while (walk.stayInSelection && !isSelectedRow(*selection, root, rows, walk.row))
    {
        walk.step(step);
    }
    const QModelIndex next =
        model->index(walk.row, table.horizontalHeader()->logicalIndex(walk.column), root);
    // In the selection the lead moves and the selection stays; else table.changeSelection(row,
    // column, false, false): the row alone.
    const QItemSelectionModel::SelectionFlags command =
        walk.stayInSelection ? QItemSelectionModel::SelectionFlags(QItemSelectionModel::NoUpdate)
                             : QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows;
    selection->setCurrentIndex(next, command);
    table.scrollTo(next, QAbstractItemView::EnsureVisible);
}

void MonteCarloTableView::keyPressEvent(QKeyEvent* event)
{
    if (state() != QAbstractItemView::EditingState)
    {
        if (const std::optional<bool> forward = nextRowCellDirection(*event); forward.has_value())
        {
            selectNextRowCell(*this, *forward, hasLeadColumn());
            // The move leads a column, also when it stays in the current cell.
            m_leadColumnUnset = false;
            event->accept();
            return;
        }
    }
    HeaderToolTipTable::keyPressEvent(event);
}

void MonteCarloTableView::focusInEvent(QFocusEvent* event)
{
    const bool hadCurrent = currentIndex().isValid();
    HeaderToolTipTable::focusInEvent(event);
    if (!hadCurrent && currentIndex().isValid())
    {
        selectionModel()->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
    }
}

void MonteCarloTableView::mousePressEvent(QMouseEvent* event)
{
    // A click on a cell leads its row and its column (JTable's changeSelection()).
    if (event->button() == Qt::LeftButton && indexAt(event->position().toPoint()).isValid())
    {
        m_leadColumnUnset = false;
    }
    HeaderToolTipTable::mousePressEvent(event);
}

void MonteCarloTableView::currentChanged(const QModelIndex& current, const QModelIndex& previous)
{
    HeaderToolTipTable::currentChanged(current, previous);
    m_leadColumnUnset = false;
}

}  // namespace QtRocket::Gui
