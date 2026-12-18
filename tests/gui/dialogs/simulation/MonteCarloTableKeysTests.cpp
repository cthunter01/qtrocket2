#include "QtRocket/gui/dialogs/simulation/MonteCarloTableKeys.h"

#include <algorithm>
#include <optional>
#include <vector>

#include <QAbstractItemView>
#include <QEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QModelIndex>
#include <QStandardItemModel>
#include <QTableView>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// JTable's Enter and Shift+Enter of the Monte Carlo dialogs' tables (BasicTableUI's
// selectNextRowCell and selectPreviousRowCell of a table that selects whole rows); the dialogs'
// own tests press the keys in their tables.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloTableKeysTest = Gui::Test::GuiTest;

/// A table of @p rows x 3 empty cells that selects whole rows, several at a time.
struct KeysTable
{
    explicit KeysTable(int rows) : model(rows, 3)
    {
        table.setModel(&model);
        table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setSelectionMode(QAbstractItemView::ExtendedSelection);
    }

    /// Selects the rows @p rows alone and leads the cell of the row @p row and the model column
    /// @p column.
    void selectAndLead(const std::vector<int>& rows, int row, int column)
    {
        QItemSelectionModel& selection = *table.selectionModel();
        selection.clearSelection();
        for (const int selected : rows)
        {
            selection.select(model.index(selected, 0),
                             QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
        selection.setCurrentIndex(model.index(row, column), QItemSelectionModel::NoUpdate);
    }

    QStandardItemModel model;
    QTableView         table;
};

/// Whether @p scene's table selects exactly the rows @p rows and leads the cell of the row
/// @p row and the model column @p column.
[[nodiscard]] testing::AssertionResult keysTableIs(const KeysTable&        scene,
                                                   const std::vector<int>& rows, int row,
                                                   int column)
{
    std::vector<int> selected;
    for (const QModelIndex& index : scene.table.selectionModel()->selectedRows())
    {
        selected.push_back(index.row());
    }
    std::ranges::sort(selected);
    const QModelIndex lead = scene.table.currentIndex();
    if (selected != rows || lead.row() != row || lead.column() != column)
    {
        return testing::AssertionFailure() << selected.size() << " rows selected, the lead at row "
                                           << lead.row() << ", column " << lead.column();
    }
    return testing::AssertionSuccess();
}

/// The direction MonteCarloTableKeys gives a press of @p key with @p modifiers.
[[nodiscard]] std::optional<bool> directionOf(int key, Qt::KeyboardModifiers modifiers)
{
    const QKeyEvent event(QEvent::KeyPress, key, modifiers);
    return MonteCarloTableKeys::nextRowCellDirection(event);
}

TEST_F(MonteCarloTableKeysTest, EnterIsTheNextCellAndShiftEnterThePrevious)
{
    EXPECT_EQ(directionOf(Qt::Key_Return, Qt::NoModifier), std::optional(true));
    EXPECT_EQ(directionOf(Qt::Key_Enter, Qt::KeypadModifier), std::optional(true));
    EXPECT_EQ(directionOf(Qt::Key_Return, Qt::ShiftModifier), std::optional(false));
    EXPECT_EQ(directionOf(Qt::Key_Enter, Qt::KeypadModifier | Qt::ShiftModifier),
              std::optional(false));
    EXPECT_EQ(directionOf(Qt::Key_Return, Qt::ControlModifier), std::nullopt);
    EXPECT_EQ(directionOf(Qt::Key_Return, Qt::ShiftModifier | Qt::AltModifier), std::nullopt);
    EXPECT_EQ(directionOf(Qt::Key_Down, Qt::NoModifier), std::nullopt);
}

TEST_F(MonteCarloTableKeysTest, TheCellsGoDownEachColumnInTheScreensOrderAndWrap)
{
    KeysTable scene(2);
    // The columns on the screen: 2, 0, 1.
    scene.table.horizontalHeader()->moveSection(2, 0);
    scene.selectAndLead({1}, 1, 2);
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0}, 0, 0));
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {1}, 1, 0));
    // From the last cell to the first, and back.
    scene.selectAndLead({1}, 1, 1);
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0}, 0, 2));
    MonteCarloTableKeys::selectNextRowCell(scene.table, false, true);
    EXPECT_TRUE(keysTableIs(scene, {1}, 1, 1));
}

TEST_F(MonteCarloTableKeysTest, WithoutALeadColumnEnterGoesToTheFirstCellAndShiftEnterToTheLast)
{
    KeysTable scene(3);
    // Java's setRowSelectionInterval(1, 1): the row led, no column.
    scene.selectAndLead({1}, 1, 0);
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, false);
    EXPECT_TRUE(keysTableIs(scene, {0}, 0, 0));
    scene.selectAndLead({1}, 1, 0);
    MonteCarloTableKeys::selectNextRowCell(scene.table, false, false);
    EXPECT_TRUE(keysTableIs(scene, {2}, 2, 2));
}

TEST_F(MonteCarloTableKeysTest, SeveralSelectedRowsKeepTheirSelectionAndSkipTheOthers)
{
    KeysTable scene(4);
    scene.selectAndLead({0, 2}, 0, 0);
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0, 2}, 2, 0));
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0, 2}, 0, 1));
    MonteCarloTableKeys::selectNextRowCell(scene.table, false, true);
    EXPECT_TRUE(keysTableIs(scene, {0, 2}, 2, 0));
    // One selected row and the lead in another row: the lead goes to the selected row.
    scene.selectAndLead({2}, 0, 1);
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {2}, 2, 1));
}

TEST_F(MonteCarloTableKeysTest, AnEmptyTableDoesNothing)
{
    KeysTable scene(0);
    MonteCarloTableKeys::selectNextRowCell(scene.table, true, false);
    EXPECT_TRUE(keysTableIs(scene, {}, -1, -1));
}

}  // namespace

}  // namespace QtRocket::Gui
