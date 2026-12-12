#include "optimization/OptimizerPins.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The schema version of optimizer.json (gen_optimizer_pins.py's SCHEMA_VERSION).
constexpr int kSchemaVersion = 1;

/// The unit groups' names in the table: Java's UnitGroup fields without "UNITS_".
struct UnitGroupName
{
    std::string_view name;
    UnitGroupId      id;
};

constexpr std::array<UnitGroupName, 43> kUnitGroupNames{{
    {.name = "NONE", .id = UnitGroupId::NONE},
    {.name = "MOTOR_DIMENSIONS", .id = UnitGroupId::MOTOR_DIMENSIONS},
    {.name = "LENGTH", .id = UnitGroupId::LENGTH},
    {.name = "ALL_LENGTHS", .id = UnitGroupId::ALL_LENGTHS},
    {.name = "DISTANCE", .id = UnitGroupId::DISTANCE},
    {.name = "SHAPE_PARAMETER", .id = UnitGroupId::SHAPE_PARAMETER},
    {.name = "AREA", .id = UnitGroupId::AREA},
    {.name = "STABILITY", .id = UnitGroupId::STABILITY},
    {.name = "SECONDARY_STABILITY", .id = UnitGroupId::SECONDARY_STABILITY},
    {.name = "STABILITY_CALIBERS", .id = UnitGroupId::STABILITY_CALIBERS},
    {.name = "VELOCITY", .id = UnitGroupId::VELOCITY},
    {.name = "WINDSPEED", .id = UnitGroupId::WINDSPEED},
    {.name = "LATITUDE", .id = UnitGroupId::LATITUDE},
    {.name = "LONGITUDE", .id = UnitGroupId::LONGITUDE},
    {.name = "ACCELERATION", .id = UnitGroupId::ACCELERATION},
    {.name = "MASS", .id = UnitGroupId::MASS},
    {.name = "INERTIA", .id = UnitGroupId::INERTIA},
    {.name = "ANGLE", .id = UnitGroupId::ANGLE},
    {.name = "DENSITY_BULK", .id = UnitGroupId::DENSITY_BULK},
    {.name = "DENSITY_SURFACE", .id = UnitGroupId::DENSITY_SURFACE},
    {.name = "DENSITY_LINE", .id = UnitGroupId::DENSITY_LINE},
    {.name = "FORCE", .id = UnitGroupId::FORCE},
    {.name = "IMPULSE", .id = UnitGroupId::IMPULSE},
    {.name = "TIME_STEP", .id = UnitGroupId::TIME_STEP},
    {.name = "SHORT_TIME", .id = UnitGroupId::SHORT_TIME},
    {.name = "LONG_TIME", .id = UnitGroupId::LONG_TIME},
    {.name = "ROLL", .id = UnitGroupId::ROLL},
    {.name = "TEMPERATURE", .id = UnitGroupId::TEMPERATURE},
    {.name = "PRESSURE", .id = UnitGroupId::PRESSURE},
    {.name = "SHEAR_MODULUS", .id = UnitGroupId::SHEAR_MODULUS},
    {.name = "RELATIVE", .id = UnitGroupId::RELATIVE},
    {.name = "ROUGHNESS", .id = UnitGroupId::ROUGHNESS},
    {.name = "COEFFICIENT", .id = UnitGroupId::COEFFICIENT},
    {.name = "FREQUENCY", .id = UnitGroupId::FREQUENCY},
    {.name = "ENERGY", .id = UnitGroupId::ENERGY},
    {.name = "POWER", .id = UnitGroupId::POWER},
    {.name = "MOMENT", .id = UnitGroupId::MOMENT},
    {.name = "MOMENTUM", .id = UnitGroupId::MOMENTUM},
    {.name = "ANGULAR_MOMENTUM", .id = UnitGroupId::ANGULAR_MOMENTUM},
    {.name = "VOLTAGE", .id = UnitGroupId::VOLTAGE},
    {.name = "CURRENT", .id = UnitGroupId::CURRENT},
    {.name = "SCALING", .id = UnitGroupId::SCALING},
    {.name = "STROKE_WIDTH", .id = UnitGroupId::STROKE_WIDTH},
}};

/// The unit group named by the member @p key of @p object.
[[nodiscard]] UnitGroupId unitGroupMember(const Json& object, std::string_view key,
                                          std::string_view what)
{
    const std::string                name = swingPinString(swingPinMember(object, key), what);
    const std::optional<UnitGroupId> id   = unitGroupIdOfJavaName(name);
    if (!id.has_value())
    {
        throw SwingPinFormatError(std::format("{}: no unit group {}", what, name));
    }
    return *id;
}

/// The number of the optional member @p key of @p object, or nullopt.
[[nodiscard]] std::optional<double> optionalNumber(const Json& object, std::string_view key,
                                                   std::string_view what)
{
    const Json* const value = swingPinOptionalMember(object, key);
    return value == nullptr ? std::nullopt : std::optional<double>(swingPinNumber(*value, what));
}

[[nodiscard]] OptimizerModifierPin modifierOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(
        value,
        {"path", "component", "class", "key", "descriptionKey", "name", "description", "unitGroup",
         "min", "max", "rangeBase", "current", "java"},
        what);
    OptimizerModifierPin pin;
    const Json&          path = swingPinMember(value, "path");
    requireSwingPinArray(path, what);
    for (const Json& index : path)
    {
        pin.path.push_back(swingPinInt(index, what));
    }
    pin.component      = swingPinString(swingPinMember(value, "component"), what);
    pin.className      = swingPinString(swingPinMember(value, "class"), what);
    pin.key            = swingPinString(swingPinMember(value, "key"), what);
    pin.descriptionKey = swingPinString(swingPinMember(value, "descriptionKey"), what);
    pin.name           = swingPinString(swingPinMember(value, "name"), what);
    pin.description    = swingPinString(swingPinMember(value, "description"), what);
    pin.unitGroupName  = swingPinString(swingPinMember(value, "unitGroup"), what);
    pin.unitGroup      = unitGroupMember(value, "unitGroup", what);
    pin.min            = swingPinNumber(swingPinMember(value, "min"), what);
    pin.max            = swingPinNumber(swingPinMember(value, "max"), what);
    pin.rangeBase      = swingPinNumber(swingPinMember(value, "rangeBase"), what);
    pin.current        = optionalNumber(value, "current", what);
    if (const Json* const java = swingPinOptionalMember(value, "java"); java != nullptr)
    {
        requireSwingPinMembers(*java, {"min", "max"}, what);
        pin.javaMin = optionalNumber(*java, "min", what);
        pin.javaMax = optionalNumber(*java, "max", what);
        if (!pin.javaMin.has_value() && !pin.javaMax.has_value())
        {
            throw SwingPinFormatError(std::format("{}: an empty \"java\"", what));
        }
    }
    return pin;
}

[[nodiscard]] OptimizerDesignPin designOf(const Json& value, std::size_t index)
{
    const std::string what = std::format("design {}", index);
    requireSwingPinMembers(value, {"file", "simulations", "modifiers"}, what);
    OptimizerDesignPin design;
    design.file           = swingPinString(swingPinMember(value, "file"), what);
    design.simulations    = swingPinInt(swingPinMember(value, "simulations"), what);
    const Json& modifiers = swingPinMember(value, "modifiers");
    requireSwingPinArray(modifiers, what);
    for (std::size_t i = 0; i < modifiers.size(); ++i)
    {
        design.modifiers.push_back(
            modifierOf(modifiers.at(i), std::format("{}, modifier {}", design.file, i)));
    }
    return design;
}

[[nodiscard]] OptimizerParameterPin parameterOf(const Json& value, std::size_t index)
{
    const std::string what = std::format("parameter {}", index);
    requireSwingPinMembers(value, {"class", "key", "name", "unitGroup"}, what);
    return OptimizerParameterPin{.className = swingPinString(swingPinMember(value, "class"), what),
                                 .key       = swingPinString(swingPinMember(value, "key"), what),
                                 .name      = swingPinString(swingPinMember(value, "name"), what),
                                 .unitGroup = unitGroupMember(value, "unitGroup", what)};
}

[[nodiscard]] OptimizerTreeNodePin nodeOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(value,
                           {"depth", "kind", "text", "tip", "class", "style", "visible", "expanded",
                            "selected", "chosen"},
                           what);
    OptimizerTreeNodePin node;
    node.depth = swingPinInt(swingPinMember(value, "depth"), what);
    node.kind  = swingPinString(swingPinMember(value, "kind"), what);
    node.text  = swingPinString(swingPinMember(value, "text"), what);
    if (const Json* const tip = swingPinOptionalMember(value, "tip"); tip != nullptr)
    {
        node.tip = swingPinString(*tip, what);
    }
    if (const Json* const className = swingPinOptionalMember(value, "class"); className != nullptr)
    {
        node.className = swingPinString(*className, what);
    }
    node.style    = swingPinString(swingPinMember(value, "style"), what);
    node.visible  = swingPinBool(swingPinMember(value, "visible"), what);
    node.expanded = swingPinBool(swingPinMember(value, "expanded"), what);
    node.selected = swingPinBool(swingPinMember(value, "selected"), what);
    if (const Json* const chosen = swingPinOptionalMember(value, "chosen"); chosen != nullptr)
    {
        node.chosen = swingPinBool(*chosen, what);
    }
    if (node.kind != "component" && node.kind != "group" && node.kind != "modifier")
    {
        throw SwingPinFormatError(std::format("{}: no node kind {}", what, node.kind));
    }
    return node;
}

[[nodiscard]] OptimizerDialogStagePin stageOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(value, {"walk", "tree", "added", "selectedRow", "rows"}, what);
    OptimizerDialogStagePin stage;
    const Json&             walk = swingPinMember(value, "walk");
    requireSwingPinArray(walk, what);
    for (std::size_t i = 0; i < walk.size(); ++i)
    {
        stage.walk.push_back(parseSwingEntryPin(walk.at(i), i));
    }
    const Json& tree = swingPinMember(value, "tree");
    requireSwingPinMembers(tree, {"rootVisible", "rows", "nodes"}, what);
    stage.rootVisible = swingPinBool(swingPinMember(tree, "rootVisible"), what);
    stage.treeRows    = swingPinInt(swingPinMember(tree, "rows"), what);
    const Json& nodes = swingPinMember(tree, "nodes");
    requireSwingPinArray(nodes, what);
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        stage.tree.push_back(nodeOf(nodes.at(i), std::format("{}, node {}", what, i)));
    }
    if (const Json* const added = swingPinOptionalMember(value, "added"); added != nullptr)
    {
        stage.added = swingPinStrings(*added, what);
    }
    if (const Json* const row = swingPinOptionalMember(value, "selectedRow"); row != nullptr)
    {
        stage.selectedRow = swingPinInt(*row, what);
    }
    if (const Json* const rows = swingPinOptionalMember(value, "rows"); rows != nullptr)
    {
        requireSwingPinArray(*rows, what);
        for (const Json& row : *rows)
        {
            requireSwingPinMembers(row, {"texts", "values"}, what);
            stage.rows.push_back(OptimizerTableRowPin{
                .texts  = swingPinStrings(swingPinMember(row, "texts"), what),
                .values = swingPinStrings(swingPinMember(row, "values"), what)});
        }
    }
    return stage;
}

[[nodiscard]] OptimizerDialogPin dialogOf(const Json& value, std::size_t index)
{
    const std::string what = std::format("dialog {}", index);
    requireSwingPinMembers(value, {"file", "title", "modal", "before", "after"}, what);
    OptimizerDialogPin dialog;
    dialog.file   = swingPinString(swingPinMember(value, "file"), what);
    dialog.title  = swingPinString(swingPinMember(value, "title"), what);
    dialog.modal  = swingPinBool(swingPinMember(value, "modal"), what);
    dialog.before = stageOf(swingPinMember(value, "before"), dialog.file + " before");
    dialog.after  = stageOf(swingPinMember(value, "after"), dialog.file + " after");
    return dialog;
}

[[nodiscard]] OptimizerPins pinsOf(const Json& document)
{
    requireSwingPinMembers(document,
                           {"schema", "schemaVersion", "generator", "openrocket", "units",
                            "parameters", "designs", "dialogs", "toolFixes"},
                           "the document");
    if (swingPinString(swingPinMember(document, "schema"), "schema") != "optimizer" ||
        swingPinInt(swingPinMember(document, "schemaVersion"), "schemaVersion") != kSchemaVersion)
    {
        throw SwingPinFormatError("not an optimizer table of schema version 1");
    }
    OptimizerPins pins;
    pins.commit = swingPinString(swingPinMember(swingPinMember(document, "openrocket"), "commit"),
                                 "the commit");
    pins.lengthUnit =
        swingPinString(swingPinMember(swingPinMember(document, "units"), "length"), "units");
    const Json& parameters = swingPinMember(document, "parameters");
    requireSwingPinArray(parameters, "parameters");
    for (std::size_t i = 0; i < parameters.size(); ++i)
    {
        pins.parameters.push_back(parameterOf(parameters.at(i), i));
    }
    const Json& designs = swingPinMember(document, "designs");
    requireSwingPinArray(designs, "designs");
    for (std::size_t i = 0; i < designs.size(); ++i)
    {
        pins.designs.push_back(designOf(designs.at(i), i));
    }
    const Json& dialogs = swingPinMember(document, "dialogs");
    requireSwingPinArray(dialogs, "dialogs");
    for (std::size_t i = 0; i < dialogs.size(); ++i)
    {
        pins.dialogs.push_back(dialogOf(dialogs.at(i), i));
    }
    const Json& fixes = swingPinMember(document, "toolFixes");
    requireSwingPinArray(fixes, "toolFixes");
    for (const Json& fix : fixes)
    {
        requireSwingPinMembers(fix, {"bug", "entries"}, "a tool fix");
        pins.toolFixes.push_back(OptimizerToolFixPin{
            .bug     = swingPinInt(swingPinMember(fix, "bug"), "a tool fix"),
            .entries = swingPinStrings(swingPinMember(fix, "entries"), "a tool fix's entries")});
    }
    return pins;
}

/// tests/data/goldens/gui/optimizer/optimizer.json, read and interpreted.
[[nodiscard]] Result<OptimizerPins> loadOptimizerPins()
{
    const Result<Json> document = loadGoldenJson(optimizerPinsPath());
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseOptimizerPins(*document);
}

}  // namespace

const OptimizerDesignPin* OptimizerPins::design(std::string_view file) const
{
    const auto found = std::ranges::find(designs, file, &OptimizerDesignPin::file);
    return found == designs.end() ? nullptr : &*found;
}

const OptimizerDialogPin* OptimizerPins::dialog(std::string_view file) const
{
    const auto found = std::ranges::find(dialogs, file, &OptimizerDialogPin::file);
    return found == dialogs.end() ? nullptr : &*found;
}

std::optional<UnitGroupId> unitGroupIdOfJavaName(std::string_view name)
{
    for (const UnitGroupName& group : kUnitGroupNames)
    {
        if (group.name == name)
        {
            return group.id;
        }
    }
    return std::nullopt;
}

Result<OptimizerPins> parseOptimizerPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("optimizer.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("optimizer.json: {}", error.what()));
    }
}

Result<OptimizerPins> parseOptimizerPinsText(std::string_view text)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseOptimizerPins(*document);
}

std::filesystem::path optimizerPinsPath()
{
    return goldensDir() / "gui" / "optimizer" / "optimizer.json";
}

const Result<OptimizerPins>& optimizerPins()
{
    static const Result<OptimizerPins> kPins = loadOptimizerPins();
    return kPins;
}

}  // namespace QtRocket::Test
