#include "goldens/SwingEntryPin.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{
namespace
{

/// The entry of the JSON text @p text, the @p index-th of its walk, or a default entry after
/// reporting why it cannot be read.
[[nodiscard]] SwingEntryPin entryOf(std::string_view text, std::size_t index = 10)
{
    Result<SwingEntryPin> entry = parseSwingEntryPinText(text, index);
    if (!entry.has_value())
    {
        ADD_FAILURE() << entry.error().message;
        return {};
    }
    return std::move(*entry);
}

/// The kinds whose name does not lead back to them.
[[nodiscard]] std::vector<std::string> kindsNotFoundByName()
{
    std::vector<std::string> lost;
    for (const SwingEntryKind kind : kAllSwingEntryKinds)
    {
        const std::string_view name = swingEntryKindName(kind);
        if (name.empty() || swingEntryKindFromName(name) != kind)
        {
            lost.push_back(std::format("kind {}", static_cast<int>(kind)));
        }
    }
    return lost;
}

TEST(SwingEntryPin, NamesEveryKindAndFindsItByItsName)
{
    EXPECT_EQ(kindsNotFoundByName(), std::vector<std::string>{});
    EXPECT_EQ(swingEntryKindName(SwingEntryKind::CHECKITEM), "CHECKITEM");
    EXPECT_EQ(swingEntryKindFromName("Menu"), std::nullopt);
    EXPECT_EQ(swingEntryKindFromName(""), std::nullopt);
}

TEST(SwingEntryPin, LeavesWhatTheTableLeavesOutAtItsDefault)
{
    const SwingEntryPin entry = entryOf(R"({"kind": "SEPARATOR"})");
    EXPECT_EQ(entry.kind, SwingEntryKind::SEPARATOR);
    EXPECT_EQ(entry.parent, std::nullopt);
    EXPECT_TRUE(entry.id.empty());
    EXPECT_TRUE(entry.name.empty());
    EXPECT_EQ(entry.text, std::nullopt);
    EXPECT_TRUE(entry.keys.empty());
    EXPECT_EQ(entry.key(), "");
    EXPECT_EQ(entry.textOrEmpty(), "");
    EXPECT_FALSE(entry.selected);
    EXPECT_TRUE(entry.enabled);
    EXPECT_TRUE(entry.visible);
    EXPECT_FALSE(entry.icon);
    EXPECT_EQ(entry.selectedTab, std::nullopt);
}

TEST(SwingEntryPin, ReadsEveryMemberOfASpinner)
{
    const SwingEntryPin entry = entryOf(
        R"({"id": "s/spinner:ScaleY", "parent": 8, "kind": "SPINNER", "name": "ScaleY",
            "text": "0.1", "tip": "Scale", "tipKeys": ["a.ttip"], "value": 0.1, "unit": "",
            "enabled": false, "visible": false, "cell": "cell 0 1"})");
    EXPECT_EQ(entry.id, "s/spinner:ScaleY");
    EXPECT_EQ(entry.parent, 8U);
    EXPECT_EQ(entry.kind, SwingEntryKind::SPINNER);
    EXPECT_EQ(entry.name, "ScaleY");
    EXPECT_EQ(entry.text, "0.1");
    EXPECT_EQ(entry.tip, "Scale");
    EXPECT_EQ(entry.tipKeys, std::vector<std::string>{"a.ttip"});
    EXPECT_EQ(entry.value, 0.1);
    EXPECT_EQ(entry.unit, "");
    EXPECT_FALSE(entry.enabled);
    EXPECT_FALSE(entry.visible);
    EXPECT_EQ(entry.cell, "cell 0 1");
}

TEST(SwingEntryPin, ReadsAMenuItemAComboBoxAndAColour)
{
    const SwingEntryPin item =
        entryOf(R"({"kind": "ITEM", "text": "New", "keys": ["main.menu.file.new"],
                    "accelerator": "ctrl pressed N", "mnemonic": "N", "icon": true})");
    EXPECT_EQ(item.key(), "main.menu.file.new");
    EXPECT_EQ(item.accelerator, "ctrl pressed N");
    EXPECT_EQ(item.mnemonic, "N");
    EXPECT_TRUE(item.icon);

    const SwingEntryPin combo =
        entryOf(R"({"kind": "COMBO", "name": "LineStyle", "text": "Default style",
                    "items": ["", "Solid"], "selectedIndex": -1, "editable": true})");
    EXPECT_EQ(combo.items, (std::vector<std::string>{"", "Solid"}));
    EXPECT_EQ(combo.selectedIndex, -1);
    EXPECT_EQ(combo.editable, true);

    const SwingEntryPin color = entryOf(R"({"kind": "COLOR", "color": [212, 185, 145, 255]})");
    EXPECT_EQ(color.color, (SwingColorPin{.red = 212, .green = 185, .blue = 145, .alpha = 255}));
}

TEST(SwingEntryPin, ReadsASliderATableATabbedPaneAndAField)
{
    const SwingEntryPin slider =
        entryOf(R"({"kind": "SLIDER", "min": 0, "max": 1000, "position": 583, "value": 0.05})");
    EXPECT_EQ(slider.min, 0);
    EXPECT_EQ(slider.max, 1000);
    EXPECT_EQ(slider.position, 583);

    const SwingEntryPin table =
        entryOf(R"({"kind": "TABLE", "columns": ["Material", "Type"], "rows": 82})");
    EXPECT_EQ(table.columns, (std::vector<std::string>{"Material", "Type"}));
    EXPECT_EQ(table.rows, 82);

    const SwingEntryPin check = entryOf(R"({"kind": "CHECK", "text": "Filled", "selected": true})");
    EXPECT_TRUE(check.selected);

    const SwingEntryPin tabs = entryOf(R"({"kind": "TABS", "selected": 3})");
    EXPECT_EQ(tabs.selectedTab, 3);
    EXPECT_FALSE(tabs.selected);

    const SwingEntryPin field =
        entryOf(R"({"kind": "FIELD", "placeholder": "Hex color", "editable": false})");
    EXPECT_EQ(field.placeholder, "Hex color");
    EXPECT_EQ(field.editable, false);

    const SwingEntryPin nan = entryOf(R"({"kind": "SPINNER", "value": "NaN"})");
    EXPECT_TRUE(std::isnan(nan.value.value_or(0.0)));
}

/// Those of @p texts that parse as an entry (the 10th of its walk).
[[nodiscard]] std::vector<std::string> acceptedEntries(const std::vector<std::string_view>& texts)
{
    std::vector<std::string> accepted;
    for (const std::string_view text : texts)
    {
        const Result<SwingEntryPin> entry = parseSwingEntryPinText(text, 10);
        if (entry.has_value() || entry.error().code != ErrorCode::PARSE)
        {
            accepted.emplace_back(text);
        }
    }
    return accepted;
}

TEST(SwingEntryPin, RefusesWhatTheTableMustNotHold)
{
    const std::vector<std::string_view> bad{
        R"({"text": "no kind"})",
        R"({"kind": "WIDGET"})",
        R"({"kind": "LABEL", "colour": [0, 0, 0, 255]})",
        R"({"kind": "LABEL", "text": 3})",
        R"({"kind": "LABEL", "parent": 10})",
        R"({"kind": "LABEL", "parent": -1})",
        R"({"kind": "CHECK", "selected": false})",
        R"({"kind": "TABS", "selected": true})",
        R"({"kind": "LABEL", "enabled": true})",
        R"({"kind": "LABEL", "visible": "no"})",
        R"({"kind": "LABEL", "icon": false})",
        R"({"kind": "LABEL", "keys": []})",
        R"({"kind": "COLOR", "color": [0, 0, 256, 255]})",
        R"({"kind": "COLOR", "color": [0, 0, 0]})",
        R"({"kind": "SPINNER", "value": "a lot"})",
        R"({"kind": "COMBO", "items": "Solid"})",
        R"({"kind": "SLIDER", "max": 4294967296})",
        R"(["kind", "LABEL"])",
        R"({"kind": "LABEL")",
    };
    EXPECT_EQ(acceptedEntries(bad), std::vector<std::string>{});
}

[[nodiscard]] std::vector<SwingEntryPin> sampleWalk()
{
    const std::vector<std::string_view> texts{
        R"({"kind": "BORDER", "text": "2D Figure Style"})",
        R"({"parent": 0, "kind": "CHECK", "keys": ["a.check"]})",
        R"({"kind": "BORDER", "text": "3D Appearance"})",
        R"({"parent": 2, "kind": "CHECK", "keys": ["a.check"]})",
        R"({"parent": 2, "kind": "TABS", "selected": 0})",
        R"({"parent": 4, "kind": "TAB", "text": "Inside"})",
        R"({"parent": 5, "kind": "SPINNER", "name": "ScaleX"})",
    };
    std::vector<SwingEntryPin> walk;
    walk.reserve(texts.size());
    for (const std::string_view text : texts)
    {
        walk.push_back(entryOf(text, walk.size()));
    }
    return walk;
}

TEST(SwingEntryPin, FindsTheChildrenAndTheEntriesBelowAnEntry)
{
    const std::vector<SwingEntryPin> walk = sampleWalk();
    EXPECT_EQ(swingEntryChildren(walk, std::nullopt), (std::vector<std::size_t>{0, 2}));
    EXPECT_EQ(swingEntryChildren(walk, 2), (std::vector<std::size_t>{3, 4}));
    EXPECT_EQ(swingEntryChildren(walk, 6), std::vector<std::size_t>{});
    EXPECT_TRUE(isSwingEntryBelow(walk, 6, 2));
    EXPECT_TRUE(isSwingEntryBelow(walk, 6, 5));
    EXPECT_FALSE(isSwingEntryBelow(walk, 6, 0));
    EXPECT_FALSE(isSwingEntryBelow(walk, 2, 2));

    EXPECT_EQ(findSwingEntryByKey(walk, SwingEntryKind::CHECK, "a.check"), 1U);
    EXPECT_EQ(findSwingEntryByKey(walk, SwingEntryKind::CHECK, "a.check", 2), 3U);
    EXPECT_EQ(findSwingEntryByKey(walk, SwingEntryKind::LABEL, "a.check"), std::nullopt);
    EXPECT_EQ(findSwingEntryByName(walk, SwingEntryKind::SPINNER, "ScaleX"), 6U);
    EXPECT_EQ(findSwingEntryByName(walk, SwingEntryKind::SPINNER, "ScaleX", 0), std::nullopt);
}

}  // namespace
}  // namespace QtRocket::Test
