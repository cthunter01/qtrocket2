#include "QtRocket/figure3d/MaterialBinding.h"

#include <optional>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureTransform.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

// MaterialBinding: the values OpenRocket's DefaultMaterialBinder binds per mode, which no JUnit
// test covers (the binder sets GL uniforms). The rules are read from DefaultMaterialBinder.java;
// the values its parts give are pinned against OpenRocket by
// figure3d_material_model_probe_tests.cpp (the colours, the x-ray specular, the class defaults),
// and the bindings of the 66 designs by the gui-pins family figure3d-materials
// (Figure3DMaterialGolden, Milestone 6 run 2). Each of QtRocket's fixes (OpenRocket bugs 115, 116
// and 117, and the object of no component in "3D Unfinished", found while porting) has a test that
// fails on Java's behaviour.

namespace QtRocket
{
namespace
{

[[nodiscard]] Decal decalOf(Decal::EdgeMode mode)
{
    return {Coordinate(0.1, 0.2), Coordinate(0.5, 0.5),
            Coordinate(2.0, 3.0), 0.3,
            "decals/stripe.png",  mode};
}

/// The binding of @p component's own material in @p mode at the default preferences.
[[nodiscard]] MaterialBinding bindingOf(const RocketComponent& component, RenderMode mode)
{
    RenderingConfiguration config;
    config.getDisplay().setMode(mode);
    const InMemoryPreferences preferences;
    return MaterialBinding::compute(MaterialSubject::ofComponent(component),
                                    Material3DFactory::createFrom(component), config, preferences);
}

/// Gives @p tube a translucent paint with a decal of @p mode (its finish stays NORMAL).
void decorate(BodyTube& tube, Decal::EdgeMode mode)
{
    tube.setAppearance(Appearance(Color{212, 185, 145, 128}, 0.6, decalOf(mode), true));
}

/// The wrap "3D Finished" binds for a body tube's decal of @p mode.
[[nodiscard]] std::optional<TextureWrap> finishedWrapOf(Decal::EdgeMode mode)
{
    BodyTube tube;
    decorate(tube, mode);
    const std::optional<MaterialBinding::Texture> texture =
        bindingOf(tube, RenderMode::FINISHED).texture;
    return texture.has_value() ? std::optional{texture->wrap} : std::nullopt;
}

/// A cache of the class defaults whose texture check counts its calls in @p checks and loads
/// every image.
[[nodiscard]] UnfinishedMaterialCache countingCache(int& checks)
{
    return UnfinishedMaterialCache{[&checks](const TextureSource&) {
        ++checks;
        return true;
    }};
}

/// Estes' motor (its default: estes.jpg, paint (1, 1, 1), shine forced to 0).
[[nodiscard]] ThrustCurveMotor estesMotor()
{
    ThrustCurveMotor::Builder builder;
    builder.setManufacturer(Manufacturer::getManufacturer("Estes"))
        .setDesignation("X6")
        .setMotorType(Motor::Type::SINGLE)
        .setStandardDelays({0})
        .setDiameter(0.018)
        .setLength(0.07)
        .setTimePoints({0, 1})
        .setThrustPoints({1, 0})
        .setCGPoints({Coordinate(0.035, 0, 0, 0.01), Coordinate(0.035, 0, 0, 0.008)})
        .setDigest("digest");
    Result<ThrustCurveMotor> motor = builder.build();
    EXPECT_TRUE(motor.has_value());
    return std::move(motor).value();
}

// "3D Finished" binds the object's own material: colour, white specular, style, shine,
// opacityAffectsTexture, transform and texture; the opacity is the paint's alpha.
TEST(MaterialBinding, FinishedBindsTheObjectsOwnMaterial)
{
    BodyTube tube;
    decorate(tube, Decal::EdgeMode::REPEAT);
    const Material3D material = Material3DFactory::createFrom(tube);

    const MaterialBinding binding = bindingOf(tube, RenderMode::FINISHED);

    EXPECT_EQ(material.getColor(), binding.objectColor);
    EXPECT_EQ(MaterialBinding::kDefaultSpecularColor, binding.materialSpecular);
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED, binding.renderStyle);
    EXPECT_EQ(material.getShine(), binding.shine);
    EXPECT_TRUE(binding.textureOpacityAffectsAlpha);
    EXPECT_EQ(material.getOpacity(), binding.opacity);
    EXPECT_EQ(material.getTextureTransform().transformMatrix(), binding.textureTransform);
    EXPECT_FALSE(binding.xrayMode);
    EXPECT_FALSE(binding.unlit);
    EXPECT_FALSE(binding.hideInnerSurfaces);
    EXPECT_EQ((std::optional{MaterialBinding::Texture{
                  .source = TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                          .name = "decals/stripe.png"},
                  .wrap   = TextureWrap::REPEAT}}),
              binding.texture);
}

// OpenRocket bug 115: each edge mode has its own wrap. Java wraps all but REPEAT as
// GL_CLAMP_TO_EDGE, "Repeat & Mirror" and "Sticker" too.
TEST(MaterialBinding, EachEdgeModeHasItsOwnWrap)
{
    EXPECT_EQ(TextureWrap::REPEAT, finishedWrapOf(Decal::EdgeMode::REPEAT));
    EXPECT_EQ(TextureWrap::MIRRORED_REPEAT, finishedWrapOf(Decal::EdgeMode::MIRROR));
    EXPECT_EQ(TextureWrap::CLAMP_TO_EDGE, finishedWrapOf(Decal::EdgeMode::CLAMP));
    EXPECT_EQ(TextureWrap::CLAMP_TO_BORDER, finishedWrapOf(Decal::EdgeMode::STICKER));
}

// "3D Unfinished" binds the class default's colour, specular (shine, shine, shine), style, shine
// and texture, but the object's own opacity rule and roughness: a body tube at 0.2 with the
// spiral-wound tube, repeated.
TEST(MaterialBinding, UnfinishedBindsTheClassDefault)
{
    BodyTube tube;
    decorate(tube, Decal::EdgeMode::STICKER);
    const Material3D material = Material3DFactory::createFrom(tube);

    const MaterialBinding binding = bindingOf(tube, RenderMode::UNFINISHED);

    // The probe's "default BodyTube": linear (212, 185, 145), shine 0.3f. The channels go through
    // pow, whose last bit is the math library's: compared with this platform's conversion (the
    // probe's bits 3f288b41, 3ef86594 and 3e90f8e1 are pinned within 1 ulp by
    // figure3d_material_model_probe_tests.cpp).
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(212.0F / 255.0F), binding.objectColor.x);
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(185.0F / 255.0F), binding.objectColor.y);
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(145.0F / 255.0F), binding.objectColor.z);
    EXPECT_EQ(Vector3f(0.3F), binding.materialSpecular);
    EXPECT_EQ(0.3F, binding.shine);
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED, binding.renderStyle);
    EXPECT_FALSE(binding.textureOpacityAffectsAlpha);
    EXPECT_EQ(0.2F, binding.opacity);
    EXPECT_EQ(TextureTransform().transformMatrix(), binding.textureTransform);
    EXPECT_EQ((std::optional{MaterialBinding::Texture{
                  .source = TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                          .name = "/datafiles/textures/spiral-wound-alpha.png"},
                  .wrap   = TextureWrap::REPEAT}}),
              binding.texture);
    const GraphicsQualitySettings quality;
    EXPECT_EQ(quality.getRoughnessFrequency(material.getRoughnessAmount()), binding.roughnessScale);
    EXPECT_EQ(quality.getRoughnessStrength(material.getRoughnessAmount()),
              binding.roughnessStrength);
}

// The texture check reaches the class defaults of "3D Unfinished": a default whose image does not
// load is bound SOLID, without a texture.
TEST(MaterialBinding, AnUnfinishedDefaultWhoseImageDoesNotLoadIsSolid)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    const InMemoryPreferences preferences;
    const MaterialBinding     binding = MaterialBinding::compute(
        MaterialSubject::ofComponent(tube), Material3DFactory::createFrom(tube), config,
        preferences, [](const TextureSource&) { return false; });
    EXPECT_EQ(Material3D::RenderStyle::SOLID, binding.renderStyle);
    EXPECT_FALSE(binding.texture.has_value());
}

// The renderer's binds take the class defaults of "3D Unfinished" from its UnfinishedMaterialCache
// (Java's per-binder cache): the same values as a one-off compute(), the default made and its
// image checked once for all the objects of the class, however often they are bound.
TEST(MaterialBinding, UnfinishedBindsThroughTheCacheMakeEachDefaultOnce)
{
    const BodyTube first;
    BodyTube       second;
    decorate(second, Decal::EdgeMode::MIRROR);
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    const InMemoryPreferences preferences;

    int                     checks        = 0;
    UnfinishedMaterialCache cache         = countingCache(checks);
    const MaterialSubject   subject       = MaterialSubject::ofComponent(first);
    const Material3D        firstMaterial = Material3DFactory::createFrom(first);
    const MaterialBinding   firstBinding =
        MaterialBinding::compute(subject, firstMaterial, config, preferences, cache);
    EXPECT_EQ(MaterialBinding::compute(subject, firstMaterial, config, preferences), firstBinding);
    const Material3D secondMaterial = Material3DFactory::createFrom(second);
    EXPECT_EQ(MaterialBinding::compute(MaterialSubject::ofComponent(second), secondMaterial, config,
                                       preferences),
              MaterialBinding::compute(MaterialSubject::ofComponent(second), secondMaterial, config,
                                       preferences, cache));
    static_cast<void>(MaterialBinding::compute(subject, firstMaterial, config, preferences, cache));
    EXPECT_EQ(1, checks);
    EXPECT_EQ(1U, cache.size());
}

// "3D Figure": the class's default colour (the light theme's blue for a body tube) in linear
// space, the x-ray specular, SOLID without a texture, the x-ray flag and opacity for a body tube.
TEST(MaterialBinding, FigureBindsTheFigureColour)
{
    BodyTube tube;
    decorate(tube, Decal::EdgeMode::REPEAT);
    const Material3D material = Material3DFactory::createFrom(tube);

    const MaterialBinding binding = bindingOf(tube, RenderMode::XRAY);

    // Through pow: the probe's bits 3f5f11ec for the blue, within 1 ulp
    // (figure3d_material_model_probe_tests.cpp).
    EXPECT_EQ(Vector3f(0.0F, 0.0F, ColorSpace::srgbChannelToLinear(240.0F / 255.0F)),
              binding.objectColor);
    EXPECT_EQ(MaterialBinding::figureXraySpecular(binding.objectColor, material.getShine()),
              binding.materialSpecular);
    EXPECT_EQ(Material3D::RenderStyle::SOLID, binding.renderStyle);
    EXPECT_FALSE(binding.texture.has_value());
    EXPECT_TRUE(binding.xrayMode);
    EXPECT_EQ(0.1F, binding.opacity);
    // The transform is bound all the same, as Java's.
    EXPECT_EQ(material.getTextureTransform().transformMatrix(), binding.textureTransform);
}

// "3D Figure" draws a component's own figure colour; a nose cone is opaque, without the flag.
TEST(MaterialBinding, FigureBindsAComponentsOwnColour)
{
    NoseCone nose;
    nose.setColor(Color{255, 0, 0});

    const MaterialBinding binding = bindingOf(nose, RenderMode::XRAY);

    EXPECT_EQ(Vector3f(1.0F, 0.0F, 0.0F), binding.objectColor);
    EXPECT_FALSE(binding.xrayMode);
    EXPECT_EQ(1.0F, binding.opacity);
}

// OpenRocket bug 117: "3D Figure" reads a class's default colour each time it binds. Java keeps
// the first one it read for the process, so after "Save as default style" its "3D Figure" draws
// the old colour.
TEST(MaterialBinding, FigureReadsTheDefaultColourEachTime)
{
    const BodyTube         tube;
    const MaterialSubject  subject  = MaterialSubject::ofComponent(tube);
    const Material3D       material = Material3DFactory::createFrom(tube);
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    InMemoryPreferences preferences;
    const Vector3f      before =
        MaterialBinding::compute(subject, material, config, preferences).objectColor;

    preferences.setDefaultColor("BodyTube", Color{255, 255, 255});

    EXPECT_NE(before, MaterialBinding::compute(subject, material, config, preferences).objectColor);
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 1.0F),
              MaterialBinding::compute(subject, material, config, preferences).objectColor);
}

// OpenRocket bug 116: a motor in "3D Unfinished" keeps its own material (Java: its mount class's
// default, the spiral-wound tube in a body tube at 0.2).
TEST(MaterialBinding, AnUnfinishedMotorKeepsItsOwnMaterial)
{
    const BodyTube         mount;
    const Material3D       motor = Material3DFactory::createFrom(estesMotor());
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    const InMemoryPreferences preferences;

    const MaterialBinding binding =
        MaterialBinding::compute(MaterialSubject::ofMotor(mount), motor, config, preferences);

    EXPECT_EQ(motor.getColor(), binding.objectColor);
    EXPECT_EQ(Vector3f(0.0F), binding.materialSpecular);
    EXPECT_EQ(0.0F, binding.shine);
    EXPECT_EQ(1.0F, binding.opacity);
    EXPECT_EQ((std::optional{MaterialBinding::Texture{
                  .source = TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                          .name = "/datafiles/textures/motors/estes.jpg"},
                  .wrap   = TextureWrap::REPEAT}}),
              binding.texture);
}

// Bug 116 in "3D Figure": a motor in a body tube is opaque and without the x-ray flag (Java: at
// 0.1 with the flag), in its mount's figure colour.
TEST(MaterialBinding, AFigureMotorIsOpaqueInItsMountsColour)
{
    BodyTube mount;
    mount.setColor(Color{0, 255, 0});
    const Material3D       motor = Material3DFactory::createFrom(estesMotor());
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    const InMemoryPreferences preferences;

    const MaterialBinding binding =
        MaterialBinding::compute(MaterialSubject::ofMotor(mount), motor, config, preferences);

    EXPECT_EQ(Vector3f(0.0F, 1.0F, 0.0F), binding.objectColor);
    EXPECT_FALSE(binding.xrayMode);
    EXPECT_EQ(1.0F, binding.opacity);
    EXPECT_FALSE(binding.texture.has_value());
}

// Found while porting: Java fails with a NullPointerException binding an object of no component
// (the origin axes) in "3D Unfinished". QtRocket draws it with its own material, its specular
// (0, 0, 0) as Java's null fallback gives.
TEST(MaterialBinding, AnObjectOfNoComponentIsBoundInUnfinished)
{
    Material3D axis(Vector3f(1.0F, 0.3F, 0.3F));
    axis.setUnlit(true);
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::UNFINISHED);
    const InMemoryPreferences preferences;

    const MaterialBinding binding =
        MaterialBinding::compute(MaterialSubject{}, axis, config, preferences);

    EXPECT_TRUE(binding.unlit);
    EXPECT_EQ(axis.getColor(), binding.objectColor);
    EXPECT_EQ(Vector3f(0.0F), binding.materialSpecular);
    EXPECT_EQ(axis.getShine(), binding.shine);
    EXPECT_EQ(Material3D::RenderStyle::SOLID, binding.renderStyle);
    EXPECT_EQ(1.0F, binding.opacity);
    EXPECT_FALSE(binding.texture.has_value());
}

// An object of no component is yellow in "3D Figure" (getFigureXrayBaseColor(null)), as Java's.
TEST(MaterialBinding, AnObjectOfNoComponentIsYellowInFigure)
{
    RenderingConfiguration config;
    config.getDisplay().setMode(RenderMode::XRAY);
    const InMemoryPreferences preferences;
    const MaterialBinding     binding =
        MaterialBinding::compute(MaterialSubject{}, Material3D(), config, preferences);
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 0.0F), binding.objectColor);
    EXPECT_FALSE(MaterialBinding::figureSourceColor(MaterialSubject{}, preferences).has_value());
}

// Without the inside surfaces the shader hides them, in every mode.
TEST(MaterialBinding, HiddenInternalSurfaces)
{
    const BodyTube         tube;
    RenderingConfiguration config;
    config.getDisplay().setRenderInternalSurfaces(false);
    const InMemoryPreferences preferences;
    EXPECT_TRUE(MaterialBinding::compute(MaterialSubject::ofComponent(tube),
                                         Material3DFactory::createFrom(tube), config, preferences)
                    .hideInnerSurfaces);
}

// A material made TEXTURED by hand without an image binds no texture (Java: no GL texture).
TEST(MaterialBinding, ATexturedMaterialWithoutAnImageBindsNoTexture)
{
    Material3D material;
    material.setRenderStyle(Material3D::RenderStyle::TEXTURED);
    const RenderingConfiguration config;
    const InMemoryPreferences    preferences;
    const MaterialBinding        binding = MaterialBinding::compute(
        MaterialSubject::ofComponent(BodyTube()), material, config, preferences);
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED, binding.renderStyle);
    EXPECT_FALSE(binding.texture.has_value());
}

// The roughness scale and strength are the quality's for the object's own roughness: a regular
// finish at HIGH 300 and 1.2 times its amount (35.735737 and 0.14294295, as the materials pins
// hold them), and at LOW the soft curve.
TEST(MaterialBinding, RoughnessFollowsTheQuality)
{
    const BodyTube            tube;
    const Material3D          material = Material3DFactory::createFrom(tube);
    RenderingConfiguration    config;
    const InMemoryPreferences preferences;
    const MaterialSubject     subject = MaterialSubject::ofComponent(tube);

    const MaterialBinding high = MaterialBinding::compute(subject, material, config, preferences);
    EXPECT_EQ(300.0F * material.getRoughnessAmount(), high.roughnessScale);
    EXPECT_EQ(1.2F * material.getRoughnessAmount(), high.roughnessStrength);
    EXPECT_NEAR(35.735737F, high.roughnessScale, 1.0e-5F);
    EXPECT_NEAR(0.14294295F, high.roughnessStrength, 1.0e-7F);

    config.getQuality().setQuality(RenderQuality::LOW);
    const MaterialBinding low = MaterialBinding::compute(subject, material, config, preferences);
    EXPECT_EQ(config.getQuality().getRoughnessFrequency(material.getRoughnessAmount()),
              low.roughnessScale);
    EXPECT_EQ(config.getQuality().getRoughnessStrength(material.getRoughnessAmount()),
              low.roughnessStrength);
}

// The frame's roughness bump: wanted, above LOW and not reduced during an interaction.
TEST(MaterialBinding, RoughnessBumpOfTheFrame)
{
    GraphicsQualitySettings quality;
    EXPECT_TRUE(MaterialBinding::roughnessBumpEnabled(quality, false));
    EXPECT_FALSE(MaterialBinding::roughnessBumpEnabled(quality, true));
    quality.setQuality(RenderQuality::LOW);
    EXPECT_FALSE(MaterialBinding::roughnessBumpEnabled(quality, false));
    quality.setQuality(RenderQuality::MEDIUM);
    quality.setRoughnessBumpEnabled(false);
    EXPECT_FALSE(MaterialBinding::roughnessBumpEnabled(quality, false));
}

// A fin set's unfinished balsa is transformed with the half turn of a texture not scaled from the
// top.
TEST(MaterialBinding, AnUnfinishedFinSetsTextureIsTurned)
{
    const TrapezoidFinSet fins;
    const MaterialBinding binding = bindingOf(fins, RenderMode::UNFINISHED);
    EXPECT_EQ(Material3DFactory::createDefaultFrom(fins).getTextureTransform().transformMatrix(),
              binding.textureTransform);
    EXPECT_FALSE(Material3DFactory::createDefaultFrom(fins).getTextureTransform().isScaleFromTop());
    EXPECT_EQ((std::optional{MaterialBinding::Texture{
                  .source = TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                          .name = "/datafiles/textures/balsa.jpg"},
                  .wrap   = TextureWrap::REPEAT}}),
              binding.texture);
}

}  // namespace
}  // namespace QtRocket
