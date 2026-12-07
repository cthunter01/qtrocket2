// The frame plan (FramePlan): RealisticRenderer's passes in their order and when each runs, and
// GeometryPass's draws of each object (its pass, culling, hideInnerSurfaces and depth test), on
// hand-made scenes. Figure3DMaterialGolden compares the draws and bindings of every design's
// objects with the figure3d-materials pins.

#include "QtRocket/figure3d/FramePlan.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
namespace
{

using PassKind = FramePlan::PassKind;
using Draws    = std::vector<FramePlan::Draw>;

[[nodiscard]] std::shared_ptr<const Mesh> emptyMesh()
{
    return std::make_shared<const Mesh>();
}

/// The object of @p component's role @p role, with its own material.
[[nodiscard]] SceneObject partOf(const RocketComponent&  component,
                                 ComponentAppearanceRole role = ComponentAppearanceRole::PRIMARY)
{
    return SceneObject::componentPart(component, role, emptyMesh(), Matrix4f{},
                                      Material3DFactory::createFrom(component));
}

/// A motor's object in @p mount.
[[nodiscard]] SceneObject motorIn(const RocketComponent& mount)
{
    const auto motor = Test::motorA8();
    return SceneObject::motorInstance(mount, motor, emptyMesh(), Matrix4f{},
                                      Material3DFactory::createFrom(*motor));
}

/// A light visualizer's part of @p opacity (on top, of no component).
[[nodiscard]] SceneObject visualizer(float opacity = 1.0F)
{
    Material3D material(Vector3f{1.0F, 1.0F, 0.0F});
    material.setUnlit(true);
    material.setOpacity(opacity);
    return SceneObject::lightVisualizer(emptyMesh(), Vector3f{}, material, true);
}

/// An origin axis (on top, of no component).
[[nodiscard]] SceneObject originAxis()
{
    Material3D material(Vector3f{1.0F, 0.3F, 0.3F});
    material.setUnlit(true);
    return SceneObject::originAxis(emptyMesh(), material, true);
}

/// Plans frames of a scene with a cache and preferences of their own.
class Planner
{
public:
    [[nodiscard]] FramePlan plan(const std::vector<SceneObject>& objects,
                                 const RenderingConfiguration&   config,
                                 const FramePlan::Frame&         frame     = {},
                                 const SceneSelection&           selection = {})
    {
        return FramePlan::create(objects, selection, config, frame, m_preferences, m_cache);
    }

private:
    InMemoryPreferences     m_preferences;
    UnfinishedMaterialCache m_cache;
};

/// Whether each pass of @p plan runs, in order.
[[nodiscard]] std::vector<bool> runFlags(const FramePlan& plan)
{
    std::vector<bool> flags;
    for (const FramePlan::Pass& pass : plan.passes())
    {
        flags.push_back(pass.runs);
    }
    return flags;
}

[[nodiscard]] FramePlan::Draw draw(std::size_t object, FrameDrawPass pass, bool cull, bool hide,
                                   bool depthTest = true)
{
    return FramePlan::Draw{.object            = object,
                           .pass              = pass,
                           .cull              = cull,
                           .hideInnerSurfaces = hide,
                           .depthTest         = depthTest};
}

/// The kinds of @p plan's passes, in order.
[[nodiscard]] std::vector<PassKind> passKinds(const FramePlan& plan)
{
    std::vector<PassKind> kinds;
    for (const FramePlan::Pass& pass : plan.passes())
    {
        kinds.push_back(pass.kind);
    }
    return kinds;
}

TEST(FramePlan, PassesRunInRealisticRenderersOrder)
{
    ASSERT_EQ(FramePlan::kAllPasses.size(), FramePlan::kPassCount);
    EXPECT_EQ(FramePlan::passName(PassKind::SHADOWS), "SHADOWS");
    EXPECT_EQ(FramePlan::passName(PassKind::ON_TOP_OPAQUE_TEXELS), "ON_TOP_OPAQUE_TEXELS");
    EXPECT_EQ(FramePlan::passName(PassKind::PRESENT), "PRESENT");
    EXPECT_EQ(frameDrawPassName(FrameDrawPass::OPAQUE_TEXELS), "OPAQUE_TEXELS");

    const BodyTube               tube;
    const RenderingConfiguration config;
    Planner                      planner;
    const FramePlan              plan = planner.plan({partOf(tube)}, config);
    EXPECT_EQ(passKinds(plan),
              (std::vector<PassKind>(FramePlan::kAllPasses.begin(), FramePlan::kAllPasses.end())));
}

// The defaults (Figure3DPreferences: HIGH, MSAA and FXAA on, shadows and ambient occlusion off,
// the carets shown, the pivot marker hidden) on an opaque body tube in "3D Finished".
TEST(FramePlan, TheDefaultFrame)
{
    const BodyTube               tube;
    const RenderingConfiguration config;
    Planner                      planner;
    const FramePlan              plan = planner.plan({partOf(tube)}, config);

    EXPECT_EQ(runFlags(plan), (std::vector<bool>{false, true, true, true, true, false, false, true,
                                                 true, true, false, false, true, true, true}));
    EXPECT_EQ(plan.mode(), RenderMode::FINISHED);
    EXPECT_EQ(plan.quality(), RenderQuality::HIGH);
    EXPECT_TRUE(plan.cullsBackFaces());
    EXPECT_FALSE(plan.reducesInteractionEffects());
    EXPECT_TRUE(plan.roughnessBumpEnabled());
    EXPECT_EQ(plan.sampleCount(), 4);
    EXPECT_EQ(plan.clearColor(), Vector4f(0.1F, 0.1F, 0.12F, 1.0F)) << "Scene.java:64";
    EXPECT_EQ(plan.pass(PassKind::OPAQUE).draws,
              (Draws{draw(0, FrameDrawPass::OPAQUE, true, false)}));
    EXPECT_EQ(plan.drawsOf(0), (Draws{draw(0, FrameDrawPass::OPAQUE, true, false)}));
    ASSERT_EQ(plan.objects().size(), 1U);
    EXPECT_FALSE(plan.object(0).transparent);
    EXPECT_TRUE(plan.object(0).transparentBody);
    EXPECT_TRUE(plan.object(0).figureTransparent);
    EXPECT_TRUE(plan.object(0).shadowCaster);
    EXPECT_FALSE(plan.object(0).selected);
    EXPECT_TRUE(plan.pass(PassKind::SHADOWS).draws.empty()) << "the shadows do not run";
}

// The binding is MaterialBinding::compute()'s with the renderer's cache, the transparency
// TransparencyPolicy's.
TEST(FramePlan, AnObjectsBindingAndTransparencyAreTheModelsOwn)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    const SceneObject         object = partOf(tube);
    const InMemoryPreferences preferences;
    Planner                   planner;
    const FramePlan           plan = planner.plan({object}, config);

    EXPECT_EQ(plan.object(0).binding,
              MaterialBinding::compute(object.getMaterialSubject(), object.getMaterial(), config,
                                       preferences));
    EXPECT_FLOAT_EQ(plan.object(0).effectiveOpacity, 0.2F) << "an unfinished body tube";
    EXPECT_TRUE(plan.object(0).transparent);
    EXPECT_TRUE(plan.object(0).opaqueTextureFragments);
}

// "3D Figure" culls nothing; a body tube is x-ray transparent, a body shell drawn on both faces
// with its inside surfaces hidden, unless its part is the SECONDARY one; a nose cone stays opaque.
TEST(FramePlan, TheFigureDrawsTransparentBodyShellsWithoutCulling)
{
    const BodyTube         tube;
    const NoseCone         nose;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    Planner         planner;
    const FramePlan plan = planner.plan(
        {partOf(nose), partOf(tube), partOf(tube, ComponentAppearanceRole::SECONDARY)}, config);

    EXPECT_FALSE(plan.cullsBackFaces());
    EXPECT_EQ(plan.drawsOf(0), (Draws{draw(0, FrameDrawPass::OPAQUE, false, false)}));
    EXPECT_EQ(plan.drawsOf(1), (Draws{draw(1, FrameDrawPass::TRANSPARENT, false, true)}));
    EXPECT_EQ(plan.drawsOf(2), (Draws{draw(2, FrameDrawPass::TRANSPARENT, false, false)}));
    EXPECT_TRUE(plan.runs(PassKind::TRANSPARENCY));
    EXPECT_FLOAT_EQ(plan.object(1).effectiveOpacity, 0.1F);
}

// "3D Unfinished": the body tube at 0.2 draws its opaque texels, then its transparent part, both
// as a body shell; a fin set (no body shell) keeps the frame's culling.
TEST(FramePlan, TheUnfinishedBodyTubeDrawsItsTexelsAndItsTransparency)
{
    const BodyTube         tube;
    const TrapezoidFinSet  fins;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    Planner         planner;
    const FramePlan plan = planner.plan({partOf(tube), partOf(fins)}, config);

    EXPECT_EQ(plan.drawsOf(0), (Draws{draw(0, FrameDrawPass::OPAQUE_TEXELS, false, true),
                                      draw(0, FrameDrawPass::TRANSPARENT, false, true)}));
    EXPECT_EQ(plan.drawsOf(1), (Draws{draw(1, FrameDrawPass::OPAQUE, true, false)}));
}

// OpenRocket bug 116: a motor in a body tube is opaque in "3D Figure" (Java: the body tube's 0.1)
// and no body shell (its null role would hide its inside surfaces otherwise).
TEST(FramePlan, AMotorIsNeverTransparentWithItsMount)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    Planner         planner;
    const FramePlan plan = planner.plan({partOf(tube), motorIn(tube)}, config);

    EXPECT_FALSE(plan.object(1).transparent);
    EXPECT_FALSE(plan.object(1).transparentBody);
    EXPECT_EQ(plan.drawsOf(1), (Draws{draw(1, FrameDrawPass::OPAQUE, false, false)}));
}

// The opaque texels of a translucent textured paint whose opacity leaves its texture alone, in
// "3D Finished"; no inside surface drawn when the display hides them; no culling when it is off.
TEST(FramePlan, TheDisplaysSwitchesReachEveryDraw)
{
    BodyTube tube;
    tube.setAppearance(Appearance(Color{200, 100, 50, 128}, 0.5,
                                  Decal(Coordinate(0, 0), Coordinate(0, 0), Coordinate(1, 1), 0.0,
                                        "decals/a.png", Decal::EdgeMode::REPEAT)));
    RenderingConfiguration config;
    config.getDisplay().setRenderInternalSurfaces(false);
    config.getQuality().setBackfaceCullingEnabled(false);
    const TrapezoidFinSet fins;
    Planner               planner;
    const FramePlan       plan = planner.plan({partOf(tube), partOf(fins)}, config);

    EXPECT_FALSE(plan.cullsBackFaces());
    EXPECT_EQ(plan.drawsOf(0), (Draws{draw(0, FrameDrawPass::OPAQUE_TEXELS, false, true),
                                      draw(0, FrameDrawPass::TRANSPARENT, false, true)}));
    EXPECT_EQ(plan.drawsOf(1), (Draws{draw(1, FrameDrawPass::OPAQUE, false, true)}));
}

// The objects on top, in "3D Unfinished": the origin axes in their own depth buffer, depth tested;
// a light visualizer's part without the depth test, its opaque texels (a transparent object in
// "3D Unfinished" may have them) before the opaque parts, its transparency in the weighted blended
// transparency after the objects that are not on top; none in the main geometry.
TEST(FramePlan, TheObjectsOnTopComeAfterTheScene)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    Planner         planner;
    const FramePlan plan =
        planner.plan({visualizer(0.5F), originAxis(), visualizer(), partOf(tube)}, config);

    EXPECT_TRUE(plan.runs(PassKind::ORIGIN_AXES));
    EXPECT_EQ(plan.pass(PassKind::ORIGIN_AXES).draws,
              (Draws{draw(1, FrameDrawPass::OPAQUE, true, false)}));
    EXPECT_EQ(plan.pass(PassKind::ON_TOP_OPAQUE_TEXELS).draws,
              (Draws{draw(0, FrameDrawPass::OPAQUE_TEXELS, true, false, false)}));
    EXPECT_EQ(plan.pass(PassKind::ON_TOP_OPAQUE).draws,
              (Draws{draw(2, FrameDrawPass::OPAQUE, true, false, false)}));
    EXPECT_EQ(plan.pass(PassKind::TRANSPARENCY).draws,
              (Draws{draw(3, FrameDrawPass::TRANSPARENT, false, true),
                     draw(0, FrameDrawPass::TRANSPARENT, true, false, false)}));
    EXPECT_TRUE(plan.pass(PassKind::OPAQUE).draws.empty());
    EXPECT_EQ(plan.pass(PassKind::OPAQUE_TEXELS).draws,
              (Draws{draw(3, FrameDrawPass::OPAQUE_TEXELS, false, true)}));
    EXPECT_EQ(plan.drawsOf(0), (Draws{draw(0, FrameDrawPass::TRANSPARENT, true, false, false),
                                      draw(0, FrameDrawPass::OPAQUE_TEXELS, true, false, false)}))
        << "in the frame's order";
}

// Without origin axes their pass does not run; without a transparent object neither does the
// weighted blended transparency.
TEST(FramePlan, PassesWithNothingToDrawDoNotRun)
{
    const BodyTube               tube;
    const RenderingConfiguration config;
    Planner                      planner;
    const FramePlan              plan = planner.plan({partOf(tube), visualizer()}, config);

    EXPECT_FALSE(plan.runs(PassKind::ORIGIN_AXES));
    EXPECT_FALSE(plan.runs(PassKind::TRANSPARENCY));
    EXPECT_TRUE(plan.pass(PassKind::TRANSPARENCY).draws.empty());
}

// The shadow pass draws what casts a shadow: not an object on top, not an unlit one, not one of a
// material opacity of 0 (the material's, not the effective one: a body tube in "3D Figure" casts).
TEST(FramePlan, TheShadowsDrawTheirCastersWithCulling)
{
    const BodyTube         tube;
    const NoseCone         nose;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    config.getQuality().setShadowsEnabled(true);
    SceneObject invisible = partOf(nose);
    invisible.getMaterial().setOpacity(0.0F);
    SceneObject unlit = partOf(nose);
    unlit.getMaterial().setUnlit(true);
    Planner         planner;
    const FramePlan plan = planner.plan({partOf(tube), invisible, unlit, visualizer()}, config);

    EXPECT_TRUE(plan.runs(PassKind::SHADOWS));
    EXPECT_EQ(plan.pass(PassKind::SHADOWS).draws,
              (Draws{draw(0, FrameDrawPass::OPAQUE, true, false)}));
    EXPECT_FALSE(plan.object(1).shadowCaster);
    EXPECT_FALSE(plan.object(2).shadowCaster);
    EXPECT_FALSE(plan.object(3).shadowCaster);
}

// "Disable shadows and post-processing during 3D interaction": while the user drags, shadows,
// ambient occlusion, the outline and the roughness bump pause; FXAA does not. Without the switch,
// or without an interaction, nothing pauses.
TEST(FramePlan, AnInteractionReducesTheEffectsWhenAsked)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    config.getQuality().setShadowsEnabled(true);
    config.getQuality().setAmbientOcclusionEnabled(true);
    Planner                planner;
    const FramePlan::Frame dragging{.interactionMode = true};

    const FramePlan withoutSwitch = planner.plan({partOf(tube)}, config, dragging);
    EXPECT_FALSE(withoutSwitch.reducesInteractionEffects());
    EXPECT_TRUE(withoutSwitch.runs(PassKind::SHADOWS));
    EXPECT_TRUE(withoutSwitch.runs(PassKind::AMBIENT_OCCLUSION));

    config.getQuality().setReduceEffectsDuringInteraction(true);
    const FramePlan idle = planner.plan({partOf(tube)}, config);
    EXPECT_FALSE(idle.reducesInteractionEffects());
    EXPECT_TRUE(idle.runs(PassKind::OUTLINE));

    const FramePlan reduced = planner.plan({partOf(tube)}, config, dragging);
    EXPECT_TRUE(reduced.reducesInteractionEffects());
    EXPECT_FALSE(reduced.runs(PassKind::SHADOWS));
    EXPECT_FALSE(reduced.runs(PassKind::AMBIENT_OCCLUSION));
    EXPECT_FALSE(reduced.runs(PassKind::OUTLINE));
    EXPECT_FALSE(reduced.roughnessBumpEnabled());
    EXPECT_TRUE(reduced.runs(PassKind::FXAA));
    EXPECT_TRUE(reduced.pass(PassKind::SHADOWS).draws.empty());
}

// The outline's mask: the selected objects in the scene's order (a component's parts and its
// motor together), with the frame's culling, depth tested, no inside surface hidden.
TEST(FramePlan, TheOutlineDrawsTheSelectedObjects)
{
    const BodyTube         tube;
    const NoseCone         nose;
    RenderingConfiguration config;
    config.getDisplay().setRenderInternalSurfaces(false);
    const std::vector<SceneObject> objects{partOf(nose), partOf(tube),
                                           partOf(tube, ComponentAppearanceRole::SECONDARY),
                                           motorIn(tube)};
    SceneSelection                 selection;
    const std::vector<Uuid>        selected{tube.getId()};
    selection.setComponents(objects, selected);
    Planner         planner;
    const FramePlan plan = planner.plan(objects, config, {}, selection);

    EXPECT_EQ(plan.pass(PassKind::OUTLINE).draws,
              (Draws{draw(1, FrameDrawPass::OPAQUE, true, false),
                     draw(2, FrameDrawPass::OPAQUE, true, false),
                     draw(3, FrameDrawPass::OPAQUE, true, false)}));
    EXPECT_FALSE(plan.object(0).selected);
    EXPECT_TRUE(plan.object(3).selected);
}

// The quality's samples (RealisticRenderer.getRequestedSceneSampleCount() before the GPU's caps),
// the resolve only with samples; the carets and the pivot marker as the view settings say.
TEST(FramePlan, TheSamplesAndTheMarkersFollowTheSettings)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    Planner                planner;
    config.getQuality().setQuality(RenderQuality::MEDIUM);
    EXPECT_EQ(planner.plan({partOf(tube)}, config).sampleCount(), 2);
    config.getQuality().setQuality(RenderQuality::LOW);
    const FramePlan low = planner.plan({partOf(tube)}, config);
    EXPECT_EQ(low.sampleCount(), 0);
    EXPECT_FALSE(low.runs(PassKind::MSAA_RESOLVE));
    EXPECT_FALSE(low.roughnessBumpEnabled());
    config.getQuality().setQuality(RenderQuality::HIGH);
    config.getQuality().setMsaaEnabled(false);
    config.getQuality().setFxaaEnabled(false);
    config.getVisualEffects().setCaretsVisible(false);
    config.getVisualEffects().setCameraPointOfInterestVisible(true);
    const FramePlan plan = planner.plan({partOf(tube)}, config);
    EXPECT_EQ(plan.sampleCount(), 0);
    EXPECT_FALSE(plan.runs(PassKind::MSAA_RESOLVE));
    EXPECT_FALSE(plan.runs(PassKind::FXAA));
    EXPECT_FALSE(plan.runs(PassKind::CARETS));
    EXPECT_TRUE(plan.runs(PassKind::POINT_OF_INTEREST));
}

// The clear: the background drawn opaque, or (a transparent export) premultiplied by its alpha.
TEST(FramePlan, TheClearColourIsTheBackgrounds)
{
    const RenderingConfiguration config;
    Planner                      planner;
    FramePlan::Frame             frame{.framebufferWidth  = 640,
                                       .framebufferHeight = 480,
                                       .background        = Vector4f(0.5F, 0.25F, 1.0F, 0.5F)};
    const FramePlan              drawn = planner.plan({}, config, frame);
    EXPECT_EQ(drawn.clearColor(), Vector4f(0.5F, 0.25F, 1.0F, 1.0F));
    EXPECT_EQ(drawn.frame().framebufferWidth, 640);
    frame.renderBackground   = false;
    const FramePlan exported = planner.plan({}, config, frame);
    EXPECT_EQ(exported.clearColor(), Vector4f(0.25F, 0.125F, 0.5F, 0.5F));
    EXPECT_TRUE(exported.objects().empty());
    EXPECT_TRUE(exported.runs(PassKind::CLEAR));
    EXPECT_TRUE(exported.runs(PassKind::PRESENT));
}

TEST(FramePlan, RefusesAnObjectItDoesNotHave)
{
    const BodyTube                 tube;
    const RenderingConfiguration   config;
    Planner                        planner;
    const std::vector<SceneObject> scene{partOf(tube)};
    const FramePlan                plan = planner.plan(scene, config);
    EXPECT_THROW(static_cast<void>(plan.object(1)), BugError);
    EXPECT_THROW(static_cast<void>(plan.drawsOf(1)), BugError);
    EXPECT_EQ(plan, planner.plan(scene, config)) << "the same scene, the same plan";
}

/// @p plan's entries without their objects' ids.
[[nodiscard]] std::vector<FramePlan::Object> entriesWithoutIds(const FramePlan& plan)
{
    std::vector<FramePlan::Object> entries(plan.objects().begin(), plan.objects().end());
    for (FramePlan::Object& entry : entries)
    {
        entry.sceneObjectId = Uuid{};
    }
    return entries;
}

// Each entry names its object by its id, so that a plan kept apart from its scene can be paired
// with it again; the same values built again into other objects (new ids) give the same passes
// and entries but for the ids, and so another plan.
TEST(FramePlan, EachEntryNamesItsObject)
{
    const BodyTube                 tube;
    const NoseCone                 nose;
    const RenderingConfiguration   config;
    Planner                        planner;
    const std::vector<SceneObject> scene{partOf(nose), partOf(tube), originAxis()};
    const FramePlan                plan = planner.plan(scene, config);
    ASSERT_EQ(plan.objects().size(), 3U);
    EXPECT_EQ(plan.object(0).sceneObjectId, scene[0].getId());
    EXPECT_EQ(plan.object(1).sceneObjectId, scene[1].getId());
    EXPECT_EQ(plan.object(2).sceneObjectId, scene[2].getId());

    const std::vector<SceneObject> rebuilt{partOf(nose), partOf(tube), originAxis()};
    const FramePlan                again = planner.plan(rebuilt, config);
    EXPECT_NE(again.object(0).sceneObjectId, plan.object(0).sceneObjectId);
    EXPECT_EQ(again.object(0).sceneObjectId, rebuilt[0].getId());
    EXPECT_TRUE(std::ranges::equal(again.passes(), plan.passes()));
    EXPECT_EQ(entriesWithoutIds(again), entriesWithoutIds(plan));
    EXPECT_NE(again, plan) << "other objects";
}

}  // namespace
}  // namespace QtRocket
