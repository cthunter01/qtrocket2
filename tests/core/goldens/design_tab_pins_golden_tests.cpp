// The design-tab pins (goldens/DesignTabPins.h): the reader against small documents, and the
// committed inventory of OpenRocket's Design tab against what it must hold for the exit check
// DesignTabChecklistGolden (plan 12.6, E1) and against what QtRocket's core says of the same
// components and designs (which kinds are massive, which decals the example holds).

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "goldens/DesignTabPins.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{
namespace
{

/// The OpenRocket commit of the goldens (tests/data/goldens/manifest.json).
constexpr std::string_view kOpenRocketCommit = "5f164fd0e05d6e188857b0185601293b7a6e9eaf";

/// What is compared: the mismatches, as lines.
using Mismatches = std::vector<std::string>;

/// The committed inventory, or null after reporting why it cannot be read.
[[nodiscard]] const DesignTabPins* committedPins()
{
    const Result<DesignTabPins>& pins = designTabPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The surface @p id of the committed inventory, or null after reporting that there is none.
[[nodiscard]] const DesignTabSurfacePin* committedSurface(std::string_view id)
{
    const DesignTabPins* pins = committedPins();
    if (pins == nullptr)
    {
        return nullptr;
    }
    const DesignTabSurfacePin* surface = pins->find(id);
    if (surface == nullptr)
    {
        ADD_FAILURE() << "no surface " << id;
    }
    return surface;
}

/// The index of the first entry of @p surface of the kind @p kind, or nullopt.
[[nodiscard]] std::optional<std::size_t> firstOfKind(const DesignTabSurfacePin& surface,
                                                     SwingEntryKind             kind)
{
    for (std::size_t i = 0; i < surface.entries.size(); ++i)
    {
        if (surface.entries[i].kind == kind)
        {
            return i;
        }
    }
    return std::nullopt;
}

/// The texts of the children of @p parent in @p surface's walk.
[[nodiscard]] std::vector<std::string> childTexts(const DesignTabSurfacePin& surface,
                                                  std::optional<std::size_t> parent)
{
    const std::vector<std::size_t> children = swingEntryChildren(surface.entries, parent);
    std::vector<std::string>       texts;
    texts.reserve(children.size());
    for (const std::size_t child : children)
    {
        texts.emplace_back(surface.entries[child].textOrEmpty());
    }
    return texts;
}

/// The one keys of the children of @p parent in @p surface's walk.
[[nodiscard]] std::vector<std::string> childKeys(const DesignTabSurfacePin& surface,
                                                 std::optional<std::size_t> parent)
{
    const std::vector<std::size_t> children = swingEntryChildren(surface.entries, parent);
    std::vector<std::string>       keys;
    keys.reserve(children.size());
    for (const std::size_t child : children)
    {
        keys.emplace_back(surface.entries[child].key());
    }
    return keys;
}

/// The texts of the tabs of the first tabbed pane of @p surface (none when it has no tabs).
[[nodiscard]] std::vector<std::string> tabTitles(const DesignTabSurfacePin& surface)
{
    const std::optional<std::size_t> tabs = firstOfKind(surface, SwingEntryKind::TABS);
    return tabs.has_value() ? childTexts(surface, tabs) : std::vector<std::string>{};
}

/// The first entry of @p surface whose one key is @p key, or null.
[[nodiscard]] const SwingEntryPin* entryWithKey(const DesignTabSurfacePin& surface,
                                                std::string_view           key)
{
    const auto found = std::ranges::find(surface.entries, key, &SwingEntryPin::key);
    return found == surface.entries.end() ? nullptr : &*found;
}

/// Whether a component of @p kind is massive in QtRocket's core.
[[nodiscard]] bool isMassiveKind(ComponentKind kind)
{
    if (!ComponentFactory::isCreatable(kind))
    {
        return false;  // the rocket
    }
    return ComponentFactory::createWithBuiltinMaterials(kind)->isMassive();
}

// ------------------------------------------------------------------------------ the reader

constexpr std::string_view kSmallInventory = R"({
 "schema": "design-tab", "schemaVersion": 1, "generator": "test",
 "openrocket": {"commit": "c"},
 "surfaces": [
  {"surface": {"id": "new/stage/menubar", "kind": "menubar", "design": "new", "selection": "stage"},
   "entries": [
    {"id": "new/stage/menubar/menu:main.menu.file", "kind": "MENU", "text": "File",
     "keys": ["main.menu.file"], "mnemonic": "F"},
    {"id": "new/stage/menubar/menu:main.menu.file/item:New", "parent": 0, "kind": "ITEM",
     "text": "New", "enabled": false}
   ]},
  {"surface": {"id": "new/dialog/scale", "kind": "dialog", "design": "new", "title": "Scale design",
               "modal": true, "opened": {"from": "Edit > Scale...", "usage": 2}},
   "entries": []}
 ]
})";

TEST(DesignTabPins, ReadsASmallInventory)
{
    const Result<DesignTabPins> pins = parseDesignTabPinsText(kSmallInventory);
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    EXPECT_EQ(pins->schemaVersion, kDesignTabPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, "c");
    ASSERT_EQ(pins->surfaces.size(), 2U);
    const DesignTabSurfacePin& menubar = pins->surfaces[0];
    EXPECT_EQ(menubar.id, "new/stage/menubar");
    EXPECT_EQ(menubar.kind, "menubar");
    EXPECT_EQ(menubar.design, "new");
    EXPECT_EQ(menubar.selection, "stage");
    ASSERT_EQ(menubar.entries.size(), 2U);
    EXPECT_EQ(menubar.indexOf("new/stage/menubar/menu:main.menu.file/item:New"), 1U);
    const SwingEntryPin* item = pins->findEntry("new/stage/menubar/menu:main.menu.file/item:New");
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(item->parent, 0U);
    EXPECT_FALSE(item->enabled);
    EXPECT_EQ(pins->findEntry("new/stage/menubar/menu:Edit"), nullptr);

    const DesignTabSurfacePin* dialog = pins->find("new/dialog/scale");
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->title, "Scale design");
    EXPECT_EQ(dialog->modal, true);
    EXPECT_EQ(dialog->opened.at("from"), "Edit > Scale...");
    EXPECT_EQ(dialog->opened.at("usage"), "2");
    EXPECT_EQ(pins->ofKind("dialog").size(), 1U);
    EXPECT_EQ(pins->ofKind("popup").size(), 0U);
}

/// @p text with its first @p from replaced by @p to.
[[nodiscard]] std::string replacedIn(std::string_view text, std::string_view from,
                                     std::string_view to)
{
    std::string replaced(text);
    const auto  where = replaced.find(from);
    if (where == std::string::npos)
    {
        ADD_FAILURE() << "no " << from;
        return replaced;
    }
    return replaced.replace(where, from.size(), to);
}

/// Those of @p texts that parse as an inventory.
[[nodiscard]] std::vector<std::string> acceptedInventories(const std::vector<std::string>& texts)
{
    std::vector<std::string> accepted;
    for (const std::string& text : texts)
    {
        const Result<DesignTabPins> pins = parseDesignTabPinsText(text);
        if (pins.has_value() || pins.error().code != ErrorCode::PARSE)
        {
            accepted.push_back(text);
        }
    }
    return accepted;
}

TEST(DesignTabPins, RefusesWhatAnInventoryMustNotHold)
{
    const std::string_view         small = kSmallInventory;
    const std::vector<std::string> bad{
        replacedIn(small, R"("schema": "design-tab")", R"("schema": "design")"),
        replacedIn(small, R"("schemaVersion": 1)", R"("schemaVersion": 2)"),
        replacedIn(small, R"("kind": "menubar")", R"("kind": "window")"),
        replacedIn(small, R"("id": "new/stage/menubar/menu:main.menu.file/item:New")",
                   R"("id": "new/stage/menubar/menu:main.menu.file")"),
        replacedIn(small, R"("id": "new/dialog/scale")", R"("id": "new/stage/menubar")"),
        replacedIn(small, R"("id": "new/stage/menubar/menu:main.menu.file/item:New", )", ""),
        replacedIn(small, R"("parent": 0)", R"("parent": 1)"),
        replacedIn(small, R"("modal": true)", R"("modal": "yes")"),
        replacedIn(small, R"("design": "new", "title")", R"("design": "new", "titel")"),
        std::string("{"),
    };
    EXPECT_EQ(acceptedInventories(bad), std::vector<std::string>{});
}

// ------------------------------------------------------------------------------ the committed
// inventory

/// The number of entries of the committed inventory.
[[nodiscard]] std::size_t entryCount(const DesignTabPins& pins)
{
    std::size_t entries = 0;
    for (const DesignTabSurfacePin& surface : pins.surfaces)
    {
        entries += surface.entries.size();
    }
    return entries;
}

TEST(DesignTabPinsGolden, ReadsTheCommittedInventory)
{
    const DesignTabPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, kDesignTabPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, kOpenRocketCommit);
    // The size of the inventory when it was made (2026-11-28): a probe that walks less fails here.
    EXPECT_EQ(pins->surfaces.size(), 54U);
    EXPECT_EQ(entryCount(*pins), 2326U);
}

/// The kinds of the new design, in the order the probe walks their dialogs.
constexpr std::array<ComponentKind, 22> kWalkedKinds{ComponentKind::ROCKET,
                                                     ComponentKind::AXIAL_STAGE,
                                                     ComponentKind::NOSE_CONE,
                                                     ComponentKind::BODY_TUBE,
                                                     ComponentKind::TRANSITION,
                                                     ComponentKind::TRAPEZOID_FIN_SET,
                                                     ComponentKind::ELLIPTICAL_FIN_SET,
                                                     ComponentKind::FREEFORM_FIN_SET,
                                                     ComponentKind::TUBE_FIN_SET,
                                                     ComponentKind::LAUNCH_LUG,
                                                     ComponentKind::RAIL_BUTTON,
                                                     ComponentKind::INNER_TUBE,
                                                     ComponentKind::TUBE_COUPLER,
                                                     ComponentKind::CENTERING_RING,
                                                     ComponentKind::BULKHEAD,
                                                     ComponentKind::ENGINE_BLOCK,
                                                     ComponentKind::PARACHUTE,
                                                     ComponentKind::STREAMER,
                                                     ComponentKind::SHOCK_CORD,
                                                     ComponentKind::MASS_COMPONENT,
                                                     ComponentKind::PARALLEL_STAGE,
                                                     ComponentKind::POD_SET};

/// The ids of the surfaces the inventory holds, in its order.
[[nodiscard]] std::vector<std::string> expectedSurfaceIds()
{
    std::vector<std::string> ids;
    for (const std::string_view selection : {"stage", "body-tube", "nose-cone+body-tube", "rocket"})
    {
        for (const std::string_view part : {"menubar", "popup", "design-panel"})
        {
            ids.push_back(std::format("new/{}/{}", selection, part));
        }
    }
    ids.emplace_back("new/rocket-panel");
    ids.emplace_back("new/calipers");
    for (const ComponentKind kind : kWalkedKinds)
    {
        ids.push_back(std::format("new/config/{}", className(kind)));
    }
    ids.emplace_back("new/config/NoseCone+BodyTube");
    ids.emplace_back("new/preferences");
    for (const std::string_view dialog :
         {"scale", "scale-fin", "custom-material", "display-settings", "capture", "edit-decal",
          "edit-decal-shared", "texture-body-tube", "texture-fin-set", "about", "license"})
    {
        ids.push_back(std::format("new/dialog/{}", dialog));
    }
    for (const std::string_view id :
         {"new/caliper-popup", "decals/stage/menubar", "decals/body-tube/popup",
          "decals/config/BodyTube", "decals/dialog/export-decals"})
    {
        ids.emplace_back(id);
    }
    return ids;
}

/// The ids of @p pins' surfaces, in its order.
[[nodiscard]] std::vector<std::string> surfaceIds(const DesignTabPins& pins)
{
    std::vector<std::string> ids;
    ids.reserve(pins.surfaces.size());
    for (const DesignTabSurfacePin& surface : pins.surfaces)
    {
        ids.push_back(surface.id);
    }
    return ids;
}

TEST(DesignTabPinsGolden, HoldsTheSurfacesOfTheDesignTab)
{
    const DesignTabPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(surfaceIds(*pins), expectedSurfaceIds());
}

/// The entries of @p pins whose id does not continue their parent's or whose parent is no
/// container.
[[nodiscard]] Mismatches nestingMismatches(const DesignTabPins& pins)
{
    const std::set<SwingEntryKind> containers{SwingEntryKind::MENU,     SwingEntryKind::KEBAB,
                                              SwingEntryKind::DROPDOWN, SwingEntryKind::COMBO,
                                              SwingEntryKind::TABS,     SwingEntryKind::TAB,
                                              SwingEntryKind::BORDER};
    Mismatches                     mismatches;
    for (const DesignTabSurfacePin& surface : pins.surfaces)
    {
        for (const SwingEntryPin& entry : surface.entries)
        {
            const SwingEntryPin* parent =
                entry.parent.has_value() ? &surface.entries.at(*entry.parent) : nullptr;
            const std::string& parentId = parent != nullptr ? parent->id : surface.id;
            if (!entry.id.starts_with(parentId + "/") ||
                (parent != nullptr && !containers.contains(parent->kind)))
            {
                mismatches.push_back(entry.id);
            }
        }
    }
    return mismatches;
}

TEST(DesignTabPinsGolden, NestsEveryEntryInAContainerOfItsSurface)
{
    const DesignTabPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(nestingMismatches(*pins), noGoldenMismatches());
}

/// The configuration dialogs whose Appearance tab is not where OpenRocket puts it: present for a
/// massive kind (as QtRocket's core says), between Override and Comment; the Rocket's dialog has
/// no tabs.
[[nodiscard]] Mismatches appearanceTabMismatches()
{
    Mismatches mismatches;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        const DesignTabSurfacePin* surface =
            committedSurface(std::format("new/config/{}", className(kind)));
        if (surface == nullptr || surface->component != className(kind))
        {
            mismatches.push_back(std::format("{}: no dialog", className(kind)));
            continue;
        }
        const std::vector<std::string> tabs       = tabTitles(*surface);
        const auto                     appearance = std::ranges::find(tabs, "Appearance");
        const bool placed   = appearance != tabs.end() && appearance != tabs.begin() &&
                              appearance + 1 != tabs.end() && *(appearance - 1) == "Override" &&
                              *(appearance + 1) == "Comment";
        const bool expected = kind == ComponentKind::ROCKET ? tabs.empty() : true;
        if (!expected || placed != isMassiveKind(kind) || (!placed && appearance != tabs.end()))
        {
            mismatches.push_back(std::format("{}: the Appearance tab", className(kind)));
        }
    }
    return mismatches;
}

TEST(DesignTabPinsGolden, GivesEveryMassiveKindAnAppearanceTabBetweenOverrideAndComment)
{
    EXPECT_EQ(appearanceTabMismatches(), noGoldenMismatches());
}

TEST(DesignTabPinsGolden, OpensAMixedSelectionOnTabIndexOne)
{
    const DesignTabSurfacePin* surface = committedSurface("new/config/NoseCone+BodyTube");
    ASSERT_NE(surface, nullptr);
    EXPECT_EQ(surface->component, "NoseCone");
    EXPECT_EQ(surface->with, std::vector<std::string>{"BodyTube"});
    EXPECT_EQ(tabTitles(*surface), (std::vector<std::string>{"Override", "Appearance", "Comment"}));
    const std::optional<std::size_t> tabs = firstOfKind(*surface, SwingEntryKind::TABS);
    ASSERT_TRUE(tabs.has_value());
    EXPECT_EQ(surface->entries.at(tabs.value_or(0)).selectedTab, 1);
}

/// The configuration dialogs whose kebab menu is not OpenRocket's: Scale, a separator, the two
/// exports, in every dialog but the Rocket's, which has none.
[[nodiscard]] Mismatches kebabMismatches(const DesignTabPins& pins)
{
    const std::vector<std::string> items{"Scale", "", "Export as OBJ (.obj)",
                                         "Export as SVG (.svg)"};
    Mismatches                     mismatches;
    for (const DesignTabSurfacePin* surface : pins.ofKind("config-dialog"))
    {
        const std::optional<std::size_t> kebab = firstOfKind(*surface, SwingEntryKind::KEBAB);
        const bool right = surface->component == "Rocket"
                               ? !kebab.has_value()
                               : kebab.has_value() && childTexts(*surface, kebab) == items;
        if (!right)
        {
            mismatches.push_back(surface->id);
        }
    }
    return mismatches;
}

TEST(DesignTabPinsGolden, GivesEveryComponentDialogButTheRocketsTheKebabMenu)
{
    const DesignTabPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(kebabMismatches(*pins), noGoldenMismatches());
}

/// The material combos (the combo boxes with children: their popup's extra buttons) of the
/// configuration dialogs, and those whose buttons are not "Add custom material" and "Edit
/// materials".
struct MaterialCombos
{
    std::size_t count{};
    Mismatches  mismatches;
};

[[nodiscard]] MaterialCombos materialCombos(const DesignTabPins& pins)
{
    const std::vector<std::string> buttons{"MaterialPanel.but.AddCustomMaterial",
                                           "MaterialPanel.but.EditMaterials"};
    MaterialCombos                 combos;
    for (const DesignTabSurfacePin* surface : pins.ofKind("config-dialog"))
    {
        for (std::size_t i = 0; i < surface->entries.size(); ++i)
        {
            if (surface->entries[i].kind != SwingEntryKind::COMBO ||
                swingEntryChildren(surface->entries, i).empty())
            {
                continue;
            }
            ++combos.count;
            if (childKeys(*surface, i) != buttons)
            {
                combos.mismatches.push_back(surface->entries[i].id);
            }
        }
    }
    return combos;
}

TEST(DesignTabPinsGolden, OffersCustomMaterialsInEveryMaterialCombo)
{
    const DesignTabPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    const MaterialCombos combos = materialCombos(*pins);
    EXPECT_EQ(combos.mismatches, noGoldenMismatches());
    // The material combos of the new design's 17 kinds that have materials (the fin sets'
    // fillets and the parachute's lines too: 21) and the decal example's body tube.
    EXPECT_EQ(combos.count, 22U);
}

TEST(DesignTabPinsGolden, PutsScaleFinIntoTheFreeformFinSetsPointActions)
{
    const DesignTabSurfacePin* surface = committedSurface("new/config/FreeformFinSet");
    ASSERT_NE(surface, nullptr);
    const SwingEntryPin* actions = entryWithKey(*surface, "FreeformFinSetConfig.lbl.pointActions");
    ASSERT_NE(actions, nullptr);
    EXPECT_EQ(actions->kind, SwingEntryKind::DROPDOWN);
    EXPECT_EQ(childKeys(*surface, surface->indexOf(actions->id)),
              (std::vector<std::string>{"FreeformFinSetConfig.lbl.scaleFin",
                                        "CustomFinImport.button.label",
                                        "FreeformFinSetConfig.lbl.exportCSV"}));
}

/// Whether the surface @p id shows the item of the key @p key enabled ("none" when it has none).
[[nodiscard]] std::string_view itemState(std::string_view id, std::string_view key)
{
    const DesignTabSurfacePin* surface = committedSurface(id);
    const SwingEntryPin*       item    = surface != nullptr ? entryWithKey(*surface, key) : nullptr;
    if (item == nullptr)
    {
        return "none";
    }
    return item->enabled ? "enabled" : "disabled";
}

TEST(DesignTabPinsGolden, EnablesTheMenuItemsOfMilestoneFiveAsOpenRocketDoes)
{
    // Save decal images...: when the design has decals (at the window's creation: OpenRocket bug
    // 64); Components of same color: for one massive component; Scale: always.
    constexpr std::string_view kDecals    = "main.menu.file.exportDecal";
    constexpr std::string_view kSameColor = "RocketActions.Select.SelectSameColorAct";
    constexpr std::string_view kScale     = "RocketActions.ScaleAct.Scale";
    EXPECT_EQ(itemState("new/stage/menubar", kDecals), "disabled");
    EXPECT_EQ(itemState("new/stage/menubar", kSameColor), "disabled");
    EXPECT_EQ(itemState("new/stage/menubar", kScale), "enabled");
    EXPECT_EQ(itemState("new/body-tube/menubar", kDecals), "disabled");
    EXPECT_EQ(itemState("new/body-tube/menubar", kSameColor), "enabled");
    EXPECT_EQ(itemState("new/body-tube/menubar", kScale), "enabled");
    EXPECT_EQ(itemState("new/nose-cone+body-tube/menubar", kSameColor), "disabled");
    EXPECT_EQ(itemState("new/rocket/menubar", kSameColor), "disabled");
    EXPECT_EQ(itemState("new/rocket/menubar", kScale), "enabled");
    EXPECT_EQ(itemState("decals/stage/menubar", kDecals), "enabled");
    EXPECT_EQ(itemState("decals/stage/menubar", kSameColor), "disabled");
}

/// The file names of the decal images of "A simple model rocket" as QtRocket loads it.
[[nodiscard]] std::vector<std::string> exampleDecalFileNames()
{
    const GoldenExample* example = findGoldenExample("A simple model rocket.ork");
    if (example == nullptr)
    {
        ADD_FAILURE() << "no example A simple model rocket";
        return {};
    }
    const Result<LoadedDocument> loaded = loadGoldenExample(*example);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().message;
        return {};
    }
    const std::vector<std::shared_ptr<DecalImage>> images = loaded->document->getDecalList();
    std::vector<std::string>                       names;
    names.reserve(images.size());
    for (const std::shared_ptr<DecalImage>& image : images)
    {
        names.push_back(std::filesystem::path(image->getName()).filename().string());
    }
    return names;
}

TEST(DesignTabPinsGolden, ExportsTheDecalsQtRocketLoadsFromTheExample)
{
    const DesignTabSurfacePin* surface = committedSurface("decals/dialog/export-decals");
    ASSERT_NE(surface, nullptr);
    const std::optional<std::size_t> list = firstOfKind(*surface, SwingEntryKind::LIST);
    ASSERT_TRUE(list.has_value());
    const std::vector<std::string> names = exampleDecalFileNames();
    EXPECT_EQ(surface->entries.at(list.value_or(0)).items, names);
    EXPECT_EQ(names, (std::vector<std::string>{"BodyStripe.png", "TailStripe.png"}));
}

/// The keys of the tabs of @p surface's first tabbed pane that have (@p walked) or have not
/// widgets below them.
[[nodiscard]] std::vector<std::string> tabKeys(const DesignTabSurfacePin& surface, bool walked)
{
    const std::optional<std::size_t> pane = firstOfKind(surface, SwingEntryKind::TABS);
    if (!pane.has_value())
    {
        return {};
    }
    std::vector<std::string> keys;
    for (const std::size_t tab : swingEntryChildren(surface.entries, pane))
    {
        if (swingEntryChildren(surface.entries, tab).empty() != walked)
        {
            keys.emplace_back(surface.entries[tab].key());
        }
    }
    return keys;
}

TEST(DesignTabPinsGolden, ListsThePreferencesTabsWithThePagesOfMilestoneFive)
{
    const DesignTabSurfacePin* surface = committedSurface("new/preferences");
    ASSERT_NE(surface, nullptr);
    EXPECT_EQ(tabKeys(*surface, true),
              (std::vector<std::string>{"pref.dlg.tab.UI", "pref.dlg.tab.Materials",
                                        "pref.dlg.tab.Graphics"}));
    EXPECT_EQ(
        tabKeys(*surface, false),
        (std::vector<std::string>{"pref.dlg.tab.General", "pref.dlg.tab.Design",
                                  "pref.dlg.tab.Simulation", "SimulationConfigDialog.tab.Warnings",
                                  "pref.dlg.tab.Launch", "pref.dlg.tab.Units"}));
}

/// Whether @p kind's text is the value its widget shows (a number, a unit, a field's text, a
/// combo box's selected item).
[[nodiscard]] bool showsAValue(SwingEntryKind kind) noexcept
{
    return kind == SwingEntryKind::SPINNER || kind == SwingEntryKind::SLIDER ||
           kind == SwingEntryKind::UNIT || kind == SwingEntryKind::FIELD ||
           kind == SwingEntryKind::TEXTAREA || kind == SwingEntryKind::COMBO;
}

/// Whether @p id is @p base or @p base with a sibling's "#<n>".
[[nodiscard]] bool isIdOrRepeat(std::string_view id, std::string_view base)
{
    if (!id.starts_with(base))
    {
        return false;
    }
    const std::string_view rest = id.substr(base.size());
    return rest.empty() ||
           (rest.size() > 1 && rest.front() == '#' &&
            rest.substr(1).find_first_not_of("0123456789") == std::string_view::npos);
}

/// The entries that show a value and have a bound property whose id does not name that property:
/// "<parent's id>/<kind>:<property>", with "#<n>" for a sibling's repeat.
[[nodiscard]] Mismatches valueWidgetIdMismatches(const DesignTabPins& pins)
{
    Mismatches mismatches;
    for (const DesignTabSurfacePin& surface : pins.surfaces)
    {
        for (const SwingEntryPin& entry : surface.entries)
        {
            if (!showsAValue(entry.kind) || entry.name.empty())
            {
                continue;
            }
            const std::string& parent =
                entry.parent.has_value() ? surface.entries.at(*entry.parent).id : surface.id;
            std::string kind(swingEntryKindName(entry.kind));
            std::ranges::transform(kind, kind.begin(), [](char c) {
                return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            });
            if (!isIdOrRepeat(entry.id, std::format("{}/{}:{}", parent, kind, entry.name)))
            {
                mismatches.push_back(entry.id);
            }
        }
    }
    return mismatches;
}

// The id of an entry that shows a value names the property its model binds (QtRocket's
// objectName), not the value: a changed default or value renames no entry of the checklist.
TEST(DesignTabPinsGolden, NamesTheWidgetsThatShowAValueByTheirProperty)
{
    const DesignTabPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(valueWidgetIdMismatches(*pins), noGoldenMismatches());
    EXPECT_NE(pins->findEntry("new/config/BodyTube/tabs:/tab:RocketCompCfg.tab.Appearance/"
                              "border:AppearanceCfg.TitledBorder.3DAppearance/spinner:ScaleY"),
              nullptr);
}

// The items of File > Open example are the example designs' titles, which OpenRocket does not
// translate: they have no key, even where messages.properties has a key of that English
// ("Simulation extensions", simedtdlg.border.SimExt).
TEST(DesignTabPinsGolden, GivesTheExampleDesignsTitlesNoKey)
{
    const DesignTabSurfacePin* surface = committedSurface("new/stage/menubar");
    ASSERT_NE(surface, nullptr);
    const std::optional<std::size_t> menu =
        surface->indexOf("new/stage/menubar/menu:main.menu.file/menu:main.menu.file.openExample");
    ASSERT_TRUE(menu.has_value());
    std::size_t items = 0;
    for (const std::size_t child : swingEntryChildren(surface->entries, menu))
    {
        const SwingEntryPin& item = surface->entries.at(child);
        if (item.kind == SwingEntryKind::ITEM)
        {
            ++items;
            EXPECT_TRUE(item.keys.empty()) << item.id;
        }
    }
    // The sixteen examples (between three separators).
    EXPECT_EQ(items, 16U);
    const SwingEntryPin* extensions = surface->find(
        "new/stage/menubar/menu:main.menu.file/menu:main.menu.file.openExample/"
        "item:Simulation extensions");
    ASSERT_NE(extensions, nullptr);
    EXPECT_EQ(extensions->textOrEmpty(), "Simulation extensions");
}

}  // namespace
}  // namespace QtRocket::Test
