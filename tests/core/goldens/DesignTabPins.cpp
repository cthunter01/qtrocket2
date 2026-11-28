#include "goldens/DesignTabPins.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The kinds of surface the inventory holds.
const std::vector<std::string_view>& surfaceKinds()
{
    static const std::vector<std::string_view> kKinds{
        "menubar",       "popup",         "design-panel", "rocket-panel", "calipers",
        "caliper-popup", "config-dialog", "preferences",  "dialog"};
    return kKinds;
}

/// The text of a member of "opened": a string as it is, a number or a boolean as JSON writes it.
[[nodiscard]] std::string openedText(const Json& value)
{
    if (value.is_string())
    {
        return value.get<std::string>();
    }
    if (value.is_number_integer() || value.is_boolean())
    {
        return value.dump();
    }
    throw SwingPinFormatError(
        "an opened member that is neither a string, an integer nor a boolean");
}

[[nodiscard]] DesignTabSurfacePin surfaceOf(const Json& value)
{
    requireSwingPinMembers(value, {"surface", "entries"}, "a surface");
    const Json& head = swingPinMember(value, "surface");
    requireSwingPinMembers(
        head,
        {"id", "kind", "design", "selection", "component", "with", "title", "modal", "opened"},
        "a surface's head");
    DesignTabSurfacePin surface;
    surface.id   = swingPinString(swingPinMember(head, "id"), "a surface's id");
    surface.kind = swingPinString(swingPinMember(head, "kind"), "a surface's kind");
    if (std::ranges::find(surfaceKinds(), std::string_view(surface.kind)) == surfaceKinds().end())
    {
        throw SwingPinFormatError(std::format("{}: no surface kind {}", surface.id, surface.kind));
    }
    surface.design = swingPinString(swingPinMember(head, "design"), "a surface's design");
    if (const Json* selection = swingPinOptionalMember(head, "selection"); selection != nullptr)
    {
        surface.selection = swingPinString(*selection, "a surface's selection");
    }
    if (const Json* component = swingPinOptionalMember(head, "component"); component != nullptr)
    {
        surface.component = swingPinString(*component, "a surface's component");
    }
    if (const Json* with = swingPinOptionalMember(head, "with"); with != nullptr)
    {
        surface.with = swingPinStrings(*with, "a surface's with");
    }
    if (const Json* title = swingPinOptionalMember(head, "title"); title != nullptr)
    {
        surface.title = swingPinString(*title, "a surface's title");
    }
    if (const Json* modal = swingPinOptionalMember(head, "modal"); modal != nullptr)
    {
        surface.modal = swingPinBool(*modal, "a surface's modality");
    }
    if (const Json* opened = swingPinOptionalMember(head, "opened"); opened != nullptr)
    {
        if (!opened->is_object())
        {
            throw SwingPinFormatError(std::format("{}: opened is not an object", surface.id));
        }
        for (const auto& [key, member] : opened->items())
        {
            surface.opened.emplace(key, openedText(member));
        }
    }
    const Json& entries = swingPinMember(value, "entries");
    requireSwingPinArray(entries, "a surface's entries");
    surface.entries.reserve(entries.size());
    for (const Json& entry : entries)
    {
        try
        {
            surface.entries.push_back(parseSwingEntryPin(entry, surface.entries.size()));
        }
        catch (const SwingPinFormatError& error)
        {
            throw SwingPinFormatError(
                std::format("{}, entry {}: {}", surface.id, surface.entries.size(), error.what()));
        }
        if (surface.entries.back().id.empty())
        {
            throw SwingPinFormatError(
                std::format("{}, entry {}: no id", surface.id, surface.entries.size() - 1));
        }
    }
    return surface;
}

[[nodiscard]] DesignTabPins pinsOf(const Json& document)
{
    requireSwingPinMembers(document,
                           {"schema", "schemaVersion", "generator", "openrocket", "surfaces"},
                           "the inventory");
    if (swingPinString(swingPinMember(document, "schema"), "the schema") != "design-tab")
    {
        throw SwingPinFormatError("not the schema \"design-tab\"");
    }
    DesignTabPins pins;
    pins.schemaVersion =
        swingPinInt(swingPinMember(document, "schemaVersion"), "the schema version");
    if (pins.schemaVersion != kDesignTabPinsSchemaVersion)
    {
        throw SwingPinFormatError(std::format("schema version {}, not {}", pins.schemaVersion,
                                              kDesignTabPinsSchemaVersion));
    }
    pins.openrocketCommit = swingPinString(
        swingPinMember(swingPinMember(document, "openrocket"), "commit"), "the commit");
    const Json& surfaces = swingPinMember(document, "surfaces");
    requireSwingPinArray(surfaces, "the surfaces");
    std::set<std::string, std::less<>> ids;
    for (const Json& surface : surfaces)
    {
        pins.surfaces.push_back(surfaceOf(surface));
        if (!ids.insert(pins.surfaces.back().id).second)
        {
            throw SwingPinFormatError(std::format("the surface {} twice", pins.surfaces.back().id));
        }
        for (const SwingEntryPin& entry : pins.surfaces.back().entries)
        {
            if (!ids.insert(entry.id).second)
            {
                throw SwingPinFormatError(std::format("the id {} twice", entry.id));
            }
        }
    }
    return pins;
}

/// tests/data/goldens/gui/design-tab/inventory.json, read and interpreted.
[[nodiscard]] Result<DesignTabPins> loadDesignTabPins()
{
    const Result<Json> document =
        loadGoldenJson(std::filesystem::path("gui") / "design-tab" / "inventory.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseDesignTabPins(*document);
}

}  // namespace

const SwingEntryPin* DesignTabSurfacePin::find(std::string_view entryId) const
{
    const std::optional<std::size_t> index = indexOf(entryId);
    return index.has_value() ? &entries[*index] : nullptr;
}

std::optional<std::size_t> DesignTabSurfacePin::indexOf(std::string_view entryId) const
{
    const auto found = std::ranges::find(entries, entryId, &SwingEntryPin::id);
    if (found == entries.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - entries.begin());
}

const DesignTabSurfacePin* DesignTabPins::find(std::string_view id) const
{
    const auto found = std::ranges::find(surfaces, id, &DesignTabSurfacePin::id);
    return found == surfaces.end() ? nullptr : &*found;
}

std::vector<const DesignTabSurfacePin*> DesignTabPins::ofKind(std::string_view kind) const
{
    std::vector<const DesignTabSurfacePin*> found;
    for (const DesignTabSurfacePin& surface : surfaces)
    {
        if (surface.kind == kind)
        {
            found.push_back(&surface);
        }
    }
    return found;
}

const SwingEntryPin* DesignTabPins::findEntry(std::string_view id) const
{
    for (const DesignTabSurfacePin& surface : surfaces)
    {
        if (id.starts_with(surface.id) && id.size() > surface.id.size() &&
            id[surface.id.size()] == '/')
        {
            if (const SwingEntryPin* entry = surface.find(id); entry != nullptr)
            {
                return entry;
            }
        }
    }
    return nullptr;
}

Result<DesignTabPins> parseDesignTabPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("inventory.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("inventory.json: {}", error.what()));
    }
}

Result<DesignTabPins> parseDesignTabPinsText(std::string_view text)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseDesignTabPins(*document);
}

const Result<DesignTabPins>& designTabPins()
{
    static const Result<DesignTabPins> kPins = loadDesignTabPins();
    return kPins;
}

}  // namespace QtRocket::Test
