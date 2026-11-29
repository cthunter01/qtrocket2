// The editing model of the Appearance tab's 3D sections (binding/AppearanceEditing; OpenRocket's
// AppearancePanel.java:237-283 and 557-892 with AppearanceBuilder's config listeners): the
// builders seeded from the components, the setters over one and several components, "Use default
// appearance" on both sections with OpenRocket bugs 59 and 60 fixed, the inside flags, the undo
// session and the dialog's Cancel, and the model's lifetime. OpenRocket has no test of the panel:
// its values are pinned by hand from the probe tools/openrocket-probes/appearance-editing
// (AppearanceEditingProbe, from the M5 appearance scout's AppearanceProbe), whose sections the
// tests name ("== multi-edit setters", ...), with QtRocket's differences beside Java's results.

#include "QtRocket/gui/binding/AppearanceEditing.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/BoolBinding.h"
#include "QtRocket/gui/binding/ColorBinding.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/EnumBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"
#include "binding/BindingTestSupport.h"
#include "configdialog/ConfigDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using AppearanceEditingTest       = Test::GuiTest;
using AppearanceEditingDialogTest = Test::ConfigDialogTest;
using Side                        = AppearanceEditing::Side;
using Test::ConfigDialogServices;
using Test::EveryKindDesign;
using Test::RocketEventRecorder;
using Test::TwoTubeRocket;

/// AppearanceBuilder's defaults with the paint @p paint: the appearances of the scout's probes
/// (`b = new AppearanceBuilder(); b.setPaint(...); c.setAppearance(b.getAppearance())`).
[[nodiscard]] Appearance paintedAppearance(const Color& paint)
{
    AppearanceBuilder builder;
    builder.setPaint(paint);
    return builder.getAppearance();
}

/// AppearanceBuilder's defaults: grey (187, 187, 187), shine 0.3, no decal.
[[nodiscard]] Appearance builderDefaults()
{
    const AppearanceBuilder builder;
    return builder.getAppearance();
}

/// The model of @p main and @p others, made over a selection of them that it outlives.
[[nodiscard]] std::unique_ptr<AppearanceEditing> editingOf(
    RocketComponent& main, std::span<RocketComponent* const> others = {})
{
    return std::make_unique<AppearanceEditing>(std::make_shared<ComponentSelection>(main, others));
}

[[nodiscard]] InsideColorComponentHandler& handlerOf(RocketComponent& component)
{
    return dynamic_cast<InsideColorComponent&>(component).getInsideColorComponentHandler();
}

[[nodiscard]] const std::optional<Appearance>& insideOf(RocketComponent& component)
{
    return handlerOf(component).getInsideAppearance();
}

/// @p appearance, or a failure and AppearanceBuilder's defaults for none (a plain value:
/// bugprone-unchecked-optional-access does not see an ASSERT_TRUE(has_value())).
[[nodiscard]] Appearance presentAppearance(const std::optional<Appearance>& appearance,
                                           std::string_view                 what)
{
    if (!appearance.has_value())
    {
        ADD_FAILURE() << what << " has no appearance";
        const AppearanceBuilder defaults;
        return defaults.getAppearance();
    }
    return *appearance;
}

/// The outside appearance of @p component, which must have one (presentAppearance()).
[[nodiscard]] Appearance outsideAppearanceOf(const RocketComponent& component)
{
    return presentAppearance(component.getAppearance(), component.getName());
}

/// The inside appearance of @p component, which must have one (presentAppearance()).
[[nodiscard]] Appearance insideAppearanceOf(RocketComponent& component)
{
    return presentAppearance(insideOf(component), component.getName());
}

/// The decal of @p appearance, or a failure and a decal of no image for none.
[[nodiscard]] Decal decalOf(const Appearance& appearance)
{
    const std::optional<Decal>& decal = appearance.getTexture();
    if (!decal.has_value())
    {
        ADD_FAILURE() << "the appearance has no decal";
        return {Coordinate{},  Coordinate{},           Coordinate{1, 1}, 0,
                std::string(), Decal::EdgeMode::REPEAT};
    }
    return *decal;
}

/// The image of @p component's outside decal, or nullopt for no appearance or no decal.
[[nodiscard]] std::optional<std::string> outsideImageOf(const RocketComponent& component)
{
    const std::optional<Appearance>& appearance = component.getAppearance();
    if (!appearance.has_value() || !appearance->getTexture().has_value())
    {
        return std::nullopt;
    }
    return appearance->getTexture()->getImageName();
}

/// Counts the emissions of a model's changed().
class ChangedCounter
{
public:
    explicit ChangedCounter(AppearanceEditing& editing)
      : m_connection(editing.changed().connect([count = m_count] { ++*count; }))
    {
    }

    [[nodiscard]] int count() const noexcept { return *m_count; }

private:
    /// Apart from the counter, which may be const.
    std::shared_ptr<int>       m_count{std::make_shared<int>(0)};
    Signal<>::ScopedConnection m_connection;
};

/// A decal of every value but the defaults.
[[nodiscard]] Appearance texturedAppearance()
{
    AppearanceBuilder builder;
    builder.setPaint(Color{10, 20, 30, 128});
    builder.setShine(0.7);
    builder.setOffset(0.1, 0.2);
    builder.setCenter(0.3, 0.4);
    builder.setScaleUV(2, 4);
    builder.setRotation(0.5);
    builder.setEdgeMode(Decal::EdgeMode::MIRROR);
    builder.setImage("decals/texture.png");
    builder.setOpacityAffectsTexture(true);
    return builder.getAppearance();
}

// -------------------------------------------------------------------------------- seeding

TEST_F(AppearanceEditingTest, NeedsAValidSelection)
{
    EveryKindDesign design;
    EXPECT_THROW(std::ignore = AppearanceEditing(nullptr), BugError);
    const auto selection =
        std::make_shared<ComponentSelection>(design.component(ComponentKind::BODY_TUBE));
    selection->release();
    EXPECT_THROW(std::ignore = AppearanceEditing(selection), BugError);
}

TEST_F(AppearanceEditingTest, SeedsTheBuildersFromTheComponentsAppearances)
{
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    tube.setAppearance(texturedAppearance());
    handlerOf(tube).setInsideAppearance(paintedAppearance(Color{7, 7, 7}));
    const auto editing = editingOf(tube);
    ASSERT_TRUE(editing->isValid());
    EXPECT_TRUE(editing->hasInside());
    EXPECT_EQ(editing->mainId(), tube.getId());
    EXPECT_EQ(editing->componentIds(), std::vector<Uuid>{tube.getId()});
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getAppearance(), texturedAppearance());
    EXPECT_EQ(editing->builder(Side::INSIDE).getAppearance(), paintedAppearance(Color{7, 7, 7}));
    EXPECT_EQ(editing->rememberedOf(tube.getId(), Side::OUTSIDE), texturedAppearance());
    EXPECT_EQ(editing->rememberedOf(tube.getId(), Side::INSIDE), paintedAppearance(Color{7, 7, 7}));
    EXPECT_FALSE(editing->usesDefault(Side::OUTSIDE));
    EXPECT_FALSE(editing->usesDefault(Side::INSIDE));
    // The fields' values (AppearancePanel's DoubleModels of the builder).
    const AppearanceBuilder& builder = editing->builder(Side::OUTSIDE);
    EXPECT_EQ(builder.getScaleX(), 0.5);
    EXPECT_EQ(builder.getScaleY(), 0.25);
    EXPECT_EQ(builder.getOffsetU(), 0.1);
    EXPECT_EQ(builder.getOffsetV(), 0.2);
    EXPECT_EQ(builder.getRotation(), 0.5);
    EXPECT_EQ(builder.getOpacity(), 128.0 / 255);
}

/// The texture transformations of @p builder are AppearanceBuilder's defaults.
void expectIdentityTransformations(const AppearanceBuilder& builder)
{
    EXPECT_EQ(builder.getScaleX(), 1);
    EXPECT_EQ(builder.getScaleY(), 1);
    EXPECT_EQ(builder.getOffsetU(), 0);
    EXPECT_EQ(builder.getOffsetV(), 0);
    EXPECT_EQ(builder.getRotation(), 0);
    EXPECT_EQ(builder.getEdgeMode(), Decal::EdgeMode::REPEAT);
}

/// The builder of @p side of @p editing, a model of @p component alone, which has no appearance
/// of that side (C19): its default's paint, no texture, the builder's transformations, the shine
/// 0.3 of AppearancePanel.java:761-763; it remembers AppearanceBuilder's defaults.
void expectDefaultSection(const AppearanceEditing& editing, const RocketComponent& component,
                          Side side)
{
    const AppearanceBuilder& builder = editing.builder(side);
    EXPECT_TRUE(editing.usesDefault(side));
    // The paint of the default with the shine 0.3, no decal, opacity not affecting the texture.
    AppearanceBuilder expected(DefaultAppearance::of(component).withoutTexture());
    expected.setShine(0.3);
    EXPECT_EQ(builder.getAppearance(), expected.getAppearance());
    EXPECT_EQ(builder.getImage(), std::nullopt);
    expectIdentityTransformations(builder);
    EXPECT_EQ(editing.rememberedOf(component.getId(), side), builderDefaults());
}

/// The builders of @p component, the main one of a model, when it has no appearance.
void expectDefaultSeeding(RocketComponent& component)
{
    SCOPED_TRACE(std::string(className(component.kind())));
    const auto editing = editingOf(component);
    EXPECT_EQ(editing->hasInside(), dynamic_cast<InsideColorComponent*>(&component) != nullptr);
    expectDefaultSection(*editing, component, Side::OUTSIDE);
    if (editing->hasInside())
    {
        expectDefaultSection(*editing, component, Side::INSIDE);
    }
}

TEST_F(AppearanceEditingTest, SeedsAMainComponentWithoutAnAppearanceFromItsDefault)
{
    // C19 of the M5 scouting: AppearancePanel.java:244-246 starts the builder from
    // DefaultAppearance.getDefaultAppearance(c) (here without its built-in texture) and remembers
    // new AppearanceBuilder().getAppearance(). The shine shown is that of the remembered
    // appearance (0.3), as the appearance-panel pins show for every such section ("30"). The
    // probe's "== seeding": a body tube's ab and insideAb [paint=212,185,145,255 shine=0.3 ...
    // decal='/datafiles/textures/spiral-wound-alpha.png' ...], previousUserSelectedAppearance
    // [paint=187,187,187,255 shine=0.3 oat=false]; a fin set's and a mass component's alike.
    EveryKindDesign design;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        RocketComponent& component = design.component(kind);
        if (component.isMassive())
        {
            expectDefaultSeeding(component);
        }
    }
}

TEST_F(AppearanceEditingTest, AnInsideSectionThatUsesTheDefaultShowsTheOutsideShine)
{
    // AppearancePanel.java:762-763 sets the shine of either section to the shine of the outside
    // appearance the panel remembers (previousUserSelectedAppearance), also in the inside section.
    // The probe's "== seeding", a body tube with an outside appearance (9,9,9 shine 0.7) only:
    // insideAb [paint=212,185,145,255 shine=0.7 ...].
    EveryKindDesign   design;
    RocketComponent&  tube = design.component(ComponentKind::BODY_TUBE);
    AppearanceBuilder outside;
    outside.setShine(0.7);
    tube.setAppearance(outside.getAppearance());
    const auto editing = editingOf(tube);
    EXPECT_FALSE(editing->usesDefault(Side::OUTSIDE));
    EXPECT_TRUE(editing->usesDefault(Side::INSIDE));
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getShine(), 0.7);
    EXPECT_EQ(editing->builder(Side::INSIDE).getShine(), 0.7);
    EXPECT_EQ(editing->builder(Side::INSIDE).getPaint(), DefaultAppearance::of(tube).getPaint());
    EXPECT_EQ(editing->rememberedOf(tube.getId(), Side::INSIDE), builderDefaults());
}

TEST_F(AppearanceEditingTest, SeedsTheOtherComponentsFromTheirAppearanceOrTheBuilderDefaults)
{
    // AppearancePanel.java:250-253 and 277-282: new AppearanceBuilder(listener's appearance), the
    // grey defaults for none. The probe's "== multi-edit seeding": ab of TrapezoidFinSet
    // [paint=7,7,7,255 shine=0.3], of LaunchLug [paint=187,187,187,255 shine=0.3]; insideAb of
    // TrapezoidFinSet [paint=187,187,187,255 ...], of LaunchLug [paint=5,5,5,255 ...]; the body
    // tube's from its default; nothing written.
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent& fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    RocketComponent& lug  = design.component(ComponentKind::LAUNCH_LUG);
    fins.setAppearance(paintedAppearance(Color{7, 7, 7}));
    handlerOf(lug).setInsideAppearance(paintedAppearance(Color{5, 5, 5}));
    const std::array<RocketComponent*, 2> others{&fins, &lug};
    const auto                            editing = editingOf(tube, others);
    EXPECT_TRUE(editing->hasInside());
    EXPECT_EQ(editing->componentIds(),
              (std::vector<Uuid>{fins.getId(), lug.getId(), tube.getId()}));
    EXPECT_EQ(editing->builderOf(fins.getId(), Side::OUTSIDE).getAppearance(),
              paintedAppearance(Color{7, 7, 7}));
    EXPECT_EQ(editing->builderOf(fins.getId(), Side::INSIDE).getAppearance(), builderDefaults());
    EXPECT_EQ(editing->builderOf(lug.getId(), Side::OUTSIDE).getAppearance(), builderDefaults());
    EXPECT_EQ(editing->builderOf(lug.getId(), Side::INSIDE).getAppearance(),
              paintedAppearance(Color{5, 5, 5}));
    EXPECT_EQ(editing->rememberedOf(lug.getId(), Side::OUTSIDE), builderDefaults());
    // The main component's from its default.
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getPaint(), DefaultAppearance::of(tube).getPaint());
    EXPECT_THROW(std::ignore = editing->builderOf(
                     design.component(ComponentKind::NOSE_CONE).getId(), Side::OUTSIDE),
                 BugError);
}

TEST_F(AppearanceEditingTest, ASelectionWithAComponentWithoutAnInsideHasNoInsideSection)
{
    // Java's allInsideColor (AppearancePanel.java:256-265): one mass component is enough.
    EveryKindDesign                       design;
    RocketComponent&                      tube = design.component(ComponentKind::BODY_TUBE);
    const std::array<RocketComponent*, 1> others{&design.component(ComponentKind::MASS_COMPONENT)};
    const auto                            editing = editingOf(tube, others);
    EXPECT_FALSE(editing->hasInside());
    EXPECT_THROW(std::ignore = editing->builder(Side::INSIDE), BugError);
    EXPECT_THROW(std::ignore = editing->usesDefault(Side::INSIDE), BugError);
    EXPECT_THROW(editing->setUseDefault(Side::INSIDE, true), BugError);
    EXPECT_THROW(editing->setShine(Side::INSIDE, 0.5), BugError);
    EXPECT_THROW(std::ignore = editing->isSeparateInsideOutside(), BugError);
    EXPECT_THROW(editing->setEdgesSameAsInside(true), BugError);
    EXPECT_FALSE(handlerOf(tube).isEdgesSameAsInside());
    EXPECT_FALSE(editingOf(design.component(ComponentKind::MASS_COMPONENT))->hasInside());
}

/// Makes and refreshes a model of @p main and @p others and checks that nothing reached the
/// rocket.
void expectNoWrite(OpenRocketDocument& document, RocketComponent& main,
                   std::span<RocketComponent* const> others = {})
{
    SCOPED_TRACE(main.getName());
    Rocket&                   rocket = document.getRocket();
    const RocketEventRecorder events(rocket);
    const auto                modId = rocket.getModId();
    // The document's modification id is the one it was saved with as long as nothing changes.
    document.setSaved(true);
    const auto editing = editingOf(main, others);
    editing->refresh();
    EXPECT_EQ(events.count(), 0U);
    EXPECT_EQ(rocket.getModId(), modId);
    EXPECT_TRUE(document.isSaved());
}

TEST_F(AppearanceEditingTest, WritesNothingWhenMadeOrRefreshed)
{
    // Java's panel changes nothing when it opens (the scout's probe: 286 panels of the examples,
    // no change); the open-design exits' Cancel depends on it.
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent& fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    design.component(ComponentKind::NOSE_CONE).setAppearance(texturedAppearance());
    // Java's panel would give the fin set the body tube's inside flags as it opens
    // (AppearancePanel.java:546-547; the probe's "== multi-edit inside flags on open": a launch
    // lug with separate=true edgesInside=true beside a body tube with neither ends with
    // separate=false edgesInside=false): here it keeps them.
    handlerOf(fins).setSeparateInsideOutside(true);
    handlerOf(fins).setEdgesSameAsInside(true);
    design.document->clearUndo();
    for (const ComponentKind kind : kAllComponentKinds)
    {
        expectNoWrite(*design.document, design.component(kind));
    }
    const std::array<RocketComponent*, 3> others{&design.component(ComponentKind::NOSE_CONE), &fins,
                                                 &design.component(ComponentKind::LAUNCH_LUG)};
    expectNoWrite(*design.document, tube, others);
    EXPECT_TRUE(handlerOf(fins).isSeparateInsideOutside());
    EXPECT_TRUE(handlerOf(fins).isEdgesSameAsInside());
    EXPECT_FALSE(handlerOf(tube).isSeparateInsideOutside());
    EXPECT_FALSE(design.document->isUndoAvailable());
}

// ------------------------------------------------------------------------------ the setters

TEST_F(AppearanceEditingTest, EverySetterWritesTheComponent)
{
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    tube.setAppearance(paintedAppearance(Color{9, 9, 9}));
    const auto editing = editingOf(tube);

    editing->setPaint(Side::OUTSIDE, Color{1, 2, 3, 200});
    EXPECT_EQ(outsideAppearanceOf(tube).getPaint(), (Color{1, 2, 3, 200}));
    editing->setShine(Side::OUTSIDE, 0.6);
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.6);
    editing->setOpacity(Side::OUTSIDE, 0.5);
    EXPECT_EQ(outsideAppearanceOf(tube).getPaint(), (Color{1, 2, 3, 127}));
    editing->setOpacityAffectsTexture(Side::OUTSIDE, true);
    EXPECT_TRUE(outsideAppearanceOf(tube).isOpacityAffectsTexture());
    // No decal without an image: the transformations wait in the builder.
    editing->setScaleX(Side::OUTSIDE, 2);
    editing->setScaleY(Side::OUTSIDE, 4);
    editing->setOffsetU(Side::OUTSIDE, 0.1);
    editing->setOffsetV(Side::OUTSIDE, 0.2);
    editing->setCenterU(Side::OUTSIDE, 0.3);
    editing->setCenterV(Side::OUTSIDE, 0.4);
    editing->setRotation(Side::OUTSIDE, 0.5);
    editing->setEdgeMode(Side::OUTSIDE, Decal::EdgeMode::STICKER);
    EXPECT_FALSE(outsideAppearanceOf(tube).getTexture().has_value());
    editing->setImage(Side::OUTSIDE, "decals/texture.png");
    const Decal decal = decalOf(outsideAppearanceOf(tube));
    EXPECT_EQ(decal.getImageName(), "decals/texture.png");
    EXPECT_EQ(decal.getScale(), (Coordinate{0.5, 0.25}));
    EXPECT_EQ(decal.getOffset(), (Coordinate{0.1, 0.2}));
    EXPECT_EQ(decal.getCenter(), (Coordinate{0.3, 0.4}));
    EXPECT_EQ(decal.getRotation(), 0.5);
    EXPECT_EQ(decal.getEdgeMode(), Decal::EdgeMode::STICKER);
    EXPECT_EQ(tube.getAppearance(), editing->builder(Side::OUTSIDE).getAppearance());

    // Create texture's "Reset texture transforms": the center stays.
    editing->resetTextureTransforms(Side::OUTSIDE);
    const Decal reset = decalOf(outsideAppearanceOf(tube));
    EXPECT_EQ(reset.getScale(), (Coordinate{1, 1}));
    EXPECT_EQ(reset.getOffset(), (Coordinate{0, 0}));
    EXPECT_EQ(reset.getCenter(), (Coordinate{0.3, 0.4}));
    EXPECT_EQ(reset.getRotation(), 0);

    // "<none>": no decal; the inside appearance never changed.
    editing->setImage(Side::OUTSIDE, std::nullopt);
    EXPECT_FALSE(outsideAppearanceOf(tube).getTexture().has_value());
    EXPECT_EQ(insideOf(tube), std::nullopt);
}

TEST_F(AppearanceEditingTest, TheInsideSettersWriteTheInsideAppearance)
{
    EveryKindDesign  design;
    RocketComponent& fins    = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const auto       editing = editingOf(fins);
    editing->setPaint(Side::INSIDE, Color{4, 5, 6});
    editing->setImage(Side::INSIDE, "decals/right.png");
    ASSERT_TRUE(insideOf(fins).has_value());
    EXPECT_EQ(insideAppearanceOf(fins).getPaint(), (Color{4, 5, 6}));
    EXPECT_EQ(decalOf(insideAppearanceOf(fins)).getImageName(), "decals/right.png");
    EXPECT_EQ(fins.getAppearance(), std::nullopt);
    EXPECT_FALSE(editing->usesDefault(Side::INSIDE));
    EXPECT_TRUE(editing->usesDefault(Side::OUTSIDE));
}

TEST_F(AppearanceEditingTest, AnInsideEditGivesEachComponentItsOwnInsideAppearance)
{
    // The user's decision U3 in the inside section. The probe's "== multi-edit inside setter": a
    // body tube (inside 9, 9, 9, shine 0.3) with a launch lug (inside 7, 7, 7, shine 0.8), the
    // inside section's setPaint(4, 5, 6): Java gives both [paint=4,5,6,255 shine=0.3], the main
    // component's inside appearance (InsideColorComponentHandler.setInsideAppearance() forwards
    // it to the config listeners), though the launch lug's builder holds [paint=4,5,6,255
    // shine=0.8]; here the launch lug keeps its shine.
    EveryKindDesign   design;
    RocketComponent&  tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&  lug  = design.component(ComponentKind::LAUNCH_LUG);
    AppearanceBuilder tubeInside;
    tubeInside.setPaint(Color{9, 9, 9});
    handlerOf(tube).setInsideAppearance(tubeInside.getAppearance());
    AppearanceBuilder lugInside;
    lugInside.setPaint(Color{7, 7, 7});
    lugInside.setShine(0.8);
    handlerOf(lug).setInsideAppearance(lugInside.getAppearance());
    const std::array<RocketComponent*, 1> others{&lug};
    const auto                            editing = editingOf(tube, others);

    editing->setPaint(Side::INSIDE, Color{4, 5, 6});
    ASSERT_TRUE(insideOf(tube).has_value());
    ASSERT_TRUE(insideOf(lug).has_value());
    EXPECT_EQ(insideAppearanceOf(tube).getPaint(), (Color{4, 5, 6}));
    EXPECT_EQ(insideAppearanceOf(tube).getShine(), 0.3);
    EXPECT_EQ(insideAppearanceOf(lug).getPaint(), (Color{4, 5, 6}));
    EXPECT_EQ(insideAppearanceOf(lug).getShine(), 0.8);
    EXPECT_EQ(insideOf(lug), editing->builderOf(lug.getId(), Side::INSIDE).getAppearance());
    // The outside appearances were not written.
    EXPECT_EQ(tube.getAppearance(), std::nullopt);
    EXPECT_EQ(lug.getAppearance(), std::nullopt);
}

TEST_F(AppearanceEditingTest, AnEditReachesEverySelectedComponentWithItsOwnValues)
{
    // The user's decision U3: each setter on every selected component, the main one last, and
    // each keeps its other values. The probe's "== multi-edit setters" (the same components):
    // after setShine(0.5) Java gives the fin set [paint=7,7,7,255 shine=0.5], the launch lug
    // [paint=187,187,187,255 shine=0.5] and the body tube [paint=9,9,9,255 shine=0.5], as here;
    // after setOpacity(0.5) it gives all three [paint=9,9,9,127 shine=0.5], the main
    // component's paint (AppearanceBuilder.setOpacity() ends in setPaint()), where each keeps
    // its own colour here.
    EveryKindDesign  design;
    Rocket&          rocket = design.document->getRocket();
    RocketComponent& tube   = design.component(ComponentKind::BODY_TUBE);
    RocketComponent& fins   = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    RocketComponent& lug    = design.component(ComponentKind::LAUNCH_LUG);
    tube.setAppearance(paintedAppearance(Color{9, 9, 9}));
    fins.setAppearance(paintedAppearance(Color{7, 7, 7}));
    const std::array<RocketComponent*, 2> others{&fins, &lug};
    const auto                            editing = editingOf(tube, others);
    RocketEventRecorder                   events(rocket);

    editing->setShine(Side::OUTSIDE, 0.5);
    // One event, its source the main component, written last.
    EXPECT_EQ(events.sources(), std::vector<std::string>{"Body"});
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.5);
    EXPECT_EQ(outsideAppearanceOf(tube).getPaint(), (Color{9, 9, 9}));
    EXPECT_EQ(outsideAppearanceOf(fins).getShine(), 0.5);
    EXPECT_EQ(outsideAppearanceOf(fins).getPaint(), (Color{7, 7, 7}));
    // The launch lug had none: AppearanceBuilder's defaults with the shine.
    ASSERT_TRUE(lug.getAppearance().has_value());
    EXPECT_EQ(outsideAppearanceOf(lug).getPaint(), (Color{187, 187, 187}));
    EXPECT_EQ(outsideAppearanceOf(lug).getShine(), 0.5);

    events.clear();
    editing->setOpacity(Side::OUTSIDE, 0.5);
    EXPECT_EQ(events.count(), 1U);
    EXPECT_EQ(outsideAppearanceOf(tube).getPaint(), (Color{9, 9, 9, 127}));
    EXPECT_EQ(outsideAppearanceOf(fins).getPaint(), (Color{7, 7, 7, 127}));
    EXPECT_EQ(outsideAppearanceOf(lug).getPaint(), (Color{187, 187, 187, 127}));

    editing->setImage(Side::OUTSIDE, "decals/stripe.png");
    EXPECT_EQ(outsideImageOf(tube), "decals/stripe.png");
    EXPECT_EQ(outsideImageOf(fins), "decals/stripe.png");
    EXPECT_EQ(outsideImageOf(lug), "decals/stripe.png");
    // Each component holds its own builder's appearance; the inside ones are untouched.
    EXPECT_EQ(fins.getAppearance(),
              editing->builderOf(fins.getId(), Side::OUTSIDE).getAppearance());
    EXPECT_EQ(insideOf(fins), std::nullopt);
    EXPECT_EQ(insideOf(tube), std::nullopt);
}

TEST_F(AppearanceEditingTest, AnEditInAFrozenRocketTakesNoSecondFreeze)
{
    EveryKindDesign      design;
    Rocket&              rocket  = design.document->getRocket();
    RocketComponent&     tube    = design.component(ComponentKind::BODY_TUBE);
    const auto           editing = editingOf(tube);
    const ChangedCounter changes(*editing);
    rocket.freeze();
    editing->setShine(Side::OUTSIDE, 0.4);
    // No event reached the model: it tells its listeners itself.
    EXPECT_EQ(changes.count(), 1);
    const RocketEventRecorder events(rocket);
    rocket.thaw();
    EXPECT_EQ(events.count(), 1U);
    EXPECT_EQ(changes.count(), 2);
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.4);
}

TEST_F(AppearanceEditingTest, TellsItsListenersOfEveryEventOfTheRocket)
{
    EveryKindDesign      design;
    RocketComponent&     tube    = design.component(ComponentKind::BODY_TUBE);
    const auto           editing = editingOf(tube);
    const ChangedCounter changes(*editing);
    editing->setShine(Side::OUTSIDE, 0.4);
    EXPECT_EQ(changes.count(), 1);
    design.component(ComponentKind::NOSE_CONE).setName("Another name");
    EXPECT_EQ(changes.count(), 2);
    editing->setUseDefault(Side::OUTSIDE, true);
    EXPECT_EQ(changes.count(), 3);
}

// ---------------------------------------------------------------- Use default appearance

TEST_F(AppearanceEditingTest, UseDefaultOfOneComponent)
{
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    tube.setAppearance(texturedAppearance());
    const auto editing = editingOf(tube);

    editing->setUseDefault(Side::OUTSIDE, true);
    EXPECT_EQ(tube.getAppearance(), std::nullopt);
    EXPECT_TRUE(editing->usesDefault(Side::OUTSIDE));
    // The section shows the default (Java: builder.setAppearance(defaultAppearance)), whose
    // built-in texture reaches no builder.
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getAppearance(),
              DefaultAppearance::of(tube).withoutTexture());
    EXPECT_EQ(editing->rememberedOf(tube.getId(), Side::OUTSIDE), texturedAppearance());

    editing->setUseDefault(Side::OUTSIDE, false);
    EXPECT_EQ(tube.getAppearance(), texturedAppearance());
    EXPECT_FALSE(editing->usesDefault(Side::OUTSIDE));
    EXPECT_EQ(insideOf(tube), std::nullopt);
}

TEST_F(AppearanceEditingTest, UntickingTheDefaultOfAComponentWithoutAnAppearanceGivesTheBuilder)
{
    // AppearancePanel.java:243-246: the appearance a component without one remembers is new
    // AppearanceBuilder().getAppearance(), which unticking gives it.
    EveryKindDesign  design;
    RocketComponent& fins    = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const auto       editing = editingOf(fins);
    EXPECT_TRUE(editing->usesDefault(Side::OUTSIDE));
    editing->setUseDefault(Side::OUTSIDE, false);
    EXPECT_EQ(fins.getAppearance(), builderDefaults());
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getAppearance(), builderDefaults());

    // An edit, ticked and unticked again: the edit comes back.
    editing->setPaint(Side::OUTSIDE, Color{50, 60, 70});
    editing->setUseDefault(Side::OUTSIDE, true);
    EXPECT_EQ(fins.getAppearance(), std::nullopt);
    editing->setUseDefault(Side::OUTSIDE, false);
    EXPECT_EQ(fins.getAppearance(), paintedAppearance(Color{50, 60, 70}));
}

TEST_F(AppearanceEditingTest, UseDefaultOfSeveralComponentsGivesEachItsDefault)
{
    // OpenRocket bug 59, fixed. The probe's "== multi-edit Use default appearance" (the M5
    // appearance scout's out-appearance.txt alike): a body tube (paint 9, 9, 9) with a
    // trapezoidal fin set (7, 7, 7) as its config listener. Java, after ticking: BodyTube
    // outside=null, TrapezoidFinSet outside=[paint=212,185,145,255 shine=0.30000001192092896
    // oat=false decal='/datafiles/textures/spiral-wound-alpha.png' ...], the body tube's
    // default on the fin set; after unticking: both [paint=9,9,9,255 shine=0.3 oat=false], the
    // main component's previous appearance. Here every component gets nullopt, and unticking
    // gives each its own back.
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent& fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    tube.setAppearance(paintedAppearance(Color{9, 9, 9}));
    fins.setAppearance(paintedAppearance(Color{7, 7, 7}));
    const std::array<RocketComponent*, 1> others{&fins};
    const auto                            editing = editingOf(tube, others);

    editing->setUseDefault(Side::OUTSIDE, true);
    EXPECT_EQ(tube.getAppearance(), std::nullopt);
    EXPECT_EQ(fins.getAppearance(), std::nullopt);
    EXPECT_EQ(editing->builderOf(fins.getId(), Side::OUTSIDE).getAppearance(),
              DefaultAppearance::of(fins).withoutTexture());

    editing->setUseDefault(Side::OUTSIDE, false);
    EXPECT_EQ(tube.getAppearance(), paintedAppearance(Color{9, 9, 9}));
    EXPECT_EQ(fins.getAppearance(), paintedAppearance(Color{7, 7, 7}));
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.3);
}

TEST_F(AppearanceEditingTest, UseDefaultWithTheMainComponentsDefaultGivesTheOthersTheirOwn)
{
    // The main component uses the default, the other has its own appearance: the box is ticked
    // (the main component's state). Unticking gives the main component the builder defaults
    // (Java's previous appearance) and the other its own. The probe's "== multi-edit Use default
    // appearance, the main component without an appearance": Java's box before: true; after
    // unticking both [paint=187,187,187,255 shine=0.3 oat=false] (the main component's
    // previous); after ticking BodyTube null and TrapezoidFinSet the body tube's default
    // [paint=212,185,145,255 ... spiral-wound-alpha.png ...] (bug 59).
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent& fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    fins.setAppearance(paintedAppearance(Color{7, 7, 7}));
    const std::array<RocketComponent*, 1> others{&fins};
    const auto                            editing = editingOf(tube, others);
    EXPECT_TRUE(editing->usesDefault(Side::OUTSIDE));
    editing->setUseDefault(Side::OUTSIDE, false);
    EXPECT_EQ(tube.getAppearance(), builderDefaults());
    EXPECT_EQ(fins.getAppearance(), paintedAppearance(Color{7, 7, 7}));
    editing->setUseDefault(Side::OUTSIDE, true);
    EXPECT_EQ(tube.getAppearance(), std::nullopt);
    EXPECT_EQ(fins.getAppearance(), std::nullopt);
}

TEST_F(AppearanceEditingTest, UseDefaultOfTheInsideChangesTheInsideOnly)
{
    // OpenRocket bug 60, fixed. The probe's "== Use default appearance on the Inside tab" (the M5
    // appearance scout's out-appearance.txt alike): a body tube with the outside (9, 9, 9), the
    // inside (7, 7, 7) and separate appearances. Java, after ticking the inside box:
    // outside=null inside=[paint=212,185,145,255 shine=0.30000001192092896 oat=false
    // decal='/datafiles/textures/spiral-wound-alpha.png' ...], the outside box unticked; after
    // unticking it: outside=null inside=[paint=7,7,7,255 shine=0.3 oat=false]. Here the inside
    // box changes the inside appearance alone.
    EveryKindDesign  design;
    RocketComponent& tube = design.component(ComponentKind::BODY_TUBE);
    tube.setAppearance(paintedAppearance(Color{9, 9, 9}));
    handlerOf(tube).setInsideAppearance(paintedAppearance(Color{7, 7, 7}));
    handlerOf(tube).setSeparateInsideOutside(true);
    const auto editing = editingOf(tube);

    editing->setUseDefault(Side::INSIDE, true);
    EXPECT_EQ(tube.getAppearance(), paintedAppearance(Color{9, 9, 9}));
    EXPECT_EQ(insideOf(tube), std::nullopt);
    EXPECT_FALSE(editing->usesDefault(Side::OUTSIDE));
    EXPECT_TRUE(editing->usesDefault(Side::INSIDE));

    editing->setUseDefault(Side::INSIDE, false);
    EXPECT_EQ(tube.getAppearance(), paintedAppearance(Color{9, 9, 9}));
    EXPECT_EQ(insideOf(tube), paintedAppearance(Color{7, 7, 7}));
    EXPECT_TRUE(handlerOf(tube).isSeparateInsideOutside());
}

// ------------------------------------------------------------------------- the inside flags

TEST_F(AppearanceEditingTest, TheInsideFlagsReachEverySelectedComponent)
{
    // InsideColorComponentHandler forwards both setters to its config listeners.
    EveryKindDesign                       design;
    RocketComponent&                      fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    RocketComponent&                      lug  = design.component(ComponentKind::LAUNCH_LUG);
    const std::array<RocketComponent*, 1> others{&lug};
    const auto                            editing = editingOf(fins, others);
    RocketEventRecorder                   events(design.document->getRocket());
    EXPECT_FALSE(editing->isSeparateInsideOutside());
    EXPECT_FALSE(editing->isEdgesSameAsInside());

    editing->setSeparateInsideOutside(true);
    EXPECT_TRUE(editing->isSeparateInsideOutside());
    EXPECT_TRUE(handlerOf(fins).isSeparateInsideOutside());
    EXPECT_TRUE(handlerOf(lug).isSeparateInsideOutside());
    editing->setEdgesSameAsInside(true);
    EXPECT_TRUE(editing->isEdgesSameAsInside());
    EXPECT_TRUE(handlerOf(fins).isEdgesSameAsInside());
    EXPECT_TRUE(handlerOf(lug).isEdgesSameAsInside());
    // One merged GRAPHIC change each.
    EXPECT_EQ(events.count(), 2U);

    editing->setSeparateInsideOutside(false);
    EXPECT_FALSE(handlerOf(lug).isSeparateInsideOutside());
    EXPECT_TRUE(handlerOf(lug).isEdgesSameAsInside());
    // No appearance was written.
    EXPECT_EQ(fins.getAppearance(), std::nullopt);
    EXPECT_EQ(insideOf(lug), std::nullopt);
}

// ------------------------------------------------------------------------------ the bindings

TEST_F(AppearanceEditingTest, BindingsOverAnObjectSelectionOfTheModel)
{
    EveryKindDesign                       design;
    RocketComponent&                      tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&                      fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const std::array<RocketComponent*, 1> others{&fins};
    const auto                            editing = editingOf(tube, others);
    const auto selection = ObjectSelection::make<AppearanceEditing>(*editing);
    const auto shine     = std::make_shared<DoubleBinding>(
        selection, AppearanceEditing::shineSource(Side::OUTSIDE), unitGroup(UnitGroupId::RELATIVE),
        DoubleBinding::Options{.min = 0, .max = 1});
    const auto useDefault = std::make_shared<BoolBinding>(
        selection, AppearanceEditing::useDefaultSource(Side::OUTSIDE));
    const auto paint =
        std::make_shared<ColorBinding>(selection, AppearanceEditing::paintSource(Side::OUTSIDE));
    const auto edgeMode = std::make_shared<EnumBinding<Decal::EdgeMode>>(
        selection, AppearanceEditing::edgeModeSource(Side::OUTSIDE), Decal::kAllEdgeModes);
    const auto separate =
        std::make_shared<BoolBinding>(selection, AppearanceEditing::separateInsideOutsideSource());
    const auto edges =
        std::make_shared<BoolBinding>(selection, AppearanceEditing::edgesSameAsInsideSource());

    // Ticked: the fields are disabled (AppearancePanel.java's mDefault.addEnableComponent()).
    EXPECT_TRUE(useDefault->value());
    EXPECT_FALSE(shine->isEnabled());
    EXPECT_FALSE(paint->isEnabled());
    EXPECT_FALSE(edgeMode->isEnabled());
    EXPECT_EQ(shine->value(), 0.3);
    EXPECT_FALSE(edges->isEnabled());

    EXPECT_TRUE(useDefault->setChecked(false));
    EXPECT_FALSE(useDefault->value());
    EXPECT_TRUE(shine->isEnabled());
    shine->setValue(0.8);
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.8);
    EXPECT_EQ(outsideAppearanceOf(fins).getShine(), 0.8);
    EXPECT_TRUE(paint->setColor(Color{1, 2, 3}));
    EXPECT_EQ(outsideAppearanceOf(fins).getPaint(), (Color{1, 2, 3}));
    EXPECT_TRUE(edgeMode->select(Decal::EdgeMode::CLAMP));
    EXPECT_EQ(editing->builderOf(fins.getId(), Side::OUTSIDE).getEdgeMode(),
              Decal::EdgeMode::CLAMP);

    // The model's own edits reach the bindings.
    editing->setShine(Side::OUTSIDE, 0.25);
    EXPECT_EQ(shine->value(), 0.25);
    EXPECT_TRUE(separate->setChecked(true));
    EXPECT_TRUE(handlerOf(fins).isSeparateInsideOutside());
    EXPECT_TRUE(edges->isEnabled());
    EXPECT_TRUE(edges->setChecked(true));
    EXPECT_TRUE(handlerOf(tube).isEdgesSameAsInside());

    // Released, the model ends its selection: the bindings write nothing more.
    editing->release();
    EXPECT_FALSE(selection->isValid());
    EXPECT_FALSE(useDefault->setChecked(true));
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.25);
}

// ------------------------------------------------------------------- undo and the lifetime

TEST_F(AppearanceEditingTest, AnUndoOfTheSessionRestoresEveryComponentAndTheModelReadsThemAgain)
{
    // The configuration dialog's session: one undo position, then the edits; one undo restores
    // every component. The model reads them again by id (Rocket::loadFrom() replaced them),
    // writing nothing.
    EveryKindDesign  design;
    RocketComponent& tube   = design.component(ComponentKind::BODY_TUBE);
    RocketComponent& fins   = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const Uuid       tubeId = tube.getId();
    const Uuid       finsId = fins.getId();
    tube.setAppearance(paintedAppearance(Color{9, 9, 9}));
    design.document->clearUndo();
    const std::array<RocketComponent*, 1> others{&fins};
    const auto                            editing = editingOf(tube, others);
    const ChangedCounter                  changes(*editing);

    design.document->addUndoPosition("Modify components");
    editing->setPaint(Side::OUTSIDE, Color{1, 2, 3});
    editing->setUseDefault(Side::INSIDE, false);
    editing->setSeparateInsideOutside(true);
    const int edits = changes.count();

    Rocket&                   rocket = design.document->getRocket();
    const RocketEventRecorder events(rocket);
    design.document->undo();
    // Only the undo's own event: the model's refresh wrote nothing.
    EXPECT_EQ(events.count(), 1U);
    EXPECT_EQ(changes.count(), edits + 1);
    ASSERT_TRUE(editing->isValid());
    const RocketComponent* restoredTube = rocket.findComponent(tubeId);
    RocketComponent*       restoredFins = rocket.findComponent(finsId);
    ASSERT_NE(restoredTube, nullptr);
    ASSERT_NE(restoredFins, nullptr);
    EXPECT_EQ(restoredTube->getAppearance(), paintedAppearance(Color{9, 9, 9}));
    EXPECT_EQ(restoredFins->getAppearance(), std::nullopt);
    EXPECT_EQ(insideOf(*restoredFins), std::nullopt);
    EXPECT_FALSE(handlerOf(*restoredFins).isSeparateInsideOutside());
    // The builders as the model's start had them.
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getAppearance(), paintedAppearance(Color{9, 9, 9}));
    EXPECT_EQ(editing->builderOf(finsId, Side::OUTSIDE).getAppearance(), builderDefaults());
    EXPECT_TRUE(editing->usesDefault(Side::INSIDE));
    EXPECT_FALSE(editing->isSeparateInsideOutside());

    // The model edits the restored components.
    editing->setShine(Side::OUTSIDE, 0.9);
    EXPECT_EQ(outsideAppearanceOf(*rocket.findComponent(finsId)).getShine(), 0.9);
    EXPECT_EQ(outsideAppearanceOf(*rocket.findComponent(tubeId)).getPaint(), (Color{9, 9, 9}));
}

TEST_F(AppearanceEditingTest, ATreeChangeLeavesOutTheComponentsThatWent)
{
    EveryKindDesign                       design;
    RocketComponent&                      tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&                      fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const Uuid                            finsId = fins.getId();
    const std::array<RocketComponent*, 1> others{&fins};
    const auto                            editing = editingOf(tube, others);
    ASSERT_TRUE(fins.getParent() != nullptr);
    std::ignore = fins.getParent()->removeChild(&fins);
    ASSERT_TRUE(editing->isValid());
    EXPECT_EQ(editing->componentIds(), std::vector<Uuid>{tube.getId()});
    EXPECT_THROW(std::ignore = editing->builderOf(finsId, Side::OUTSIDE), BugError);
    editing->setShine(Side::OUTSIDE, 0.6);
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.6);

    // The main component's removal ends the model.
    const ChangedCounter changes(*editing);
    RocketComponent&     tubeParent = *tube.getParent();
    std::ignore                     = tubeParent.removeChild(&tube);
    EXPECT_FALSE(editing->isValid());
    EXPECT_TRUE(editing->changed().empty());
    EXPECT_EQ(changes.count(), 0);
    EXPECT_THROW(editing->setShine(Side::OUTSIDE, 0.1), BugError);
    EXPECT_THROW(std::ignore = editing->usesDefault(Side::OUTSIDE), BugError);
    // The last builders stay readable.
    EXPECT_EQ(editing->builder(Side::OUTSIDE).getShine(), 0.6);
}

TEST_F(AppearanceEditingTest, ReleaseEndsTheModel)
{
    EveryKindDesign      design;
    RocketComponent&     tube    = design.component(ComponentKind::BODY_TUBE);
    const auto           editing = editingOf(tube);
    const ChangedCounter changes(*editing);
    editing->release();
    EXPECT_FALSE(editing->isValid());
    EXPECT_TRUE(editing->changed().empty());
    editing->release();
    editing->refresh();
    EXPECT_THROW(editing->setUseDefault(Side::OUTSIDE, false), BugError);
    EXPECT_THROW(editing->setSeparateInsideOutside(true), BugError);
    tube.setName("Renamed");
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(tube.getAppearance(), std::nullopt);
}

TEST_F(AppearanceEditingTest, TheModelEndsWithItsRocket)
{
    TwoTubeRocket design;
    const auto    editing = editingOf(*design.tubeA);
    ASSERT_TRUE(editing->isValid());
    design.owner.reset();
    EXPECT_FALSE(editing->isValid());
    editing->refresh();
    EXPECT_THROW(editing->setShine(Side::OUTSIDE, 0.5), BugError);
}

TEST_F(AppearanceEditingTest, AListenerOfAnEditsEventMayDestroyTheModel)
{
    // A configuration dialog's listener of the rocket, made before the model, closes on an event
    // and may take the model with it: the edit then returns without touching the model.
    EveryKindDesign                    design;
    Rocket&                            rocket = design.document->getRocket();
    RocketComponent&                   tube   = design.component(ComponentKind::BODY_TUBE);
    std::unique_ptr<AppearanceEditing> editing;
    const auto                         connection = rocket.addComponentChangeListener(
        [&editing](const ComponentChangeEvent& /*event*/) { editing.reset(); });
    editing = editingOf(tube);
    editing->setShine(Side::OUTSIDE, 0.6);
    EXPECT_EQ(editing.get(), nullptr);
    ASSERT_TRUE(tube.getAppearance().has_value());
    EXPECT_EQ(outsideAppearanceOf(tube).getShine(), 0.6);
}

// ---------------------------------------------------------------------- the dialog's Cancel

TEST_F(AppearanceEditingDialogTest, TheDialogsCancelUndoesEveryEdit)
{
    // ComponentConfigDialog's session: its undo position "Modify components", the model's edits
    // in it, and Cancel's undo, after the dialog closed.
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    RocketComponent&           tube   = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&           fins   = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const Uuid                 tubeId = tube.getId();
    const Uuid                 finsId = fins.getId();
    fins.setAppearance(texturedAppearance());
    design.document->clearUndo();
    services.services().preferences().setShowDiscardConfirmation(false);
    const std::array<RocketComponent*, 1> others{&fins};
    ComponentConfigDialog::showDialog(window, services.services(), *design.document, tube, others);
    ComponentConfigDialog* dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    AppearanceEditing editing(dialog->configurator().selection());
    // Nothing is written when the model is made: the dialog is not modified.
    EXPECT_FALSE(dialog->isModified());

    editing.setUseDefault(Side::OUTSIDE, false);
    editing.setPaint(Side::OUTSIDE, Color{1, 2, 3});
    editing.setImage(Side::INSIDE, "decals/inside.png");
    editing.setSeparateInsideOutside(true);
    EXPECT_TRUE(dialog->isModified());
    EXPECT_EQ(outsideAppearanceOf(tube).getPaint(), (Color{1, 2, 3}));

    dialog->cancel();
    EXPECT_EQ(ComponentConfigDialog::dialog(), nullptr);
    const Rocket&          rocket       = design.document->getRocket();
    const RocketComponent* restoredTube = rocket.findComponent(tubeId);
    const RocketComponent* restoredFins = rocket.findComponent(finsId);
    ASSERT_NE(restoredTube, nullptr);
    ASSERT_NE(restoredFins, nullptr);
    EXPECT_EQ(restoredTube->getAppearance(), std::nullopt);
    EXPECT_EQ(restoredFins->getAppearance(), texturedAppearance());
    // A reference cast: GCC's -Wnull-dereference (ci-gcc) sees a pointer cast's null.
    EXPECT_EQ(dynamic_cast<const InsideColorComponent&>(*restoredFins)
                  .getInsideColorComponentHandler()
                  .getInsideAppearance(),
              std::nullopt);
    EXPECT_FALSE(dynamic_cast<const InsideColorComponent&>(*restoredTube)
                     .getInsideColorComponentHandler()
                     .isSeparateInsideOutside());
    EXPECT_FALSE(design.document->isUndoAvailable());
    editing.release();
}

}  // namespace

}  // namespace QtRocket::Gui
