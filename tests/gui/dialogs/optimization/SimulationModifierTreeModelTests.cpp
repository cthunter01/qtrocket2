// SimulationModifierTreeModel: the model of the Rocket optimization dialog's tree of available
// parameters (OpenRocket's SimulationModifierTree and its renderer, with the dialog's
// loadSimulationModifiers()). OpenRocket's SimulationModifierTreeTest (a regression of Swing's
// GUIUtil.setNullModels() on a JTree whose node has a null user object) is not ported (plan 14.6):
// the Qt model has no such step; QAbstractItemModelTester and these tests take its place, and
// simulation_modifier_tree_golden_tests.cpp compares the tree with OpenRocket's (the optimizer
// pins).

#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModelTester>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QList>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui
{

namespace
{

using NodeKind  = SimulationModifierTreeModel::NodeKind;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// TestRockets' Estes Alpha III, its modifiers (DefaultSimulationModifierService), a table of
/// chosen modifiers (no simulation) and the tree over both.
class SimulationModifierTreeModelTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        Gui::Test::GuiTest::SetUp();
        m_modifiers = DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
        m_model.populate(*m_estes.rocket, m_modifiers);
    }

    [[nodiscard]] QModelIndex rocketRow() const { return m_model.index(0, 0); }

    /// The row of the component @p component.
    [[nodiscard]] QModelIndex rowOf(const RocketComponent& component) const
    {
        return m_model.indexOfComponent(component.getId());
    }

    /// The texts of the rows below @p parent.
    [[nodiscard]] std::vector<QString> childTexts(const QModelIndex& parent) const
    {
        std::vector<QString> texts;
        texts.reserve(static_cast<std::size_t>(m_model.rowCount(parent)));
        for (int row = 0; row < m_model.rowCount(parent); ++row)
        {
            texts.push_back(m_model.index(row, 0, parent).data().toString());
        }
        return texts;
    }

    /// The modifier of the service named @p name of @p component.
    [[nodiscard]] std::shared_ptr<SimulationModifier> modifierOf(const RocketComponent& component,
                                                                 const std::string&     name) const
    {
        return Gui::Test::optimizationModifierOf(m_modifiers, component, name);
    }

    QtRocket::Test::TestEstesAlphaIII m_estes;
    Modifiers                         m_modifiers;
    ParameterSelectionTableModel      m_table{[] { return nullptr; }};
    SimulationModifierTreeModel       m_model{m_table};
};

/// Whether the font of @p index is italic and bold as given.
[[nodiscard]] testing::AssertionResult hasStyle(const QModelIndex& index, bool italic, bool bold)
{
    const auto font = index.data(Qt::FontRole).value<QFont>();
    if (font.italic() != italic || font.bold() != bold)
    {
        return testing::AssertionFailure()
               << QtStrings::toUtf8(index.data().toString()) << ": italic " << font.italic()
               << ", bold " << font.bold();
    }
    return testing::AssertionSuccess();
}

/// Whether the names of the modifier rows below @p parent are in order by String.compareTo().
[[nodiscard]] testing::AssertionResult sortedByName(const QModelIndex& parent)
{
    const QAbstractItemModel& model = *parent.model();
    QString                   previous;
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        const QString name = model.index(row, 0, parent).data().toString();
        if (QString::compare(previous, name, Qt::CaseSensitive) > 0)
        {
            return testing::AssertionFailure()
                   << QtStrings::toUtf8(name) << " after " << QtStrings::toUtf8(previous);
        }
        previous = name;
    }
    return testing::AssertionSuccess();
}

/// Whether every row below @p parent is a modifier of the component @p component, a leaf.
[[nodiscard]] testing::AssertionResult modifiersOf(const SimulationModifierTreeModel& model,
                                                   const QModelIndex& parent, const Uuid& component)
{
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        const QModelIndex modifier = model.index(row, 0, parent);
        if (model.nodeKind(modifier) != NodeKind::MODIFIER ||
            model.componentIdAt(modifier) != component ||
            (model.flags(modifier) & Qt::ItemNeverHasChildren) != Qt::ItemNeverHasChildren)
        {
            return testing::AssertionFailure() << "row " << row << " is no modifier leaf";
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p texts are the names of @p component's children.
[[nodiscard]] testing::AssertionResult namesTheChildren(const std::vector<QString>& texts,
                                                        const RocketComponent&      component)
{
    std::vector<QString> names;
    for (const RocketComponent* const child : component.getChildren())
    {
        names.push_back(QtStrings::fromUtf8(child->toString()));
    }
    if (texts != names)
    {
        return testing::AssertionFailure()
               << texts.size() << " rows, " << names.size() << " children";
    }
    return testing::AssertionSuccess();
}

/// Whether @p model shows each of @p modifiers once, at its component.
[[nodiscard]] testing::AssertionResult showsEachModifier(const SimulationModifierTreeModel& model,
                                                         const Modifiers& modifiers)
{
    if (model.modifierIndexes().size() != modifiers.size())
    {
        return testing::AssertionFailure() << model.modifierIndexes().size() << " modifier rows";
    }
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        const QModelIndex row = model.indexOf(*modifier);
        if (!row.isValid() || model.modifierAt(row) != modifier ||
            model.componentIdAt(row) != modifier->getRelatedComponent().id)
        {
            return testing::AssertionFailure() << modifier->getName() << " is not shown";
        }
    }
    return testing::AssertionSuccess();
}

/// The ids of the components of @p model's rows @p rows, a test failure for a row of another kind.
[[nodiscard]] std::vector<Uuid> componentIdsOf(const SimulationModifierTreeModel& model,
                                               const std::vector<QModelIndex>&    rows)
{
    std::vector<Uuid> ids;
    for (const QModelIndex& row : rows)
    {
        if (model.nodeKind(row) != NodeKind::COMPONENT)
        {
            ADD_FAILURE() << "a row of another kind";
        }
        ids.push_back(model.componentIdAt(row));
    }
    return ids;
}

/// The ids of @p rocket's components in pre-order, the rocket first.
[[nodiscard]] std::vector<Uuid> preOrderIds(const RocketComponent& rocket)
{
    std::vector<Uuid> ids;
    for (const RocketComponent& component : rocket.subtree())
    {
        ids.push_back(component.getId());
    }
    return ids;
}

/// Whether each of @p others is found in @p model as the modifier of @p modifiers at its place.
[[nodiscard]] testing::AssertionResult findsEachByIdentity(const SimulationModifierTreeModel& model,
                                                           const Modifiers& others,
                                                           const Modifiers& modifiers)
{
    if (others.size() != modifiers.size())
    {
        return testing::AssertionFailure() << others.size() << " others";
    }
    for (std::size_t i = 0; i < others.size(); ++i)
    {
        if (model.findModifier(*others.at(i)) != modifiers.at(i) ||
            model.indexOf(*others.at(i)) != model.indexOf(*modifiers.at(i)))
        {
            return testing::AssertionFailure() << others.at(i)->getName() << " is not found";
        }
    }
    return testing::AssertionSuccess();
}

}  // namespace

TEST_F(SimulationModifierTreeModelTest, TheModelPassesQAbstractItemModelTester)
{
    const QAbstractItemModelTester tester(&m_model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    m_table.addModifiers(m_modifiers);
    m_table.removeAll();
    m_model.populate(*m_estes.rocket,
                     DefaultSimulationModifierService::getModifiers(*m_estes.rocket));
    m_model.clear();
    EXPECT_EQ(m_model.rowCount(), 0);
    m_model.populate(*m_estes.rocket, m_modifiers);
    EXPECT_EQ(m_model.rowCount(), 1);
}

TEST_F(SimulationModifierTreeModelTest, IsJavasTreeOfTheRocketItsComponentsAndTheirModifiers)
{
    // The rocket is the one top-level row (Java's root, shown), with its stage.
    ASSERT_EQ(m_model.rowCount(), 1);
    EXPECT_EQ(m_model.columnCount(), 1);
    EXPECT_EQ(rocketRow().data().toString(),
              QStringLiteral("Estes Alpha III / Code Verification Rocket"));
    EXPECT_EQ(m_model.nodeKind(rocketRow()), NodeKind::COMPONENT);
    EXPECT_EQ(childTexts(rocketRow()), std::vector<QString>{QStringLiteral("Stage")});

    // A component without children holds its modifiers directly, sorted by name.
    const QModelIndex nose = rowOf(*m_estes.nose);
    ASSERT_TRUE(nose.isValid());
    EXPECT_EQ(m_model.parent(nose), rowOf(*m_estes.stage));
    ASSERT_GT(m_model.rowCount(nose), 0);
    EXPECT_TRUE(modifiersOf(m_model, nose, m_estes.nose->getId()));
    EXPECT_TRUE(sortedByName(nose));

    // One with children: its modifiers under "Optimization Parameters" first, then its children.
    const QModelIndex body = rowOf(*m_estes.body);
    ASSERT_TRUE(body.isValid());
    std::vector<QString> bodyRows = childTexts(body);
    ASSERT_FALSE(bodyRows.empty());
    EXPECT_EQ(bodyRows.front(), QStringLiteral("Optimization Parameters"));
    const QModelIndex group = m_model.index(0, 0, body);
    EXPECT_EQ(m_model.nodeKind(group), NodeKind::GROUP);
    EXPECT_EQ(m_model.componentIdAt(group), m_estes.body->getId());
    EXPECT_TRUE(sortedByName(group));
    EXPECT_TRUE(modifiersOf(m_model, group, m_estes.body->getId()));
    bodyRows.erase(bodyRows.begin());
    EXPECT_TRUE(namesTheChildren(bodyRows, *m_estes.body));

    // Every modifier of the service is shown once, at its component.
    EXPECT_TRUE(showsEachModifier(m_model, m_modifiers));
    EXPECT_EQ(m_model.modifiers(), m_modifiers);
}

TEST_F(SimulationModifierTreeModelTest, TheComponentsAreInPreOrderTheRocketFirst)
{
    EXPECT_EQ(componentIdsOf(m_model, m_model.componentIndexes()),
              preOrderIds(std::as_const(*m_estes.rocket)));
}

TEST_F(SimulationModifierTreeModelTest, AComponentIsItalicDimWithItsKindsIconAndItsComment)
{
    m_estes.nose->setComment("  A <b>nose</b> & 'cone'\nwith \"two\" lines  \n");
    m_model.populate(*m_estes.rocket, m_modifiers);
    const QModelIndex nose = rowOf(*m_estes.nose);
    EXPECT_EQ(nose.data().toString(), QStringLiteral("Nose Cone"));
    EXPECT_TRUE(hasStyle(nose, true, false));
    EXPECT_EQ(nose.data(Qt::ForegroundRole).value<QColor>(),
              ThemeColors::color(ThemeColors::Key::TEXT_DIM));
    // Java: "<html>" + TextUtil.escapeXML(comment.trim()) with "\n" as "<br>".
    EXPECT_EQ(nose.data(Qt::ToolTipRole).toString(),
              QStringLiteral("<html>A &lt;b&gt;nose&lt;/b&gt; &amp; &#39;cone&#39;<br>with "
                             "&quot;two&quot; lines"));
    // ComponentIcons.getSmallIcon(object.getClass()).
    EXPECT_EQ(nose.data(Qt::DecorationRole).value<QIcon>().cacheKey(),
              ComponentIcons::smallIcon(ComponentKind::NOSE_CONE).cacheKey());

    // No tool tip without a comment, a blank one included; the rocket has no icon.
    const QModelIndex body = rowOf(*m_estes.body);
    EXPECT_FALSE(body.data(Qt::ToolTipRole).isValid());
    m_estes.body->setComment(" \n ");
    m_model.populate(*m_estes.rocket, m_modifiers);
    EXPECT_FALSE(rowOf(*m_estes.body).data(Qt::ToolTipRole).isValid());
    EXPECT_FALSE(rocketRow().data(Qt::DecorationRole).isValid());
    EXPECT_TRUE(hasStyle(rocketRow(), true, false));
}

TEST_F(SimulationModifierTreeModelTest, AGroupIsPlainDimWithoutIconOrToolTip)
{
    const QModelIndex group = m_model.index(0, 0, rowOf(*m_estes.body));
    EXPECT_EQ(group.data().toString(), QStringLiteral("Optimization Parameters"));
    EXPECT_TRUE(hasStyle(group, false, false));
    EXPECT_EQ(group.data(Qt::ForegroundRole).value<QColor>(),
              ThemeColors::color(ThemeColors::Key::TEXT_DIM));
    EXPECT_FALSE(group.data(Qt::ToolTipRole).isValid());
    EXPECT_FALSE(group.data(Qt::DecorationRole).isValid());
    EXPECT_FALSE(m_model.modifierAt(group));
    EXPECT_FALSE(m_model.isChosen(group));
}

TEST_F(SimulationModifierTreeModelTest, AModifierIsBoldWithItsDescriptionAndPlainGreyedWhenChosen)
{
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    ASSERT_NE(length, nullptr);
    const QModelIndex row = m_model.indexOf(*length);
    EXPECT_EQ(row.data().toString(), QStringLiteral("Length"));
    EXPECT_EQ(row.data(Qt::ToolTipRole).toString(),
              QStringLiteral("Optimize the nose cone length."));
    EXPECT_FALSE(row.data(Qt::DecorationRole).isValid());
    EXPECT_TRUE(hasStyle(row, false, true));
    EXPECT_EQ(row.data(Qt::ForegroundRole).value<QColor>(),
              ThemeColors::color(ThemeColors::Key::TEXT));
    EXPECT_FALSE(m_model.isChosen(row));

    // Added to the table: plain, in the disabled text colour, told to the view.
    QSignalSpy changed(&m_model, &QAbstractItemModel::dataChanged);
    ASSERT_TRUE(m_table.addModifiers(Modifiers{length}));
    EXPECT_TRUE(m_model.isChosen(row));
    EXPECT_TRUE(hasStyle(row, false, false));
    EXPECT_EQ(row.data(Qt::ForegroundRole).value<QColor>(),
              ThemeColors::color(ThemeColors::Key::TEXT_DISABLED));
    ASSERT_EQ(changed.size(), 1);
    EXPECT_EQ(changed.front().at(0).value<QModelIndex>(), row);
    EXPECT_EQ(changed.front().at(2).value<QList<int>>(),
              (QList<int>{Qt::FontRole, Qt::ForegroundRole}));
    // The other modifiers stay as they were.
    const QModelIndex diameter = m_model.indexOf(*modifierOf(*m_estes.nose, "Thickness"));
    EXPECT_FALSE(m_model.isChosen(diameter));
    EXPECT_TRUE(hasStyle(diameter, false, true));

    // Removed: bold again.
    m_table.removeAll();
    EXPECT_FALSE(m_model.isChosen(row));
    EXPECT_TRUE(hasStyle(row, false, true));
    EXPECT_EQ(changed.size(), 2);
}

TEST_F(SimulationModifierTreeModelTest, AModifierOfAnotherCopyIsFoundByItsIdentity)
{
    // A new service call gives new modifiers of the same components (Java's resetDesign() maps
    // the chosen ones by equals()).
    const Modifiers others = DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
    EXPECT_TRUE(findsEachByIdentity(m_model, others, m_modifiers));
    ASSERT_FALSE(others.empty());
    // Chosen by identity, not by object: the table holds the other object.
    ASSERT_TRUE(m_table.addModifiers(Modifiers{others.front()}));
    EXPECT_TRUE(m_model.isChosen(m_model.indexOf(*m_modifiers.front())));
}

TEST_F(SimulationModifierTreeModelTest, AModifierOfAComponentNotInTheRocketIsNotShown)
{
    const QtRocket::Test::TestEstesAlphaIII other;
    Modifiers         mixed     = DefaultSimulationModifierService::getModifiers(*other.rocket);
    const std::size_t strangers = mixed.size();
    mixed.insert(mixed.end(), m_modifiers.begin(), m_modifiers.end());
    m_model.populate(*m_estes.rocket, mixed);
    EXPECT_EQ(m_model.modifierIndexes().size(), mixed.size() - strangers);
    EXPECT_FALSE(m_model.indexOf(*mixed.front()).isValid());
    EXPECT_EQ(m_model.findModifier(*mixed.front()), nullptr);
    EXPECT_FALSE(m_model.indexOfComponent(other.nose->getId()).isValid());
}

TEST_F(SimulationModifierTreeModelTest, AnIndexOfNoNodeHasNothing)
{
    m_model.clear();
    EXPECT_TRUE(m_model.modifiers().empty());
    EXPECT_TRUE(m_model.componentIndexes().empty());
    EXPECT_FALSE(m_model.indexOfComponent(m_estes.nose->getId()).isValid());
    EXPECT_FALSE(m_model.index(0, 0).isValid());
    EXPECT_EQ(m_model.modifierAt(QModelIndex()), nullptr);
    EXPECT_EQ(m_model.componentIdAt(QModelIndex()), Uuid::nil());
    EXPECT_FALSE(m_model.isChosen(QModelIndex()));
    EXPECT_EQ(m_model.flags(QModelIndex()), Qt::NoItemFlags);
    EXPECT_THROW(static_cast<void>(m_model.nodeKind(QModelIndex())), BugError);
}

}  // namespace QtRocket::Gui
