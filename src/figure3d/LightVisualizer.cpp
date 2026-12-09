#include "QtRocket/figure3d/LightVisualizer.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// updateSunSpokes()'s threshold of a plane normal or basis vector too short to use (1.0e-6f).
constexpr float kMinimumLengthSquared = 1.0e-6F;

/// createVisualizerAppearance(color, opacity): @p srgbColor, unlit, at @p opacity.
[[nodiscard]] Material3D visualizerMaterial(const Vector3f& srgbColor, float opacity = 1.0F)
{
    Material3D material(srgbColor);
    material.setUnlit(true);
    material.setOpacity(opacity);
    return material;
}

/// A sphere of @p radius with @p segments sectors and stacks.
[[nodiscard]] std::shared_ptr<const Mesh> sphereOf(float radius, int segments)
{
    return std::make_shared<const Mesh>(SphereGenerator::create(radius, segments, segments));
}

/// TubeGenerator.create(radius, radius, 0, length, LOW_SEGMENT_COUNT, true): a filled cylinder.
[[nodiscard]] std::shared_ptr<const Mesh> rodOf(float radius, float length)
{
    return std::make_shared<const Mesh>(TubeGenerator::create(
        radius, radius, 0.0F, length, RenderingConstants::kLowSegmentCount, true));
}

/// configureVisualizerObject(): the part of @p mesh at @p position in @p material, @p selectable,
/// on top (SceneObject::lightVisualizer()).
[[nodiscard]] SceneObject partOf(std::shared_ptr<const Mesh> mesh, const Vector3f& position,
                                 const Material3D& material, bool selectable)
{
    return SceneObject::lightVisualizer(std::move(mesh), position, material, selectable);
}

/// updateRayTransform(ray, anchorPosition, sunPosition).
void placeRay(SceneObject& ray, const Vector3f& anchorPosition, const Vector3f& sunPosition)
{
    Vector3f targetDirection = sunPosition;
    targetDirection.sub(anchorPosition).normalize();
    Vector3f rayCenter = anchorPosition;
    rayCenter.add(sunPosition).mul(0.5F);
    LightVisualizer::placeSegment(ray.getModelMatrix(), rayCenter, targetDirection);
}

/// updateSunSpokes(sunSpokes, sunPosition, camera).
void placeSpokes(std::span<SceneObject* const> spokes, const Vector3f& sunPosition,
                 const Vector3f& cameraPosition)
{
    Vector3f planeNormal = cameraPosition;
    planeNormal.sub(sunPosition);
    if (planeNormal.lengthSquared() < kMinimumLengthSquared)
    {
        planeNormal.set(0.0F, 0.0F, 1.0F);
    }
    else
    {
        planeNormal.normalize();
    }
    Vector3f basisU = planeNormal;
    basisU.cross(0.0F, 1.0F, 0.0F);
    if (basisU.lengthSquared() < kMinimumLengthSquared)
    {
        basisU.set(planeNormal).cross(1.0F, 0.0F, 0.0F);
    }
    basisU.normalize();
    Vector3f basisV = planeNormal;
    basisV.cross(basisU).normalize();

    // SUN_GLYPH_CORE_RADIUS + SUN_SPOKE_GAP + SUN_SPOKE_LENGTH * 0.5f, in float.
    const float baseDistance =
        (LightVisualizer::kSunGlyphCoreRadius + LightVisualizer::kSunSpokeGap) +
        (LightVisualizer::kSunSpokeLength * 0.5F);
    const auto count = static_cast<double>(spokes.size());
    for (std::size_t i = 0; i < spokes.size(); ++i)
    {
        // (float) (Math.PI * 2.0 * i / sunSpokes.size()), then Math.cos() and Math.sin() of the
        // float widened to double, each rounded to float.
        const auto angle =
            static_cast<float>(std::numbers::pi * 2.0 * static_cast<double>(i) / count);
        const auto cosine         = static_cast<float>(std::cos(static_cast<double>(angle)));
        const auto sine           = static_cast<float>(std::sin(static_cast<double>(angle)));
        Vector3f   spokeDirection = basisU;
        Vector3f   alongV         = basisV;
        spokeDirection.mul(cosine).add(alongV.mul(sine)).normalize();
        Vector3f spokeCenter = sunPosition;
        spokeCenter.fma(baseDistance, spokeDirection);
        LightVisualizer::placeSegment(spokes[i]->getModelMatrix(), spokeCenter, spokeDirection);
    }
}

/// The parts of a directional light's visualizer placed (updateVisualsForLight()'s directional
/// half, in its order: the spokes, the spheres, the rays).
void placeDirectional(const Light& light, std::span<SceneObject* const> visuals,
                      const Vector3f& lightAnchor, const Vector3f& cameraPosition)
{
    const Vector3f sunPosition = LightVisualizer::sunPositionOf(light.getDirection(), lightAnchor);
    placeSpokes(visuals.subspan(LightVisualizer::kFirstSpokePart,
                                static_cast<std::size_t>(LightVisualizer::kSunSpokeCount)),
                sunPosition, cameraPosition);
    visuals[LightVisualizer::kSunOutlinePart]->setPosition(sunPosition);
    visuals[LightVisualizer::kSunPart]->setPosition(sunPosition);
    visuals[LightVisualizer::kGlyphCorePart]->setPosition(sunPosition);
    placeRay(*visuals[LightVisualizer::kRayPart], lightAnchor, sunPosition);
    placeRay(*visuals[LightVisualizer::kRayOutlinePart], lightAnchor, sunPosition);
}

/// addPointLightVisuals(): the outline, then the sphere, at the light's position.
[[nodiscard]] std::vector<SceneObject> pointLightVisuals(const Light&      light,
                                                         const Material3D& visual,
                                                         const Material3D& outline)
{
    std::vector<SceneObject> visuals;
    visuals.push_back(partOf(
        sphereOf(LightVisualizer::kPointOutlineRadius, RenderingConstants::kHighSegmentCount),
        light.getPosition(), outline, false));
    visuals.push_back(
        partOf(sphereOf(LightVisualizer::kPointRadius, RenderingConstants::kHighSegmentCount),
               light.getPosition(), visual, true));
    return visuals;
}

/// addDirectionalLightVisuals(): the sun's outline, the ray's outline, the ray, the sun, the
/// glyph's core and the spokes, placed.
[[nodiscard]] std::vector<SceneObject> directionalLightVisuals(const Light&      light,
                                                               const Material3D& visual,
                                                               const Material3D& outline,
                                                               const Vector3f&   lightAnchor,
                                                               const Vector3f&   cameraPosition)
{
    const Material3D ray       = visualizerMaterial(light.getColor(), 1.0F);
    const Vector3f sunPosition = LightVisualizer::sunPositionOf(light.getDirection(), lightAnchor);
    const Vector3f origin(0.0F, 0.0F, 0.0F);

    std::vector<SceneObject> visuals;
    visuals.push_back(
        partOf(sphereOf(LightVisualizer::kSunOutlineRadius, RenderingConstants::kHighSegmentCount),
               sunPosition, outline, false));
    // addRay(): each at the origin, then placed between the anchor and the sun.
    visuals.push_back(
        partOf(rodOf(LightVisualizer::kRayOutlineRadius, LightVisualizer::kSunDistance), origin,
               outline, false));
    visuals.push_back(partOf(rodOf(LightVisualizer::kRayRadius, LightVisualizer::kSunDistance),
                             origin, ray, false));
    placeRay(visuals[LightVisualizer::kRayOutlinePart], lightAnchor, sunPosition);
    placeRay(visuals[LightVisualizer::kRayPart], lightAnchor, sunPosition);
    visuals.push_back(
        partOf(sphereOf(LightVisualizer::kSunRadius, RenderingConstants::kHighSegmentCount),
               sunPosition, visual, true));
    visuals.push_back(
        partOf(sphereOf(LightVisualizer::kSunGlyphCoreRadius, RenderingConstants::kLowSegmentCount),
               sunPosition, outline, false));

    // addSunSpokes(): one mesh for every spoke, each at the origin; then updateSunSpokes().
    const std::shared_ptr<const Mesh> spoke =
        rodOf(LightVisualizer::kSunSpokeRadius, LightVisualizer::kSunSpokeLength);
    for (int i = 0; i < LightVisualizer::kSunSpokeCount; ++i)
    {
        visuals.push_back(partOf(spoke, origin, outline, false));
    }
    std::vector<SceneObject*> spokes;
    for (std::size_t i = LightVisualizer::kFirstSpokePart; i < visuals.size(); ++i)
    {
        spokes.push_back(&visuals[i]);
    }
    placeSpokes(spokes, sunPosition, cameraPosition);
    return visuals;
}

}  // namespace

Vector3f LightVisualizer::lightAnchorOf(const BoundingBox&    rocketBounds,
                                        const RocketRotation& rotation) noexcept
{
    if (rocketBounds.isEmpty())
    {
        return {};
    }
    // (float) ((bounds.min.getX() + bounds.max.getX()) * 0.5 * RenderingConstants.WORLD_SCALE).
    const auto middle = [](double minimum, double maximum) {
        return static_cast<float>((minimum + maximum) * 0.5 *
                                  static_cast<double>(RenderingConstants::kWorldScale));
    };
    const Vector3f localCenter(middle(rocketBounds.min().x, rocketBounds.max().x),
                               middle(rocketBounds.min().y, rocketBounds.max().y),
                               middle(rocketBounds.min().z, rocketBounds.max().z));
    Vector3f       anchor;
    rotation.transformRocketPoint(localCenter, anchor);
    return anchor;
}

std::vector<SceneObject> LightVisualizer::createVisualsForLight(const Light&    light,
                                                                const Vector3f& lightAnchor,
                                                                const Vector3f& cameraPosition)
{
    const Material3D visual  = visualizerMaterial(light.getColor(), 1.0F);
    const Material3D outline = visualizerMaterial(kOutlineColor);
    if (light.getType() == LightType::POINT)
    {
        return pointLightVisuals(light, visual, outline);
    }
    return directionalLightVisuals(light, visual, outline, lightAnchor, cameraPosition);
}

void LightVisualizer::updateVisualsForLight(const Light&                  light,
                                            std::span<SceneObject* const> visuals,
                                            const Vector3f&               lightAnchor,
                                            const Vector3f&               cameraPosition)
{
    if (visuals.empty())
    {
        return;
    }
    if (light.getType() == LightType::POINT)
    {
        if (visuals.size() < kPointParts)
        {
            return;
        }
        visuals[0]->setPosition(light.getPosition());
        visuals[1]->setPosition(light.getPosition());
        return;
    }
    if (visuals.size() < kDirectionalParts)
    {
        return;
    }
    placeDirectional(light, visuals, lightAnchor, cameraPosition);
}

Vector3f LightVisualizer::sunPositionOf(const Vector3f& direction,
                                        const Vector3f& lightAnchor) noexcept
{
    Vector3f sun = direction;
    sun.negate().mul(kSunDistance).add(lightAnchor);
    return sun;
}

void LightVisualizer::placeSegment(Matrix4f& modelMatrix, const Vector3f& center,
                                   const Vector3f& direction) noexcept
{
    // The tube lies along +x; rotationTowards() turns +z: first +x onto +z.
    Matrix4f correction;
    correction.rotateY(static_cast<float>(MathUtil::javaToRadians(-90.0)));
    Matrix4f finalRotation;
    finalRotation.rotationTowards(direction, Vector3f(0.0F, 1.0F, 0.0F));
    finalRotation.mul(correction);
    // First translate to the centre, then rotate: the tube turns about its centre.
    modelMatrix.identity().translate(center).mul(finalRotation);
}

}  // namespace QtRocket
