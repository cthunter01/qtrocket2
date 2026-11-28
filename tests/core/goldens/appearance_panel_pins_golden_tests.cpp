// The appearance-panel pins (goldens/AppearancePanelPins.h): the reader against small documents,
// and the committed table of OpenRocket's Appearance tab against QtRocket's core: for the sixteen
// examples and their re-saves, the components in tree order and, for every massive one, the values
// OpenRocket's tab shows of the component's own colour, line style and appearances, which come
// from the loaded design (the tab of a component that uses the default appearance shows
// DefaultAppearance's values, which the GUI's tests compare: Milestone 5, run 2, A3).

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/LineStyle.h"
#include "figure/DesignPinSupport.h"
#include "goldens/AppearancePanelPins.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{
namespace
{

/// The OpenRocket commit of the goldens (tests/data/goldens/manifest.json).
constexpr std::string_view kOpenRocketCommit = "5f164fd0e05d6e188857b0185601293b7a6e9eaf";

// ------------------------------------------------------------------------------ the reader

constexpr std::string_view kSmallTable = R"({
 "schema": "appearance-panel", "schemaVersion": 1, "generator": "test",
 "openrocket": {"commit": "c"},
 "tabSets": [["General", "Override", "Appearance", "Comment"], ["Override", "Appearance", "Comment"]],
 "entries": [
  {"kind": "BORDER", "text": "2D Figure Style"},
  {"parent": 0, "kind": "CHECK", "text": "Use default style", "selected": true},
  {"parent": 0, "kind": "COLOR", "color": [0, 0, 240, 255], "enabled": false}
 ],
 "panels": [[0, 1, 2], [0, 2]],
 "designs": [
  {"name": "example_a", "kind": "example", "file": "A.ork",
   "components": [["Rocket", "A", false], ["AxialStage", "Sustainer", false],
                  ["BodyTube", "Body tube", true], ["NoseCone", "Nose cone", true]],
   "dialogs": [
    {"component": 2, "title": "Body Tube configuration", "tabs": 0, "selected": 0, "appearance": 2,
     "changed": false, "panel": 0},
    {"component": 2, "with": [3], "title": "Multi-component configuration", "tabs": 1, "selected": 1,
     "appearance": 1, "changed": true, "panel": 1}
   ]}
 ]
})";

TEST(AppearancePanelPins, ReadsASmallTable)
{
    const Result<AppearancePanelPins> pins = parseAppearancePanelPinsText(kSmallTable);
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    EXPECT_EQ(pins->schemaVersion, kAppearancePanelPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, "c");
    ASSERT_EQ(pins->panels.size(), 2U);
    const AppearancePanelDesignPin* design = pins->find("example_a");
    ASSERT_NE(design, nullptr);
    EXPECT_EQ(pins->find("example_b"), nullptr);
    EXPECT_EQ(design->kind, "example");
    EXPECT_EQ(design->file, "A.ork");
    ASSERT_EQ(design->components.size(), 4U);
    EXPECT_EQ(design->components[2].className, "BodyTube");
    EXPECT_EQ(design->components[2].name, "Body tube");
    EXPECT_TRUE(design->components[2].massive);
    EXPECT_FALSE(design->components[0].massive);

    const AppearancePanelDialogPin* single = design->dialogOf(2);
    ASSERT_NE(single, nullptr);
    EXPECT_EQ(design->dialogOf(3), nullptr);
    EXPECT_EQ(single->tabs,
              (std::vector<std::string>{"General", "Override", "Appearance", "Comment"}));
    EXPECT_EQ(single->appearance, 2U);
    const std::vector<SwingEntryPin>& panel = pins->panelOf(*single);
    ASSERT_EQ(panel.size(), 3U);
    EXPECT_EQ(panel[1].parent, 0U);
    EXPECT_TRUE(panel[1].selected);

    const AppearancePanelDialogPin* multi = design->multiEdit();
    ASSERT_NE(multi, nullptr);
    EXPECT_EQ(multi->with, std::vector<std::size_t>{3});
    EXPECT_EQ(multi->selected, 1U);
    EXPECT_TRUE(multi->changed);
    EXPECT_EQ(pins->panelOf(*multi).size(), 2U);
}

TEST(AppearancePanelPins, RefusesWhatATableMustNotHold)
{
    const std::string small(kSmallTable);
    const auto        replaced = [&small](std::string_view from, std::string_view to) {
        std::string text  = small;
        const auto  where = text.find(from);
        EXPECT_NE(where, std::string::npos) << from;
        return text.replace(where, from.size(), to);
    };
    for (const std::string& text : {
             replaced(R"("schema": "appearance-panel")", R"("schema": "appearance")"),
             replaced(R"("schemaVersion": 1)", R"("schemaVersion": 2)"),
             replaced(R"("panels": [[0, 1, 2], [0, 2]])", R"("panels": [[0, 1, 3], [0, 2]])"),
             replaced(R"("panels": [[0, 1, 2], [0, 2]])", R"("panels": [[1, 0, 2], [0, 2]])"),
             replaced(R"("tabs": 1, "selected": 1)", R"("tabs": 2, "selected": 1)"),
             replaced(R"("appearance": 2,)", R"("appearance": 4,)"),
             replaced(R"("component": 2, "title")", R"("component": 1, "title")"),
             replaced(R"("with": [3])", R"("with": [4])"),
             replaced(R"("panel": 1})", R"("panel": 2})"),
             replaced(R"(["NoseCone", "Nose cone", true])", R"(["NoseCone", "Nose cone"])"),
             replaced(R"("changed": false,)", R"("changed": false, "modified": false,)"),
         })
    {
        const Result<AppearancePanelPins> pins = parseAppearancePanelPinsText(text);
        ASSERT_FALSE(pins.has_value()) << text;
        EXPECT_EQ(pins.error().code, ErrorCode::PARSE);
    }
}

// ------------------------------------------------------------------------------ the committed
// table

/// The committed table, or null after reporting why it cannot be read.
[[nodiscard]] const AppearancePanelPins* committedPins()
{
    const Result<AppearancePanelPins>& pins = appearancePanelPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// What is compared: the mismatches, as lines.
using Mismatches = std::vector<std::string>;

/// The name a design of OpenDesignsExitGolden has (designs.py's): the golden input's with '_'
/// for '-', after "resave_" for a re-save.
[[nodiscard]] std::string openDesignNameOf(const GoldenExample& example, ExampleSource source)
{
    std::string name = example.name;
    std::ranges::replace(name, '-', '_');
    return source == ExampleSource::RESAVE ? "resave_" + name : name;
}

/// The names of the designs of @p pins that are not where OpenDesignsExitGolden has them: the
/// sixteen examples, then their re-saves, the GUI reference last.
[[nodiscard]] Mismatches designOrderMismatches(const AppearancePanelPins& pins)
{
    Mismatches                        mismatches;
    const std::vector<GoldenExample>& examples = goldenExamples();
    if (examples.size() != 16 || pins.designs.size() != 66)
    {
        mismatches.push_back(
            std::format("{} examples, {} designs", examples.size(), pins.designs.size()));
        return mismatches;
    }
    for (std::size_t i = 0; i < examples.size(); ++i)
    {
        if (pins.designs[i].name != openDesignNameOf(examples[i], ExampleSource::ORIGINAL) ||
            pins.designs[i].file != examples[i].file ||
            pins.designs[16 + i].name != openDesignNameOf(examples[i], ExampleSource::RESAVE))
        {
            mismatches.push_back(examples[i].name);
        }
    }
    if (pins.designs.back().name != "gui_from_scratch")
    {
        mismatches.push_back(pins.designs.back().name);
    }
    return mismatches;
}

/// The dialogs of a table: all of them, the mixed multi-component edits, those that changed the
/// rocket.
struct DialogCounts
{
    std::size_t dialogs{};
    std::size_t multis{};
    std::size_t changing{};
};

[[nodiscard]] DialogCounts dialogCounts(const AppearancePanelPins& pins)
{
    DialogCounts counts;
    for (const AppearancePanelDesignPin& design : pins.designs)
    {
        counts.dialogs += design.dialogs.size();
        if (design.multiEdit() != nullptr)
        {
            ++counts.multis;
        }
        counts.changing += static_cast<std::size_t>(
            std::ranges::count(design.dialogs, true, &AppearancePanelDialogPin::changed));
    }
    return counts;
}

TEST(AppearancePanelTableGolden, ReadsTheCommittedTable)
{
    const AppearancePanelPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, kAppearancePanelPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, kOpenRocketCommit);
    // The 66 designs of OpenDesignsExitGolden, the examples first, then their re-saves.
    EXPECT_EQ(designOrderMismatches(*pins), noGoldenMismatches());
    // The size of the table when it was made (2026-11-28).
    const DialogCounts counts = dialogCounts(*pins);
    EXPECT_EQ(counts.dialogs, 1040U);
    EXPECT_EQ(counts.multis, 65U);
    // Only the dialogs of TestRockets' makeClusterPods' two body tubes change the rocket.
    EXPECT_EQ(counts.changing, 2U);
}

/// Whether @p dialog's Appearance tab sits between Override and Comment, and the dialog opens
/// on its first tab, or, a mixed multi-component edit, on the Appearance tab, index 1.
[[nodiscard]] bool isPlacedAsInOpenRocket(const AppearancePanelDialogPin& dialog)
{
    const std::size_t appearance = dialog.appearance;
    if (appearance == 0 || appearance + 1 >= dialog.tabs.size() ||
        dialog.tabs[appearance] != "Appearance" || dialog.tabs[appearance - 1] != "Override" ||
        dialog.tabs[appearance + 1] != "Comment")
    {
        return false;
    }
    if (dialog.with.empty())
    {
        return dialog.selected == 0;
    }
    return dialog.tabs == std::vector<std::string>{"Override", "Appearance", "Comment"} &&
           dialog.selected == 1 && dialog.title == "Multi-component configuration";
}

/// The dialogs of @p pins that are not isPlacedAsInOpenRocket().
[[nodiscard]] Mismatches placementMismatches(const AppearancePanelPins& pins)
{
    Mismatches mismatches;
    for (const AppearancePanelDesignPin& design : pins.designs)
    {
        for (const AppearancePanelDialogPin& dialog : design.dialogs)
        {
            if (!isPlacedAsInOpenRocket(dialog))
            {
                mismatches.push_back(std::format("{} #{}", design.name, dialog.component));
            }
        }
    }
    return mismatches;
}

TEST(AppearancePanelTableGolden, OpensEveryDialogOnItsFirstTabAndAMixedEditOnTheAppearanceTab)
{
    const AppearancePanelPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(placementMismatches(*pins), noGoldenMismatches());
}

// ------------------------------------------------------------------------------ against the core

/// A design of the table that the core loads: an example or its re-save.
struct AppearanceDesign
{
    const GoldenExample* example{nullptr};
    ExampleSource        source{ExampleSource::ORIGINAL};
};

// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const AppearanceDesign& design, std::ostream* out)
{
    *out << openDesignNameOf(*design.example, design.source);
}

[[nodiscard]] std::vector<AppearanceDesign> appearanceDesigns()
{
    std::vector<AppearanceDesign> designs;
    for (const ExampleSource source : {ExampleSource::ORIGINAL, ExampleSource::RESAVE})
    {
        for (const GoldenExample& example : goldenExamples())
        {
            designs.push_back({.example = &example, .source = source});
        }
    }
    return designs;
}

/// The decal images of a design as QtRocket loaded it.
struct DesignDecals
{
    /// The names of the document's decal list, in its order.
    std::vector<std::string> names;
    /// Whether QtRocket refused the design's decal images: the absolute paths of a plain .ork file
    /// (the decision 8 of 2026-10-14, the lookup-CSV rule: FileSystemAttachmentFactory), which
    /// OpenRocket takes (DecalRegistry names them "decals/<file>") and lists in the texture combo.
    bool refused{false};
};

/// The designs of the core's comparison whose decal images QtRocket refuses: OpenRocket's plain
/// re-save of "Parallel booster staging" names its six built-in textures by their absolute paths
/// in OpenRocket's jar ("/datafiles/textures/balsa.jpg").
constexpr std::array<std::string_view, 1> kRefusedDecalDesigns{
    "resave_example_parallel_booster_staging"};

/// The entry of @p panel of the kind @p kind with the one key @p key, below @p below (nullopt:
/// anywhere): its index, or nullopt after adding a mismatch.
[[nodiscard]] std::optional<std::size_t> keyed(const std::vector<SwingEntryPin>& panel,
                                               SwingEntryKind kind, std::string_view key,
                                               std::optional<std::size_t> below,
                                               Mismatches& mismatches, std::string_view where)
{
    const std::optional<std::size_t> found = findSwingEntryByKey(panel, kind, key, below);
    if (!found.has_value())
    {
        mismatches.push_back(std::format("{}: no {} {}", where, swingEntryKindName(kind), key));
    }
    return found;
}

/// @p texts joined by ", ".
[[nodiscard]] std::string joined(const std::vector<std::string>& texts)
{
    std::string text;
    for (const std::string& part : texts)
    {
        text += text.empty() ? part : ", " + part;
    }
    return text;
}

[[nodiscard]] bool sameColor(const std::optional<SwingColorPin>& pinned, const Color& color)
{
    return pinned == SwingColorPin{.red   = color.red(),
                                   .green = color.green(),
                                   .blue  = color.blue(),
                                   .alpha = color.alpha()};
}

/// The 2D figure style: Use default style for a component without a colour, else its colour;
/// the line style (Java's EnumModel over null and the four styles: "Default style", no index,
/// for none).
void compareFigureStyle(const std::vector<SwingEntryPin>& panel, const RocketComponent& component,
                        Mismatches& mismatches, std::string_view where)
{
    const std::optional<std::size_t> border =
        keyed(panel, SwingEntryKind::BORDER, "AppearanceCfg.TitledBorder.2DFigureStyle",
              std::nullopt, mismatches, where);
    const std::optional<std::size_t> useDefault =
        keyed(panel, SwingEntryKind::CHECK, "RocketCompCfg.checkbox.Usedefaultcolor", border,
              mismatches, where);
    if (!border.has_value() || !useDefault.has_value())
    {
        return;
    }
    if (panel[*useDefault].selected != !component.getColor().has_value())
    {
        mismatches.push_back(std::format("{}: Use default style", where));
    }
    const auto color = std::ranges::find_if(panel, [&](const SwingEntryPin& entry) {
        return entry.kind == SwingEntryKind::COLOR && entry.parent == border;
    });
    if (component.getColor().has_value() &&
        (color == panel.end() || !sameColor(color->color, *component.getColor())))
    {
        mismatches.push_back(std::format("{}: the component colour", where));
    }
    const std::optional<std::size_t> style =
        findSwingEntryByName(panel, SwingEntryKind::COMBO, "LineStyle", border);
    if (!style.has_value())
    {
        mismatches.push_back(std::format("{}: no line style", where));
        return;
    }
    const std::optional<LineStyle> lineStyle = component.getLineStyle();
    const int index = lineStyle.has_value()
                          ? 1 + static_cast<int>(std::ranges::find(kAllLineStyles, *lineStyle) -
                                                 kAllLineStyles.begin())
                          : -1;
    if (panel[*style].selectedIndex != index)
    {
        mismatches.push_back(std::format("{}: the line style", where));
    }
}

/// The spinner of @p panel below @p section bound to @p name: its value, or nullopt.
[[nodiscard]] std::optional<double> spinnerValue(const std::vector<SwingEntryPin>& panel,
                                                 std::string_view name, std::size_t section)
{
    const std::optional<std::size_t> spinner =
        findSwingEntryByName(panel, SwingEntryKind::SPINNER, name, section);
    return spinner.has_value() ? panel[*spinner].value : std::nullopt;
}

/// The texture combo box below @p section: the one whose first item is OpenRocket's "<none>".
[[nodiscard]] const SwingEntryPin* textureCombo(const std::vector<SwingEntryPin>& panel,
                                                std::size_t                       section)
{
    for (std::size_t i = 0; i < panel.size(); ++i)
    {
        if (panel[i].kind == SwingEntryKind::COMBO && isSwingEntryBelow(panel, i, section) &&
            !panel[i].items.empty() && panel[i].items.front() == "<none>")
        {
            return &panel[i];
        }
    }
    return nullptr;
}

/// The values a section of the 3D appearance shows of the explicit @p appearance (Java's
/// AppearanceBuilder of it): the paint, the shine and opacity, the texture's transformation,
/// image and edge mode.
void compareAppearanceValues(const std::vector<SwingEntryPin>& panel, std::size_t section,
                             const Appearance& appearance, const DesignDecals& decals,
                             Mismatches& mismatches, std::string_view where)
{
    const AppearanceBuilder builder(appearance);
    using Value = std::pair<std::string_view, double>;
    for (const auto& [name, value] :
         std::array{Value{"ScaleX", builder.getScaleX()}, Value{"ScaleY", builder.getScaleY()},
                    Value{"OffsetU", builder.getOffsetU()}, Value{"OffsetV", builder.getOffsetV()},
                    Value{"Rotation", builder.getRotation()}, Value{"Shine", builder.getShine()},
                    Value{"Opacity", builder.getOpacity()}})
    {
        if (spinnerValue(panel, name, section) != value)
        {
            mismatches.push_back(std::format("{}: {}", where, name));
        }
    }
    const auto paint = std::ranges::find_if(panel, [&](const SwingEntryPin& entry) {
        return entry.kind == SwingEntryKind::COLOR && entry.parent == section;
    });
    if (paint == panel.end() || !sameColor(paint->color, builder.getPaint()))
    {
        mismatches.push_back(std::format("{}: the paint", where));
    }
    const std::optional<std::size_t> affects =
        findSwingEntryByName(panel, SwingEntryKind::CHECK, "OpacityAffectsTexture", section);
    if (!affects.has_value() || panel[*affects].selected != builder.isOpacityAffectsTexture())
    {
        mismatches.push_back(std::format("{}: Opacity affects texture", where));
    }
    const std::optional<std::size_t> edge =
        findSwingEntryByName(panel, SwingEntryKind::COMBO, "EdgeMode", section);
    const auto mode =
        static_cast<int>(std::ranges::find(Decal::kAllEdgeModes, builder.getEdgeMode()) -
                         Decal::kAllEdgeModes.begin());
    if (!edge.has_value() || panel[*edge].selectedIndex != mode)
    {
        mismatches.push_back(std::format("{}: the edge mode", where));
    }
    const SwingEntryPin* texture = textureCombo(panel, section);
    if (texture == nullptr)
    {
        mismatches.push_back(std::format("{}: no texture", where));
        return;
    }
    if (decals.refused)
    {
        // OpenRocket lists the images QtRocket refused; QtRocket's component names none.
        if (!decals.names.empty() || builder.getImage().has_value() || texture->items.size() < 2)
        {
            mismatches.push_back(std::format("{}: the refused texture", where));
        }
        return;
    }
    std::vector<std::string> items{"<none>"};
    items.insert(items.end(), decals.names.begin(), decals.names.end());
    if (texture->items != items || texture->textOrEmpty() != builder.getImage().value_or("<none>"))
    {
        mismatches.push_back(
            std::format("{}: the texture: OpenRocket {} of [{}], QtRocket {} of [{}]", where,
                        texture->textOrEmpty(), joined(texture->items),
                        builder.getImage().value_or("<none>"), joined(items)));
    }
}

/// A section of the 3D appearance (the one below @p section, an outside or inside one): Use
/// default appearance for a component without that appearance, else its values when the box is
/// not ticked (a ticked box with an appearance is one equal to DefaultAppearance's, which the GUI
/// compares).
void compareAppearanceSection(const std::vector<SwingEntryPin>& panel, std::size_t section,
                              const std::optional<Appearance>& appearance,
                              const DesignDecals& decals, Mismatches& mismatches,
                              std::string_view where)
{
    const std::optional<std::size_t> useDefault = keyed(
        panel, SwingEntryKind::CHECK, "AppearanceCfg.lbl.Usedefault", section, mismatches, where);
    if (!useDefault.has_value())
    {
        return;
    }
    if (!appearance.has_value())
    {
        if (!panel[*useDefault].selected)
        {
            mismatches.push_back(std::format("{}: Use default appearance", where));
        }
        return;
    }
    if (!panel[*useDefault].selected)
    {
        compareAppearanceValues(panel, section, *appearance, decals, mismatches, where);
    }
}

/// The entry of @p panel below @p below whose tab text is @p title (a TAB), or nullopt.
[[nodiscard]] std::optional<std::size_t> tabNamed(const std::vector<SwingEntryPin>& panel,
                                                  std::string_view title, std::size_t below)
{
    for (std::size_t i = 0; i < panel.size(); ++i)
    {
        if (panel[i].kind == SwingEntryKind::TAB && panel[i].textOrEmpty() == title &&
            isSwingEntryBelow(panel, i, below))
        {
            return i;
        }
    }
    return std::nullopt;
}

/// The separate inside appearance of an InsideColorComponent (when @p allInside, every edited
/// component is one): the box, the edges, and, when separate, the inside section (its tab
/// "Inside", "Right Side" for a fin set).
void compareInside(const std::vector<SwingEntryPin>& panel, std::size_t border,
                   const RocketComponent& component, bool allInside, const DesignDecals& decals,
                   Mismatches& mismatches, std::string_view where)
{
    // Java shows the separate inside appearance only when every edited component has one.
    const auto* inside =
        allInside ? dynamic_cast<const InsideColorComponent*>(&component) : nullptr;
    const bool                       finSet = isFinSet(component.kind());
    const std::optional<std::size_t> separate =
        findSwingEntryByKey(panel, SwingEntryKind::CHECK,
                            finSet ? "AppearanceCfg.lbl.separateLeftSideRightSide"
                                   : "AppearanceCfg.lbl.separateInsideOutside",
                            border);
    if (inside == nullptr)
    {
        if (separate.has_value())
        {
            mismatches.push_back(std::format("{}: a separate inside appearance", where));
        }
        return;
    }
    const InsideColorComponentHandler& handler = inside->getInsideColorComponentHandler();
    if (!separate.has_value() || panel[*separate].selected != handler.isSeparateInsideOutside())
    {
        std::string_view shown = "none";
        if (separate.has_value())
        {
            shown = panel[*separate].selected ? "ticked" : "unticked";
        }
        mismatches.push_back(std::format("{}: Use separate appearance: OpenRocket {}, QtRocket {}",
                                         where, shown, handler.isSeparateInsideOutside()));
        return;
    }
    const std::optional<std::size_t> edges = findSwingEntryByKey(
        panel, SwingEntryKind::COMBO,
        finSet ? "RocketCompCfg.tab.LeftSide" : "RocketCompCfg.tab.Outside", border);
    const std::optional<std::size_t> insideEdges = findSwingEntryByKey(
        panel, SwingEntryKind::COMBO,
        finSet ? "RocketCompCfg.tab.RightSide" : "RocketCompCfg.tab.Inside", border);
    const std::optional<std::size_t> shown = edges.has_value() ? edges : insideEdges;
    if (!shown.has_value() ||
        panel[*shown].selectedIndex != (handler.isEdgesSameAsInside() ? 1 : 0))
    {
        mismatches.push_back(std::format("{}: the edges' appearance", where));
    }
    if (handler.isSeparateInsideOutside())
    {
        const std::optional<std::size_t> tab =
            tabNamed(panel, finSet ? "Right Side" : "Inside", border);
        if (!tab.has_value())
        {
            mismatches.push_back(std::format("{}: no inside tab", where));
            return;
        }
        compareAppearanceSection(panel, *tab, handler.getInsideAppearance(), decals, mismatches,
                                 std::format("{} (inside)", where));
    }
}

/// The section of the outside appearance below the 3D border @p border: the tab "Outside" ("Left
/// Side") of a separate one, else the border itself.
[[nodiscard]] std::size_t outsideSection(const std::vector<SwingEntryPin>& panel,
                                         std::size_t border, const RocketComponent& component)
{
    const std::optional<std::size_t> tab =
        tabNamed(panel, isFinSet(component.kind()) ? "Left Side" : "Outside", border);
    return tab.value_or(border);
}

/// The mismatches of @p panel, the Appearance tab of @p component, against the core's values.
[[nodiscard]] Mismatches panelMismatches(const std::vector<SwingEntryPin>& panel,
                                         const RocketComponent& component, bool allInside,
                                         const DesignDecals& decals, std::string_view where)
{
    Mismatches mismatches;
    compareFigureStyle(panel, component, mismatches, where);
    const std::optional<std::size_t> border =
        keyed(panel, SwingEntryKind::BORDER, "AppearanceCfg.TitledBorder.3DAppearance",
              std::nullopt, mismatches, where);
    if (!border.has_value())
    {
        return mismatches;
    }
    compareInside(panel, *border, component, allInside, decals, mismatches, where);
    compareAppearanceSection(panel, outsideSection(panel, *border, component),
                             component.getAppearance(), decals, mismatches, where);
    return mismatches;
}

/// The mismatches of a design's components and dialogs against @p rocket's.
[[nodiscard]] Mismatches designMismatches(const AppearancePanelPins&      pins,
                                          const AppearancePanelDesignPin& design,
                                          const Rocket& rocket, const DesignDecals& decals)
{
    Mismatches                                mismatches;
    const std::vector<const RocketComponent*> order = treeOrder(rocket);
    std::vector<std::string>                  ours;
    std::vector<std::string>                  theirs;
    ours.reserve(order.size());
    theirs.reserve(design.components.size());
    for (const RocketComponent* component : order)
    {
        ours.push_back(std::format("{} '{}' {}", className(component->kind()), component->getName(),
                                   component->isMassive()));
    }
    for (const AppearancePanelComponentPin& component : design.components)
    {
        theirs.push_back(
            std::format("{} '{}' {}", component.className, component.name, component.massive));
    }
    if (ours != theirs)
    {
        mismatches.emplace_back("the components differ from OpenRocket's tree");
        return mismatches;
    }
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        if (order[i]->isMassive() && design.dialogOf(i) == nullptr)
        {
            mismatches.push_back(std::format("#{}: no dialog", i));
        }
    }
    for (const AppearancePanelDialogPin& dialog : design.dialogs)
    {
        const RocketComponent& component = *order[dialog.component];
        const std::string      where = std::format("#{} {}", dialog.component, component.getName());
        if (dialog.with.empty() &&
            dialog.title != std::format("{} configuration", displayName(component.kind())))
        {
            mismatches.push_back(std::format("{}: the title {}", where, dialog.title));
        }
        if (dialog.changed)
        {
            mismatches.push_back(std::format("{}: opening the dialog changed the rocket", where));
        }
        bool allInside = dynamic_cast<const InsideColorComponent*>(&component) != nullptr;
        for (const std::size_t other : dialog.with)
        {
            allInside =
                allInside && dynamic_cast<const InsideColorComponent*>(order[other]) != nullptr;
        }
        const Mismatches panel =
            panelMismatches(pins.panelOf(dialog), component, allInside, decals, where);
        mismatches.insert(mismatches.end(), panel.begin(), panel.end());
    }
    return mismatches;
}

class AppearancePanelPinsGolden : public ::testing::TestWithParam<AppearanceDesign>
{ };

TEST_P(AppearancePanelPinsGolden, ShowsTheValuesOfTheLoadedDesign)
{
    const AppearanceDesign&    param = GetParam();
    const AppearancePanelPins* pins  = committedPins();
    ASSERT_NE(pins, nullptr);
    const AppearancePanelDesignPin* design =
        pins->find(openDesignNameOf(*param.example, param.source));
    ASSERT_NE(design, nullptr);
    const Result<LoadedDocument> loaded = loadGoldenExample(*param.example, param.source);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    DesignDecals decals;
    for (const std::shared_ptr<DecalImage>& image : loaded->document->getDecalList())
    {
        decals.names.push_back(image->getName());
    }
    decals.refused =
        std::ranges::find(kRefusedDecalDesigns, design->name) != kRefusedDecalDesigns.end();
    EXPECT_EQ(designMismatches(*pins, *design, loaded->document->getRocket(), decals),
              noGoldenMismatches());
}

/// The name of the test of a design: its name in OpenDesignsExitGolden.
[[nodiscard]] std::string appearanceDesignTestName(
    const ::testing::TestParamInfo<AppearanceDesign>& design)
{
    return openDesignNameOf(*design.param.example, design.param.source);
}

INSTANTIATE_TEST_SUITE_P(Examples, AppearancePanelPinsGolden,
                         ::testing::ValuesIn(appearanceDesigns()), appearanceDesignTestName);

}  // namespace
}  // namespace QtRocket::Test
