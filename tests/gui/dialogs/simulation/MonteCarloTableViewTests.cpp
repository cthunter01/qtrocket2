#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"

#include <algorithm>
#include <optional>
#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QEvent>
#include <QFocusEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QModelIndex>
#include <QStandardItemModel>
#include <QString>
#include <QTableView>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"

// The tables of the Monte Carlo dialogs with a JTable's keys: Enter and Shift+Enter (BasicTableUI's
// selectNextRowCell and selectPreviousRowCell of a table that selects whole rows) and the lead
// column; the dialogs' own tests press the keys, click and type in their tables.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloTableViewTest = Gui::Test::GuiTest;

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

/// The direction MonteCarloTableView gives a press of @p key with @p modifiers.
[[nodiscard]] std::optional<bool> directionOf(int key, Qt::KeyboardModifiers modifiers)
{
    const QKeyEvent event(QEvent::KeyPress, key, modifiers);
    return MonteCarloTableView::nextRowCellDirection(event);
}

TEST_F(MonteCarloTableViewTest, EnterIsTheNextCellAndShiftEnterThePrevious)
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

TEST_F(MonteCarloTableViewTest, TheCellsGoDownEachColumnInTheScreensOrderAndWrap)
{
    KeysTable scene(2);
    // The columns on the screen: 2, 0, 1.
    scene.table.horizontalHeader()->moveSection(2, 0);
    scene.selectAndLead({1}, 1, 2);
    MonteCarloTableView::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0}, 0, 0));
    MonteCarloTableView::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {1}, 1, 0));
    // From the last cell to the first, and back.
    scene.selectAndLead({1}, 1, 1);
    MonteCarloTableView::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0}, 0, 2));
    MonteCarloTableView::selectNextRowCell(scene.table, false, true);
    EXPECT_TRUE(keysTableIs(scene, {1}, 1, 1));
}

TEST_F(MonteCarloTableViewTest, WithoutALeadColumnEnterGoesToTheFirstCellAndShiftEnterToTheLast)
{
    KeysTable scene(3);
    // Java's setRowSelectionInterval(1, 1): the row led, no column.
    scene.selectAndLead({1}, 1, 0);
    MonteCarloTableView::selectNextRowCell(scene.table, true, false);
    EXPECT_TRUE(keysTableIs(scene, {0}, 0, 0));
    scene.selectAndLead({1}, 1, 0);
    MonteCarloTableView::selectNextRowCell(scene.table, false, false);
    EXPECT_TRUE(keysTableIs(scene, {2}, 2, 2));
}

TEST_F(MonteCarloTableViewTest, SeveralSelectedRowsKeepTheirSelectionAndSkipTheOthers)
{
    KeysTable scene(4);
    scene.selectAndLead({0, 2}, 0, 0);
    MonteCarloTableView::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0, 2}, 2, 0));
    MonteCarloTableView::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {0, 2}, 0, 1));
    MonteCarloTableView::selectNextRowCell(scene.table, false, true);
    EXPECT_TRUE(keysTableIs(scene, {0, 2}, 2, 0));
    // One selected row and the lead in another row: the lead goes to the selected row.
    scene.selectAndLead({2}, 0, 1);
    MonteCarloTableView::selectNextRowCell(scene.table, true, true);
    EXPECT_TRUE(keysTableIs(scene, {2}, 2, 1));
}

TEST_F(MonteCarloTableViewTest, AnEmptyTableDoesNothing)
{
    KeysTable scene(0);
    MonteCarloTableView::selectNextRowCell(scene.table, true, false);
    EXPECT_TRUE(keysTableIs(scene, {}, -1, -1));
}

/// A MonteCarloTableView of three rows of the texts "a", "b" and "c" (one column), whole rows
/// selected one at a time.
struct ViewScene
{
    ViewScene() : model(3, 1), view(&model, HeaderToolTipTable::ToolTipProvider())
    {
        model.setData(model.index(0, 0), QStringLiteral("a"));
        model.setData(model.index(1, 0), QStringLiteral("b"));
        model.setData(model.index(2, 0), QStringLiteral("c"));
        view.setSelectionBehavior(QAbstractItemView::SelectRows);
        view.setSelectionMode(QAbstractItemView::SingleSelection);
    }

    /// The row of the view's lead (current index), -1 for none.
    [[nodiscard]] int leadRow() const { return view.currentIndex().row(); }

    QStandardItemModel  model;
    MonteCarloTableView view;
};

TEST_F(MonteCarloTableViewTest, ARowSelectionLeadsNoColumnUntilEnterMoves)
{
    ViewScene scene;
    // Java's setRowSelectionInterval(1, 1): the row current, no lead column.
    scene.view.setRowSelection(1);
    EXPECT_EQ(scene.leadRow(), 1);
    EXPECT_FALSE(scene.view.hasLeadColumn());
    // selectNextRowCell from no lead column: the first cell, which leads a column.
    QTest::keyClick(&scene.view, Qt::Key_Return);
    EXPECT_EQ(scene.leadRow(), 0);
    EXPECT_TRUE(scene.view.hasLeadColumn());
    QTest::keyClick(&scene.view, Qt::Key_Return);
    EXPECT_EQ(scene.leadRow(), 1);
    // A selection of the first row: Enter stays on it, then goes on.
    scene.view.setRowSelection(0);
    QTest::keyClick(&scene.view, Qt::Key_Return);
    EXPECT_EQ(scene.leadRow(), 0);
    QTest::keyClick(&scene.view, Qt::Key_Return);
    EXPECT_EQ(scene.leadRow(), 1);
    // Other modifiers pass the key on; typed text searches nothing.
    QTest::keyClick(&scene.view, Qt::Key_Return, Qt::ControlModifier);
    QTest::keyClick(&scene.view, Qt::Key_C);
    EXPECT_EQ(scene.leadRow(), 1);
}

TEST_F(MonteCarloTableViewTest, TheFocusMakesNoCellCurrent)
{
    ViewScene   scene;
    QFocusEvent focus(QEvent::FocusIn, Qt::TabFocusReason);
    QApplication::sendEvent(&scene.view, &focus);
    EXPECT_EQ(scene.leadRow(), -1);
    QTest::keyClick(&scene.view, Qt::Key_Return, Qt::ShiftModifier);
    EXPECT_EQ(scene.leadRow(), 2);
}

}  // namespace

}  // namespace QtRocket::Gui
