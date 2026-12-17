// The expression builder's Operator Selector (OpenRocket's OperatorSelector, which has no JUnit
// test): its walk as the probe expression-builder (tools/openrocket-probes) printed OpenRocket's,
// what inserts a row (Insert, the Enter key, a double click), OpenRocket bug 155, Cancel and
// Escape, and choose().

#include "QtRocket/gui/dialogs/customexpression/OperatorSelector.h"

#include <optional>

#include <QAbstractItemView>
#include <QDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QTableView>
#include <QTest>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/customexpression/OperatorTableModel.h"
#include "QtRocket/gui/dialogs/customexpression/SelectorRowSorter.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"
#include "tree/TreeViewMouse.h"

namespace QtRocket::Gui
{

namespace
{

using OperatorSelectorTest = Gui::Test::GuiTest;

/// Selects the row of "mean([:])" in the selector shown and clicks Insert.
void insertMean(QWidget& shown)
{
    auto* const selector = qobject_cast<OperatorSelector*>(&shown);
    ASSERT_NE(selector, nullptr) << "not the Operator Selector: "
                                 << shown.metaObject()->className();
    EXPECT_EQ(selector->windowModality(), Qt::WindowModal);
    ASSERT_TRUE(Gui::Test::selectSelectorRow(*selector, QStringLiteral("mean([:])")));
    selector->insertButton().click();
}

/// Cancel of the selector shown.
void cancelSelector(QWidget& shown)
{
    if (const auto* const selector = qobject_cast<OperatorSelector*>(&shown); selector != nullptr)
    {
        selector->cancelButton().click();
    }
}

/// Escape in the selector shown.
void escapeSelector(QWidget& shown)
{
    QTest::keyClick(&shown, Qt::Key_Escape);
}

TEST_F(OperatorSelectorTest, TheSelectorIsOpenRockets)
{
    // The probe: title [Operator Selector] modality DOCUMENT_MODAL; columns [Operator] and
    // [Description] (preferred widths 15 and 135 of 150: 10 % and 90 %); viewport 450x400;
    // insert [Insert Operator] enabled false.
    const OperatorSelector selector(nullptr);
    EXPECT_EQ(selector.objectName(), QStringLiteral("operatorSelector"));
    EXPECT_EQ(selector.windowTitle(), QStringLiteral("Operator Selector"));
    EXPECT_EQ(selector.windowModality(), Qt::WindowModal);

    const QTableView& table = selector.table();
    EXPECT_EQ(table.objectName(), QStringLiteral("table"));
    EXPECT_EQ(table.model(), &selector.rowSorter());
    EXPECT_EQ(selector.tableModel().objectName(), QStringLiteral("tableModel"));
    EXPECT_EQ(table.model()->rowCount(), 37);
    EXPECT_EQ(table.model()->headerData(0, Qt::Horizontal).toString(), QStringLiteral("Operator"));
    EXPECT_EQ(table.model()->headerData(1, Qt::Horizontal).toString(),
              QStringLiteral("Description"));
    EXPECT_EQ(table.columnWidth(0), 45);
    EXPECT_TRUE(table.horizontalHeader()->stretchLastSection());
    // The columns stay in their places (a deviation: Java's JTableHeader lets them be dragged).
    EXPECT_FALSE(table.horizontalHeader()->sectionsMovable());
    EXPECT_GE(table.sizeHint().width(), OperatorSelector::kViewportWidth);
    EXPECT_GE(table.sizeHint().height(), OperatorSelector::kViewportHeight);
    EXPECT_EQ(table.selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_EQ(table.selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(table.editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_FALSE(table.isSortingEnabled());
    EXPECT_FALSE(table.selectionModel()->hasSelection());

    EXPECT_EQ(selector.insertButton().objectName(), QStringLiteral("insertButton"));
    EXPECT_EQ(selector.insertButton().text(), QStringLiteral("Insert Operator"));
    EXPECT_FALSE(selector.insertButton().isEnabled());
    EXPECT_FALSE(selector.insertButton().autoDefault());
    EXPECT_EQ(selector.cancelButton().objectName(), QStringLiteral("cancelButton"));
    EXPECT_EQ(selector.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_TRUE(selector.cancelButton().isEnabled());
    EXPECT_FALSE(selector.cancelButton().autoDefault());
    EXPECT_EQ(selector.insertedColumn(), OperatorTableModel::kOperatorColumn);
    EXPECT_EQ(selector.insertedText(), std::nullopt);
}

TEST_F(OperatorSelectorTest, TheDescriptionsShowTheirToolTips)
{
    const OperatorSelector selector(nullptr);
    const QModelIndex      lclip = selector.table().model()->index(18, 1);
    EXPECT_EQ(lclip.data(Qt::ToolTipRole).toString(),
              QStringLiteral("Clips a value (1st parameter) to be no less than a given\nvalue "
                             "(2nd parameter)"));
    EXPECT_FALSE(selector.table().model()->index(18, 0).data(Qt::ToolTipRole).isValid());
}

TEST_F(OperatorSelectorTest, InsertIsEnabledWhileOneRowIsSelected)
{
    const OperatorSelector selector(nullptr);
    ASSERT_TRUE(Gui::Test::selectSelectorRow(selector, QStringLiteral("*")));
    EXPECT_TRUE(selector.insertButton().isEnabled());
    EXPECT_EQ(selector.selectedText(), QStringLiteral("*"));
    selector.table().selectionModel()->clearSelection();
    EXPECT_FALSE(selector.insertButton().isEnabled());
    EXPECT_EQ(selector.selectedText(), std::nullopt);
}

TEST_F(OperatorSelectorTest, EnterWithoutASelectedRowInsertsNothing)
{
    // OpenRocket bug 155: Java's Enter reads the selected row -1 (the probe: "OP Enter with
    // selected row -1: IndexOutOfBoundsException Invalid index"), which ends in the internal error
    // dialog. Here nothing happens, and the selector stays open (an error report would fail the
    // test).
    OperatorSelector selector(nullptr);
    selector.show();
    QTest::keyClick(&selector.table(), Qt::Key_Return);
    QTest::keyClick(&selector.table(), Qt::Key_Enter, Qt::KeypadModifier);
    EXPECT_TRUE(selector.isVisible());
    EXPECT_EQ(selector.insertedText(), std::nullopt);
    EXPECT_FALSE(selector.insertSelectedRow());
    EXPECT_TRUE(selector.isVisible());
    selector.cancelButton().click();
    EXPECT_FALSE(selector.isVisible());
    EXPECT_EQ(selector.result(), QDialog::Rejected);
}

TEST_F(OperatorSelectorTest, EnterInsertsTheSelectedRow)
{
    // The probe: Enter with the row 1 selected pastes "*" ("h * ", caret 4).
    OperatorSelector selector(nullptr);
    selector.show();
    selector.table().selectionModel()->select(
        selector.table().model()->index(1, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QTest::keyClick(&selector.table(), Qt::Key_Return);
    EXPECT_FALSE(selector.isVisible());
    EXPECT_EQ(selector.result(), QDialog::Accepted);
    EXPECT_EQ(selector.insertedText(), QStringLiteral("*"));
}

TEST_F(OperatorSelectorTest, ASortedTableInsertsTheRowShown)
{
    // Java's selectOperator() reads the view row (JTable.getValueAt()): sorted by the
    // descriptions, the first row is "abs()".
    const OperatorSelector selector(nullptr);
    selector.rowSorter().toggleSortOrder(OperatorTableModel::kDescriptionColumn);
    selector.table().selectionModel()->select(
        selector.table().model()->index(0, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    selector.insertButton().click();
    EXPECT_EQ(selector.insertedText(), QStringLiteral("abs()"));
    EXPECT_EQ(selector.result(), QDialog::Accepted);
}

TEST_F(OperatorSelectorTest, ADoubleClickOnARowInsertsIt)
{
    OperatorSelector selector(nullptr);
    selector.show();
    const QTableView& table = selector.table();
    const QModelIndex cbrt  = table.model()->index(11, 1);
    Gui::Test::doubleClickAt(*table.viewport(), table.visualRect(cbrt).center());
    EXPECT_EQ(selector.insertedText(), QStringLiteral("cbrt()"));
    EXPECT_EQ(selector.result(), QDialog::Accepted);
    EXPECT_FALSE(selector.isVisible());
}

TEST_F(OperatorSelectorTest, AClickOnAHeaderSortsTheRows)
{
    OperatorSelector selector(nullptr);
    selector.show();
    const QHeaderView& header = *selector.table().horizontalHeader();
    const int middle = header.sectionViewportPosition(OperatorTableModel::kDescriptionColumn) +
                       (header.sectionSize(OperatorTableModel::kDescriptionColumn) / 2);
    QTest::mouseClick(header.viewport(), Qt::LeftButton, {}, QPoint(middle, header.height() / 2));
    EXPECT_EQ(header.sortIndicatorSection(), OperatorTableModel::kDescriptionColumn);
    EXPECT_EQ(selector.table().model()->index(0, 0).data().toString(), QStringLiteral("abs()"));
    selector.cancelButton().click();
}

TEST_F(OperatorSelectorTest, ChooseGivesTheOperatorInserted)
{
    std::optional<QString> chosen;
    {
        const Gui::Test::NextModalDialog insert(&insertMean);
        chosen = OperatorSelector::choose(nullptr);
        EXPECT_TRUE(insert.acted());
    }
    EXPECT_EQ(chosen, QStringLiteral("mean([:])"));
}

TEST_F(OperatorSelectorTest, CancelAndEscapeInsertNothing)
{
    {
        const Gui::Test::NextModalDialog cancel(&cancelSelector);
        EXPECT_EQ(OperatorSelector::choose(nullptr), std::nullopt);
    }
    {
        const Gui::Test::NextModalDialog escape(&escapeSelector);
        EXPECT_EQ(OperatorSelector::choose(nullptr), std::nullopt);
    }
}

}  // namespace

}  // namespace QtRocket::Gui
