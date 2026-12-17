// SimulationModifierTree: the Rocket optimization dialog's tree of available parameters
// (OpenRocket's SimulationModifierTree, a BasicTree, with the dialog's double-click listener):
// its look, the components expanded and the modifiers not (expandComponents()), the selection's
// modifiers, selectModifiers() and the double-click that asks for a modifier to be added.

#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"

#include <memory>
#include <string>
#include <vector>

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QStandardItemModel>
#include <QString>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "rocket/TestRockets.h"
#include "tree/TreeViewMouse.h"

namespace QtRocket::Gui
{

namespace
{

using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// TestRockets' Estes Alpha III with its modifiers in a tree model and its view.
class SimulationModifierTreeTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        Gui::Test::GuiTest::SetUp();
        m_modifiers = DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
        m_model.populate(*m_estes.rocket, m_modifiers);
        m_view                       = std::make_unique<SimulationModifierTree>(m_model);
        const QObject* const context = m_view.get();
        QObject::connect(m_view.get(), &SimulationModifierTree::addRequested, context,
                         [this](const Modifiers& modifiers) { m_added.push_back(modifiers); });
    }

    void TearDown() override
    {
        m_view = nullptr;
        Gui::Test::GuiTest::TearDown();
    }

    /// Shows the view at a size that holds every row.
    void show()
    {
        m_view->resize(320, 900);
        m_view->show();
        QCoreApplication::processEvents();
    }

    [[nodiscard]] QModelIndex rowOf(const RocketComponent& component) const
    {
        return m_model.indexOfComponent(component.getId());
    }

    /// The modifier of the service named @p name of @p component.
    [[nodiscard]] std::shared_ptr<SimulationModifier> modifierOf(const RocketComponent& component,
                                                                 const std::string&     name) const
    {
        return Gui::Test::optimizationModifierOf(m_modifiers, component, name);
    }

    /// The middle of the row of @p modifier in the viewport.
    [[nodiscard]] QPoint centerOf(const SimulationModifier& modifier) const
    {
        return m_view->visualRect(m_model.indexOf(modifier)).center();
    }

    QtRocket::Test::TestEstesAlphaIII       m_estes;
    Modifiers                               m_modifiers;
    ParameterSelectionTableModel            m_table{[] { return nullptr; }};
    SimulationModifierTreeModel             m_model{m_table};
    std::unique_ptr<SimulationModifierTree> m_view;
    /// What the view asked to add, in order.
    std::vector<Modifiers> m_added;
};

}  // namespace

TEST_F(SimulationModifierTreeTest, HasBasicTreesLook)
{
    EXPECT_EQ(m_view->objectName(), QStringLiteral("availableModifierTree"));
    EXPECT_EQ(&m_view->modifierModel(), &m_model);
    EXPECT_EQ(m_view->model(), &m_model);
    EXPECT_TRUE(m_view->isHeaderHidden());
    // showsRootHandles false; BasicTree's indentation; a double-click toggles nothing.
    EXPECT_FALSE(m_view->rootIsDecorated());
    EXPECT_EQ(m_view->indentation(), ComponentTreeView::kIndentation);
    EXPECT_FALSE(m_view->expandsOnDoubleClick());
    EXPECT_EQ(m_view->selectionMode(), QAbstractItemView::ExtendedSelection);
    EXPECT_EQ(m_view->selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(m_view->editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_FALSE(m_view->dragEnabled());
    EXPECT_FALSE(m_view->acceptDrops());

    QStandardItemModel other;
    EXPECT_THROW(m_view->setModel(&other), BugError);
    EXPECT_EQ(m_view->model(), &m_model);
}

TEST_F(SimulationModifierTreeTest, ShowsEveryComponentAndNoModifier)
{
    // Java's expandComponents(): every component's row is visible; the modifiers are not.
    EXPECT_TRUE(m_view->isExpanded(m_model.index(0, 0)));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.stage)));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.body)));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.inner)));
    // A component with modifiers only, and a group, stay collapsed.
    EXPECT_FALSE(m_view->isExpanded(rowOf(*m_estes.nose)));
    EXPECT_FALSE(m_view->isExpanded(m_model.index(0, 0, rowOf(*m_estes.body))));
    EXPECT_FALSE(m_view->isExpanded(rowOf(*m_estes.fins)));

    // So again after the model is populated anew (the dialog's Reset).
    m_view->expand(rowOf(*m_estes.nose));
    m_model.populate(*m_estes.rocket,
                     DefaultSimulationModifierService::getModifiers(*m_estes.rocket));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.body)));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.inner)));
    EXPECT_FALSE(m_view->isExpanded(rowOf(*m_estes.nose)));
}

TEST_F(SimulationModifierTreeTest, SelectModifiersSelectsThemVisibleInPlaceOfTheSelection)
{
    const std::shared_ptr<SimulationModifier> length   = modifierOf(*m_estes.nose, "Length");
    const std::shared_ptr<SimulationModifier> position = modifierOf(*m_estes.block, "Position");
    const std::shared_ptr<SimulationModifier> height   = modifierOf(*m_estes.fins, "Height");
    ASSERT_NE(position, nullptr);
    m_view->selectionModel()->select(rowOf(*m_estes.body), QItemSelectionModel::ClearAndSelect);

    m_view->selectModifiers(Modifiers{position, length, nullptr, height});
    EXPECT_EQ(m_view->selectedModifiers(), (Modifiers{position, length, height}));
    EXPECT_FALSE(m_view->selectionModel()->isSelected(rowOf(*m_estes.body)));
    // JTree's expandsSelectedPaths: each selected row made visible.
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.nose)));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.block)));
    EXPECT_TRUE(m_view->isExpanded(rowOf(*m_estes.fins)));
    EXPECT_EQ(m_view->currentIndex(), m_model.indexOf(*height));

    // A modifier of another rocket's component is skipped; none selects nothing.
    const QtRocket::Test::TestEstesAlphaIII other;
    m_view->selectModifiers(DefaultSimulationModifierService::getModifiers(*other.rocket));
    EXPECT_TRUE(m_view->selectedModifiers().empty());
}

TEST_F(SimulationModifierTreeTest, TheSelectionsModifiersLeaveItsComponentsAndGroupsOut)
{
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    m_view->selectModifiers(Modifiers{length});
    m_view->selectionModel()->select(rowOf(*m_estes.nose), QItemSelectionModel::Select);
    m_view->selectionModel()->select(m_model.index(0, 0, rowOf(*m_estes.body)),
                                     QItemSelectionModel::Select);
    EXPECT_EQ(m_view->selectionModel()->selectedIndexes().size(), 3);
    EXPECT_EQ(m_view->selectedModifiers(), Modifiers{length});
}

TEST_F(SimulationModifierTreeTest, ADoubleClickWithOneModifierSelectedAsksToAddIt)
{
    const std::shared_ptr<SimulationModifier> length    = modifierOf(*m_estes.nose, "Length");
    const std::shared_ptr<SimulationModifier> thickness = modifierOf(*m_estes.nose, "Thickness");
    m_view->expand(rowOf(*m_estes.nose));
    show();

    Gui::Test::doubleClickAt(*m_view->viewport(), centerOf(*length));
    ASSERT_EQ(m_added.size(), 1U);
    EXPECT_EQ(m_added.front(), Modifiers{length});
    // The row stays as it was: no toggle.
    EXPECT_FALSE(m_view->isExpanded(m_model.indexOf(*length)));

    // Two modifiers selected (Ctrl with the double-click): nothing asked (Java: "Double-clicked
    // non-available option").
    m_view->selectModifiers(Modifiers{length});
    Gui::Test::doubleClickAt(*m_view->viewport(), centerOf(*thickness), Qt::ControlModifier);
    EXPECT_EQ(m_view->selectedModifiers().size(), 2U);
    EXPECT_EQ(m_added.size(), 1U);

    // A component's row: nothing asked.
    Gui::Test::doubleClickAt(*m_view->viewport(),
                             m_view->visualRect(rowOf(*m_estes.body)).center());
    EXPECT_TRUE(m_view->selectedModifiers().empty());
    EXPECT_EQ(m_added.size(), 1U);
    m_view->hide();
}

}  // namespace QtRocket::Gui
