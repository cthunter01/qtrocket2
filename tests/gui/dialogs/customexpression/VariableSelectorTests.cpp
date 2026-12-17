// The expression builder's Variable Selector (OpenRocket's VariableSelector, which has no JUnit
// test): its walk as the probe expression-builder (tools/openrocket-probes) printed OpenRocket's,
// that a row inserts its symbol, OpenRocket bug 155 and choose().

#include "QtRocket/gui/dialogs/customexpression/VariableSelector.h"

#include <memory>
#include <optional>

#include <QAbstractItemView>
#include <QDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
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
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/customexpression/SelectorRowSorter.h"
#include "QtRocket/gui/dialogs/customexpression/VariableTableModel.h"
#include "dialogs/customexpression/CustomExpressionDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using VariableSelectorTest = Gui::Test::GuiTest;

/// Selects the row of the altitude ("h") in the selector shown and clicks Insert.
void insertAltitude(QWidget& shown)
{
    auto* const selector = qobject_cast<VariableSelector*>(&shown);
    ASSERT_NE(selector, nullptr) << "not the Variable Selector: "
                                 << shown.metaObject()->className();
    EXPECT_EQ(selector->windowModality(), Qt::WindowModal);
    ASSERT_TRUE(Gui::Test::selectSelectorRow(*selector, QStringLiteral("h")));
    selector->insertButton().click();
}

/// Cancel of the selector shown.
void cancelVariables(QWidget& shown)
{
    if (const auto* const selector = qobject_cast<VariableSelector*>(&shown); selector != nullptr)
    {
        selector->cancelButton().click();
    }
}

TEST_F(VariableSelectorTest, TheSelectorIsOpenRockets)
{
    // The probe: title [Variable Selector] modality DOCUMENT_MODAL; columns [Name], [Symbol] and
    // [Units] (preferred widths 157, 33 and 33 of 225: 70 %, 15 % and 15 %); viewport 450x400;
    // insert [Insert Variable] enabled false.
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const VariableSelector                    selector(*document, nullptr);
    EXPECT_EQ(selector.objectName(), QStringLiteral("variableSelector"));
    EXPECT_EQ(selector.windowTitle(), QStringLiteral("Variable Selector"));
    EXPECT_EQ(selector.windowModality(), Qt::WindowModal);

    const QTableView& table = selector.table();
    EXPECT_EQ(table.objectName(), QStringLiteral("table"));
    EXPECT_EQ(table.model(), &selector.rowSorter());
    EXPECT_EQ(selector.tableModel().objectName(), QStringLiteral("tableModel"));
    EXPECT_EQ(table.model()->rowCount(), 73);
    EXPECT_EQ(table.model()->headerData(0, Qt::Horizontal).toString(), QStringLiteral("Name"));
    EXPECT_EQ(table.model()->headerData(1, Qt::Horizontal).toString(), QStringLiteral("Symbol"));
    EXPECT_EQ(table.model()->headerData(2, Qt::Horizontal).toString(), QStringLiteral("Units"));
    EXPECT_EQ(table.columnWidth(0), 315);
    EXPECT_EQ(table.columnWidth(1), 67);
    EXPECT_TRUE(table.horizontalHeader()->stretchLastSection());
    // The columns stay in their places (a deviation: Java's JTableHeader lets them be dragged).
    EXPECT_FALSE(table.horizontalHeader()->sectionsMovable());
    EXPECT_EQ(table.selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_EQ(table.selectionBehavior(), QAbstractItemView::SelectRows);

    EXPECT_EQ(selector.insertButton().text(), QStringLiteral("Insert Variable"));
    EXPECT_FALSE(selector.insertButton().isEnabled());
    EXPECT_EQ(selector.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_EQ(selector.insertedColumn(), VariableTableModel::kSymbolColumn);
}

TEST_F(VariableSelectorTest, ARowInsertsItsSymbol)
{
    // The probe: Enter with the row 1 selected pastes "h" ("2* h ", caret 5).
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    VariableSelector                          selector(*document, nullptr);
    selector.show();
    selector.table().selectionModel()->select(
        selector.table().model()->index(1, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QTest::keyClick(&selector.table(), Qt::Key_Return);
    EXPECT_EQ(selector.insertedText(), QStringLiteral("h"));
    EXPECT_EQ(selector.result(), QDialog::Accepted);
    EXPECT_FALSE(selector.isVisible());
}

TEST_F(VariableSelectorTest, AnExpressionsRowInsertsItsSymbol)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    const VariableSelector                    selector(*document, nullptr);
    selector.table().selectionModel()->select(
        selector.table().model()->index(71, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    EXPECT_EQ(selector.selectedText(), QStringLiteral("qtrProbeEk"));
    selector.insertButton().click();
    EXPECT_EQ(selector.insertedText(), QStringLiteral("qtrProbeEk"));
}

TEST_F(VariableSelectorTest, EnterWithoutASelectedRowInsertsNothing)
{
    // OpenRocket bug 155: the probe's "VAR Enter with selected row -1: IndexOutOfBoundsException
    // Invalid index"; here nothing happens and the selector stays open.
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    VariableSelector                          selector(*document, nullptr);
    selector.show();
    QTest::keyClick(&selector.table(), Qt::Key_Return);
    EXPECT_TRUE(selector.isVisible());
    EXPECT_EQ(selector.insertedText(), std::nullopt);
    selector.cancelButton().click();
    EXPECT_EQ(selector.result(), QDialog::Rejected);
}

TEST_F(VariableSelectorTest, ChooseGivesTheSymbolInserted)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::builderProbeDocument();
    std::optional<QString>                    chosen;
    {
        const Gui::Test::NextModalDialog insert(&insertAltitude);
        chosen = VariableSelector::choose(nullptr, *document);
        EXPECT_TRUE(insert.acted());
    }
    EXPECT_EQ(chosen, QStringLiteral("h"));
    {
        const Gui::Test::NextModalDialog cancel(&cancelVariables);
        EXPECT_EQ(VariableSelector::choose(nullptr, *document), std::nullopt);
    }
}

}  // namespace

}  // namespace QtRocket::Gui
