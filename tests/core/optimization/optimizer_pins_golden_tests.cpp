// The optimization services against OpenRocket's (the gui-pins family "optimizer",
// tests/data/goldens/gui/optimizer/optimizer.json; OptimizerPins.h): the simulation modifiers of
// the 16 example designs (DefaultSimulationModifierService over the copy of each, loaded and
// settled as the goldens load it, as the Rocket optimization dialog asks for them), the
// optimizable parameters (DefaultOptimizableParameterService), and the consistency of the
// dialog's part of the table with QtRocket's services (its parameter combo, its modifier tree),
// which run 3's dialog compares with. Kinds, keys, texts and unit groups exactly; the numbers
// within a relative 1e-9 (an absolute 1e-15 for a value that is zero but for rounding). The table
// holds QtRocket's fix of OpenRocket bug 167, applied by its generator (toolFixes).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/DefaultOptimizableParameterService.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"
#include "goldens/SwingEntryPin.h"
#include "optimization/OptimizerPins.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::DefaultOptimizableParameterService;
using QtRocket::DefaultSimulationModifierService;
using QtRocket::OpenRocketDocument;
using QtRocket::OptimizableParameter;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::Simulation;
using QtRocket::SimulationModifier;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::OptimizerDesignPin;
using QtRocket::Test::OptimizerDialogPin;
using QtRocket::Test::OptimizerModifierPin;
using QtRocket::Test::OptimizerPins;
using QtRocket::Test::OptimizerTreeNodePin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// The relative tolerance of the numbers, and the absolute one below which a value is zero but
/// for rounding.
constexpr double kRelative = 1e-9;
constexpr double kAbsolute = 1e-15;

/// The table; a failure of the test and null when it cannot be read.
[[nodiscard]] const OptimizerPins* pins()
{
    const Result<OptimizerPins>& pins = QtRocket::Test::optimizerPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// An example as the dialog sees it: loaded and settled as the goldens load it, and its copy
/// (OpenRocketDocument::copy(), settled), whose modifiers the dialog asks the service for.
struct ExampleCopy
{
    QtRocket::LoadedDocument            loaded;
    std::unique_ptr<OpenRocketDocument> copy;
};

/// @p example as ExampleCopy; nullopt, and a failure of the test, when it does not load.
[[nodiscard]] std::optional<ExampleCopy> loadExampleCopy(const GoldenExample& example)
{
    Result<QtRocket::LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(example);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << example.file << ": " << loaded.error().message;
        return std::nullopt;
    }
    ExampleCopy result{.loaded = std::move(*loaded), .copy = nullptr};
    result.copy = result.loaded.document->copy();
    if (!QtRocket::settleAutomaticDimensions(result.copy->getRocket()).has_value())
    {
        ADD_FAILURE() << example.file << ": the copy does not settle";
        return std::nullopt;
    }
    return result;
}

/// Whether @p actual is @p expected within kRelative (kAbsolute near zero; NaN equals NaN).
[[nodiscard]] bool closeOptimizerValue(double expected, double actual)
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) && std::isnan(actual);
    }
    return std::abs(actual - expected) <= (kRelative * std::abs(expected)) + kAbsolute;
}

/// The child indices from the rocket down to @p component.
[[nodiscard]] std::vector<int> treePathOf(const RocketComponent& component)
{
    std::vector<int> path;
    for (const RocketComponent* c = &component; c->getParent() != nullptr; c = c->getParent())
    {
        path.push_back(static_cast<int>(c->getParent()->getChildPosition(c).value_or(0)));
    }
    std::ranges::reverse(path);
    return path;
}

/// Where @p actual differs from @p pin in its component, texts and unit group (empty when they
/// are the same).
[[nodiscard]] std::string textDifferences(const SimulationModifier&   actual,
                                          const RocketComponent&      component,
                                          const OptimizerModifierPin& pin)
{
    std::string differences;
    const auto  differ = [&differences](std::string_view what, const std::string& expected,
                                        const std::string& found) {
        if (expected != found)
        {
            differences += std::format(" {}: {} not {};", what, found, expected);
        }
    };
    differ("component", pin.component, component.getName());
    differ("class", pin.className, std::string(QtRocket::className(component.kind())));
    differ("key", pin.key, actual.getNameKey());
    differ("description key", pin.descriptionKey, actual.getDescriptionKey());
    differ("name", pin.name, actual.getName());
    differ("description", pin.description, actual.getDescription());
    if (treePathOf(component) != pin.path)
    {
        differences += " path;";
    }
    if (actual.getUnitGroup() != pin.unitGroup)
    {
        differences += std::format(" unit group not {};", pin.unitGroupName);
    }
    return differences;
}

/// Where @p actual differs from @p pin in its numbers: the range, the value the default range is
/// made from (in @p rangeSimulation) and the current value in @p first (empty when the same).
[[nodiscard]] std::string numberDifferences(const SimulationModifier&   actual,
                                            const OptimizerModifierPin& pin,
                                            const Simulation&           rangeSimulation,
                                            const Simulation*           first)
{
    std::string differences;
    const auto  differ = [&differences](std::string_view what, double expected, double found) {
        if (!closeOptimizerValue(expected, found))
        {
            differences += std::format(" {}: {:.17g} not {:.17g};", what, found, expected);
        }
    };
    differ("min", pin.min, actual.getMinValue());
    differ("max", pin.max, actual.getMaxValue());
    differ("rangeBase", pin.rangeBase,
           actual.getCurrentSIValue(rangeSimulation).value_or(std::nan("")));
    if (pin.current.has_value() != (first != nullptr))
    {
        differences += " current;";
    }
    else if (first != nullptr)
    {
        differ("current", pin.current.value_or(std::nan("")),
               actual.getCurrentSIValue(*first).value_or(std::nan("")));
    }
    return differences;
}

/// Whether QtRocket's modifiers of @p example's copy are those of @p pin, in order.
[[nodiscard]] testing::AssertionResult sameModifiers(const GoldenExample&      example,
                                                     const OptimizerDesignPin& pin)
{
    std::optional<ExampleCopy> loaded = loadExampleCopy(example);
    if (!loaded.has_value())
    {
        return testing::AssertionFailure() << "not loaded";
    }
    OpenRocketDocument& copy      = *loaded->copy;
    const Modifiers     modifiers = DefaultSimulationModifierService::getModifiers(copy);
    if (copy.getSimulationCount() != static_cast<std::size_t>(pin.simulations) ||
        modifiers.size() != pin.modifiers.size())
    {
        return testing::AssertionFailure()
               << modifiers.size() << " modifiers, not " << pin.modifiers.size();
    }
    const Simulation                  rangeSimulation(copy.getRocket());
    const std::shared_ptr<Simulation> first =
        copy.getSimulationCount() == 0 ? nullptr : copy.getSimulation(0);
    std::string failures;
    for (std::size_t i = 0; i < modifiers.size(); ++i)
    {
        const RocketComponent* const component =
            copy.getRocket().findComponent(modifiers[i]->getRelatedComponent().id);
        if (component == nullptr)
        {
            failures += std::format("\n  {}: no component", i);
            continue;
        }
        const std::string differences =
            textDifferences(*modifiers[i], *component, pin.modifiers[i]) +
            numberDifferences(*modifiers[i], pin.modifiers[i], rangeSimulation, first.get());
        if (!differences.empty())
        {
            failures += std::format("\n  {} ({} {}):{}", i, pin.modifiers[i].component,
                                    pin.modifiers[i].key, differences);
        }
    }
    if (!failures.empty())
    {
        return testing::AssertionFailure() << failures;
    }
    return testing::AssertionSuccess();
}

/// Whether @p table's designs are the examples, in their order, with 781 modifiers in all (the
/// scout's count, handoff/m7-scout/optimizer.txt).
[[nodiscard]] testing::AssertionResult holdTheExamples(const OptimizerPins& table)
{
    const std::vector<GoldenExample>& examples = QtRocket::Test::goldenExamples();
    if (table.designs.size() != examples.size())
    {
        return testing::AssertionFailure() << table.designs.size() << " designs";
    }
    std::size_t count = 0;
    for (std::size_t i = 0; i < table.designs.size(); ++i)
    {
        if (table.designs[i].file != examples[i].file)
        {
            return testing::AssertionFailure() << "design " << i << " is " << table.designs[i].file;
        }
        count += table.designs[i].modifiers.size();
    }
    if (count != 781)
    {
        return testing::AssertionFailure() << count << " modifiers";
    }
    return testing::AssertionSuccess();
}

TEST(OptimizerPins, HoldTheSixteenExamplesTheParametersAndThreeDialogs)
{
    const OptimizerPins* const table = pins();
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(table->commit.size(), 40U);
    EXPECT_EQ(table->lengthUnit, "cm");
    EXPECT_EQ(table->parameters.size(), 9U);
    EXPECT_TRUE(holdTheExamples(*table));
    ASSERT_EQ(table->dialogs.size(), 3U);
    EXPECT_NE(table->dialog("A simple model rocket.ork"), nullptr);
    EXPECT_NE(table->dialog("Two stage high power rocket.ork"), nullptr);
    EXPECT_NE(table->dialog("Pods--airframes and winglets.ork"), nullptr);
}

// The table's names of the unit groups are the declaration order of UnitGroupId.
TEST(OptimizerPins, NameEveryUnitGroup)
{
    EXPECT_EQ(QtRocket::Test::unitGroupIdOfJavaName("LENGTH"), QtRocket::UnitGroupId::LENGTH);
    EXPECT_EQ(QtRocket::Test::unitGroupIdOfJavaName("STABILITY_CALIBERS"),
              QtRocket::UnitGroupId::STABILITY_CALIBERS);
    EXPECT_EQ(QtRocket::Test::unitGroupIdOfJavaName("STROKE_WIDTH"),
              QtRocket::UnitGroupId::STROKE_WIDTH);
    EXPECT_EQ(QtRocket::Test::unitGroupIdOfJavaName("UNITS_LENGTH"), std::nullopt);
}

TEST(OptimizerPins, RefuseAnotherSchema)
{
    const Result<OptimizerPins> parsed = QtRocket::Test::parseOptimizerPinsText(
        R"({"schema": "optimizer", "schemaVersion": 2, "generator": "", "openrocket": {"commit": ""},
            "units": {"length": "cm"}, "parameters": [], "designs": [], "dialogs": [],
            "toolFixes": []})");
    ASSERT_FALSE(parsed.has_value());
    EXPECT_EQ(parsed.error().code, QtRocket::ErrorCode::PARSE);
    EXPECT_FALSE(QtRocket::Test::parseOptimizerPinsText("[").has_value());
}

// DefaultSimulationModifierService over the copy of each example gives OpenRocket's modifiers, in
// its order (one process: the motor database is read once).
/// Whether QtRocket's modifiers of every example are those of @p table.
[[nodiscard]] testing::AssertionResult sameModifiersOfEveryExample(const OptimizerPins& table)
{
    testing::AssertionResult result = testing::AssertionSuccess();
    for (const GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        const OptimizerDesignPin* const pin = table.design(example.file);
        if (pin == nullptr)
        {
            return testing::AssertionFailure() << example.file << ": not in the table";
        }
        const testing::AssertionResult same = sameModifiers(example, *pin);
        if (!same)
        {
            result = testing::AssertionFailure() << result.message() << "\n"
                                                 << example.file << ":" << same.message();
        }
    }
    return result;
}

TEST(OptimizerModifiersGolden, AreOpenRocketsForEveryExample)
{
    const OptimizerPins* const table = pins();
    ASSERT_NE(table, nullptr);
    EXPECT_TRUE(sameModifiersOfEveryExample(*table));
}

/// Whether @p modifier is a bug 167 entry of the table: OpenRocket's range the singular [2v, 2v]
/// of a negative v, QtRocket's [2v, v / 2].
[[nodiscard]] testing::AssertionResult isBug167Fix(const OptimizerModifierPin& modifier)
{
    const double v = modifier.rangeBase;
    if (!(v < 0.0) || modifier.javaMin.value_or(2 * v) != 2 * v ||
        modifier.javaMax.value_or(2 * v) != 2 * v || modifier.min != 2 * v || modifier.max != v / 2)
    {
        return testing::AssertionFailure() << modifier.component << " " << modifier.key << ": ["
                                           << modifier.min << ", " << modifier.max << "] of " << v;
    }
    return testing::AssertionSuccess();
}

/// The pointers of the values the fix of bug 167 changed in @p table: each modifier's "min" or
/// "max" that has a Java value beside it.
[[nodiscard]] std::vector<std::string> bug167Entries(const OptimizerPins& table)
{
    std::vector<std::string> entries;
    for (std::size_t i = 0; i < table.designs.size(); ++i)
    {
        for (std::size_t j = 0; j < table.designs[i].modifiers.size(); ++j)
        {
            const OptimizerModifierPin& modifier = table.designs[i].modifiers[j];
            if (modifier.javaMin.has_value())
            {
                entries.push_back(std::format("/designs/{}/modifiers/{}/min", i, j));
            }
            if (modifier.javaMax.has_value())
            {
                entries.push_back(std::format("/designs/{}/modifiers/{}/max", i, j));
            }
        }
    }
    return entries;
}

// OpenRocket bug 167, the table's one tool fix: where OpenRocket's default range of a negative
// value is the singular [2v, 2v], the table holds QtRocket's [2v, v / 2] (the cant angle of
// "Simulation extensions"' CONTROL fin set), which the test above gives.
/// The modifiers of @p table with Java's values beside QtRocket's.
[[nodiscard]] std::vector<const OptimizerModifierPin*> fixedModifiers(const OptimizerPins& table)
{
    std::vector<const OptimizerModifierPin*> fixed;
    for (const OptimizerDesignPin& design : table.designs)
    {
        for (const OptimizerModifierPin& modifier : design.modifiers)
        {
            if (modifier.javaMin.has_value() || modifier.javaMax.has_value())
            {
                fixed.push_back(&modifier);
            }
        }
    }
    return fixed;
}

TEST(OptimizerModifiersGolden, HoldQtRocketsFixOfBug167)
{
    const OptimizerPins* const table = pins();
    ASSERT_NE(table, nullptr);
    const std::vector<const OptimizerModifierPin*> fixed = fixedModifiers(*table);
    ASSERT_EQ(fixed.size(), 1U);
    EXPECT_TRUE(isBug167Fix(*fixed.front()));
    EXPECT_EQ(fixed.front()->component, "CONTROL");
    ASSERT_EQ(table->toolFixes.size(), 1U);
    EXPECT_EQ(table->toolFixes.front().bug, 167);
    EXPECT_EQ(table->toolFixes.front().entries, bug167Entries(*table));
}

// DefaultOptimizableParameterService gives OpenRocket's parameters, in its order, with the
// default units' names.
/// Whether QtRocket's parameters are those of @p table, in its order.
[[nodiscard]] testing::AssertionResult sameParameters(const OptimizerPins& table)
{
    const std::vector<std::shared_ptr<const OptimizableParameter>> parameters =
        DefaultOptimizableParameterService::getParameters(0.3);
    if (parameters.size() != table.parameters.size())
    {
        return testing::AssertionFailure() << parameters.size() << " parameters";
    }
    for (std::size_t i = 0; i < parameters.size(); ++i)
    {
        const QtRocket::Test::OptimizerParameterPin& pin = table.parameters[i];
        if (parameters[i]->getName() != pin.name || parameters[i]->getNameKey() != pin.key ||
            std::string(parameters[i]->getNameKey()) != pin.className + ".name" ||
            parameters[i]->getUnitGroup() != pin.unitGroup)
        {
            return testing::AssertionFailure() << "parameter " << i << " is "
                                               << parameters[i]->getName() << ", not " << pin.name;
        }
    }
    return testing::AssertionSuccess();
}

TEST(OptimizerParametersGolden, AreOpenRockets)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const OptimizerPins* const              table = pins();
    ASSERT_NE(table, nullptr);
    EXPECT_TRUE(sameParameters(*table));
}

/// The entries of @p walk of @p kind.
[[nodiscard]] std::vector<const SwingEntryPin*> entriesOf(const std::vector<SwingEntryPin>& walk,
                                                          SwingEntryKind                    kind)
{
    std::vector<const SwingEntryPin*> entries;
    for (const SwingEntryPin& entry : walk)
    {
        if (entry.kind == kind)
        {
            entries.push_back(&entry);
        }
    }
    return entries;
}

// The dialog's combo of the optimized value lists QtRocket's parameters sorted by name
// (GeneralOptimizationDialog.java:1011, Comparator.comparing(getName)), "Apogee altitude" first.
/// The names of QtRocket's parameters sorted by name (Java's String.compareTo, a stable sort).
[[nodiscard]] std::vector<std::string> sortedParameterNames()
{
    std::vector<std::string> names;
    for (const std::shared_ptr<const OptimizableParameter>& parameter :
         DefaultOptimizableParameterService::getParameters(0.3))
    {
        names.push_back(parameter->getName());
    }
    std::ranges::stable_sort(names);
    return names;
}

/// Whether the combo of the optimized value of @p dialog's walk lists @p names, the first one
/// selected.
[[nodiscard]] testing::AssertionResult listsTheParameters(const OptimizerDialogPin&       dialog,
                                                          const std::vector<std::string>& names)
{
    for (const SwingEntryPin* const combo : entriesOf(dialog.before.walk, SwingEntryKind::COMBO))
    {
        if (combo->key() == "MaximumAltitudeParameter.name")
        {
            if (combo->items != names || combo->selectedIndex != 0)
            {
                return testing::AssertionFailure() << dialog.file << ": another list";
            }
            return testing::AssertionSuccess();
        }
    }
    return testing::AssertionFailure() << dialog.file << ": no combo of the optimized value";
}

TEST(OptimizerDialogsGolden, ListTheParametersByName)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const OptimizerPins* const              table = pins();
    ASSERT_NE(table, nullptr);
    const std::vector<std::string> names = sortedParameterNames();
    for (const OptimizerDialogPin& dialog : table->dialogs)
    {
        EXPECT_TRUE(listsTheParameters(dialog, names));
    }
}

/// A node of a tree at @p depth of @p kind showing @p text.
[[nodiscard]] OptimizerTreeNodePin treeNode(int depth, std::string kind, std::string text)
{
    OptimizerTreeNodePin node;
    node.depth = depth;
    node.kind  = std::move(kind);
    node.text  = std::move(text);
    return node;
}

/// The modifier tree of GeneralOptimizationDialog's SimulationModifierTree.populateTree() over
/// @p modifiers of @p component, @p depth its depth: the component, its modifiers sorted by name
/// (GeneralOptimizationDialog.java:1023-1025, a stable sort) under an "Optimization Parameters"
/// node when it has children, then its children.
void appendTree(std::vector<OptimizerTreeNodePin>& tree, const RocketComponent& component,
                int depth, const Modifiers& modifiers)
{
    tree.push_back(treeNode(depth, "component", component.getName()));
    tree.back().className = std::string(QtRocket::className(component.kind()));
    std::vector<const SimulationModifier*> own;
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        if (modifier->getRelatedComponent().id == component.getId())
        {
            own.push_back(modifier.get());
        }
    }
    std::ranges::stable_sort(own, {}, &SimulationModifier::getName);
    int modifierDepth = depth + 1;
    if (!own.empty() && component.getChildCount() > 0)
    {
        tree.push_back(treeNode(depth + 1, "group", "Optimization Parameters"));
        modifierDepth = depth + 2;
    }
    for (const SimulationModifier* const modifier : own)
    {
        tree.push_back(treeNode(modifierDepth, "modifier", modifier->getName()));
        tree.back().tip = modifier->getDescription();
    }
    for (const RocketComponent* const child : component.getChildren())
    {
        appendTree(tree, *child, depth + 1, modifiers);
    }
}

/// Whether @p actual's nodes are @p expected's in depth, kind, text, class and a modifier's tip.
[[nodiscard]] testing::AssertionResult sameTree(const std::vector<OptimizerTreeNodePin>& expected,
                                                const std::vector<OptimizerTreeNodePin>& actual)
{
    if (expected.size() != actual.size())
    {
        return testing::AssertionFailure() << actual.size() << " nodes, not " << expected.size();
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const OptimizerTreeNodePin& e = expected[i];
        const OptimizerTreeNodePin& a = actual[i];
        if (e.depth != a.depth || e.kind != a.kind || e.text != a.text ||
            e.className != a.className || (e.kind == "modifier" && e.tip != a.tip))
        {
            return testing::AssertionFailure() << "node " << i << " is " << a.kind << " " << a.text
                                               << ", not " << e.kind << " " << e.text;
        }
    }
    return testing::AssertionSuccess();
}

// The dialog's modifier tree shows QtRocket's modifiers of the design's copy, each component's
// sorted by name, as SimulationModifierTree builds it.
/// Whether @p dialog's trees, before and after adding modifiers, show QtRocket's modifiers of the
/// copy of its example.
[[nodiscard]] testing::AssertionResult treesShowTheModifiers(const OptimizerDialogPin& dialog)
{
    const GoldenExample* const example = QtRocket::Test::findGoldenExample(dialog.file);
    if (example == nullptr)
    {
        return testing::AssertionFailure() << dialog.file << ": no example";
    }
    std::optional<ExampleCopy> loaded = loadExampleCopy(*example);
    if (!loaded.has_value())
    {
        return testing::AssertionFailure() << dialog.file << ": not loaded";
    }
    OpenRocketDocument& copy      = *loaded.value().copy;
    const Modifiers     modifiers = DefaultSimulationModifierService::getModifiers(copy);
    std::vector<OptimizerTreeNodePin> expected;
    appendTree(expected, copy.getRocket(), 0, modifiers);
    testing::AssertionResult before = sameTree(expected, dialog.before.tree);
    if (!before)
    {
        return before << " (" << dialog.file << ", before)";
    }
    testing::AssertionResult after = sameTree(expected, dialog.after.tree);
    if (!after)
    {
        return after << " (" << dialog.file << ", after)";
    }
    return testing::AssertionSuccess();
}

TEST(OptimizerDialogsGolden, TreesShowTheServicesModifiers)
{
    const OptimizerPins* const table = pins();
    ASSERT_NE(table, nullptr);
    for (const OptimizerDialogPin& dialog : table->dialogs)
    {
        EXPECT_TRUE(treesShowTheModifiers(dialog));
    }
}

// The walks are there and readable: the dialog's title, its table before and after three
// modifiers were added, their rows.
/// The one table of @p walk, or null.
[[nodiscard]] const SwingEntryPin* tableOf(const std::vector<SwingEntryPin>& walk)
{
    const std::vector<const SwingEntryPin*> tables = entriesOf(walk, SwingEntryKind::TABLE);
    return tables.size() == 1 ? tables.front() : nullptr;
}

/// Whether @p dialog is the dialog with its table empty before and three rows after (each
/// showing an added modifier first).
[[nodiscard]] testing::AssertionResult holdsTheTables(const OptimizerDialogPin& dialog)
{
    const SwingEntryPin* const before = tableOf(dialog.before.walk);
    const SwingEntryPin* const after  = tableOf(dialog.after.walk);
    if (dialog.title != "Rocket optimization" || dialog.modal || before == nullptr ||
        after == nullptr)
    {
        return testing::AssertionFailure() << dialog.file << ": not the dialog with its table";
    }
    if (before->columns != std::vector<std::string>{"Parameter", "Current", "Minimum", "Maximum"} ||
        before->rows != 0 || after->rows != 3 || dialog.after.rows.size() != 3 ||
        dialog.after.added.size() != 3 || dialog.after.selectedRow != 0)
    {
        return testing::AssertionFailure() << dialog.file << ": not the tables";
    }
    for (std::size_t i = 0; i < dialog.after.rows.size(); ++i)
    {
        const std::vector<std::string>& texts = dialog.after.rows[i].texts;
        if (texts.size() != 4 || texts.front() != dialog.after.added[i])
        {
            return testing::AssertionFailure() << dialog.file << ": row " << i;
        }
    }
    return testing::AssertionSuccess();
}

TEST(OptimizerDialogsGolden, HoldTheDialogsBeforeAndAfterAddingModifiers)
{
    const OptimizerPins* const table = pins();
    ASSERT_NE(table, nullptr);
    for (const OptimizerDialogPin& dialog : table->dialogs)
    {
        EXPECT_TRUE(holdsTheTables(dialog));
    }
}

}  // namespace
