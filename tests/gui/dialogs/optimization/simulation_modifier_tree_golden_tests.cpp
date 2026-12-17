// The Rocket optimization dialog's tree of available parameters (SimulationModifierTree over its
// SimulationModifierTreeModel) and its table of the parameters to optimize
// (ParameterSelectionTableModel) against OpenRocket's: the gui-pins family "optimizer"
// (tests/data/goldens/gui/optimizer/optimizer.json, OptimizerPins.h), whose OptimizerDialogProbe
// walked the dialog over three examples, before and after the first, the second and the last
// modifier node of the tree (in pre-order) were selected and added with "Add". Every node of the
// tree in pre-order (its depth, kind, text, tool tip, class, style, whether it shows, is expanded,
// selected and chosen), the number of rows the tree shows, the modifiers added and the table's
// rows: their texts exactly, their values (Java's getValueAt(), the number in the unit) within a
// relative 1e-9 (an absolute 1e-15 for a value that is zero but for rounding), as the core's
// OptimizerModifiersGolden compares the modifiers' values. The design is the example's copy as
// the dialog makes it (OptimizationTestSupport.h), with the default units.

#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QFont>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/optimization/OptimizationTestSupport.h"
#include "optimization/OptimizerPins.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::OptimizerDialogPin;
using QtRocket::Test::OptimizerDialogStagePin;
using QtRocket::Test::OptimizerPins;
using QtRocket::Test::OptimizerTableRowPin;
using QtRocket::Test::OptimizerTreeNodePin;
using NodeKind  = SimulationModifierTreeModel::NodeKind;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

using SimulationModifierTreeGolden = Gui::Test::GuiTest;

/// The relative tolerance of the table's values, and the absolute one below which a value is
/// zero but for rounding (the core's OptimizerModifiersGolden's).
constexpr double kRelative = 1e-9;
constexpr double kAbsolute = 1e-15;

/// The dialog of the pins over @p file; a failure of the test and null when there is none.
[[nodiscard]] const OptimizerDialogPin* dialogPin(std::string_view file)
{
    const Result<OptimizerPins>& pins = QtRocket::Test::optimizerPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    const OptimizerDialogPin* const dialog = pins->dialog(file);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << file << ": no dialog in the pins";
    }
    return dialog;
}

/// The pins' name of @p kind.
[[nodiscard]] std::string_view kindName(NodeKind kind)
{
    switch (kind)
    {
        case NodeKind::COMPONENT:
            return "component";
        case NodeKind::GROUP:
            return "group";
        case NodeKind::MODIFIER:
            return "modifier";
    }
    return "?";
}

/// The pins' name of the style of the node at @p index (its font).
[[nodiscard]] std::string_view styleName(const QModelIndex& index)
{
    const auto font = index.data(Qt::FontRole).value<QFont>();
    if (font.italic())
    {
        return "italic";
    }
    return font.bold() ? "bold" : "plain";
}

/// Whether every ancestor of @p index is expanded in @p view (the rocket's row always shows).
[[nodiscard]] bool showsRow(const SimulationModifierTree& view, const QModelIndex& index)
{
    for (QModelIndex ancestor = index.parent(); ancestor.isValid(); ancestor = ancestor.parent())
    {
        if (!view.isExpanded(ancestor))
        {
            return false;
        }
    }
    return true;
}

/// What @p view shows of the subtree at @p index, at @p depth, appended to @p nodes in pre-order.
void appendShown(const SimulationModifierTree& view, const RocketComponent& rocket,
                 const QModelIndex& index, int depth, std::vector<OptimizerTreeNodePin>& nodes)
{
    const SimulationModifierTreeModel& model = view.modifierModel();
    OptimizerTreeNodePin               node;
    node.depth          = depth;
    const NodeKind kind = model.nodeKind(index);
    node.kind           = std::string(kindName(kind));
    node.text           = QtStrings::toUtf8(index.data().toString());
    if (const QVariant tip = index.data(Qt::ToolTipRole); tip.isValid())
    {
        node.tip = QtStrings::toUtf8(tip.toString());
    }
    if (kind == NodeKind::COMPONENT)
    {
        const RocketComponent* const component = rocket.findComponent(model.componentIdAt(index));
        node.className = component == nullptr ? "?" : std::string(className(component->kind()));
    }
    node.style    = std::string(styleName(index));
    node.visible  = showsRow(view, index);
    node.expanded = view.isExpanded(index);
    node.selected = view.selectionModel()->isSelected(index);
    if (kind == NodeKind::MODIFIER)
    {
        node.chosen = model.isChosen(index);
    }
    nodes.push_back(node);
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        appendShown(view, rocket, model.index(row, 0, index), depth + 1, nodes);
    }
}

/// What @p view shows of its whole tree, in pre-order.
[[nodiscard]] std::vector<OptimizerTreeNodePin> shownTree(const SimulationModifierTree& view,
                                                          const RocketComponent&        rocket)
{
    std::vector<OptimizerTreeNodePin>  nodes;
    const SimulationModifierTreeModel& model = view.modifierModel();
    for (int row = 0; row < model.rowCount(); ++row)
    {
        appendShown(view, rocket, model.index(row, 0), 0, nodes);
    }
    return nodes;
}

/// The first field in which @p actual differs from @p expected; empty when none does.
[[nodiscard]] std::string differenceOf(const OptimizerTreeNodePin& expected,
                                       const OptimizerTreeNodePin& actual)
{
    if (expected.depth != actual.depth || expected.kind != actual.kind ||
        expected.text != actual.text)
    {
        return "is " + actual.kind + " '" + actual.text + "' at " + std::to_string(actual.depth);
    }
    if (expected.tip != actual.tip)
    {
        return "has the tool tip '" + actual.tip.value_or("<none>") + "'";
    }
    if (expected.className != actual.className || expected.style != actual.style)
    {
        return "is of " + actual.className + ", " + actual.style;
    }
    if (expected.visible != actual.visible || expected.expanded != actual.expanded)
    {
        return std::string(actual.visible ? "shows" : "hides") +
               (actual.expanded ? ", expanded" : ", collapsed");
    }
    if (expected.selected != actual.selected || expected.chosen != actual.chosen)
    {
        return std::string(actual.selected ? "selected" : "not selected") +
               (actual.chosen.value_or(false) ? ", chosen" : ", not chosen");
    }
    return {};
}

/// Whether @p view shows the tree of @p stage: every node, and as many rows.
[[nodiscard]] testing::AssertionResult showsTheStagesTree(const SimulationModifierTree&  view,
                                                          const RocketComponent&         rocket,
                                                          const OptimizerDialogStagePin& stage)
{
    const std::vector<OptimizerTreeNodePin> shown = shownTree(view, rocket);
    if (shown.size() != stage.tree.size())
    {
        return testing::AssertionFailure() << shown.size() << " nodes, not " << stage.tree.size();
    }
    int visible = 0;
    for (std::size_t i = 0; i < shown.size(); ++i)
    {
        const OptimizerTreeNodePin& expected = stage.tree.at(i);
        if (const std::string difference = differenceOf(expected, shown.at(i)); !difference.empty())
        {
            return testing::AssertionFailure()
                   << "node " << i << " ('" << expected.text << "') " << difference;
        }
        visible += shown.at(i).visible ? 1 : 0;
    }
    // Java's root is shown: the rocket is the tree's one top-level row.
    if (!stage.rootVisible || view.modifierModel().rowCount() != 1 || visible != stage.treeRows)
    {
        return testing::AssertionFailure() << visible << " rows shown, not " << stage.treeRows;
    }
    return testing::AssertionSuccess();
}

/// Whether @p actual is @p expected (Java's text of a double) within kRelative.
[[nodiscard]] bool closeTableValue(std::string_view expected, double actual)
{
    const std::optional<double> value = Strings::javaParseDouble(expected);
    if (!value.has_value())
    {
        return false;
    }
    return std::abs(actual - *value) <= (kRelative * std::abs(*value)) + kAbsolute;
}

/// Whether the row @p row of @p table is @p pin: its texts exactly, its values within kRelative.
[[nodiscard]] testing::AssertionResult isTheRow(const ParameterSelectionTableModel& table, int row,
                                                const OptimizerTableRowPin& pin)
{
    if (pin.texts.size() != 4 || pin.values.size() != 4)
    {
        return testing::AssertionFailure() << "a pinned row of another size";
    }
    for (int column = 0; column < ParameterSelectionTableModel::kColumnCount; ++column)
    {
        const QModelIndex index  = table.index(row, column);
        const auto        cell   = static_cast<std::size_t>(column);
        const std::string text   = QtStrings::toUtf8(index.data(Qt::DisplayRole).toString());
        const QVariant    edited = index.data(Qt::EditRole);
        const bool        value  = column == ParameterSelectionTableModel::kParameterColumn
                                       ? QtStrings::toUtf8(edited.toString()) == pin.values.at(cell)
                                       : closeTableValue(pin.values.at(cell), edited.toDouble());
        if (text != pin.texts.at(cell) || !value)
        {
            return testing::AssertionFailure()
                   << "row " << row << ", column " << column << ": '" << text << "' ("
                   << QtStrings::toUtf8(edited.toString()) << "), not '" << pin.texts.at(cell)
                   << "' (" << pin.values.at(cell) << ")";
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p table holds the rows of @p stage, each showing an added modifier first.
[[nodiscard]] testing::AssertionResult holdsTheStagesRows(const ParameterSelectionTableModel& table,
                                                          const OptimizerDialogStagePin&      stage)
{
    if (table.rowCount() != static_cast<int>(stage.rows.size()) ||
        stage.added.size() != stage.rows.size())
    {
        return testing::AssertionFailure()
               << table.rowCount() << " rows, not " << stage.rows.size();
    }
    for (std::size_t row = 0; row < stage.rows.size(); ++row)
    {
        const auto shownRow = static_cast<int>(row);
        if (QtStrings::toUtf8(table.index(shownRow, 0).data().toString()) != stage.added.at(row))
        {
            return testing::AssertionFailure() << "row " << row << " is no " << stage.added.at(row);
        }
        const testing::AssertionResult same = isTheRow(table, shownRow, stage.rows.at(row));
        if (!same)
        {
            return testing::AssertionFailure() << same.message();
        }
    }
    return testing::AssertionSuccess();
}

/// The first, the second and the last modifier of @p model's tree in pre-order (the probe's
/// choice).
[[nodiscard]] Modifiers probesChoice(const SimulationModifierTreeModel& model)
{
    const std::vector<QModelIndex> rows = model.modifierIndexes();
    if (rows.size() < 3)
    {
        ADD_FAILURE() << "fewer than three modifiers";
        return {};
    }
    return {model.modifierAt(rows.at(0)), model.modifierAt(rows.at(1)),
            model.modifierAt(rows.at(rows.size() - 1))};
}

/// Whether the dialog over @p file shows OpenRocket's tree and table, before and after the
/// probe's three modifiers were added.
[[nodiscard]] testing::AssertionResult showsOpenRocketsTreeAndTable(std::string_view file)
{
    const OptimizerDialogPin* const pin = dialogPin(file);
    if (pin == nullptr)
    {
        return testing::AssertionFailure() << file << ": not pinned";
    }
    const std::optional<Gui::Test::OptimizationExample> example =
        Gui::Test::loadOptimizationExample(file);
    if (!example.has_value())
    {
        return testing::AssertionFailure() << file << ": not loaded";
    }
    const Simulation* const      simulation = example->firstSimulation();
    ParameterSelectionTableModel table([simulation] { return simulation; });
    SimulationModifierTreeModel  model(table);
    model.populate(example->rocket(), example->modifiers);
    SimulationModifierTree view(model);
    if (testing::AssertionResult before = showsTheStagesTree(view, example->rocket(), pin->before);
        !before)
    {
        return before << " (" << file << ", before)";
    }

    // Java: the selection's modifiers added with "Add" (getSelectedAvailableModifiers()).
    view.selectModifiers(probesChoice(model));
    table.addModifiers(view.selectedModifiers());
    if (testing::AssertionResult after = showsTheStagesTree(view, example->rocket(), pin->after);
        !after)
    {
        return after << " (" << file << ", after)";
    }
    if (testing::AssertionResult rows = holdsTheStagesRows(table, pin->after); !rows)
    {
        return rows << " (" << file << ")";
    }
    return testing::AssertionSuccess();
}

}  // namespace

TEST_F(SimulationModifierTreeGolden, IsOpenRocketsForASimpleModelRocket)
{
    EXPECT_TRUE(showsOpenRocketsTreeAndTable("A simple model rocket.ork"));
}

TEST_F(SimulationModifierTreeGolden, IsOpenRocketsForTheTwoStageHighPowerRocket)
{
    EXPECT_TRUE(showsOpenRocketsTreeAndTable("Two stage high power rocket.ork"));
}

TEST_F(SimulationModifierTreeGolden, IsOpenRocketsForThePodsAirframesAndWinglets)
{
    EXPECT_TRUE(showsOpenRocketsTreeAndTable("Pods--airframes and winglets.ork"));
}

}  // namespace QtRocket::Gui
