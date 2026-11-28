#include "goldens/AppearancePanelPins.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The distinct entries of the table ("entries"; their parents are checked per walk).
[[nodiscard]] std::vector<SwingEntryPin> entriesOf(const Json& document)
{
    const Json& value = swingPinMember(document, "entries");
    requireSwingPinArray(value, "the entries");
    std::vector<SwingEntryPin> entries;
    entries.reserve(value.size());
    for (const Json& entry : value)
    {
        try
        {
            entries.push_back(parseSwingEntryPin(entry, std::numeric_limits<std::size_t>::max()));
        }
        catch (const SwingPinFormatError& error)
        {
            throw SwingPinFormatError(std::format("entry {}: {}", entries.size(), error.what()));
        }
    }
    return entries;
}

/// The walks ("panels"), each resolved from the indices of its entries, every parent before
/// its child.
[[nodiscard]] std::vector<std::vector<SwingEntryPin>> panelsOf(
    const Json& document, const std::vector<SwingEntryPin>& entries)
{
    const Json& value = swingPinMember(document, "panels");
    requireSwingPinArray(value, "the panels");
    std::vector<std::vector<SwingEntryPin>> panels;
    panels.reserve(value.size());
    for (const Json& indices : value)
    {
        requireSwingPinArray(indices, "a panel");
        std::vector<SwingEntryPin> panel;
        panel.reserve(indices.size());
        for (const Json& index : indices)
        {
            const std::size_t entry = swingPinCount(index, "a panel's entry");
            if (entry >= entries.size())
            {
                throw SwingPinFormatError(
                    std::format("panel {}: no entry {}", panels.size(), entry));
            }
            const std::optional<std::size_t>& parent = entries[entry].parent;
            if (parent.has_value() && *parent >= panel.size())
            {
                throw SwingPinFormatError(
                    std::format("panel {}: the parent of its entry {} does not come before it",
                                panels.size(), panel.size()));
            }
            panel.push_back(entries[entry]);
        }
        panels.push_back(std::move(panel));
    }
    return panels;
}

[[nodiscard]] std::vector<std::vector<std::string>> tabSetsOf(const Json& document)
{
    const Json& value = swingPinMember(document, "tabSets");
    requireSwingPinArray(value, "the tab sets");
    std::vector<std::vector<std::string>> sets;
    sets.reserve(value.size());
    for (const Json& set : value)
    {
        sets.push_back(swingPinStrings(set, "a tab set"));
    }
    return sets;
}

[[nodiscard]] AppearancePanelComponentPin componentOf(const Json& value)
{
    requireSwingPinArray(value, "a component", 3);
    return AppearancePanelComponentPin{
        .className = swingPinString(value.at(0), "a component's class"),
        .name      = swingPinString(value.at(1), "a component's name"),
        .massive   = swingPinBool(value.at(2), "a component's massiveness")};
}

[[nodiscard]] AppearancePanelDialogPin dialogOf(
    const Json& value, const std::vector<std::vector<std::string>>& tabSets, std::size_t panels,
    const std::vector<AppearancePanelComponentPin>& components)
{
    requireSwingPinMembers(
        value, {"component", "with", "title", "tabs", "selected", "appearance", "changed", "panel"},
        "a dialog");
    AppearancePanelDialogPin dialog;
    const auto               componentIndex = [&](const Json& index) {
        const std::size_t component = swingPinCount(index, "a dialog's component");
        if (component >= components.size() || !components[component].massive)
        {
            throw SwingPinFormatError(
                std::format("a dialog of component {}, no massive one", component));
        }
        return component;
    };
    dialog.component = componentIndex(swingPinMember(value, "component"));
    if (const Json* with = swingPinOptionalMember(value, "with"); with != nullptr)
    {
        requireSwingPinArray(*with, "a dialog's with");
        for (const Json& index : *with)
        {
            dialog.with.push_back(componentIndex(index));
        }
    }
    dialog.title          = swingPinString(swingPinMember(value, "title"), "a dialog's title");
    const std::size_t set = swingPinCount(swingPinMember(value, "tabs"), "a dialog's tabs");
    if (set >= tabSets.size())
    {
        throw SwingPinFormatError(std::format("no tab set {}", set));
    }
    dialog.tabs       = tabSets[set];
    dialog.selected   = swingPinCount(swingPinMember(value, "selected"), "a dialog's selected tab");
    dialog.appearance = swingPinCount(swingPinMember(value, "appearance"), "the Appearance tab");
    if (dialog.selected >= dialog.tabs.size() || dialog.appearance >= dialog.tabs.size())
    {
        throw SwingPinFormatError("a tab index out of the dialog's tabs");
    }
    dialog.changed = swingPinBool(swingPinMember(value, "changed"), "a dialog's change");
    dialog.panel   = swingPinCount(swingPinMember(value, "panel"), "a dialog's panel");
    if (dialog.panel >= panels)
    {
        throw SwingPinFormatError(std::format("no panel {}", dialog.panel));
    }
    return dialog;
}

[[nodiscard]] AppearancePanelDesignPin designOf(
    const Json& value, const std::vector<std::vector<std::string>>& tabSets, std::size_t panels)
{
    requireSwingPinMembers(value, {"name", "kind", "file", "components", "dialogs"}, "a design");
    AppearancePanelDesignPin design;
    design.name            = swingPinString(swingPinMember(value, "name"), "a design's name");
    design.kind            = swingPinString(swingPinMember(value, "kind"), "a design's kind");
    design.file            = swingPinString(swingPinMember(value, "file"), "a design's file");
    const Json& components = swingPinMember(value, "components");
    requireSwingPinArray(components, "a design's components");
    for (const Json& component : components)
    {
        design.components.push_back(componentOf(component));
    }
    const Json& dialogs = swingPinMember(value, "dialogs");
    requireSwingPinArray(dialogs, "a design's dialogs");
    for (const Json& dialog : dialogs)
    {
        try
        {
            design.dialogs.push_back(dialogOf(dialog, tabSets, panels, design.components));
        }
        catch (const SwingPinFormatError& error)
        {
            throw SwingPinFormatError(std::format("{}: {}", design.name, error.what()));
        }
    }
    return design;
}

[[nodiscard]] AppearancePanelPins pinsOf(const Json& document)
{
    requireSwingPinMembers(document,
                           {"schema", "schemaVersion", "generator", "openrocket", "tabSets",
                            "entries", "panels", "designs"},
                           "the table");
    if (swingPinString(swingPinMember(document, "schema"), "the schema") != "appearance-panel")
    {
        throw SwingPinFormatError("not the schema \"appearance-panel\"");
    }
    AppearancePanelPins pins;
    pins.schemaVersion =
        swingPinInt(swingPinMember(document, "schemaVersion"), "the schema version");
    if (pins.schemaVersion != kAppearancePanelPinsSchemaVersion)
    {
        throw SwingPinFormatError(std::format("schema version {}, not {}", pins.schemaVersion,
                                              kAppearancePanelPinsSchemaVersion));
    }
    pins.openrocketCommit = swingPinString(
        swingPinMember(swingPinMember(document, "openrocket"), "commit"), "the commit");
    const std::vector<std::vector<std::string>> tabSets = tabSetsOf(document);
    pins.panels                                         = panelsOf(document, entriesOf(document));
    const Json& designs                                 = swingPinMember(document, "designs");
    requireSwingPinArray(designs, "the designs");
    for (const Json& design : designs)
    {
        pins.designs.push_back(designOf(design, tabSets, pins.panels.size()));
    }
    return pins;
}

/// tests/data/goldens/gui/appearance-panel/appearance-panel.json, read and interpreted.
[[nodiscard]] Result<AppearancePanelPins> loadAppearancePanelPins()
{
    const Result<Json> document =
        loadGoldenJson(std::filesystem::path("gui") / "appearance-panel" / "appearance-panel.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseAppearancePanelPins(*document);
}

}  // namespace

const AppearancePanelDialogPin* AppearancePanelDesignPin::dialogOf(std::size_t component) const
{
    const auto found = std::ranges::find_if(dialogs, [&](const AppearancePanelDialogPin& dialog) {
        return dialog.component == component && dialog.with.empty();
    });
    return found == dialogs.end() ? nullptr : &*found;
}

const AppearancePanelDialogPin* AppearancePanelDesignPin::multiEdit() const
{
    const auto found = std::ranges::find_if(
        dialogs, [](const AppearancePanelDialogPin& dialog) { return !dialog.with.empty(); });
    return found == dialogs.end() ? nullptr : &*found;
}

const AppearancePanelDesignPin* AppearancePanelPins::find(std::string_view name) const
{
    const auto found = std::ranges::find(designs, name, &AppearancePanelDesignPin::name);
    return found == designs.end() ? nullptr : &*found;
}

const std::vector<SwingEntryPin>& AppearancePanelPins::panelOf(
    const AppearancePanelDialogPin& dialog) const
{
    QTROCKET_ASSERT(dialog.panel < panels.size());
    return panels[dialog.panel];
}

Result<AppearancePanelPins> parseAppearancePanelPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("appearance-panel.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("appearance-panel.json: {}", error.what()));
    }
}

Result<AppearancePanelPins> parseAppearancePanelPinsText(std::string_view text)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseAppearancePanelPins(*document);
}

const Result<AppearancePanelPins>& appearancePanelPins()
{
    static const Result<AppearancePanelPins> kPins = loadAppearancePanelPins();
    return kPins;
}

}  // namespace QtRocket::Test
