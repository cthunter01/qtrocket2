#include "QtRocket/figure3d/Material3DFactory.h"

#include <bit>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/CapturedAppearance.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"

// Port of OpenRocket's AppearanceFactoryTest (swing/src/test/java/info/openrocket/swing/gui/
// figure3d/materials/AppearanceFactoryTest.java), its three tests of the roughness and the
// snapshot. Java mocks a RocketComponent (not an ExternalComponent) and an ExternalComponent;
// here an inner tube (an internal component) and a body tube (an external one). Its three tests
// of the decal texture cache (reusesCachedDecalTextureAcrossAppearances,
// reloadsCachedTextureWhenDecalImageVersionChanges,
// reclaimsSupersededTextureAfterSceneStopsReferencingIt) test the GUI's GL texture cache
// (Milestone 6 run 3). The values of every other case are pinned against OpenRocket by
// figure3d_material_model_probe_tests.cpp; the tests after the ports pin by hand what QtRocket
// adds or changes: the texture check, the kinds of the texture's image, OpenRocket bug 115 and the
// in-place update.

namespace QtRocket
{
namespace
{

[[nodiscard]] std::uint32_t bitsOf(float value)
{
    return std::bit_cast<std::uint32_t>(value);
}

[[nodiscard]] Decal decalOf(std::string image, Decal::EdgeMode mode)
{
    return {Coordinate(0.1, 0.2), Coordinate(0.5, 0.5),
            Coordinate(2.0, 3.0), 0.3,
            std::move(image),     mode};
}

// Port of AppearanceFactoryTest.internalComponentsRenderWithoutSurfaceRoughness
TEST(Material3DFactory, InternalComponentsRenderWithoutSurfaceRoughness)
{
    InnerTube internal;
    internal.setAppearance(Appearance(Color{200, 200, 200}, 0.3));

    const Material3D appearance = Material3DFactory::createFrom(internal);

    EXPECT_EQ(0.0F, appearance.getRoughnessAmount());
}

// Port of AppearanceFactoryTest.capturedAppearanceDoesNotReadLaterComponentState. Java checks
// that the snapshot holds the very Appearance; here it holds the captured values.
TEST(Material3DFactory, CapturedAppearanceDoesNotReadLaterComponentState)
{
    BodyTube         component;
    const Appearance capturedAppearance(Color{0, 0, 255}, 0.3);
    component.setAppearance(capturedAppearance);

    const ComponentAppearanceSnapshot snapshot =
        Material3DFactory::captureComponentAppearance(component);
    component.setAppearance(Appearance(Color{255, 0, 0}, 0.8));

    EXPECT_EQ(CapturedAppearance::of(capturedAppearance), snapshot.appearance);
}

// Port of AppearanceFactoryTest.externalComponentsKeepTheRoughnessOfTheirFinish
TEST(Material3DFactory, ExternalComponentsKeepTheRoughnessOfTheirFinish)
{
    BodyTube external;
    external.setAppearance(Appearance(Color{200, 200, 200}, 0.3));
    external.setFinish(Finish::ROUGH);

    const Material3D appearance = Material3DFactory::createFrom(external);

    EXPECT_GT(appearance.getRoughnessAmount(), 0.0F)
        << "a rough finish must still produce a bumpy surface";
}

// The roughness of each finish, as the probe printed it (its "== appearance" lines): the roughest
// 1, regular paint 0.11911912 (3df3f4ba), the polished and mirror finishes 0.
TEST(Material3DFactory, RoughnessFollowsTheFinish)
{
    EXPECT_EQ(1.0F, Material3DFactory::roughnessAmountOf(Finish::ROUGH));
    EXPECT_EQ(0x3df3f4baU, bitsOf(Material3DFactory::roughnessAmountOf(Finish::NORMAL)));
    EXPECT_EQ(0x3b44ce08U, bitsOf(Material3DFactory::roughnessAmountOf(Finish::POLISHED)));
    EXPECT_EQ(0.0F, Material3DFactory::roughnessAmountOf(Finish::FINISHPOLISHED));
    EXPECT_EQ(0.0F, Material3DFactory::roughnessAmountOf(Finish::MIRROR));
}

// A component's own decal names an image of the design, a default's a built-in image; a material
// keeps the image's kind with its name.
TEST(Material3DFactory, TheTexturesImageKeepsItsKind)
{
    BodyTube component;
    EXPECT_EQ((TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                             .name = "/datafiles/textures/spiral-wound-alpha.png"}),
              Material3DFactory::createFrom(component).getTextureSource());

    component.setAppearance(Appearance(Color{255, 255, 255}, 0.0,
                                       decalOf("decals/stripe.png", Decal::EdgeMode::CLAMP)));
    EXPECT_EQ(
        (TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = "decals/stripe.png"}),
        Material3DFactory::createFrom(component).getTextureSource());

    // "Parallel booster staging" names built-in names as images of its own: still the design's.
    component.setAppearance(
        Appearance(Color{255, 255, 255}, 0.0,
                   decalOf("/datafiles/textures/balsa.jpg", Decal::EdgeMode::REPEAT)));
    EXPECT_EQ((std::optional{TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                           .name = "/datafiles/textures/balsa.jpg"}}),
              Material3DFactory::createFrom(component).getTextureSource());
}

/// The edge mode of the material made of a body tube whose decal's edge mode is @p mode.
[[nodiscard]] Decal::EdgeMode edgeModeOfMaterialWith(Decal::EdgeMode mode)
{
    BodyTube component;
    component.setAppearance(
        Appearance(Color{255, 255, 255}, 0.0, decalOf("decals/stripe.png", mode)));
    return Material3DFactory::createFrom(component).getEdgeMode();
}

// OpenRocket bug 115: the material keeps the decal's own edge mode, where Java keeps REPEAT for
// REPEAT and STRETCH (drawn as CLAMP) for MIRROR, CLAMP and STICKER.
TEST(Material3DFactory, AMaterialKeepsItsDecalsEdgeMode)
{
    EXPECT_EQ(Decal::EdgeMode::REPEAT, edgeModeOfMaterialWith(Decal::EdgeMode::REPEAT));
    EXPECT_EQ(Decal::EdgeMode::MIRROR, edgeModeOfMaterialWith(Decal::EdgeMode::MIRROR));
    EXPECT_EQ(Decal::EdgeMode::CLAMP, edgeModeOfMaterialWith(Decal::EdgeMode::CLAMP));
    EXPECT_EQ(Decal::EdgeMode::STICKER, edgeModeOfMaterialWith(Decal::EdgeMode::STICKER));
}

// The texture check: an image that does not load leaves the material SOLID, with the image kept
// (as Java keeps its textureSourceImage) and the edge mode and transform untouched (Java's
// updateTexture() sets them only with a texture).
TEST(Material3DFactory, AnImageThatDoesNotLoadLeavesTheMaterialSolid)
{
    BodyTube component;
    component.setAppearance(
        Appearance(Color{255, 255, 255}, 0.0, decalOf("decals/gone.png", Decal::EdgeMode::MIRROR)));
    const Material3DFactory::TextureLoadCheck nothingLoads = [](const TextureSource&) {
        return false;
    };

    const Material3D material = Material3DFactory::createFrom(component, nothingLoads);

    EXPECT_EQ(Material3D::RenderStyle::SOLID, material.getStyle());
    EXPECT_EQ((std::optional{TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                           .name = "decals/gone.png"}}),
              material.getTextureSource());
    EXPECT_EQ(Decal::EdgeMode::CLAMP, material.getEdgeMode());
    EXPECT_EQ(TextureTransform(), material.getTextureTransform());

    const Material3D loaded = Material3DFactory::createFrom(component);
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED, loaded.getStyle());
    EXPECT_EQ(Decal::EdgeMode::MIRROR, loaded.getEdgeMode());
}

// The check is asked with the image's source, the default's built-in one included.
TEST(Material3DFactory, TheCheckIsAskedWithTheImage)
{
    std::optional<TextureSource>              asked;
    const Material3DFactory::TextureLoadCheck record = [&asked](const TextureSource& source) {
        asked = source;
        return true;
    };
    const Material3D material =
        Material3DFactory::createDefaultFrom(ComponentKind::PARACHUTE, record);
    EXPECT_EQ(material.getTextureSource(), asked);
    EXPECT_EQ((TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                             .name = "/datafiles/textures/chute.jpg"}),
              asked);
}

// Java's update of an existing Appearance3D sets what the appearance gives and keeps the rest:
// unlit, and the edge mode and transform once the decal is gone (only the image is forgotten).
TEST(Material3DFactory, AnUpdateKeepsWhatTheAppearanceDoesNotSet)
{
    BodyTube component;
    component.setAppearance(Appearance(Color{255, 255, 255}, 0.0,
                                       decalOf("decals/stripe.png", Decal::EdgeMode::STICKER)));
    Material3D material = Material3DFactory::createFrom(component);
    material.setUnlit(true);

    component.setAppearance(Appearance(Color{10, 20, 30}, 0.5));
    Material3DFactory::updateFrom(material, component);

    EXPECT_TRUE(material.isUnlit());
    EXPECT_EQ(Material3D::RenderStyle::SOLID, material.getStyle());
    EXPECT_FALSE(material.getTextureSource().has_value());
    EXPECT_EQ(Decal::EdgeMode::STICKER, material.getEdgeMode());
    EXPECT_EQ(2.0F, material.getTextureTransform().getScale().x);
    EXPECT_EQ(0.5F, material.getShine());
}

// A component that is no InsideColorComponent has its appearance in both roles and neither flag;
// an InsideColorComponent without an inside appearance has its class default inside.
TEST(Material3DFactory, TheRolesOfAComponent)
{
    MassComponent internal;
    internal.setAppearance(Appearance(Color{90, 90, 90}, 0.4));
    const ComponentAppearancesSnapshot single =
        Material3DFactory::captureComponentAppearances(internal);
    EXPECT_EQ(single.primary, single.secondary);
    EXPECT_FALSE(single.separateInsideOutside);
    EXPECT_FALSE(single.edgesSameAsInside);
    EXPECT_FALSE(single.primary.finish.has_value());

    BodyTube tube;
    tube.setAppearance(Appearance(Color{90, 90, 90}, 0.4));
    tube.getInsideColorComponentHandler().setSeparateInsideOutside(true);
    const ComponentAppearancesSnapshot both = Material3DFactory::captureComponentAppearances(tube);
    EXPECT_TRUE(both.separateInsideOutside);
    EXPECT_EQ(
        TextureSource::Kind::BUILT_IN,
        both.secondary.appearance.texture.value_or(CapturedAppearance::Texture{}).source.kind);
    EXPECT_EQ(&both.secondary, &both.forRole(ComponentAppearanceRole::SECONDARY));
    EXPECT_EQ(&both.primary, &both.forRole(ComponentAppearanceRole::PRIMARY));
    EXPECT_EQ(both.primary.finish, both.secondary.finish);
}

// A fin set's texture is not scaled from the top, in either role and for its class default.
TEST(Material3DFactory, AFinSetsTextureIsNotScaledFromTheTop)
{
    const TrapezoidFinSet              fins;
    const ComponentAppearancesSnapshot snapshot =
        Material3DFactory::captureComponentAppearances(fins);
    EXPECT_FALSE(snapshot.primary.scaleTextureFromTop);
    EXPECT_FALSE(snapshot.secondary.scaleTextureFromTop);
    EXPECT_FALSE(Material3DFactory::createDefaultFrom(fins).getTextureTransform().isScaleFromTop());
    EXPECT_FALSE(Material3DFactory::createDefaultFrom(ComponentKind::FREEFORM_FIN_SET)
                     .getTextureTransform()
                     .isScaleFromTop());
    EXPECT_TRUE(Material3DFactory::createDefaultFrom(ComponentKind::TUBE_FIN_SET)
                    .getTextureTransform()
                    .isScaleFromTop());
}

/// The kinds whose class default from createDefaultFrom(kind) differs from the one of a new
/// component of the kind (ComponentFactory makes every kind but the Rocket).
[[nodiscard]] std::vector<std::string> kindsWhoseDefaultDiffers()
{
    std::vector<std::string> differing;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (ComponentFactory::isCreatable(kind) &&
            Material3DFactory::createDefaultFrom(*ComponentFactory::createWithBuiltinMaterials(
                kind)) != Material3DFactory::createDefaultFrom(kind))
        {
            differing.emplace_back(className(kind));
        }
    }
    return differing;
}

// createDefaultFrom() of a kind is createDefaultFrom() of a component of that kind.
TEST(Material3DFactory, TheDefaultOfAKindIsTheDefaultOfItsComponents)
{
    EXPECT_EQ(std::vector<std::string>{}, kindsWhoseDefaultDiffers());
}

}  // namespace
}  // namespace QtRocket
