#include "QtRocket/gui/dialogs/simulation/MonteCarloTableKeys.h"

#include <algorithm>
#include <optional>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QModelIndex>
#include <QTableView>
#include <Qt>

namespace QtRocket::Gui
{

std::optional<bool> MonteCarloTableKeys::nextRowCellDirection(const QKeyEvent& event)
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

void MonteCarloTableKeys::selectNextRowCell(QTableView& table, bool forward, bool hasLeadColumn)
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
    const QHeaderView& header = *table.horizontalHeader();
    const QModelIndex  lead   = table.currentIndex();
    // Java's leads: the rows of the view, the columns in their order on the screen.
    int leadRow    = lead.isValid() ? lead.row() : -1;
    int leadColumn = lead.isValid() && hasLeadColumn ? header.visualIndex(lead.column()) : -1;
    const auto isRowSelected = [selection, &root, rows](int row) {
        return row >= 0 && row < rows && selection->isRowSelected(row, root);
    };

    // moveWithinSelectedRange() of a table with row selection only: the selected rows, from the
    // first to the last.
    const QModelIndexList selected = selection->selectedRows();
    int                   minY     = rows;
    int                   maxY     = -1;
    for (const QModelIndex& index : selected)
    {
        minY = std::min(minY, index.row());
        maxY = std::max(maxY, index.row());
    }
    const int  minX = 0;
    const int  maxX = columns - 1;
    const bool stayInSelection =
        !selected.isEmpty() && !(selected.size() == 1 && isRowSelected(leadRow));
    if (!stayInSelection)
    {
        // Nothing selected, or one row and the lead in it: through the whole table.
        minY = 0;
        maxY = rows - 1;
    }
    // "the algorithm below isn't prepared to deal with -1 lead/anchor".
    if (leadColumn == -1)
    {
        leadColumn = forward ? minX : maxX;
        leadRow    = forward ? -1 : maxY + 1;
    }
    // "In cases where the lead is not within the search range, we need to bring it within one
    // cell for the search to work properly."
    leadRow    = std::clamp(leadRow, minY - 1, maxY + 1);
    leadColumn = std::clamp(leadColumn, minX - 1, maxX + 1);
    // calcNextPos() down (up) the columns, until a selected row when staying in the selection.
    const int step = forward ? 1 : -1;
    do
    {
        leadRow += step;
        if (leadRow > maxY)
        {
            leadRow    = minY;
            leadColumn = leadColumn + 1 > maxX ? minX : leadColumn + 1;
        }
        else if (leadRow < minY)
        {
            leadRow    = maxY;
            leadColumn = leadColumn - 1 < minX ? maxX : leadColumn - 1;
        }
    } while (stayInSelection && !isRowSelected(leadRow));

    const QModelIndex next = model->index(leadRow, header.logicalIndex(leadColumn), root);
    if (stayInSelection)
    {
        // The lead moves, the selection stays.
        selection->setCurrentIndex(next, QItemSelectionModel::NoUpdate);
    }
    else
    {
        // table.changeSelection(leadRow, leadColumn, false, false): the row alone.
        selection->setCurrentIndex(next,
                                   QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
    table.scrollTo(next, QAbstractItemView::EnsureVisible);
}

}  // namespace QtRocket::Gui
