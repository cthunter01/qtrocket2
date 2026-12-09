#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

class BoundingBox;
class RocketRotation;

/// The scene objects that show a light of the 3D view (OpenRocket's
/// figure3d/scene/graph/LightVisualizer; Milestone 6 run 4, O2), while "Show light visualizers"
/// is on (View settings' Advanced tab): for a directional light, a "sun" kSunDistance world units
/// from the rocket's middle against the light's direction, with a dark outline, a dark glyph of a
/// core and kSunSpokeCount spokes facing the camera, and a ray back to the rocket's middle (two
/// concentric tubes, the outline's and the light's); for a point light, a sphere at the light's
/// position over a dark outline. Every part is unlit, drawn on top (FramePlan's ON_TOP_* passes,
/// without the depth test, in the parts' order: the outlines under the sun and the ray), belongs
/// to no component (SceneObject::lightVisualizer()); only the sun (a point light's sphere) can be
/// picked. In "3D Figure" they are yellow, as every object of no component (MaterialBinding.h):
/// OpenRocket's behaviour, kept.
///
/// The parts, in Java's order (createVisualsForLight()): a directional light's kDirectionalParts:
/// the sun's outline (a sphere of kSunOutlineRadius, kHighSegmentCount sectors and stacks), the
/// ray's outline (a filled tube of kRayOutlineRadius and kSunDistance long, kLowSegmentCount
/// segments), the ray (kRayRadius), the sun (kSunRadius, HIGH, the light's colour), the glyph's
/// core (kSunGlyphCoreRadius, LOW) and the spokes (one shared filled tube of kSunSpokeRadius and
/// kSunSpokeLength, LOW); a point light's kPointParts: the outline (kPointOutlineRadius, HIGH) and
/// the sphere (kPointRadius, HIGH). The light's own parts are the light's colour (sRGB, so a white
/// light's are white), the outlines', the glyph's and the spokes' kOutlineColor; each part has its
/// own material (Java shares two Appearance3D objects among them; nothing changes them).
///
/// Where the parts go (updateVisualsForLight(), placeDirectional()): the sun at the light anchor
/// minus kSunDistance times the light's direction; the ray centred between the anchor and the sun,
/// along the line between them (its tube, made along +x and centred, turned onto +z first, then
/// rotationTowards() the direction with the up (0, 1, 0): updateSegmentTransform()); the spokes in
/// the plane through the sun facing the camera's eye, at angles 2 pi i / kSunSpokeCount from the
/// plane's first basis vector (that normal crossed with +y, or with +x when that is too short),
/// centred kSunGlyphCoreRadius + kSunSpokeGap + kSunSpokeLength / 2 from the sun, each along its
/// own direction. The light anchor (lightAnchorOf(), Java's getLightAnchor()) is the middle of the
/// rocket's bounds in world units, moved by the rocket's drag rotation, or the origin for an empty
/// box. A point light's two parts sit at its position.
///
/// Java reads the anchor and the camera off its Scene; here the scene's owner
/// (Scene3DOrchestrator, which makes the parts once when a light gains its visualizer, moves the
/// same objects when LightModel::visualizerMoved() says so, and removes them when the light loses
/// it) passes them. Every value as Java computes it: JOML's float arithmetic through Vector3f and
/// Matrix4f, the anchor's middle in double, the spokes' angles in double and their cosines and
/// sines rounded to float.
///
/// Qt-free and GL-free; the renderer uploads the meshes at their first draw.
class LightVisualizer
{
public:
    /// The outlines' colour, OUTLINE_COLOR (sRGB).
    static constexpr Vector3f kOutlineColor{0.08F, 0.08F, 0.08F};
    /// POINT_RADIUS and POINT_OUTLINE_RADIUS.
    static constexpr float kPointRadius        = 0.4F;
    static constexpr float kPointOutlineRadius = 0.46F;
    /// SUN_RADIUS, SUN_OUTLINE_RADIUS and SUN_GLYPH_CORE_RADIUS.
    static constexpr float kSunRadius          = 0.5F;
    static constexpr float kSunOutlineRadius   = 0.535F;
    static constexpr float kSunGlyphCoreRadius = 0.09F;
    /// SUN_SPOKE_COUNT, SUN_SPOKE_RADIUS, SUN_SPOKE_LENGTH and SUN_SPOKE_GAP.
    static constexpr int   kSunSpokeCount  = 8;
    static constexpr float kSunSpokeRadius = 0.012F;
    static constexpr float kSunSpokeLength = 0.09F;
    static constexpr float kSunSpokeGap    = 0.085F;
    /// RAY_RADIUS and RAY_OUTLINE_RADIUS.
    static constexpr float kRayRadius        = 0.012F;
    static constexpr float kRayOutlineRadius = 0.021F;
    /// SUN_DISTANCE: how far from the rocket's middle the sun sits (world units).
    static constexpr float kSunDistance = 10.0F;
    /// How many parts a directional light's visualizer has (3 + 2 + kSunSpokeCount), and a point
    /// light's.
    static constexpr std::size_t kDirectionalParts = 13;
    static constexpr std::size_t kPointParts       = 2;

    /// The parts' indices of a directional light's visualizer (the order of
    /// createVisualsForLight()).
    static constexpr std::size_t kSunOutlinePart = 0;
    static constexpr std::size_t kRayOutlinePart = 1;
    static constexpr std::size_t kRayPart        = 2;
    static constexpr std::size_t kSunPart        = 3;
    static constexpr std::size_t kGlyphCorePart  = 4;
    static constexpr std::size_t kFirstSpokePart = 5;

    LightVisualizer() = delete;

    /// getLightAnchor(scene): the middle of @p rocketBounds (Rocket::getBoundingBox()) in world
    /// units, (float) ((min + max) * 0.5 * RenderingConstants::kWorldScale) per axis in double,
    /// moved by @p rotation (RocketRotation::transformRocketPoint()); the origin when the box is
    /// empty.
    [[nodiscard]] static Vector3f lightAnchorOf(const BoundingBox&    rocketBounds,
                                                const RocketRotation& rotation) noexcept;

    /// createVisualsForLight(light, scene): the parts of @p light's visualizer (the class comment),
    /// a directional light's placed from @p lightAnchor (lightAnchorOf()) and the camera's eye
    /// @p cameraPosition (Camera::getPosition()); new objects, each of its own id.
    [[nodiscard]] static std::vector<SceneObject> createVisualsForLight(
        const Light& light, const Vector3f& lightAnchor, const Vector3f& cameraPosition);

    /// updateVisualsForLight(light, visuals, scene): the parts @p visuals of @p light's visualizer
    /// (createVisualsForLight()'s objects, in its order) placed again from @p light, @p lightAnchor
    /// and @p cameraPosition; their ids, meshes and materials stay. Nothing for no part, or for a
    /// directional light's visualizer of fewer than kDirectionalParts parts (Java's guards); a
    /// point light's first two parts moved to its position.
    static void updateVisualsForLight(const Light& light, std::span<SceneObject* const> visuals,
                                      const Vector3f& lightAnchor, const Vector3f& cameraPosition);

    /// The sun's position of a directional light along @p direction from @p lightAnchor:
    /// Vector3f(direction).negate().mul(kSunDistance).add(lightAnchor).
    [[nodiscard]] static Vector3f sunPositionOf(const Vector3f& direction,
                                                const Vector3f& lightAnchor) noexcept;

    /// updateSegmentTransform(segment, center, direction): @p modelMatrix made the transform of a
    /// tube along +x centred on the origin onto the segment centred at @p center along
    /// @p direction: identity().translate(center).mul(Matrix4f().rotationTowards(direction,
    /// (0, 1, 0)).mul(Matrix4f().rotateY((float) toRadians(-90)))).
    static void placeSegment(Matrix4f& modelMatrix, const Vector3f& center,
                             const Vector3f& direction) noexcept;
};

}  // namespace QtRocket
