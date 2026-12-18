#include "dialogs/optimization/OptimizationDialogInput.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QModelIndex>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QTest>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/CaliberUnit.h"
#include "QtRocket/unit/PercentageOfLengthUnit.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "exit/ScenarioInput.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenOptimizer.h"
#include "optimization/OptimizerPins.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::GoldenOptimizerModifier;

/// Clicks the expand indicator of the row @p index of @p tree (scrolled into view first), as a
/// user expands a collapsed row; what went wrong, or "".
[[nodiscard]] std::string expandRow(SimulationModifierTree& tree, const QModelIndex& index)
{
    tree.scrollTo(index);
    const QRect  row = tree.visualRect(index);
    const QPoint indicator(row.left() - (tree.indentation() / 2), row.center().y());
    if (!tree.viewport()->rect().contains(indicator))
    {
        return std::format("the expand indicator of {} is out of view",
                           QtStrings::toUtf8(index.data().toString()));
    }
    QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier, indicator);
    return tree.isExpanded(index) ? std::string()
                                  : std::format(
                                        "a click on the expand indicator of {} leaves it "
                                        "collapsed",
                                        QtStrings::toUtf8(index.data().toString()));
}

/// Brings the row @p index of @p tree into view as a user does: each collapsed row above it
/// expanded (expandRow(), from the top down), then scrolled to; what went wrong, or "".
[[nodiscard]] std::string revealRow(SimulationModifierTree& tree, const QModelIndex& index)
{
    std::vector<QModelIndex> ancestors;
    for (QModelIndex ancestor = index.parent(); ancestor.isValid(); ancestor = ancestor.parent())
    {
        ancestors.push_back(ancestor);
    }
    for (const QModelIndex& ancestor : std::views::reverse(ancestors))
    {
        if (tree.isExpanded(ancestor))
        {
            continue;
        }
        if (std::string problem = expandRow(tree, ancestor); !problem.empty())
        {
            return problem;
        }
    }
    tree.scrollTo(index);
    return tree.viewport()->rect().contains(tree.visualRect(index).center())
               ? std::string()
               : std::string("the row is out of view");
}

/// Whether the row @p row of @p dialog's table is @p wanted (holdsTheGoldensModifiers()).
[[nodiscard]] testing::AssertionResult isTheGoldensRow(const GeneralOptimizationDialog& dialog,
                                                       int                              row,
                                                       const GoldenOptimizerModifier&   wanted)
{
    const ParameterSelectionTableModel&       table     = dialog.tableModel();
    const std::shared_ptr<SimulationModifier> modifier  = table.modifierAt(row);
    const std::string                         parameter = QtStrings::toUtf8(
        table.index(row, ParameterSelectionTableModel::kParameterColumn).data().toString());
    if (modifier == nullptr || parameter != wanted.component + ": " + wanted.name ||
        modifier->getUnitGroup() != QtRocket::Test::unitGroupIdOfJavaName(wanted.unitGroup))
    {
        return testing::AssertionFailure() << "row " << row << " is " << parameter;
    }
    const double current = modifierSIValueIn(*modifier, dialog.selectedSimulation());
    if (modifier->getMinValue() != wanted.min || modifier->getMaxValue() != wanted.max ||
        current != wanted.current)
    {
        return testing::AssertionFailure() << parameter << ": [" << modifier->getMinValue() << ", "
                                           << modifier->getMaxValue() << "] at " << current;
    }
    const Unit&                 unit  = table.unitOf(row);
    const std::array<double, 3> cells = {
        table.index(row, ParameterSelectionTableModel::kCurrentColumn)
            .data(Qt::EditRole)
            .toDouble(),
        table.index(row, ParameterSelectionTableModel::kMinColumn).data(Qt::EditRole).toDouble(),
        table.index(row, ParameterSelectionTableModel::kMaxColumn).data(Qt::EditRole).toDouble()};
    const std::array<double, 3> shown = {unit.toUnit(wanted.current), unit.toUnit(wanted.min),
                                         unit.toUnit(wanted.max)};
    if (cells != shown)
    {
        return testing::AssertionFailure() << parameter << ": the cells show other values";
    }
    return testing::AssertionSuccess();
}

/// Whether @p unit is the caliber (a limit in it is relative: the dialog's stabilityDomain()).
[[nodiscard]] bool isCaliber(const Unit& unit)
{
    return dynamic_cast<const CaliberUnit*>(&unit) != nullptr;
}

/// The stability limit the dialog reads from @p binding (GeneralOptimizationDialog's
/// stabilityDomain()): in calibers when its unit is the caliber, else absolute (SI).
[[nodiscard]] double limitOf(const DoubleBinding& binding)
{
    const Unit& unit = binding.getCurrentUnit();
    return isCaliber(unit) ? unit.toUnit(binding.value()) : binding.value();
}

/// The unit of @p group, @p preferred first, in which the Java text of @p value (SI) in that
/// unit reads back as @p value exactly (what a user types, then, gives the golden's value), and
/// which is no caliber or percentage unit (whose values are of the rocket); null for none.
[[nodiscard]] const Unit* exactUnitFor(const UnitGroup& group, const Unit& preferred, double value)
{
    std::vector<const Unit*> candidates{&preferred};
    std::ranges::copy(group.getUnits(), std::back_inserter(candidates));
    for (const Unit* const unit : candidates)
    {
        const std::optional<double> typed =
            Strings::javaParseDouble(Strings::javaDoubleToString(unit->toUnit(value)));
        const bool ofTheRocket =
            isCaliber(*unit) || dynamic_cast<const PercentageOfLengthUnit*>(unit) != nullptr;
        if (!ofTheRocket && typed.has_value() && unit->fromUnit(*typed) == value)
        {
            return unit;
        }
    }
    return nullptr;
}

/// The caliber unit of @p group, or null.
[[nodiscard]] const Unit* caliberUnitOf(const UnitGroup& group)
{
    for (const Unit* const unit : group.getUnits())
    {
        if (isCaliber(*unit))
        {
            return unit;
        }
    }
    return nullptr;
}

/// Sets a stability limit (the box @p box, the field @p spinBox and the unit selector
/// @p selector, named @p name) to @p value as a user does: the box ticked, or unticked for NaN;
/// for a relative limit the caliber chosen, for an absolute one a length unit (the default length
/// unit when the value types exactly in it), and the value typed when the field does not show it
/// already. What went wrong, or "".
[[nodiscard]] std::string setLimitAsAUser(QCheckBox& box, UnitSpinBox& spinBox,
                                          UnitSelector& selector, double value, bool absolute,
                                          std::string_view name)
{
    const bool ticked = !std::isnan(value);
    if (box.isChecked() != ticked)
    {
        if (std::string problem = ScenarioInput::setChecked(box, ticked, name); !problem.empty())
        {
            return problem;
        }
    }
    if (!ticked)
    {
        return {};
    }
    const UnitGroup& group = selector.getUnitGroup();
    const Unit*      unit  = caliberUnitOf(group);
    if (absolute)
    {
        const Unit* const length =
            group.getUnit(unitGroup(UnitGroupId::LENGTH).getDefaultUnit().getUnit());
        unit = length == nullptr ? nullptr : exactUnitFor(group, *length, value);
    }
    if (unit == nullptr)
    {
        return std::format("{}: no unit to type {} in", name, value);
    }
    if (std::string problem = ScenarioInput::chooseUnit(selector, name, unit->getUnit());
        !problem.empty())
    {
        return problem;
    }
    const DoubleBinding& binding = *spinBox.binding();
    if (limitOf(binding) != value)
    {
        const std::string text =
            Strings::javaDoubleToString(absolute ? unit->toUnit(value) : value);
        if (std::string problem =
                ScenarioInput::typeValue(spinBox, &selector, unit->getUnit(), text, name);
            !problem.empty())
        {
            return problem;
        }
    }
    if (limitOf(binding) != value || isCaliber(binding.getCurrentUnit()) == absolute)
    {
        return std::format("{} reads {} {}", name, limitOf(binding),
                           binding.getCurrentUnit().getUnit());
    }
    return {};
}

/// Types the sought value @p value (SI) into @p dialog's field as a user does, in the unit its
/// selector shows when the value types exactly in it (else in one it does); what went wrong, or
/// "".
[[nodiscard]] std::string typeTheSoughtValue(const GeneralOptimizationDialog& dialog, double value)
{
    UnitSelector&     selector = dialog.seekUnitSelector();
    const Unit* const unit =
        exactUnitFor(selector.getUnitGroup(), selector.getSelectedUnit(), value);
    if (unit == nullptr)
    {
        return std::format("no unit to type the sought value {} in", value);
    }
    if (std::string problem = ScenarioInput::typeValue(
            dialog.seekSpinBox(), &selector, unit->getUnit(),
            Strings::javaDoubleToString(unit->toUnit(value)), "Seek value of");
        !problem.empty())
    {
        return problem;
    }
    return dialog.seekSpinBox().binding()->value() == value
               ? std::string()
               : std::format("the sought value is {}", dialog.seekSpinBox().binding()->value());
}

/// Chooses @p golden's simulation, parameter and goal in @p dialog's combo boxes (each only when
/// it shows another item), then types its sought value; what went wrong, or "".
[[nodiscard]] std::string chooseTheGoalAsAUser(const GeneralOptimizationDialog& dialog,
                                               const GoldenOptimizerCase&       golden)
{
    const int simulation = static_cast<int>(golden.simulationIndex);
    if (dialog.simulationCombo().currentIndex() != simulation)
    {
        if (std::string problem = ScenarioInput::chooseComboItem(
                dialog.simulationCombo(), simulation, "Optimize simulation:");
            !problem.empty())
        {
            return problem;
        }
    }
    if (dialog.selectedSimulation().getName() != golden.simulationName)
    {
        return std::format("the simulation {} is chosen", dialog.selectedSimulation().getName());
    }
    const int parameter =
        dialog.parameterCombo().findText(QtStrings::fromUtf8(golden.parameterName));
    if (parameter < 0)
    {
        return std::format("no parameter {}", golden.parameterName);
    }
    if (dialog.parameterCombo().currentIndex() != parameter)
    {
        if (std::string problem = ScenarioInput::chooseComboItem(dialog.parameterCombo(), parameter,
                                                                 "Optimized value:");
            !problem.empty())
        {
            return problem;
        }
    }
    const int goal = static_cast<int>(golden.goal);
    if (dialog.goalCombo().currentIndex() != goal)
    {
        if (std::string problem =
                ScenarioInput::chooseComboItem(dialog.goalCombo(), goal, "Optimization goal:");
            !problem.empty())
        {
            return problem;
        }
    }
    return golden.goal == QtRocket::Test::GoldenOptimizerGoal::SEEK
               ? typeTheSoughtValue(dialog, golden.seekValue)
               : std::string();
}

/// Sets @p golden's required stability in @p dialog as a user does (setLimitAsAUser()); what went
/// wrong, or "".
[[nodiscard]] std::string requireTheStabilityAsAUser(const GeneralOptimizationDialog& dialog,
                                                     const GoldenOptimizerCase&       golden)
{
    const QtRocket::Test::GoldenOptimizerDomain& domain  = golden.domain;
    const double                                 nan     = std::nan("");
    const double                                 minimum = domain.stability ? domain.minimum : nan;
    const double                                 maximum = domain.stability ? domain.maximum : nan;
    if (std::string problem =
            setLimitAsAUser(dialog.minimumStabilityBox(), dialog.minimumStabilitySpinBox(),
                            dialog.minimumStabilityUnitSelector(), minimum, domain.minAbsolute,
                            "Minimum stability:");
        !problem.empty())
    {
        return problem;
    }
    return setLimitAsAUser(dialog.maximumStabilityBox(), dialog.maximumStabilitySpinBox(),
                           dialog.maximumStabilityUnitSelector(), maximum, domain.maxAbsolute,
                           "Maximum stability:");
}

}  // namespace

std::string addGoldenModifierAsAUser(const GeneralOptimizationDialog& dialog,
                                     const GoldenOptimizerModifier&   wanted)
{
    const RocketComponent* const component =
        QtRocket::Test::componentAtGoldenPath(dialog.workingCopy().getRocket(), wanted.path);
    if (component == nullptr)
    {
        return std::format("no component at {}", wanted.path);
    }
    const std::shared_ptr<SimulationModifier> modifier =
        optimizationModifierOf(dialog.treeModel().modifiers(), *component, wanted.name);
    const QModelIndex index =
        modifier == nullptr ? QModelIndex() : dialog.treeModel().indexOf(*modifier);
    if (!index.isValid())
    {
        return std::format("{}: {} is not in the tree", wanted.component, wanted.name);
    }
    SimulationModifierTree& tree = dialog.tree();
    if (std::string problem = revealRow(tree, index); !problem.empty())
    {
        return std::format("{}: {}: {}", wanted.component, wanted.name, problem);
    }
    QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier,
                      tree.visualRect(index).center());
    if (tree.selectedModifiers() != std::vector<std::shared_ptr<SimulationModifier>>{modifier})
    {
        return std::format("a click on {}: {} selects something else", wanted.component,
                           wanted.name);
    }
    if (std::string problem = ScenarioInput::click(dialog.addButton(), "<- Add"); !problem.empty())
    {
        return problem;
    }
    return dialog.tableModel().contains(*modifier)
               ? std::string()
               : std::format("Add leaves {}: {} out of the table", wanted.component, wanted.name);
}

testing::AssertionResult holdsTheGoldensModifiers(const GeneralOptimizationDialog& dialog,
                                                  const GoldenOptimizerCase&       golden)
{
    if (dialog.tableModel().rowCount() != static_cast<int>(golden.modifiers.size()))
    {
        return testing::AssertionFailure() << dialog.tableModel().rowCount() << " rows";
    }
    for (std::size_t row = 0; row < golden.modifiers.size(); ++row)
    {
        if (const testing::AssertionResult same =
                isTheGoldensRow(dialog, static_cast<int>(row), golden.modifiers.at(row));
            !same)
        {
            return testing::AssertionFailure() << same.message();
        }
    }
    return testing::AssertionSuccess();
}

testing::AssertionResult setUpTheGoldenCaseAsAUser(const GeneralOptimizationDialog& dialog,
                                                   const GoldenOptimizerCase&       golden)
{
    for (const GoldenOptimizerModifier& wanted : golden.modifiers)
    {
        if (const std::string problem = addGoldenModifierAsAUser(dialog, wanted); !problem.empty())
        {
            return testing::AssertionFailure() << problem;
        }
    }
    if (const testing::AssertionResult rows = holdsTheGoldensModifiers(dialog, golden); !rows)
    {
        return testing::AssertionFailure() << rows.message();
    }
    if (const std::string problem = chooseTheGoalAsAUser(dialog, golden); !problem.empty())
    {
        return testing::AssertionFailure() << problem;
    }
    if (const std::string problem = requireTheStabilityAsAUser(dialog, golden); !problem.empty())
    {
        return testing::AssertionFailure() << problem;
    }
    return testing::AssertionSuccess();
}

testing::AssertionResult startTheRunAsAUser(const GeneralOptimizationDialog& dialog,
                                            OptimizationRunRecord&           record)
{
    if (const std::string problem =
            ScenarioInput::click(dialog.startButton(), "Start optimization");
        !problem.empty())
    {
        return testing::AssertionFailure() << problem;
    }
    OptimizationWorker* const worker = dialog.worker();
    if (worker == nullptr)
    {
        return testing::AssertionFailure() << "Start made no worker";
    }
    hearOptimizationRun(*worker, dialog, record);
    return testing::AssertionSuccess();
}

double modifierSIValueIn(const SimulationModifier& modifier, const Simulation& simulation)
{
    const Result<double> value = modifier.getCurrentSIValue(simulation);
    if (!value.has_value())
    {
        ADD_FAILURE() << value.error().message;
        return std::nan("");
    }
    return *value;
}

}  // namespace QtRocket::Gui::Test
