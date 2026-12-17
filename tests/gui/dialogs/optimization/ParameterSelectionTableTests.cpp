// ParameterSelectionTable: the Rocket optimization dialog's table of the parameters to optimize
// (GeneralOptimizationDialog's selectedModifierTable): its look, the Minimum and Maximum cells
// edited in a spin box of the modifier's unit (Java's DoubleCellEditor; the shared
// DoubleCellDelegate), Escape, commitEdit() and the selected rows' modifiers.

#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTable.h"

#include <memory>
#include <string>
#include <vector>

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QStandardItemModel>
#include <QString>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/widgets/DoubleCellDelegate.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "rocket/TestRockets.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Model     = ParameterSelectionTableModel;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// TestRockets' Estes Alpha III with the nose cone's length and the fin set's height chosen, in
/// the table's view.
class ParameterSelectionTableTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        Gui::Test::GuiTest::SetUp();
        const Modifiers modifiers = DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
        m_chosen = {Gui::Test::optimizationModifierOf(modifiers, *m_estes.nose, "Length"),
                    Gui::Test::optimizationModifierOf(modifiers, *m_estes.fins, "Height")};
        ASSERT_TRUE(m_model.addModifiers(m_chosen));
        ASSERT_EQ(m_model.rowCount(), 2);
        m_view = std::make_unique<ParameterSelectionTable>(m_model);
    }

    void TearDown() override
    {
        m_view = nullptr;
        Gui::Test::GuiTest::TearDown();
    }

    /// Shows the view active (the editors take the focus).
    [[nodiscard]] bool show()
    {
        m_view->resize(480, 200);
        return Gui::Test::showActive(*m_view);
    }

    /// Opens the editor of the cell at @p row and @p column: the spin box it shows.
    [[nodiscard]] UnitSpinBox* openEditor(int row, int column)
    {
        const QModelIndex index = m_model.index(row, column);
        m_view->setCurrentIndex(index);
        m_view->edit(index);
        QCoreApplication::processEvents();
        return qobject_cast<UnitSpinBox*>(m_view->indexWidget(index));
    }

    QtRocket::Test::TestEstesAlphaIII        m_estes;
    Simulation                               m_simulation{*m_estes.rocket};
    Modifiers                                m_chosen;
    Model                                    m_model{[this] { return &m_simulation; }};
    std::unique_ptr<ParameterSelectionTable> m_view;
};

}  // namespace

TEST_F(ParameterSelectionTableTest, IsJavasSelectedModifierTable)
{
    EXPECT_EQ(m_view->objectName(), QStringLiteral("selectedModifierTable"));
    EXPECT_EQ(&m_view->parameterModel(), &m_model);
    EXPECT_EQ(m_view->model(), &m_model);
    EXPECT_NE(qobject_cast<DoubleCellDelegate*>(m_view->itemDelegate()), nullptr);
    EXPECT_EQ(m_view->selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(m_view->selectionMode(), QAbstractItemView::ExtendedSelection);
    EXPECT_EQ(m_view->editTriggers(), QAbstractItemView::DoubleClicked |
                                          QAbstractItemView::EditKeyPressed |
                                          QAbstractItemView::AnyKeyPressed);
    EXPECT_TRUE(m_view->verticalHeader()->isHidden());
    EXPECT_EQ(m_view->horizontalHeader()->sectionResizeMode(Model::kParameterColumn),
              QHeaderView::Stretch);

    QStandardItemModel other;
    EXPECT_THROW(m_view->setModel(&other), BugError);
    EXPECT_EQ(m_view->model(), &m_model);
}

TEST_F(ParameterSelectionTableTest, AMinimumIsEditedInASpinBoxOfItsUnit)
{
    ASSERT_TRUE(show());
    UnitSpinBox* const spin = openEditor(0, Model::kMinColumn);
    ASSERT_NE(spin, nullptr);
    EXPECT_EQ(spin->objectName(), QStringLiteral("cellEditor"));
    // The nose cone's minimum, 3.5 cm, as a number of centimetres.
    EXPECT_EQ(spin->text(), QStringLiteral("3.5"));
    Gui::Test::typeInto(*spin, QStringLiteral("2+2"));
    QTest::keyClick(spin, Qt::Key_Return);
    QCoreApplication::processEvents();
    EXPECT_DOUBLE_EQ(m_chosen.front()->getMinValue(), 0.04);
    EXPECT_EQ(m_model.index(0, Model::kMinColumn).data().toString(), QStringLiteral("4 cm"));
    EXPECT_EQ(m_view->indexWidget(m_model.index(0, Model::kMinColumn)), nullptr);

    // The Parameter and Current cells get no editor (nor are they editable).
    QWidget parent;
    EXPECT_EQ(m_view->itemDelegate()->createEditor(&parent, QStyleOptionViewItem(),
                                                   m_model.index(0, Model::kParameterColumn)),
              nullptr);
    EXPECT_EQ(m_view->itemDelegate()->createEditor(&parent, QStyleOptionViewItem(),
                                                   m_model.index(0, Model::kCurrentColumn)),
              nullptr);
    m_view->hide();
}

TEST_F(ParameterSelectionTableTest, EscapeDropsTheEditAndCommitEditCommitsIt)
{
    ASSERT_TRUE(show());
    const double before = m_chosen.back()->getMaxValue();
    UnitSpinBox* spin   = openEditor(1, Model::kMaxColumn);
    ASSERT_NE(spin, nullptr);
    Gui::Test::typeInto(*spin, QStringLiteral("30"));
    QTest::keyClick(spin, Qt::Key_Escape);
    QCoreApplication::processEvents();
    EXPECT_EQ(m_chosen.back()->getMaxValue(), before);
    EXPECT_EQ(m_view->indexWidget(m_model.index(1, Model::kMaxColumn)), nullptr);

    // Java's stopCellEditing() before Add and Delete: the open editor's text committed.
    spin = openEditor(1, Model::kMaxColumn);
    ASSERT_NE(spin, nullptr);
    Gui::Test::typeInto(*spin, QStringLiteral("30"));
    m_view->commitEdit();
    QCoreApplication::processEvents();
    EXPECT_DOUBLE_EQ(m_chosen.back()->getMaxValue(), 0.3);
    EXPECT_EQ(m_view->indexWidget(m_model.index(1, Model::kMaxColumn)), nullptr);
    // Without an open editor nothing happens.
    m_view->commitEdit();
    EXPECT_DOUBLE_EQ(m_chosen.back()->getMaxValue(), 0.3);
    m_view->hide();
}

TEST_F(ParameterSelectionTableTest, TheSelectedRowsModifiersAreInTheOrderOfTheRows)
{
    EXPECT_TRUE(m_view->selectedModifiers().empty());
    m_view->selectionModel()->select(m_model.index(1, 0),
                                     QItemSelectionModel::Select | QItemSelectionModel::Rows);
    m_view->selectionModel()->select(m_model.index(0, 0),
                                     QItemSelectionModel::Select | QItemSelectionModel::Rows);
    EXPECT_EQ(m_view->selectedModifiers(), m_chosen);
    // Java's fireTableDataChanged(): a change of the rows clears the selection.
    m_model.removeModifiers(Modifiers{m_chosen.back()});
    EXPECT_TRUE(m_view->selectedModifiers().empty());
}

}  // namespace QtRocket::Gui
