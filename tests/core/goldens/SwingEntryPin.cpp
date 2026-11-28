#include "goldens/SwingEntryPin.h"

#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The members an entry may have (SwingFacts.java's and the design-tab generator's "id").
const std::vector<std::string_view>& entryMembers()
{
    static const std::vector<std::string_view> kMembers{
        "id",          "parent",   "kind",          "name",     "text", "keys",     "tip",
        "tipKeys",     "value",    "unit",          "min",      "max",  "position", "color",
        "placeholder", "items",    "selectedIndex", "columns",  "rows", "selected", "enabled",
        "visible",     "editable", "accelerator",   "mnemonic", "icon", "cell"};
    return kMembers;
}

[[nodiscard]] std::optional<std::string> optionalString(const Json& entry, std::string_view key)
{
    const Json* value = swingPinOptionalMember(entry, key);
    if (value == nullptr)
    {
        return std::nullopt;
    }
    return swingPinString(*value, key);
}

[[nodiscard]] std::optional<int> optionalInt(const Json& entry, std::string_view key)
{
    const Json* value = swingPinOptionalMember(entry, key);
    if (value == nullptr)
    {
        return std::nullopt;
    }
    return swingPinInt(*value, key);
}

[[nodiscard]] std::vector<std::string> optionalStrings(const Json& entry, std::string_view key)
{
    const Json* value = swingPinOptionalMember(entry, key);
    if (value == nullptr)
    {
        return {};
    }
    std::vector<std::string> strings = swingPinStrings(*value, key);
    if (strings.empty() && (key == "keys" || key == "tipKeys"))
    {
        throw SwingPinFormatError(std::format(R"(an empty "{}")", key));
    }
    return strings;
}

[[nodiscard]] SwingColorPin colorOf(const Json& value)
{
    requireSwingPinArray(value, "a colour", 4);
    SwingColorPin color{.red   = swingPinInt(value.at(0), "a colour"),
                        .green = swingPinInt(value.at(1), "a colour"),
                        .blue  = swingPinInt(value.at(2), "a colour"),
                        .alpha = swingPinInt(value.at(3), "a colour")};
    for (const int component : {color.red, color.green, color.blue, color.alpha})
    {
        if (component < 0 || component > 255)
        {
            throw SwingPinFormatError(std::format("a colour component {}", component));
        }
    }
    return color;
}

/// "selected": a tabbed pane's index, true for a selected button (the table leaves false out).
void readSelected(const Json& entry, SwingEntryPin& pin)
{
    const Json* value = swingPinOptionalMember(entry, "selected");
    if (value == nullptr)
    {
        return;
    }
    if (pin.kind == SwingEntryKind::TABS)
    {
        pin.selectedTab = swingPinInt(*value, "a tabbed pane's selected tab");
        return;
    }
    if (!swingPinBool(*value, "selected"))
    {
        throw SwingPinFormatError("a selected member that is false");
    }
    pin.selected = true;
}

/// "enabled" and "visible", which the table writes only when false.
[[nodiscard]] bool flagOf(const Json& entry, std::string_view key)
{
    const Json* value = swingPinOptionalMember(entry, key);
    if (value == nullptr)
    {
        return true;
    }
    if (swingPinBool(*value, key))
    {
        throw SwingPinFormatError(std::format("a member {} that is true", key));
    }
    return false;
}

}  // namespace

std::string_view swingEntryKindName(SwingEntryKind kind) noexcept
{
    switch (kind)
    {
        case SwingEntryKind::MENU:
            return "MENU";
        case SwingEntryKind::ITEM:
            return "ITEM";
        case SwingEntryKind::CHECKITEM:
            return "CHECKITEM";
        case SwingEntryKind::RADIOITEM:
            return "RADIOITEM";
        case SwingEntryKind::SEPARATOR:
            return "SEPARATOR";
        case SwingEntryKind::KEBAB:
            return "KEBAB";
        case SwingEntryKind::BUTTON:
            return "BUTTON";
        case SwingEntryKind::DROPDOWN:
            return "DROPDOWN";
        case SwingEntryKind::TOGGLE:
            return "TOGGLE";
        case SwingEntryKind::CHECK:
            return "CHECK";
        case SwingEntryKind::RADIO:
            return "RADIO";
        case SwingEntryKind::COMBO:
            return "COMBO";
        case SwingEntryKind::SPINNER:
            return "SPINNER";
        case SwingEntryKind::SLIDER:
            return "SLIDER";
        case SwingEntryKind::FIELD:
            return "FIELD";
        case SwingEntryKind::TEXTAREA:
            return "TEXTAREA";
        case SwingEntryKind::LABEL:
            return "LABEL";
        case SwingEntryKind::UNIT:
            return "UNIT";
        case SwingEntryKind::COLOR:
            return "COLOR";
        case SwingEntryKind::LIST:
            return "LIST";
        case SwingEntryKind::TABLE:
            return "TABLE";
        case SwingEntryKind::TREE:
            return "TREE";
        case SwingEntryKind::DESCRIPTION:
            return "DESCRIPTION";
        case SwingEntryKind::TABS:
            return "TABS";
        case SwingEntryKind::TAB:
            return "TAB";
        case SwingEntryKind::BORDER:
            return "BORDER";
        case SwingEntryKind::POPUP:
            return "POPUP";
    }
    return {};
}

std::optional<SwingEntryKind> swingEntryKindFromName(std::string_view name) noexcept
{
    for (const SwingEntryKind kind : kAllSwingEntryKinds)
    {
        if (swingEntryKindName(kind) == name)
        {
            return kind;
        }
    }
    return std::nullopt;
}

SwingEntryPin parseSwingEntryPin(const nlohmann::json& value, std::size_t index)
{
    requireSwingPinMembers(value, entryMembers(), "an entry");
    SwingEntryPin     pin;
    const std::string kindName = swingPinString(swingPinMember(value, "kind"), "kind");
    const std::optional<SwingEntryKind> kind = swingEntryKindFromName(kindName);
    if (!kind.has_value())
    {
        throw SwingPinFormatError(std::format("no entry kind {}", kindName));
    }
    pin.kind = *kind;
    pin.id   = optionalString(value, "id").value_or(std::string());
    if (const Json* parent = swingPinOptionalMember(value, "parent"); parent != nullptr)
    {
        pin.parent = swingPinCount(*parent, "parent");
        if (*pin.parent >= index)
        {
            throw SwingPinFormatError(std::format(
                "the parent {} of entry {} does not come before it", *pin.parent, index));
        }
    }
    pin.name    = optionalString(value, "name").value_or(std::string());
    pin.text    = optionalString(value, "text");
    pin.keys    = optionalStrings(value, "keys");
    pin.tip     = optionalString(value, "tip");
    pin.tipKeys = optionalStrings(value, "tipKeys");
    if (const Json* number = swingPinOptionalMember(value, "value"); number != nullptr)
    {
        pin.value = swingPinNumber(*number, "value");
    }
    pin.unit     = optionalString(value, "unit");
    pin.min      = optionalInt(value, "min");
    pin.max      = optionalInt(value, "max");
    pin.position = optionalInt(value, "position");
    if (const Json* color = swingPinOptionalMember(value, "color"); color != nullptr)
    {
        pin.color = colorOf(*color);
    }
    pin.placeholder   = optionalString(value, "placeholder");
    pin.items         = optionalStrings(value, "items");
    pin.selectedIndex = optionalInt(value, "selectedIndex");
    pin.columns       = optionalStrings(value, "columns");
    pin.rows          = optionalInt(value, "rows");
    readSelected(value, pin);
    pin.enabled = flagOf(value, "enabled");
    pin.visible = flagOf(value, "visible");
    if (const Json* editable = swingPinOptionalMember(value, "editable"); editable != nullptr)
    {
        pin.editable = swingPinBool(*editable, "editable");
    }
    pin.accelerator = optionalString(value, "accelerator");
    pin.mnemonic    = optionalString(value, "mnemonic");
    if (const Json* icon = swingPinOptionalMember(value, "icon"); icon != nullptr)
    {
        if (!swingPinBool(*icon, "icon"))
        {
            throw SwingPinFormatError("a member icon that is false");
        }
        pin.icon = true;
    }
    pin.cell = optionalString(value, "cell");
    return pin;
}

Result<SwingEntryPin> parseSwingEntryPinText(std::string_view text, std::size_t index)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    try
    {
        return parseSwingEntryPin(*document, index);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("an entry: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("an entry: {}", error.what()));
    }
}

std::vector<std::size_t> swingEntryChildren(const std::vector<SwingEntryPin>& walk,
                                            std::optional<std::size_t>        parent)
{
    std::vector<std::size_t> children;
    for (std::size_t i = 0; i < walk.size(); ++i)
    {
        if (walk[i].parent == parent)
        {
            children.push_back(i);
        }
    }
    return children;
}

bool isSwingEntryBelow(const std::vector<SwingEntryPin>& walk, std::size_t index,
                       std::size_t ancestor)
{
    std::optional<std::size_t> parent = walk.at(index).parent;
    while (parent.has_value())
    {
        if (*parent == ancestor)
        {
            return true;
        }
        parent = walk.at(*parent).parent;
    }
    return false;
}

namespace
{

/// The first entry of @p walk below @p parent (anywhere for nullopt) that @p matches.
template <typename Matches>
[[nodiscard]] std::optional<std::size_t> findBelow(const std::vector<SwingEntryPin>& walk,
                                                   std::optional<std::size_t>        parent,
                                                   const Matches&                    matches)
{
    for (std::size_t i = 0; i < walk.size(); ++i)
    {
        if (matches(walk[i]) && (!parent.has_value() || isSwingEntryBelow(walk, i, *parent)))
        {
            return i;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::size_t> findSwingEntryByName(const std::vector<SwingEntryPin>& walk,
                                                SwingEntryKind kind, std::string_view name,
                                                std::optional<std::size_t> parent)
{
    return findBelow(walk, parent, [&](const SwingEntryPin& entry) {
        return entry.kind == kind && entry.name == name;
    });
}

std::optional<std::size_t> findSwingEntryByKey(const std::vector<SwingEntryPin>& walk,
                                               SwingEntryKind kind, std::string_view key,
                                               std::optional<std::size_t> parent)
{
    return findBelow(walk, parent, [&](const SwingEntryPin& entry) {
        return entry.kind == kind && entry.key() == key;
    });
}

}  // namespace QtRocket::Test
