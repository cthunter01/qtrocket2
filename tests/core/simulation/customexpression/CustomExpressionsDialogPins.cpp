#include "simulation/customexpression/CustomExpressionsDialogPins.h"

#include <algorithm>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The schema version of custom-expressions.json (gen_custom_expressions_pins.py's
/// SCHEMA_VERSION).
constexpr int kSchemaVersion = 1;

[[nodiscard]] std::string stringOf(const Json& object, std::string_view key)
{
    return swingPinString(swingPinMember(object, key), key);
}

[[nodiscard]] bool boolOf(const Json& object, std::string_view key)
{
    return swingPinBool(swingPinMember(object, key), key);
}

[[nodiscard]] std::vector<std::string> stringsOf(const Json& object, std::string_view key)
{
    return swingPinStrings(swingPinMember(object, key), key);
}

/// A text that may be null (a Swing widget without a tool tip).
[[nodiscard]] std::optional<std::string> optionalStringOf(const Json& object, std::string_view key)
{
    const Json& value = swingPinMember(object, key);
    if (value.is_null())
    {
        return std::nullopt;
    }
    return swingPinString(value, key);
}

/// An LED: true for "OK" (green), false for "Bad" (red).
[[nodiscard]] bool ledOf(const Json& leds, std::string_view key)
{
    const std::string led = stringOf(leds, key);
    if (led != "OK" && led != "Bad")
    {
        throw SwingPinFormatError(std::format("the LED {} is \"{}\"", key, led));
    }
    return led == "OK";
}

[[nodiscard]] CEDialogFactsPin factsOf(const Json& dialog)
{
    requireSwingPinMembers(dialog, {"title", "modality", "defaultClose", "rowsTip", "buttons"},
                           "dialog");
    CEDialogFactsPin facts;
    facts.title         = stringOf(dialog, "title");
    facts.modality      = stringOf(dialog, "modality");
    facts.defaultClose  = swingPinInt(swingPinMember(dialog, "defaultClose"), "defaultClose");
    facts.rowsTip       = stringOf(dialog, "rowsTip");
    const Json& buttons = swingPinMember(dialog, "buttons");
    requireSwingPinArray(buttons, "dialog buttons");
    for (const Json& button : buttons)
    {
        requireSwingPinMembers(button, {"text", "tip"}, "a dialog button");
        facts.buttons.push_back(CEDialogButtonPin{.text = stringOf(button, "text"),
                                                  .tip  = optionalStringOf(button, "tip")});
    }
    return facts;
}

[[nodiscard]] CEDialogExpressionPin expressionOf(const Json& expression)
{
    requireSwingPinMembers(expression, {"name", "symbol", "unit", "expression"}, "an expression");
    return CEDialogExpressionPin{.name       = stringOf(expression, "name"),
                                 .symbol     = stringOf(expression, "symbol"),
                                 .unit       = stringOf(expression, "unit"),
                                 .expression = stringOf(expression, "expression")};
}

[[nodiscard]] CEDialogRowButtonPin rowButtonOf(const Json& row, std::string_view key)
{
    const Json& button = swingPinMember(row, key);
    requireSwingPinMembers(button, {"tip", "visible"}, "a row's button");
    return CEDialogRowButtonPin{.tip     = optionalStringOf(button, "tip"),
                                .visible = boolOf(button, "visible")};
}

[[nodiscard]] CEDialogRowPin rowOf(const Json& row)
{
    requireSwingPinMembers(row,
                           {"nameLabel", "name", "symbolLabel", "symbol", "unitLabel", "unit",
                            "units", "up", "down", "edit", "delete"},
                           "a row");
    return CEDialogRowPin{.nameLabel   = stringOf(row, "nameLabel"),
                          .name        = stringOf(row, "name"),
                          .symbolLabel = stringOf(row, "symbolLabel"),
                          .symbol      = stringOf(row, "symbol"),
                          .unitLabel   = stringOf(row, "unitLabel"),
                          .unit        = stringOf(row, "unit"),
                          .units       = stringsOf(row, "units"),
                          .up          = rowButtonOf(row, "up"),
                          .down        = rowButtonOf(row, "down"),
                          .edit        = rowButtonOf(row, "edit"),
                          .remove      = rowButtonOf(row, "delete")};
}

[[nodiscard]] CEDialogBuilderPin builderOf(const Json& builder)
{
    requireSwingPinMembers(
        builder, {"row", "title", "modality", "labels", "fields", "leds", "ledTips", "buttons"},
        "a builder");
    CEDialogBuilderPin pin;
    pin.row          = swingPinCount(swingPinMember(builder, "row"), "row");
    pin.title        = stringOf(builder, "title");
    pin.modality     = stringOf(builder, "modality");
    pin.labels       = stringsOf(builder, "labels");
    pin.fields       = stringsOf(builder, "fields");
    const Json& leds = swingPinMember(builder, "leds");
    requireSwingPinMembers(leds, {"name", "unit", "expression"}, "the LEDs");
    pin.nameLed         = ledOf(leds, "name");
    pin.unitLed         = ledOf(leds, "unit");
    pin.expressionLed   = ledOf(leds, "expression");
    pin.ledTips         = stringsOf(builder, "ledTips");
    const Json& buttons = swingPinMember(builder, "buttons");
    requireSwingPinArray(buttons, "builder buttons");
    for (const Json& button : buttons)
    {
        requireSwingPinMembers(button, {"text", "enabled"}, "a builder button");
        pin.buttons.push_back(CEDialogBuilderButtonPin{.text    = stringOf(button, "text"),
                                                       .enabled = boolOf(button, "enabled")});
    }
    if (pin.fields.size() != 4 || pin.labels.size() != 4 || pin.ledTips.size() != 3)
    {
        throw SwingPinFormatError("a builder without four labels, four fields and three LEDs");
    }
    return pin;
}

[[nodiscard]] CEDialogTypePin typeOf(const Json& type)
{
    requireSwingPinMembers(type, {"name", "symbol", "unit", "units", "group"}, "a type");
    return CEDialogTypePin{.name   = stringOf(type, "name"),
                           .symbol = stringOf(type, "symbol"),
                           .unit   = stringOf(type, "unit"),
                           .units  = stringsOf(type, "units"),
                           .group  = stringOf(type, "group")};
}

[[nodiscard]] CEDialogRunPin runOf(const Json& run)
{
    requireSwingPinMembers(run, {"simulation", "branches", "types", "plot", "export"}, "the run");
    CEDialogRunPin pin;
    pin.simulation    = stringOf(run, "simulation");
    pin.branches      = swingPinCount(swingPinMember(run, "branches"), "branches");
    const Json& types = swingPinMember(run, "types");
    requireSwingPinArray(types, "the run's types");
    for (const Json& type : types)
    {
        pin.types.push_back(typeOf(type));
    }
    const Json& plot = swingPinMember(run, "plot");
    requireSwingPinMembers(plot, {"domain", "rowTypes", "domainGroups"}, "the plot tab");
    pin.domain         = stringsOf(plot, "domain");
    pin.rowTypes       = stringsOf(plot, "rowTypes");
    const Json& groups = swingPinMember(plot, "domainGroups");
    requireSwingPinArray(groups, "the popup's groups");
    for (const Json& group : groups)
    {
        requireSwingPinMembers(group, {"group", "items"}, "a popup group");
        pin.domainGroups.push_back(CEDialogPlotGroupPin{.group = stringOf(group, "group"),
                                                        .items = stringsOf(group, "items")});
    }
    const Json& rows = swingPinMember(run, "export");
    requireSwingPinArray(rows, "the export's rows");
    for (const Json& row : rows)
    {
        requireSwingPinMembers(row, {"name", "selected", "unit"}, "an export row");
        pin.exportRows.push_back(CEDialogExportRowPin{.name     = stringOf(row, "name"),
                                                      .selected = boolOf(row, "selected"),
                                                      .unit     = stringOf(row, "unit")});
    }
    return pin;
}

[[nodiscard]] CEDialogDesignPin designOf(const Json& design)
{
    requireSwingPinMembers(design,
                           {"name", "file", "entries", "rocket", "simulations", "expressions",
                            "rows", "builders", "run"},
                           "a design");
    CEDialogDesignPin pin;
    pin.name                = stringOf(design, "name");
    pin.file                = stringOf(design, "file");
    pin.entries             = stringsOf(design, "entries");
    pin.rocket              = stringOf(design, "rocket");
    pin.simulations         = swingPinCount(swingPinMember(design, "simulations"), "simulations");
    const Json& expressions = swingPinMember(design, "expressions");
    requireSwingPinArray(expressions, "expressions");
    for (const Json& expression : expressions)
    {
        pin.expressions.push_back(expressionOf(expression));
    }
    const Json& rows = swingPinMember(design, "rows");
    requireSwingPinArray(rows, "rows", pin.expressions.size());
    for (const Json& row : rows)
    {
        pin.rows.push_back(rowOf(row));
    }
    const Json& builders = swingPinMember(design, "builders");
    requireSwingPinArray(builders, "builders", pin.expressions.size());
    for (const Json& builder : builders)
    {
        pin.builders.push_back(builderOf(builder));
    }
    if (const Json* const run = swingPinOptionalMember(design, "run"); run != nullptr)
    {
        pin.run = runOf(*run);
    }
    return pin;
}

[[nodiscard]] CustomExpressionsDialogPins pinsOf(const Json& document)
{
    requireSwingPinMembers(
        document, {"schema", "schemaVersion", "generator", "openrocket", "dialog", "designs"},
        "the document");
    if (stringOf(document, "schema") != "custom-expressions" ||
        swingPinInt(swingPinMember(document, "schemaVersion"), "schemaVersion") != kSchemaVersion)
    {
        throw SwingPinFormatError("not a custom-expressions table of schema version 1");
    }
    CustomExpressionsDialogPins pins;
    pins.schemaVersion    = kSchemaVersion;
    pins.openrocketCommit = stringOf(swingPinMember(document, "openrocket"), "commit");
    pins.dialog           = factsOf(swingPinMember(document, "dialog"));
    const Json& designs   = swingPinMember(document, "designs");
    requireSwingPinArray(designs, "designs");
    for (const Json& design : designs)
    {
        pins.designs.push_back(designOf(design));
    }
    return pins;
}

[[nodiscard]] Result<CustomExpressionsDialogPins> loadCustomExpressionsDialogPins()
{
    const Result<Json> document =
        loadGoldenJson(customExpressionsDialogPinsDirectory() / "custom-expressions.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseCustomExpressionsDialogPins(*document);
}

}  // namespace

std::filesystem::path CEDialogDesignPin::path() const
{
    return customExpressionsDialogPinsDirectory() / pathFromUtf8(file);
}

const CEDialogDesignPin* CustomExpressionsDialogPins::design(std::string_view name) const
{
    const auto found = std::ranges::find(designs, name, &CEDialogDesignPin::name);
    return found == designs.end() ? nullptr : &*found;
}

Result<CustomExpressionsDialogPins> parseCustomExpressionsDialogPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("custom-expressions.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("custom-expressions.json: {}", error.what()));
    }
}

std::filesystem::path customExpressionsDialogPinsDirectory()
{
    return goldensDir() / "gui" / "custom-expressions";
}

const Result<CustomExpressionsDialogPins>& customExpressionsDialogPins()
{
    static const Result<CustomExpressionsDialogPins> kPins = loadCustomExpressionsDialogPins();
    return kPins;
}

}  // namespace QtRocket::Test
