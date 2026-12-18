#include "simulation/extension/SimulationExtensionsDialogPins.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Config.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "TestPaths.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The schema version of simulation-extensions.json (gen_simulation_extensions_pins.py's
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

[[nodiscard]] std::size_t countOf(const Json& object, std::string_view key)
{
    return swingPinCount(swingPinMember(object, key), key);
}

/// A text that may be null.
[[nodiscard]] std::optional<std::string> optionalStringOf(const Json& object, std::string_view key)
{
    const Json& value = swingPinMember(object, key);
    if (value.is_null())
    {
        return std::nullopt;
    }
    return swingPinString(value, key);
}

/// A member that holds a Java value beside QtRocket's ("java": {key: value}), or null.
[[nodiscard]] const Json* javaValueOf(const Json& object, std::string_view key)
{
    const Json* const java = swingPinOptionalMember(object, "java");
    if (java == nullptr)
    {
        return nullptr;
    }
    requireSwingPinMembers(*java, {key}, "the Java values");
    return &swingPinMember(*java, key);
}

[[nodiscard]] std::vector<ExtensionTabEntryPin> entriesOf(const Json& config)
{
    requireSwingPinArray(config, "a configuration");
    std::vector<ExtensionTabEntryPin> entries;
    for (const Json& entry : config)
    {
        requireSwingPinMembers(entry, {"key", "type", "value"}, "a configuration entry");
        entries.push_back(ExtensionTabEntryPin{.key   = stringOf(entry, "key"),
                                               .type  = stringOf(entry, "type"),
                                               .value = stringOf(entry, "value")});
    }
    return entries;
}

[[nodiscard]] std::vector<ExtensionTabExtensionPin> extensionsOf(const Json& extensions)
{
    requireSwingPinArray(extensions, "extensions");
    std::vector<ExtensionTabExtensionPin> result;
    for (const Json& extension : extensions)
    {
        requireSwingPinMembers(extension, {"id", "name", "config"}, "an extension");
        result.push_back(
            ExtensionTabExtensionPin{.id     = stringOf(extension, "id"),
                                     .name   = stringOf(extension, "name"),
                                     .config = entriesOf(swingPinMember(extension, "config"))});
    }
    return result;
}

[[nodiscard]] std::vector<ExtensionTabRowPin> rowsOf(const Json& rows)
{
    requireSwingPinArray(rows, "rows");
    std::vector<ExtensionTabRowPin> result;
    for (const Json& row : rows)
    {
        requireSwingPinMembers(row, {"name", "buttons"}, "a row");
        ExtensionTabRowPin pin{.name = stringOf(row, "name")};
        for (const std::string& button : swingPinStrings(swingPinMember(row, "buttons"), "buttons"))
        {
            if (button == "CONFIGURE")
            {
                pin.configure = true;
            }
            else if (button == "HELP")
            {
                pin.help = true;
            }
            else if (button == "DELETE")
            {
                pin.remove = true;
            }
            else
            {
                throw SwingPinFormatError(std::format("a row's button {}", button));
            }
        }
        result.push_back(std::move(pin));
    }
    return result;
}

[[nodiscard]] ExtensionTabWidgetPin widgetOf(const Json& widget)
{
    requireSwingPinMembers(widget, {"kind", "text", "value", "min", "max", "position", "java"},
                           "a widget");
    ExtensionTabWidgetPin pin;
    pin.kind = stringOf(widget, "kind");
    if (pin.kind == "SLIDER")
    {
        pin.minimum  = swingPinInt(swingPinMember(widget, "min"), "min");
        pin.maximum  = swingPinInt(swingPinMember(widget, "max"), "max");
        pin.position = swingPinInt(swingPinMember(widget, "position"), "position");
        if (const Json* const java = javaValueOf(widget, "position"); java != nullptr)
        {
            pin.javaPosition = swingPinInt(*java, "java position");
        }
        return pin;
    }
    if (pin.kind != "LABEL" && pin.kind != "SPINNER" && pin.kind != "UNIT" && pin.kind != "TEXT" &&
        pin.kind != "BUTTON")
    {
        throw SwingPinFormatError(std::format("a widget of the kind {}", pin.kind));
    }
    pin.text = stringOf(widget, "text");
    if (pin.kind == "SPINNER")
    {
        pin.value = stringOf(widget, "value");
    }
    return pin;
}

[[nodiscard]] std::vector<ExtensionTabWidgetPin> walkOf(const Json& walk)
{
    requireSwingPinArray(walk, "a walk");
    std::vector<ExtensionTabWidgetPin> widgets;
    for (const Json& widget : walk)
    {
        widgets.push_back(widgetOf(widget));
    }
    return widgets;
}

[[nodiscard]] ExtensionTabConfiguratorPin configuratorOf(const Json& configurator)
{
    requireSwingPinMembers(configurator,
                           {"row", "title", "modality", "defaultButton", "escape", "resizable",
                            "walk", "configAfterClose"},
                           "a configurator");
    return ExtensionTabConfiguratorPin{
        .row              = countOf(configurator, "row"),
        .title            = stringOf(configurator, "title"),
        .modality         = stringOf(configurator, "modality"),
        .defaultButton    = optionalStringOf(configurator, "defaultButton"),
        .escape           = boolOf(configurator, "escape"),
        .resizable        = boolOf(configurator, "resizable"),
        .walk             = walkOf(swingPinMember(configurator, "walk")),
        .configAfterClose = entriesOf(swingPinMember(configurator, "configAfterClose"))};
}

/// A simulation: its status and extensions; with @p tab its rows, empty line, submenu and
/// configurators too.
[[nodiscard]] ExtensionTabSimulationPin simulationOf(const Json& simulation, bool tab)
{
    requireSwingPinMembers(simulation,
                           {"index", "name", "status", "java", "extensions", "rows", "empty",
                            "copyMenu", "configurators"},
                           "a simulation");
    ExtensionTabSimulationPin pin;
    pin.index      = countOf(simulation, "index");
    pin.name       = stringOf(simulation, "name");
    pin.status     = stringOf(simulation, "status");
    pin.extensions = extensionsOf(swingPinMember(simulation, "extensions"));
    if (const Json* const java = javaValueOf(simulation, "status"); java != nullptr)
    {
        pin.javaStatus = swingPinString(*java, "java status");
    }
    if (tab)
    {
        pin.rows     = rowsOf(swingPinMember(simulation, "rows"));
        pin.empty    = optionalStringOf(simulation, "empty");
        pin.copyMenu = swingPinStrings(swingPinMember(simulation, "copyMenu"), "copyMenu");
        const Json& configurators = swingPinMember(simulation, "configurators");
        requireSwingPinArray(configurators, "configurators");
        for (const Json& configurator : configurators)
        {
            pin.configurators.push_back(configuratorOf(configurator));
        }
    }
    return pin;
}

[[nodiscard]] ExtensionTabDesignPin designOf(const Json& design)
{
    requireSwingPinMembers(design, {"name", "file", "simulations"}, "a design");
    ExtensionTabDesignPin pin;
    pin.name                = stringOf(design, "name");
    pin.file                = stringOf(design, "file");
    const Json& simulations = swingPinMember(design, "simulations");
    requireSwingPinArray(simulations, "simulations");
    for (const Json& simulation : simulations)
    {
        pin.simulations.push_back(simulationOf(simulation, true));
    }
    return pin;
}

[[nodiscard]] ExtensionTabAction actionOf(const std::string& action)
{
    if (action == "configure")
    {
        return ExtensionTabAction::CONFIGURE;
    }
    if (action == "copy")
    {
        return ExtensionTabAction::COPY;
    }
    if (action == "delete")
    {
        return ExtensionTabAction::REMOVE;
    }
    throw SwingPinFormatError(std::format("a step's action {}", action));
}

[[nodiscard]] ExtensionTabStepPin stepOf(const Json& step)
{
    requireSwingPinMembers(
        step,
        {"step", "session", "action", "simulation", "row", "path", "field", "text", "unit",
         "dialog", "walk", "simulations", "rows", "empty", "copyMenu"},
        "a step");
    ExtensionTabStepPin pin;
    pin.step       = countOf(step, "step");
    pin.session    = countOf(step, "session");
    pin.action     = actionOf(stringOf(step, "action"));
    pin.simulation = countOf(step, "simulation");
    pin.dialog     = optionalStringOf(step, "dialog");
    if (pin.action == ExtensionTabAction::COPY)
    {
        pin.path = swingPinStrings(swingPinMember(step, "path"), "path");
    }
    else
    {
        pin.row = countOf(step, "row");
    }
    if (pin.action == ExtensionTabAction::CONFIGURE)
    {
        pin.field = stringOf(step, "field");
        pin.text  = stringOf(step, "text");
        pin.unit  = stringOf(step, "unit");
        pin.walk  = walkOf(swingPinMember(step, "walk"));
    }
    const Json& simulations = swingPinMember(step, "simulations");
    requireSwingPinArray(simulations, "a step's simulations");
    for (const Json& simulation : simulations)
    {
        pin.simulations.push_back(simulationOf(simulation, false));
    }
    if (pin.simulation >= pin.simulations.size())
    {
        throw SwingPinFormatError("a step of a simulation it does not hold");
    }
    pin.rows     = rowsOf(swingPinMember(step, "rows"));
    pin.empty    = optionalStringOf(step, "empty");
    pin.copyMenu = swingPinStrings(swingPinMember(step, "copyMenu"), "copyMenu");
    return pin;
}

[[nodiscard]] SimulationExtensionsDialogPins pinsOf(const Json& document)
{
    requireSwingPinMembers(
        document,
        {"schema", "schemaVersion", "generator", "openrocket", "designs", "edits", "toolFixes"},
        "the document");
    if (stringOf(document, "schema") != "simulation-extensions" ||
        swingPinInt(swingPinMember(document, "schemaVersion"), "schemaVersion") != kSchemaVersion)
    {
        throw SwingPinFormatError("not a simulation-extensions table of schema version 1");
    }
    SimulationExtensionsDialogPins pins;
    pins.schemaVersion    = kSchemaVersion;
    pins.openrocketCommit = stringOf(swingPinMember(document, "openrocket"), "commit");
    const Json& designs   = swingPinMember(document, "designs");
    requireSwingPinArray(designs, "designs");
    for (const Json& design : designs)
    {
        pins.designs.push_back(designOf(design));
    }
    const Json& edits = swingPinMember(document, "edits");
    requireSwingPinMembers(edits, {"design", "steps"}, "the edits");
    pins.editedDesign = stringOf(edits, "design");
    if (pins.design(pins.editedDesign) == nullptr)
    {
        throw SwingPinFormatError("the edits of a design the table does not hold");
    }
    const Json& steps = swingPinMember(edits, "steps");
    requireSwingPinArray(steps, "steps");
    for (const Json& step : steps)
    {
        pins.steps.push_back(stepOf(step));
    }
    const Json& fixes = swingPinMember(document, "toolFixes");
    requireSwingPinArray(fixes, "toolFixes");
    for (const Json& fix : fixes)
    {
        requireSwingPinMembers(fix, {"bug", "entries"}, "a tool fix");
        pins.toolFixes.push_back(ExtensionTabToolFixPin{
            .bug     = swingPinInt(swingPinMember(fix, "bug"), "a tool fix"),
            .entries = swingPinStrings(swingPinMember(fix, "entries"), "a tool fix's entries")});
    }
    return pins;
}

[[nodiscard]] Result<SimulationExtensionsDialogPins> loadSimulationExtensionsDialogPins()
{
    const Result<Json> document = loadGoldenJson(simulationExtensionsDialogPinsPath());
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseSimulationExtensionsDialogPins(*document);
}

/// The Config value of @p entry, or nullopt.
[[nodiscard]] std::optional<Config::Value> valueOf(const ExtensionTabEntryPin& entry)
{
    if (entry.type == "String")
    {
        return Config::Value(entry.value);
    }
    if (entry.type == "Boolean" && (entry.value == "true" || entry.value == "false"))
    {
        return Config::Value(entry.value == "true");
    }
    if (entry.type == "Double")
    {
        if (const std::optional<double> value = Strings::javaParseDouble(entry.value))
        {
            return Config::Value(*value);
        }
        return std::nullopt;
    }
    if (entry.type == "Integer")
    {
        if (const std::optional<int> value = Strings::parseInt(entry.value))
        {
            return Config::Value(std::int32_t{*value});
        }
    }
    return std::nullopt;
}

}  // namespace

Result<Config> extensionTabConfig(const std::vector<ExtensionTabEntryPin>& entries)
{
    Config config;
    for (const ExtensionTabEntryPin& entry : entries)
    {
        std::optional<Config::Value> value = valueOf(entry);
        if (!value.has_value())
        {
            return fail(ErrorCode::PARSE, std::format("the entry {} of the type {}: \"{}\"",
                                                      entry.key, entry.type, entry.value));
        }
        config.put(entry.key, std::move(*value));
    }
    return config;
}

std::filesystem::path ExtensionTabDesignPin::path() const
{
    return dataDir() / "examples" / pathFromUtf8(file);
}

const ExtensionTabDesignPin* SimulationExtensionsDialogPins::design(std::string_view name) const
{
    const auto found = std::ranges::find(designs, name, &ExtensionTabDesignPin::name);
    return found == designs.end() ? nullptr : &*found;
}

Result<SimulationExtensionsDialogPins> parseSimulationExtensionsDialogPins(
    const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("simulation-extensions.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("simulation-extensions.json: {}", error.what()));
    }
}

std::filesystem::path simulationExtensionsDialogPinsPath()
{
    return goldensDir() / "gui" / "simulation-extensions" / "simulation-extensions.json";
}

const Result<SimulationExtensionsDialogPins>& simulationExtensionsDialogPins()
{
    static const Result<SimulationExtensionsDialogPins> kPins =
        loadSimulationExtensionsDialogPins();
    return kPins;
}

}  // namespace QtRocket::Test
