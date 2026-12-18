// The gui-pins family custom-expressions (CustomExpressionsDialogPins.h; Milestone 7, run 4, part
// T2) against QtRocket's core: its designs, which OpenRocket saved, load in QtRocket with
// OpenRocket's expressions and without a warning; the LEDs OpenRocket's Expression Builder shows
// for each row's expression are QtRocket's checks of it (CustomExpression's checkName(),
// checkUnit() and checkSymbol(), checkExpression() over the document's other types, as
// ExpressionBuilderDialog lights them); the units a row's unit selector offers are its expression's
// type's unit group's; and the custom types of the run OpenRocket flew are the expressions' types.
// The GUI's exit CustomExpressionsExitGolden compares QtRocket's dialogs with the same table. The
// symbols are the table's own (qtrProbe..., qtrExit...).

#include <cstddef>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightDataTypeGroup.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/unit/FixedUnitGroup.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "simulation/customexpression/CustomExpressionsDialogPins.h"

namespace QtRocket::Test
{
namespace
{

/// The table, or an empty one after a test failure.
[[nodiscard]] const CustomExpressionsDialogPins& pins()
{
    static const CustomExpressionsDialogPins   kEmpty;
    const Result<CustomExpressionsDialogPins>& loaded = customExpressionsDialogPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return kEmpty;
    }
    return *loaded;
}

/// The design @p pin as QtRocket loads it (the six presets of the examples, the bundled motors), or
/// null after a test failure.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> loadPinnedDesign(const CEDialogDesignPin& pin)
{
    const DesignFileEnvironment environment;
    Result<LoadedDocument> loaded = GeneralRocketLoader(environment.context()).load(pin.path());
    if (!loaded.has_value())
    {
        ADD_FAILURE() << pin.name << ": " << loaded.error().toString();
        return nullptr;
    }
    if (!loaded->warnings.empty())
    {
        ADD_FAILURE() << pin.name << ": the load gave warnings";
    }
    return std::move(loaded->document);
}

/// The expression of @p pin.
[[nodiscard]] CustomExpression expressionOfPin(const CEDialogExpressionPin& pin)
{
    return {pin.name, pin.symbol, pin.unit, pin.expression};
}

/// The names of the units of @p group, in its order; a FixedUnitGroup's one unit (its
/// getUnitCount() is 1 but it holds no unit, as Java's: the probe reads its getDefaultUnit()).
[[nodiscard]] std::vector<std::string> unitNamesOf(const UnitGroup& group)
{
    if (const auto* const fixed = dynamic_cast<const FixedUnitGroup*>(&group); fixed != nullptr)
    {
        return {fixed->getDefaultUnit().getUnit()};
    }
    std::vector<std::string> names;
    names.reserve(static_cast<std::size_t>(group.getUnitCount()));
    for (int i = 0; i < group.getUnitCount(); ++i)
    {
        names.push_back(group.getUnit(i).getUnit());
    }
    return names;
}

/// Whether QtRocket's load of @p pin is the design OpenRocket loaded: its rocket, its number of
/// simulations and its expressions.
[[nodiscard]] testing::AssertionResult opensAsOpenRocketLoadedIt(const CEDialogDesignPin& pin)
{
    const std::unique_ptr<OpenRocketDocument> document = loadPinnedDesign(pin);
    if (document == nullptr)
    {
        return testing::AssertionFailure() << pin.name << " does not load";
    }
    if (document->getRocket().getName() != pin.rocket ||
        document->getSimulationCount() != pin.simulations)
    {
        return testing::AssertionFailure()
               << pin.name << ": the rocket " << document->getRocket().getName() << " with "
               << document->getSimulationCount() << " simulations";
    }
    std::vector<CustomExpression> expected;
    expected.reserve(pin.expressions.size());
    for (const CEDialogExpressionPin& expression : pin.expressions)
    {
        expected.push_back(expressionOfPin(expression));
    }
    if (document->getCustomExpressions() != expected)
    {
        return testing::AssertionFailure() << pin.name << ": not OpenRocket's expressions";
    }
    return testing::AssertionSuccess();
}

/// Whether the LEDs of the builders of @p pin are QtRocket's checks of the rows' expressions, in
/// QtRocket's load of the design: the name's checkName(), the symbol and unit's checkUnit() and
/// checkSymbol(), the expression's checkExpression(), each over the document's types but the
/// expression's own (ExpressionBuilderDialog's), and OK enabled when all three are green.
[[nodiscard]] testing::AssertionResult ledsAreQtRocketsChecks(const CEDialogDesignPin& pin)
{
    const std::unique_ptr<OpenRocketDocument> document = loadPinnedDesign(pin);
    if (document == nullptr || pin.builders.size() != document->getCustomExpressions().size())
    {
        return testing::AssertionFailure() << pin.name << ": no builder per expression";
    }
    const std::vector<const FlightDataType*> types = document->getFlightDataTypes();
    for (const CEDialogBuilderPin& builder : pin.builders)
    {
        const CustomExpression& expression = document->getCustomExpressions().at(builder.row);
        const std::vector<const FlightDataType*> others =
            CustomExpression::otherTypes(types, expression);
        const bool name      = expression.checkName(others);
        const bool unit      = expression.checkUnit() && expression.checkSymbol(others);
        const bool evaluates = expression.checkExpression(others);
        if (name != builder.nameLed || unit != builder.unitLed ||
            evaluates != builder.expressionLed)
        {
            return testing::AssertionFailure() << std::format(
                       "{} row {}: QtRocket's checks {} {} {}, OpenRocket's LEDs {} {} {}",
                       pin.name, builder.row, name, unit, evaluates, builder.nameLed,
                       builder.unitLed, builder.expressionLed);
        }
    }
    return testing::AssertionSuccess();
}

/// Whether the unit selector of each row of @p pin offers the units of the row's expression's
/// type's unit group, its default unit shown.
[[nodiscard]] testing::AssertionResult rowUnitsAreTheTypesGroups(const CEDialogDesignPin& pin)
{
    for (std::size_t i = 0; i < pin.rows.size(); ++i)
    {
        const CustomExpression expression = expressionOfPin(pin.expressions.at(i));
        const FlightDataType&  type       = expression.getType();
        const UnitGroup&       group      = type.getUnitGroup();
        if (unitNamesOf(group) != pin.rows[i].units ||
            group.getDefaultUnit().getUnit() != pin.rows[i].unit)
        {
            return testing::AssertionFailure()
                   << pin.name << " row " << i << ": QtRocket's units of "
                   << pin.expressions.at(i).unit << " shown as "
                   << group.getDefaultUnit().getUnit();
        }
    }
    return testing::AssertionSuccess();
}

/// Whether the types of OpenRocket's run of @p pin in the group Custom are the Coriolis
/// acceleration (a built-in type of that group) and the expressions' types (getType()), in the
/// expressions' order: the name, the symbol, the default unit and the units.
[[nodiscard]] testing::AssertionResult customTypesAreTheExpressions(const CEDialogDesignPin& pin)
{
    if (!pin.run.has_value())
    {
        return testing::AssertionFailure() << pin.name << " has no run";
    }
    std::vector<const CEDialogTypePin*> custom;
    for (const CEDialogTypePin& type : pin.run->types)
    {
        if (type.group == displayName(FlightDataTypeGroup::CUSTOM))
        {
            custom.push_back(&type);
        }
    }
    if (custom.size() != pin.expressions.size() + 1 ||
        custom.front()->symbol !=
            FlightDataType::builtin(FlightDataTypeId::TYPE_CORIOLIS_ACCELERATION).getSymbol())
    {
        return testing::AssertionFailure() << pin.name << ": " << custom.size() << " custom types";
    }
    for (std::size_t i = 0; i < pin.expressions.size(); ++i)
    {
        const CustomExpression expression = expressionOfPin(pin.expressions[i]);
        const FlightDataType&  type       = expression.getType();
        const CEDialogTypePin& pinned     = *custom[i + 1];
        if (type.getName() != pinned.name || type.getSymbol() != pinned.symbol ||
            type.getUnitGroup().getDefaultUnit().getUnit() != pinned.unit ||
            unitNamesOf(type.getUnitGroup()) != pinned.units)
        {
            return testing::AssertionFailure()
                   << pin.name << ": the type of " << pinned.name << " is not QtRocket's";
        }
    }
    return testing::AssertionSuccess();
}

TEST(CustomExpressionsDialogPinsGolden, TheTableHasItsThreeDesignsAndOneRun)
{
    const CustomExpressionsDialogPins& table = pins();
    ASSERT_EQ(table.designs.size(), 3U);
    EXPECT_EQ(table.designs[0].name, "builder-probe");
    EXPECT_EQ(table.designs[1].name, "simple-model-rocket");
    EXPECT_EQ(table.designs[2].name, "unparsable");
    EXPECT_EQ(table.dialog.buttons.size(), 3U);
    EXPECT_FALSE(table.designs[0].run.has_value());
    EXPECT_TRUE(table.designs[1].run.has_value());
    EXPECT_FALSE(table.designs[2].run.has_value());
    EXPECT_EQ(table.designs[1].rocket, "A simple model rocket");
}

TEST(CustomExpressionsDialogPinsGolden, EveryDesignOpensWithOpenRocketsExpressions)
{
    for (const CEDialogDesignPin& design : pins().designs)
    {
        EXPECT_TRUE(opensAsOpenRocketLoadedIt(design));
    }
}

TEST(CustomExpressionsDialogPinsGolden, TheBuildersLedsAreQtRocketsChecks)
{
    for (const CEDialogDesignPin& design : pins().designs)
    {
        EXPECT_TRUE(ledsAreQtRocketsChecks(design));
    }
}

TEST(CustomExpressionsDialogPinsGolden, TheRowsUnitsAreTheirTypesUnitGroups)
{
    for (const CEDialogDesignPin& design : pins().designs)
    {
        EXPECT_TRUE(rowUnitsAreTheTypesGroups(design));
    }
}

TEST(CustomExpressionsDialogPinsGolden, TheRunsCustomTypesAreTheExpressionsTypes)
{
    const CEDialogDesignPin* const design = pins().design("simple-model-rocket");
    ASSERT_NE(design, nullptr);
    EXPECT_TRUE(customTypesAreTheExpressions(*design));
}

// The reader refuses a table of another family (or schema version).
TEST(CustomExpressionsDialogPinsGolden, RefuseAnotherSchema)
{
    nlohmann::json document                          = nlohmann::json::object();
    document["schema"]                               = "component-analysis";
    document["schemaVersion"]                        = 1;
    document["generator"]                            = "";
    document["openrocket"]                           = {{"commit", ""}};
    document["dialog"]                               = nlohmann::json::object();
    document["designs"]                              = nlohmann::json::array();
    const Result<CustomExpressionsDialogPins> parsed = parseCustomExpressionsDialogPins(document);
    ASSERT_FALSE(parsed.has_value());
    EXPECT_EQ(parsed.error().code, ErrorCode::PARSE);
    document["schema"]                              = "custom-expressions";
    document["schemaVersion"]                       = 2;
    const Result<CustomExpressionsDialogPins> newer = parseCustomExpressionsDialogPins(document);
    ASSERT_FALSE(newer.has_value());
    EXPECT_EQ(newer.error().code, ErrorCode::PARSE);
}

}  // namespace
}  // namespace QtRocket::Test
