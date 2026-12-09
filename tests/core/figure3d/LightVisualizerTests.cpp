#include "QtRocket/figure3d/LightVisualizer.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"

// LightVisualizer: OpenRocket's LightVisualizer, the scene objects that show a light (a
// directional light's sun, ray, glyph and spokes; a point light's sphere), made and placed again.
// The values Java gives on a real scene are pinned by figure3d_light_visualizer_probe_tests.cpp;
// here the rules the class comment states.

namespace QtRocket
{
namespace
{

using Parts = std::vector<SceneObject>;

/// The design view's light.
[[nodiscard]] Light designLight() noexcept
{
    return LightModel::designViewLight();
}

/// Pointers to @p parts, as the scene hands them to updateVisualsForLight().
[[nodiscard]] std::vector<SceneObject*> pointersTo(Parts& parts)
{
    std::vector<SceneObject*> pointers;
    for (SceneObject& part : parts)
    {
        pointers.push_back(&part);
    }
    return pointers;
}

/// Where @p model puts the origin (its translation).
[[nodiscard]] Vector3f originOf(const Matrix4f& model)
{
    Vector3f origin;
    model.transformPosition(origin);
    return origin;
}

/// How @p model turns +x (a tube's axis), normalized.
[[nodiscard]] Vector3f axisOf(const Matrix4f& model)
{
    Vector3f axis(1.0F, 0.0F, 0.0F);
    model.transformDirection(axis);
    return axis.normalize();
}

/// Whether @p actual and @p expected are within @p tolerance on each axis.
[[nodiscard]] ::testing::AssertionResult nearPoint(const Vector3f& actual, const Vector3f& expected,
                                                   float tolerance = 1.0e-5F)
{
    if (std::abs(actual.x - expected.x) <= tolerance &&
        std::abs(actual.y - expected.y) <= tolerance &&
        std::abs(actual.z - expected.z) <= tolerance)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << std::format("({}, {}, {}) is not ({}, {}, {})", actual.x, actual.y, actual.z,
                          expected.x, expected.y, expected.z);
}

/// A visualizer material: @p srgb, unlit, opaque.
[[nodiscard]] Material3D visualizerMaterial(const Vector3f& srgb)
{
    Material3D material(srgb);
    material.setUnlit(true);
    material.setOpacity(1.0F);
    return material;
}

/// The kinds, flags and materials of @p parts against a directional light's of @p color: the
/// differences, none when they agree.
[[nodiscard]] std::vector<std::string> directionalPartProblems(const Parts&    parts,
                                                               const Vector3f& color)
{
    std::vector<std::string> problems;
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        const SceneObject& part = parts[i];
        const bool ownColour    = i == LightVisualizer::kSunPart || i == LightVisualizer::kRayPart;
        const Material3D expected =
            visualizerMaterial(ownColour ? color : LightVisualizer::kOutlineColor);
        if (part.getKind() != SceneObjectKind::LIGHT_VISUALIZER || part.isRocketObject() ||
            part.isOriginAxis() || !part.isRenderOnTop() ||
            part.isSelectable() != (i == LightVisualizer::kSunPart) ||
            part.getMaterial() != expected)
        {
            problems.push_back(std::format("part {}", i));
        }
    }
    return problems;
}

/// Whether the eight spokes of @p parts share one mesh.
[[nodiscard]] ::testing::AssertionResult spokesShareOneMesh(const Parts& parts)
{
    for (std::size_t i = LightVisualizer::kFirstSpokePart; i < parts.size(); ++i)
    {
        if (parts[i].getMeshKey() != parts[LightVisualizer::kFirstSpokePart].getMeshKey())
        {
            return ::testing::AssertionFailure() << "spoke " << i << " has a mesh of its own";
        }
    }
    return ::testing::AssertionSuccess();
}

/// Expects the sun, its outline and the glyph's core of @p parts at @p sun.
void expectSpheresAtTheSun(const Parts& parts, const Vector3f& sun)
{
    for (const std::size_t part : {LightVisualizer::kSunOutlinePart, LightVisualizer::kSunPart,
                                   LightVisualizer::kGlyphCorePart})
    {
        EXPECT_EQ(originOf(parts[part].getModelMatrix()), sun) << part;
    }
}

/// Expects the two rays of @p parts centred between @p anchor and @p sun, along the line between.
void expectRaysBetween(const Parts& parts, const Vector3f& anchor, const Vector3f& sun)
{
    Vector3f middle = anchor;
    middle.add(sun).mul(0.5F);
    Vector3f along = sun;
    along.sub(anchor).normalize();
    for (const std::size_t ray : {LightVisualizer::kRayOutlinePart, LightVisualizer::kRayPart})
    {
        EXPECT_TRUE(nearPoint(originOf(parts[ray].getModelMatrix()), middle)) << ray;
        EXPECT_TRUE(nearPoint(axisOf(parts[ray].getModelMatrix()), along)) << ray;
    }
}

/// Expects the spokes of @p parts around @p sun in the plane facing @p eye, each along its own
/// direction, centred core + gap + half a spoke from the sun, the first along the plane's first
/// basis vector (the normal x (0, 1, 0)).
void expectSpokesFacing(const Parts& parts, const Vector3f& sun, const Vector3f& eye)
{
    Vector3f facing = eye;
    facing.sub(sun).normalize();
    const float baseDistance =
        (LightVisualizer::kSunGlyphCoreRadius + LightVisualizer::kSunSpokeGap) +
        (LightVisualizer::kSunSpokeLength * 0.5F);
    for (std::size_t i = LightVisualizer::kFirstSpokePart; i < parts.size(); ++i)
    {
        Vector3f out = originOf(parts[i].getModelMatrix());
        out.sub(sun);
        EXPECT_NEAR(out.length(), baseDistance, 1.0e-5F) << i;
        EXPECT_NEAR(out.dot(facing), 0.0F, 1.0e-5F) << i;
        EXPECT_TRUE(nearPoint(axisOf(parts[i].getModelMatrix()), out.normalize())) << i;
    }
    Vector3f firstBasis = facing;
    firstBasis.cross(0.0F, 1.0F, 0.0F).normalize();
    EXPECT_TRUE(
        nearPoint(axisOf(parts[LightVisualizer::kFirstSpokePart].getModelMatrix()), firstBasis));
}

// lightAnchorOf(): the middle of the rocket's box in world units, turned with the rocket; the
// origin for an empty box.
TEST(LightVisualizer, TheAnchorIsTheMiddleOfTheRocketsBounds)
{
    const RocketRotation unturned;
    EXPECT_EQ(LightVisualizer::lightAnchorOf(BoundingBox{}, unturned), Vector3f(0.0F, 0.0F, 0.0F));
    const BoundingBox box(Coordinate(0.0, -0.05, -0.1), Coordinate(0.5, 0.05, 0.3));
    // (float) ((min + max) * 0.5 * 20.0) per axis.
    EXPECT_EQ(LightVisualizer::lightAnchorOf(box, unturned), Vector3f(5.0F, 0.0F, 2.0F));
}

// A directional light: 13 parts in Java's order, only the sun selectable, every part on top and
// unlit, the sun and the ray in the light's colour, the rest dark; the meshes of the class
// comment, one spoke mesh for the eight spokes.
TEST(LightVisualizer, ADirectionalLightHasASunARayAndSpokes)
{
    const Light    light = designLight();
    const Vector3f anchor(5.0F, 0.0F, 0.0F);
    const Vector3f eye(5.0F, 0.0F, 50.0F);
    const Parts    parts = LightVisualizer::createVisualsForLight(light, anchor, eye);
    ASSERT_EQ(parts.size(), LightVisualizer::kDirectionalParts);
    EXPECT_EQ(directionalPartProblems(parts, light.getColor()), std::vector<std::string>{});

    using LV       = LightVisualizer;
    const int high = RenderingConstants::kHighSegmentCount;
    const int low  = RenderingConstants::kLowSegmentCount;
    EXPECT_EQ(*parts[LV::kSunOutlinePart].getMesh(),
              SphereGenerator::create(LV::kSunOutlineRadius, high, high));
    EXPECT_EQ(*parts[LV::kSunPart].getMesh(), SphereGenerator::create(LV::kSunRadius, high, high));
    EXPECT_EQ(*parts[LV::kGlyphCorePart].getMesh(),
              SphereGenerator::create(LV::kSunGlyphCoreRadius, low, low));
    EXPECT_EQ(*parts[LV::kRayOutlinePart].getMesh(),
              TubeGenerator::create(LV::kRayOutlineRadius, LV::kRayOutlineRadius, 0.0F,
                                    LV::kSunDistance, low, true));
    EXPECT_EQ(
        *parts[LV::kRayPart].getMesh(),
        TubeGenerator::create(LV::kRayRadius, LV::kRayRadius, 0.0F, LV::kSunDistance, low, true));
    EXPECT_EQ(*parts[LV::kFirstSpokePart].getMesh(),
              TubeGenerator::create(LV::kSunSpokeRadius, LV::kSunSpokeRadius, 0.0F,
                                    LV::kSunSpokeLength, low, true));
    EXPECT_TRUE(spokesShareOneMesh(parts));
}

// Where the parts go: the sun kSunDistance from the anchor against the light, the ray along the
// line between them, centred; the spokes around the sun in the plane facing the eye, each
// along its own direction and centred core + gap + half a spoke from the sun.
TEST(LightVisualizer, TheSunSitsAgainstTheLightAndTheSpokesFaceTheEye)
{
    const Light    light = designLight();
    const Vector3f anchor(5.0F, 1.0F, -2.0F);
    const Vector3f eye(5.0F, 0.0F, 50.0F);
    const Parts    parts = LightVisualizer::createVisualsForLight(light, anchor, eye);
    ASSERT_EQ(parts.size(), LightVisualizer::kDirectionalParts);

    // Vector3f(direction).negate().mul(10).add(anchor): every operation exact but the sum's.
    Vector3f sun = light.getDirection();
    sun.negate().mul(LightVisualizer::kSunDistance).add(anchor);
    EXPECT_EQ(LightVisualizer::sunPositionOf(light.getDirection(), anchor), sun);
    expectSpheresAtTheSun(parts, sun);
    expectRaysBetween(parts, anchor, sun);
    expectSpokesFacing(parts, sun, eye);
}

// updateVisualsForLight(): the same objects (their ids) placed again for a turned light, a new
// anchor and a new eye, as a new visualizer of the same light places its parts.
TEST(LightVisualizer, UpdatingPlacesTheSameObjectsAsANewVisualizer)
{
    Light light = designLight();
    Parts parts = LightVisualizer::createVisualsForLight(light, Vector3f(5.0F, 0.0F, 0.0F),
                                                         Vector3f(5.0F, 0.0F, 50.0F));
    std::vector<Uuid> ids;
    for (const SceneObject& part : parts)
    {
        ids.push_back(part.getId());
    }
    light.setDirection(0.3F, -0.8F, 0.5F);
    const Vector3f anchor(2.0F, 0.5F, -1.0F);
    const Vector3f eye(-20.0F, 30.0F, 40.0F);
    LightVisualizer::updateVisualsForLight(light, pointersTo(parts), anchor, eye);

    const Parts fresh = LightVisualizer::createVisualsForLight(light, anchor, eye);
    ASSERT_EQ(parts.size(), fresh.size());
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        EXPECT_EQ(parts[i].getId(), ids[i]) << i;
        EXPECT_EQ(parts[i].getModelMatrix().data(), fresh[i].getModelMatrix().data()) << i;
    }
}

// Java's guards: no part, or a directional visualizer short of its 13 parts, is left alone.
TEST(LightVisualizer, AVisualizerShortOfItsPartsIsLeftAlone)
{
    Light       light    = designLight();
    Parts       parts    = LightVisualizer::createVisualsForLight(light, Vector3f(5.0F, 0.0F, 0.0F),
                                                                  Vector3f(5.0F, 0.0F, 50.0F));
    const Parts original = parts;
    light.setDirection(1.0F, 0.0F, 0.0F);
    std::vector<SceneObject*> some = pointersTo(parts);
    some.pop_back();
    LightVisualizer::updateVisualsForLight(light, some, Vector3f(), Vector3f());
    LightVisualizer::updateVisualsForLight(light, {}, Vector3f(), Vector3f());
    EXPECT_EQ(parts, original);
}

// A point light: its outline and its sphere (selectable) at its position, in its colour and the
// outline's; moved with the light.
TEST(LightVisualizer, APointLightHasASphereOverAnOutline)
{
    Light light = Light::point(Vector3f(1.0F, 2.0F, 3.0F), Vector3f(1.0F, 0.5F, 0.25F));
    Parts parts = LightVisualizer::createVisualsForLight(light, Vector3f(), Vector3f());
    ASSERT_EQ(parts.size(), LightVisualizer::kPointParts);
    const int high = RenderingConstants::kHighSegmentCount;
    EXPECT_EQ(*parts[0].getMesh(),
              SphereGenerator::create(LightVisualizer::kPointOutlineRadius, high, high));
    EXPECT_EQ(*parts[1].getMesh(),
              SphereGenerator::create(LightVisualizer::kPointRadius, high, high));
    EXPECT_FALSE(parts[0].isSelectable());
    EXPECT_TRUE(parts[1].isSelectable());
    EXPECT_EQ(parts[0].getMaterial(), visualizerMaterial(LightVisualizer::kOutlineColor));
    EXPECT_EQ(parts[1].getMaterial(), visualizerMaterial(light.getColor()));
    for (const SceneObject& part : parts)
    {
        EXPECT_TRUE(part.isRenderOnTop());
        EXPECT_EQ(originOf(part.getModelMatrix()), light.getPosition());
    }

    light.setPosition(-4.0F, 0.0F, 6.0F);
    LightVisualizer::updateVisualsForLight(light, pointersTo(parts), Vector3f(), Vector3f());
    for (const SceneObject& part : parts)
    {
        EXPECT_EQ(originOf(part.getModelMatrix()), light.getPosition());
    }
}

}  // namespace
}  // namespace QtRocket
