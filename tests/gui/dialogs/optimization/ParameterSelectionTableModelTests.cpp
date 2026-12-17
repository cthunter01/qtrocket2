// ParameterSelectionTableModel: the model of the Rocket optimization dialog's table of the
// parameters to optimize (GeneralOptimizationDialog's ParameterSelectionTableModel with its
// DoubleCellRenderer and DoubleCellEditor): the columns, what each cell shows in its modifier's
// unit, the rows Add, Delete, Delete all and Reset make, the edits of the Minimum and the Maximum
// (setData() as Java's setValueAt(), and the DoubleCellDelegate's binding) and how the table
// follows its modifiers. simulation_modifier_tree_golden_tests.cpp compares its rows with
// OpenRocket's (the optimizer pins).

#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <QAbstractItemModelTester>
#include <QList>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "rocket/TestRockets.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Gui
{

namespace
{

using Model     = ParameterSelectionTableModel;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// TestRockets' Estes Alpha III, a simulation of it, its modifiers and the table showing the
/// simulation's current values.
class ParameterSelectionTableModelTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        Gui::Test::GuiTest::SetUp();
        m_modifiers = DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
    }

    /// The modifier of the service named @p name of @p component.
    [[nodiscard]] std::shared_ptr<SimulationModifier> modifierOf(const RocketComponent& component,
                                                                 const std::string&     name) const
    {
        return Gui::Test::optimizationModifierOf(m_modifiers, component, name);
    }

    /// The text the cell at @p row and @p column shows.
    [[nodiscard]] QString shown(int row, int column) const
    {
        return m_model.data(m_model.index(row, column), Qt::DisplayRole).toString();
    }

    /// The number the cell at @p row and @p column edits.
    [[nodiscard]] double edited(int row, int column) const
    {
        return m_model.data(m_model.index(row, column), Qt::EditRole).toDouble();
    }

    QtRocket::Test::TestEstesAlphaIII m_estes;
    Simulation                        m_simulation{*m_estes.rocket};
    Modifiers                         m_modifiers;
    const Simulation*                 m_shown{&m_simulation};
    Model                             m_model{[this] { return m_shown; }};
};

/// The one modifier of @p modifiers equal to @p like (SimulationModifier::equals()); null, and a
/// test failure, unless there is exactly one.
[[nodiscard]] std::shared_ptr<SimulationModifier> theEqualModifier(const Modifiers& modifiers,
                                                                   const SimulationModifier& like)
{
    std::shared_ptr<SimulationModifier> found;
    int                                 count = 0;
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        if (modifier->equals(like))
        {
            found = modifier;
            ++count;
        }
    }
    if (count != 1)
    {
        ADD_FAILURE() << count << " modifiers equal to " << like.getName();
        return nullptr;
    }
    return found;
}

}  // namespace

TEST_F(ParameterSelectionTableModelTest, TheModelPassesQAbstractItemModelTester)
{
    const QAbstractItemModelTester tester(&m_model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_TRUE(m_model.addModifiers(m_modifiers));
    m_model.refreshValues();
    EXPECT_TRUE(m_model.setData(m_model.index(0, Model::kMinColumn), 1.0, Qt::EditRole));
    EXPECT_TRUE(m_model.removeModifiers(Modifiers{m_modifiers.front()}));
    m_model.setModifiers(Modifiers{m_modifiers.back()});
    m_model.removeAll();
    EXPECT_EQ(m_model.rowCount(), 0);
}

TEST_F(ParameterSelectionTableModelTest, HasJavasFourColumnsWithTheBoundsEditable)
{
    EXPECT_EQ(m_model.columnCount(), 4);
    EXPECT_EQ(m_model.rowCount(), 0);
    EXPECT_EQ(m_model.headerData(Model::kParameterColumn, Qt::Horizontal, Qt::DisplayRole),
              QVariant(QStringLiteral("Parameter")));
    EXPECT_EQ(m_model.headerData(Model::kCurrentColumn, Qt::Horizontal, Qt::DisplayRole),
              QVariant(QStringLiteral("Current")));
    EXPECT_EQ(m_model.headerData(Model::kMinColumn, Qt::Horizontal, Qt::DisplayRole),
              QVariant(QStringLiteral("Minimum")));
    EXPECT_EQ(m_model.headerData(Model::kMaxColumn, Qt::Horizontal, Qt::DisplayRole),
              QVariant(QStringLiteral("Maximum")));
    EXPECT_FALSE(m_model.headerData(4, Qt::Horizontal, Qt::DisplayRole).isValid());
    EXPECT_FALSE(m_model.headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());

    ASSERT_TRUE(m_model.addModifiers(Modifiers{modifierOf(*m_estes.nose, "Length")}));
    const Qt::ItemFlags plain = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    EXPECT_EQ(m_model.flags(m_model.index(0, Model::kParameterColumn)), plain);
    EXPECT_EQ(m_model.flags(m_model.index(0, Model::kCurrentColumn)), plain);
    EXPECT_EQ(m_model.flags(m_model.index(0, Model::kMinColumn)), plain | Qt::ItemIsEditable);
    EXPECT_EQ(m_model.flags(m_model.index(0, Model::kMaxColumn)), plain | Qt::ItemIsEditable);
}

TEST_F(ParameterSelectionTableModelTest, ShowsEachValueInItsModifiersUnit)
{
    // The nose cone's length, 7 cm, with the default range 3.5 cm to 14 cm; the fin set's cant
    // angle in degrees.
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    ASSERT_TRUE(m_model.addModifiers(Modifiers{length}));
    EXPECT_EQ(shown(0, Model::kParameterColumn), QStringLiteral("Nose Cone: Length"));
    EXPECT_EQ(m_model.data(m_model.index(0, Model::kParameterColumn), Qt::EditRole).toString(),
              QStringLiteral("Nose Cone: Length"));
    EXPECT_EQ(shown(0, Model::kCurrentColumn), QStringLiteral("7 cm"));
    EXPECT_EQ(shown(0, Model::kMinColumn), QStringLiteral("3.5 cm"));
    EXPECT_EQ(shown(0, Model::kMaxColumn), QStringLiteral("14 cm"));
    // Java's getValueAt(): the number in the unit.
    const Unit& cm = unitGroup(UnitGroupId::LENGTH).getDefaultUnit();
    EXPECT_EQ(&m_model.unitOf(0), &cm);
    EXPECT_EQ(edited(0, Model::kCurrentColumn), cm.toUnit(0.07));
    EXPECT_EQ(edited(0, Model::kMinColumn), cm.toUnit(length->getMinValue()));
    EXPECT_EQ(edited(0, Model::kMaxColumn), cm.toUnit(length->getMaxValue()));
    EXPECT_FALSE(m_model.data(m_model.index(0, Model::kMinColumn), Qt::ToolTipRole).isValid());

    // The unit is the group's default when shown.
    const QtRocket::Test::DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("mm"));
    EXPECT_EQ(shown(0, Model::kCurrentColumn), QStringLiteral("70 mm"));
    EXPECT_EQ(shown(0, Model::kMinColumn), QStringLiteral("35 mm"));
    EXPECT_EQ(edited(0, Model::kMaxColumn),
              unitGroup(UnitGroupId::LENGTH).getDefaultUnit().toUnit(length->getMaxValue()));
}

TEST_F(ParameterSelectionTableModelTest, ShowsTheCurrentValueOfTheProvidersSimulation)
{
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    ASSERT_TRUE(m_model.addModifiers(Modifiers{length}));
    m_estes.nose->setLength(0.09);
    const QSignalSpy changed(&m_model, &QAbstractItemModel::dataChanged);
    m_model.refreshValues();
    ASSERT_EQ(changed.size(), 1);
    EXPECT_EQ(changed.front().at(0).value<QModelIndex>(), m_model.index(0, 0));
    EXPECT_EQ(changed.front().at(1).value<QModelIndex>(), m_model.index(0, Model::kMaxColumn));
    EXPECT_EQ(shown(0, Model::kCurrentColumn), QStringLiteral("9 cm"));

    // Without a simulation: no current value, and the modifier's name alone (QtRocket's; Java
    // always has one).
    m_shown = nullptr;
    EXPECT_EQ(shown(0, Model::kCurrentColumn), QStringLiteral("N/A"));
    EXPECT_TRUE(std::isnan(edited(0, Model::kCurrentColumn)));
    EXPECT_EQ(shown(0, Model::kParameterColumn), QStringLiteral("Length"));
    EXPECT_EQ(shown(0, Model::kMinColumn), QStringLiteral("3.5 cm"));

    // A simulation of a rocket without the component: the same (Java throws a BugException).
    const QtRocket::Test::TestEstesAlphaIII other;
    const Simulation                        otherSimulation(*other.rocket);
    m_shown = &otherSimulation;
    EXPECT_EQ(shown(0, Model::kCurrentColumn), QStringLiteral("N/A"));
    EXPECT_EQ(shown(0, Model::kParameterColumn), QStringLiteral("Length"));
    m_shown = &m_simulation;
}

TEST_F(ParameterSelectionTableModelTest, AddAppendsTheModifiersItDoesNotHoldWithAReset)
{
    const std::shared_ptr<SimulationModifier> length    = modifierOf(*m_estes.nose, "Length");
    const std::shared_ptr<SimulationModifier> thickness = modifierOf(*m_estes.nose, "Thickness");
    const std::shared_ptr<SimulationModifier> height    = modifierOf(*m_estes.fins, "Height");
    const QSignalSpy                          resets(&m_model, &QAbstractItemModel::modelReset);
    EXPECT_TRUE(m_model.addModifiers(Modifiers{length, nullptr, height, length}));
    EXPECT_EQ(m_model.modifiers(), (Modifiers{length, height}));
    EXPECT_EQ(resets.size(), 1);

    // A modifier equal to one held (another copy's, Java's equals()) is not added again.
    const Modifiers others = DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
    const std::shared_ptr<SimulationModifier> sameAsLength = theEqualModifier(others, *length);
    ASSERT_NE(sameAsLength, nullptr);
    EXPECT_NE(sameAsLength, length);
    EXPECT_TRUE(m_model.contains(*sameAsLength));
    EXPECT_EQ(m_model.rowOf(*sameAsLength), 0);
    EXPECT_FALSE(m_model.addModifiers(Modifiers{sameAsLength}));
    EXPECT_EQ(resets.size(), 1);

    EXPECT_TRUE(m_model.containsAll(Modifiers{height, length}));
    EXPECT_FALSE(m_model.containsAll(Modifiers{height, thickness}));
    EXPECT_FALSE(m_model.contains(*thickness));
    EXPECT_EQ(m_model.rowOf(*thickness), -1);
    EXPECT_TRUE(m_model.addModifiers(Modifiers{thickness}));
    EXPECT_EQ(m_model.modifiers(), (Modifiers{length, height, thickness}));
    EXPECT_EQ(m_model.modifierAt(2), thickness);
    EXPECT_EQ(m_model.modifierAt(3), nullptr);
    EXPECT_EQ(m_model.modifierAt(-1), nullptr);
}

TEST_F(ParameterSelectionTableModelTest, DeleteDeleteAllAndResetChangeTheRows)
{
    const std::shared_ptr<SimulationModifier> length    = modifierOf(*m_estes.nose, "Length");
    const std::shared_ptr<SimulationModifier> thickness = modifierOf(*m_estes.nose, "Thickness");
    const std::shared_ptr<SimulationModifier> height    = modifierOf(*m_estes.fins, "Height");
    ASSERT_TRUE(m_model.addModifiers(Modifiers{length, thickness, height}));
    const QSignalSpy resets(&m_model, &QAbstractItemModel::modelReset);

    EXPECT_TRUE(m_model.removeModifiers(Modifiers{height, nullptr, length}));
    EXPECT_EQ(m_model.modifiers(), Modifiers{thickness});
    EXPECT_FALSE(m_model.removeModifiers(Modifiers{height}));
    EXPECT_EQ(resets.size(), 1);

    m_model.setModifiers(Modifiers{height, length});
    EXPECT_EQ(m_model.modifiers(), (Modifiers{height, length}));
    EXPECT_EQ(resets.size(), 2);
    EXPECT_THROW(m_model.setModifiers(Modifiers{height, nullptr}), BugError);
    EXPECT_EQ(m_model.modifiers(), (Modifiers{height, length}));

    m_model.removeAll();
    EXPECT_TRUE(m_model.modifiers().empty());
    EXPECT_EQ(resets.size(), 3);
    m_model.removeAll();
    EXPECT_EQ(resets.size(), 3);
    EXPECT_THROW(static_cast<void>(m_model.unitOf(0)), BugError);
}

TEST_F(ParameterSelectionTableModelTest, SetDataSetsABoundFromANumberInTheUnit)
{
    // Java's setValueAt(): the number converted from the unit, setMinValue() or setMaxValue().
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    ASSERT_TRUE(m_model.addModifiers(Modifiers{length}));
    const QSignalSpy ranges(&m_model, &Model::rangeChanged);
    const QSignalSpy changed(&m_model, &QAbstractItemModel::dataChanged);
    const Unit&      cm = unitGroup(UnitGroupId::LENGTH).getDefaultUnit();

    EXPECT_TRUE(m_model.setData(m_model.index(0, Model::kMinColumn), 5.0, Qt::EditRole));
    EXPECT_EQ(length->getMinValue(), cm.fromUnit(5.0));
    EXPECT_EQ(shown(0, Model::kMinColumn), QStringLiteral("5 cm"));
    ASSERT_EQ(ranges.size(), 1);
    EXPECT_EQ(ranges.front().front().toInt(), 0);
    ASSERT_EQ(changed.size(), 1);
    EXPECT_EQ(changed.front().at(0).value<QModelIndex>(), m_model.index(0, 0));
    EXPECT_EQ(changed.front().at(1).value<QModelIndex>(), m_model.index(0, Model::kMaxColumn));

    // A text that reads as a number is one; the maximum below the minimum lowers it (the core's
    // coupling).
    EXPECT_TRUE(
        m_model.setData(m_model.index(0, Model::kMaxColumn), QStringLiteral("4"), Qt::EditRole));
    EXPECT_EQ(length->getMaxValue(), cm.fromUnit(4.0));
    EXPECT_EQ(length->getMinValue(), cm.fromUnit(4.0));
    EXPECT_EQ(ranges.size(), 2);

    // Nothing else is set.
    EXPECT_FALSE(m_model.setData(m_model.index(0, Model::kCurrentColumn), 1.0, Qt::EditRole));
    EXPECT_FALSE(m_model.setData(m_model.index(0, Model::kParameterColumn), 1.0, Qt::EditRole));
    EXPECT_FALSE(m_model.setData(m_model.index(0, Model::kMinColumn), 1.0, Qt::DisplayRole));
    EXPECT_FALSE(
        m_model.setData(m_model.index(0, Model::kMinColumn), QStringLiteral("2*x"), Qt::EditRole));
    EXPECT_FALSE(m_model.setData(QModelIndex(), 1.0, Qt::EditRole));
    EXPECT_EQ(length->getMinValue(), cm.fromUnit(4.0));
    EXPECT_EQ(ranges.size(), 2);
}

TEST_F(ParameterSelectionTableModelTest, TheCellBindingEditsABoundInTheUnit)
{
    // K4's recipe: a DoubleBinding over the modifier's minimum or maximum, in its unit group and
    // unit, whose commit writes the modifier (the DoubleCellDelegate's editor).
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    const std::shared_ptr<SimulationModifier> cant   = modifierOf(*m_estes.fins, "Cant angle");
    ASSERT_TRUE(m_model.addModifiers(Modifiers{length, cant}));
    const QSignalSpy ranges(&m_model, &Model::rangeChanged);

    const std::shared_ptr<DoubleBinding> minimum =
        m_model.cellBinding(m_model.index(0, Model::kMinColumn));
    ASSERT_NE(minimum, nullptr);
    EXPECT_EQ(&minimum->getUnitGroup(), &unitGroup(UnitGroupId::LENGTH));
    EXPECT_EQ(&minimum->getCurrentUnit(), &unitGroup(UnitGroupId::LENGTH).getDefaultUnit());
    EXPECT_EQ(minimum->text(), "3.5");
    EXPECT_TRUE(minimum->commitText("2*3"));
    EXPECT_DOUBLE_EQ(length->getMinValue(), 0.06);
    EXPECT_EQ(shown(0, Model::kMinColumn), QStringLiteral("6 cm"));
    EXPECT_EQ(ranges.size(), 1);

    const std::shared_ptr<DoubleBinding> maximum =
        m_model.cellBinding(m_model.index(1, Model::kMaxColumn));
    ASSERT_NE(maximum, nullptr);
    EXPECT_EQ(&maximum->getUnitGroup(), &unitGroup(UnitGroupId::ANGLE));
    EXPECT_TRUE(maximum->commitText("10"));
    EXPECT_EQ(shown(1, Model::kMaxColumn), QStringLiteral("10\u00b0"));
    EXPECT_EQ(ranges.size(), 2);
    // A change made elsewhere shows in the binding (the modifier's change event).
    length->setMinValue(0.05);
    EXPECT_EQ(minimum->text(), "5");
    EXPECT_EQ(ranges.size(), 3);

    // No binding for the other columns or another model's index.
    EXPECT_EQ(m_model.cellBinding(m_model.index(0, Model::kParameterColumn)), nullptr);
    EXPECT_EQ(m_model.cellBinding(m_model.index(0, Model::kCurrentColumn)), nullptr);
    EXPECT_EQ(m_model.cellBinding(QModelIndex()), nullptr);
}

TEST_F(ParameterSelectionTableModelTest, ARowFollowsItsModifiersRangeUntilItGoes)
{
    const std::shared_ptr<SimulationModifier> length = modifierOf(*m_estes.nose, "Length");
    const std::shared_ptr<SimulationModifier> height = modifierOf(*m_estes.fins, "Height");
    ASSERT_TRUE(m_model.addModifiers(Modifiers{length, height}));
    const QSignalSpy ranges(&m_model, &Model::rangeChanged);
    const QSignalSpy changed(&m_model, &QAbstractItemModel::dataChanged);
    height->setMaxValue(0.5);
    ASSERT_EQ(ranges.size(), 1);
    EXPECT_EQ(ranges.front().front().toInt(), 1);
    ASSERT_EQ(changed.size(), 1);
    EXPECT_EQ(changed.front().at(0).value<QModelIndex>(), m_model.index(1, 0));
    EXPECT_EQ(shown(1, Model::kMaxColumn), QStringLiteral("50 cm"));

    // A modifier deleted from the table is no longer heard.
    ASSERT_TRUE(m_model.removeModifiers(Modifiers{height}));
    height->setMaxValue(0.6);
    EXPECT_EQ(ranges.size(), 1);
    length->setMaxValue(0.2);
    ASSERT_EQ(ranges.size(), 2);
    EXPECT_EQ(ranges.back().front().toInt(), 0);
}

}  // namespace QtRocket::Gui
