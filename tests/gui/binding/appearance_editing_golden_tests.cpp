// The editing model of the Appearance tab (binding/AppearanceEditing) against OpenRocket's own tab:
// for every configuration dialog of the appearance-panel pins (goldens/AppearancePanelPins.h: the
// Appearance tab of every massive component of the 66 designs of OpenDesignsExitGolden, and one
// mixed multi-component edit per design), the model made over the dialog's components shows, in
// each section Java shows, what Java's AppearancePanel shows: "Use default appearance", the paint,
// the shine, the opacity, the texture's scale, offset and rotation, "Opacity affects texture", the
// edge mode and the texture, and the inside flags. Its builders are seeded as Java's panel seeds
// its own (C19 of the M5 scouting: the main component without an appearance from its default,
// with the shine of AppearancePanel.java:761-763), and making them writes nothing.

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "exit/OpenDesigns.h"
#include "figure/DesignPinSupport.h"
#include "goldens/AppearancePanelPins.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::AppearancePanelDesignPin;
using QtRocket::Test::AppearancePanelDialogPin;
using QtRocket::Test::AppearancePanelPins;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;
using Side       = AppearanceEditing::Side;
using Mismatches = std::vector<std::string>;

/// The designs whose decal images QtRocket refuses (as the core's AppearancePanelPinsGolden
/// has them): OpenRocket's plain re-save of "Parallel booster staging" names its built-in
/// textures by absolute paths, which OpenRocket lists in the texture combo box.
constexpr std::array<std::string_view, 1> kRefusedDecalDesigns{
    "resave_example_parallel_booster_staging"};

/// What a section of a walk is compared with: the model, its side, the document's decal images.
struct SectionContext
{
    const std::vector<SwingEntryPin>* panel;
    const AppearanceEditing*          editing;
    const std::vector<std::string>*   decals;
    bool                              refusedDecals;
};

/// The spinner below @p section bound to @p name: its value, or nullopt.
[[nodiscard]] std::optional<double> spinnerValue(const std::vector<SwingEntryPin>& panel,
                                                 std::string_view name, std::size_t section)
{
    const std::optional<std::size_t> spinner =
        findSwingEntryByName(panel, SwingEntryKind::SPINNER, name, section);
    return spinner.has_value() ? panel[*spinner].value : std::nullopt;
}

/// The numbers of the section below @p section (AppearancePanel's DoubleModels of the builder).
void compareNumbers(const SectionContext& context, std::size_t section, Side side,
                    Mismatches& mismatches, std::string_view where)
{
    const AppearanceBuilder& builder = context.editing->builder(side);
    using Value                      = std::pair<std::string_view, double>;
    for (const auto& [name, value] :
         std::array{Value{"ScaleX", builder.getScaleX()}, Value{"ScaleY", builder.getScaleY()},
                    Value{"OffsetU", builder.getOffsetU()}, Value{"OffsetV", builder.getOffsetV()},
                    Value{"Rotation", builder.getRotation()}, Value{"Shine", builder.getShine()},
                    Value{"Opacity", builder.getOpacity()}})
    {
        const std::optional<double> pinned = spinnerValue(*context.panel, name, section);
        if (pinned != value)
        {
            mismatches.push_back(std::format("{}: {} OpenRocket {}, QtRocket {}", where, name,
                                             pinned.value_or(-1), value));
        }
    }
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

/// The texture the combo box shows: the builder's image when the document lists it, else
/// "<none>" (DecalModel.getSelectedItem()).
void compareTexture(const SectionContext& context, std::size_t section, Side side,
                    Mismatches& mismatches, std::string_view where)
{
    const SwingEntryPin* combo = textureCombo(*context.panel, section);
    if (combo == nullptr)
    {
        mismatches.push_back(std::format("{}: no texture", where));
        return;
    }
    if (context.refusedDecals)
    {
        return;  // OpenRocket lists images QtRocket refused (see kRefusedDecalDesigns)
    }
    std::vector<std::string> items{"<none>"};
    items.insert(items.end(), context.decals->begin(), context.decals->end());
    const std::optional<std::string>& image = context.editing->builder(side).getImage();
    const bool                        listed =
        image.has_value() && std::ranges::find(*context.decals, *image) != context.decals->end();
    const std::string expected = listed ? *image : std::string("<none>");
    if (combo->items != items || combo->textOrEmpty() != expected)
    {
        mismatches.push_back(std::format("{}: the texture OpenRocket {}, QtRocket {}", where,
                                         combo->textOrEmpty(), expected));
    }
}

/// The paint button of the section below @p section (its COLOR entry).
void comparePaint(const std::vector<SwingEntryPin>& panel, std::size_t section, const Color& paint,
                  Mismatches& mismatches, std::string_view where)
{
    const auto button = std::ranges::find_if(panel, [section](const SwingEntryPin& entry) {
        return entry.kind == SwingEntryKind::COLOR && entry.parent == section;
    });
    if (button == panel.end() || button->color != QtRocket::Test::SwingColorPin{
                                                      .red   = paint.red(),
                                                      .green = paint.green(),
                                                      .blue  = paint.blue(),
                                                      .alpha = paint.alpha(),
                                                  })
    {
        mismatches.push_back(std::format("{}: the paint", where));
    }
}

/// The section of @p side below @p section.
void compareSection(const SectionContext& context, std::size_t section, Side side,
                    Mismatches& mismatches, std::string_view where)
{
    const std::vector<SwingEntryPin>& panel   = *context.panel;
    const AppearanceEditing&          editing = *context.editing;
    const AppearanceBuilder&          builder = editing.builder(side);
    const std::optional<std::size_t>  useDefault =
        findSwingEntryByKey(panel, SwingEntryKind::CHECK, "AppearanceCfg.lbl.Usedefault", section);
    if (!useDefault.has_value() || panel[*useDefault].selected != editing.usesDefault(side))
    {
        mismatches.push_back(std::format("{}: Use default appearance", where));
    }
    compareNumbers(context, section, side, mismatches, where);
    comparePaint(panel, section, builder.getPaint(), mismatches, where);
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
    compareTexture(context, section, side, mismatches, where);
}

/// The entry below @p below whose tab text is @p title (a TAB), or nullopt.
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

/// The texts of a section's tabs and flags: a fin set's left and right sides, else the outside
/// and inside.
struct InsideTexts
{
    std::string_view separateKey;
    std::string_view outsideKey;
    std::string_view insideKey;
    std::string_view outsideTab;
    std::string_view insideTab;
};

[[nodiscard]] InsideTexts insideTextsOf(const RocketComponent& main)
{
    if (isFinSet(main.kind()))
    {
        return {.separateKey = "AppearanceCfg.lbl.separateLeftSideRightSide",
                .outsideKey  = "RocketCompCfg.tab.LeftSide",
                .insideKey   = "RocketCompCfg.tab.RightSide",
                .outsideTab  = "Left Side",
                .insideTab   = "Right Side"};
    }
    return {.separateKey = "AppearanceCfg.lbl.separateInsideOutside",
            .outsideKey  = "RocketCompCfg.tab.Outside",
            .insideKey   = "RocketCompCfg.tab.Inside",
            .outsideTab  = "Outside",
            .insideTab   = "Inside"};
}

/// The inside flags below the 3D border @p border (Java's check box @p separate) and, when
/// separate, the inside section.
void compareInside(const SectionContext& context, std::size_t border, std::size_t separate,
                   const InsideTexts& texts, Mismatches& mismatches, std::string_view where)
{
    const std::vector<SwingEntryPin>& panel   = *context.panel;
    const AppearanceEditing&          editing = *context.editing;
    if (panel[separate].selected != editing.isSeparateInsideOutside())
    {
        mismatches.push_back(std::format("{}: Use separate appearance", where));
    }
    // The edges' combo box: its text is the selected item's.
    const std::optional<std::size_t> outsideEdges =
        findSwingEntryByKey(panel, SwingEntryKind::COMBO, texts.outsideKey, border);
    const std::optional<std::size_t> edges =
        outsideEdges.has_value()
            ? outsideEdges
            : findSwingEntryByKey(panel, SwingEntryKind::COMBO, texts.insideKey, border);
    const int index = editing.isEdgesSameAsInside() ? 1 : 0;
    if (!edges.has_value() || panel[*edges].selectedIndex != index)
    {
        mismatches.push_back(std::format("{}: the edges' appearance", where));
    }
    if (!editing.isSeparateInsideOutside())
    {
        return;
    }
    const std::optional<std::size_t> inside = tabNamed(panel, texts.insideTab, border);
    if (!inside.has_value())
    {
        mismatches.push_back(std::format("{}: no inside tab", where));
        return;
    }
    compareSection(context, *inside, Side::INSIDE, mismatches, std::format("{} (inside)", where));
}

/// The 3D appearance of the dialog of @p main (the walk's border @p border): the inside flags
/// and, when separate, the inside section; then the outside section (its tab when separate).
void compareAppearance(const SectionContext& context, std::size_t border,
                       const RocketComponent& main, Mismatches& mismatches, std::string_view where)
{
    const InsideTexts                texts = insideTextsOf(main);
    const std::optional<std::size_t> separate =
        findSwingEntryByKey(*context.panel, SwingEntryKind::CHECK, texts.separateKey, border);
    if (separate.has_value() != context.editing->hasInside())
    {
        mismatches.push_back(std::format("{}: the inside section", where));
    }
    else if (separate.has_value())
    {
        compareInside(context, border, *separate, texts, mismatches, where);
    }
    const std::size_t outside = tabNamed(*context.panel, texts.outsideTab, border).value_or(border);
    compareSection(context, outside, Side::OUTSIDE, mismatches, where);
}

/// The model of @p dialog's components against its walk.
void compareDialog(const AppearancePanelPins& pins, const AppearancePanelDialogPin& dialog,
                   Rocket& rocket, const std::vector<const RocketComponent*>& order,
                   const std::vector<std::string>& decals, bool refusedDecals,
                   Mismatches& mismatches)
{
    RocketComponent* main = rocket.findComponent(order.at(dialog.component)->getId());
    if (main == nullptr)
    {
        mismatches.emplace_back("no main component");
        return;
    }
    std::vector<RocketComponent*> others;
    others.reserve(dialog.with.size());
    for (const std::size_t other : dialog.with)
    {
        others.push_back(rocket.findComponent(order.at(other)->getId()));
    }
    const std::string where = std::format("#{} {}", dialog.component, main->getName());
    const auto        modId = rocket.getModId();
    const auto        editing =
        std::make_unique<AppearanceEditing>(std::make_shared<ComponentSelection>(*main, others));
    const std::vector<SwingEntryPin>& panel  = pins.panelOf(dialog);
    const std::optional<std::size_t>  border = findSwingEntryByKey(
        panel, SwingEntryKind::BORDER, "AppearanceCfg.TitledBorder.3DAppearance");
    if (!border.has_value())
    {
        mismatches.push_back(std::format("{}: no 3D appearance", where));
        return;
    }
    const SectionContext context{.panel         = &panel,
                                 .editing       = editing.get(),
                                 .decals        = &decals,
                                 .refusedDecals = refusedDecals};
    compareAppearance(context, *border, *main, mismatches, where);
    if (rocket.getModId() != modId)
    {
        mismatches.push_back(std::format("{}: the model changed the rocket", where));
    }
}

/// The mismatches of the models of every dialog of @p design, the pins of @p document's design.
[[nodiscard]] Mismatches designMismatches(const AppearancePanelPins&      pins,
                                          const AppearancePanelDesignPin& design,
                                          OpenRocketDocument&             document)
{
    Rocket&                                   rocket = document.getRocket();
    const std::vector<const RocketComponent*> order  = QtRocket::Test::treeOrder(rocket);
    if (order.size() != design.components.size())
    {
        return {std::format("{} components, OpenRocket's tree {}", order.size(),
                            design.components.size())};
    }
    const std::vector<std::shared_ptr<DecalImage>> images = document.getDecalList();
    std::vector<std::string>                       decals;
    decals.reserve(images.size());
    for (const std::shared_ptr<DecalImage>& pointer : images)
    {
        const DecalImage& image = *pointer;
        decals.push_back(image.getName());
    }
    const bool refused =
        std::ranges::find(kRefusedDecalDesigns, design.name) != kRefusedDecalDesigns.end();
    Mismatches mismatches;
    for (const AppearancePanelDialogPin& dialog : design.dialogs)
    {
        compareDialog(pins, dialog, rocket, order, decals, refused, mismatches);
    }
    return mismatches;
}

class AppearanceEditingGolden : public Test::GuiTest,
                                public ::testing::WithParamInterface<Test::OpenDesign>
{ };

TEST_P(AppearanceEditingGolden, ShowsWhatOpenRocketsAppearanceTabShows)
{
    const Result<AppearancePanelPins>& pins = QtRocket::Test::appearancePanelPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const AppearancePanelDesignPin* design = pins->find(GetParam().name);
    ASSERT_NE(design, nullptr) << GetParam().name;
    Result<Gui::Test::LoadedOpenDesign> loaded = Gui::Test::loadOpenDesign(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_FALSE(design->dialogs.empty());
    EXPECT_EQ(designMismatches(*pins, *design, *loaded->document),
              QtRocket::Test::noGoldenMismatches());
}

INSTANTIATE_TEST_SUITE_P(Designs, AppearanceEditingGolden, ::testing::ValuesIn(Test::openDesigns()),
                         Test::openDesignTestName);

}  // namespace

}  // namespace QtRocket::Gui
