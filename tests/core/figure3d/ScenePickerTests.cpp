#include "QtRocket/figure3d/ScenePicker.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

// ScenePicker: a click's pick in the 3D view (processClickInput()'s ray through the framebuffer,
// the nearest selectable object, the component it selects) and the prefilter of the figure3d-scene
// probe (ScenePinsProbe.worldBoxes() and candidates()), which must pick what every object picks.

namespace QtRocket
{
namespace
{

constexpr Uuid kBody{0, 1};
constexpr Uuid kInner{0, 2};
constexpr Uuid kFin{0, 3};
constexpr Uuid kMount{0, 4};

/// The window and framebuffer of the pins' runs.
constexpr int kWidth  = 800;
constexpr int kHeight = 400;

/// What a pick picked: the object's index and the component it selects (both nothing for no pick).
using Picked = std::pair<std::optional<std::size_t>, std::optional<Uuid>>;

/// pickedOf(@p pick).
[[nodiscard]] Picked pickedOf(const std::optional<ScenePicker::Pick>& pick)
{
    if (!pick.has_value())
    {
        return {};
    }
    return {pick->objectIndex, pick->componentId};
}

/// A vertex at @p position.
[[nodiscard]] MeshVertex vertexAt(float x, float y, float z) noexcept
{
    MeshVertex vertex;
    vertex.position = Vector3f(x, y, z);
    return vertex;
}

/// The cube [-0.5, 0.5]^3, twelve triangles.
[[nodiscard]] std::shared_ptr<const Mesh> cubeMesh()
{
    std::vector<MeshVertex> corners;
    for (const int corner : {0, 1, 2, 3, 4, 5, 6, 7})
    {
        corners.push_back(vertexAt((corner & 1) != 0 ? 0.5F : -0.5F,
                                   (corner & 2) != 0 ? 0.5F : -0.5F,
                                   (corner & 4) != 0 ? 0.5F : -0.5F));
    }
    std::vector<std::uint32_t> indices{
        0, 2, 1, 1, 2, 3,  // z -
        4, 5, 6, 5, 7, 6,  // z +
        0, 1, 4, 1, 5, 4,  // y -
        2, 6, 3, 3, 6, 7,  // y +
        0, 4, 2, 2, 4, 6,  // x -
        1, 3, 5, 3, 7, 5,  // x +
    };
    return std::make_shared<const Mesh>(std::move(corners), std::move(indices));
}

/// A model matrix: translated by @p at, turned about x by @p angleX, scaled by @p size (JOML's
/// chain, as the mesh builder's).
[[nodiscard]] Matrix4f placed(const Vector3f& at, float angleX, const Vector3f& size)
{
    Matrix4f model;
    model.translate(at).rotateX(angleX).scale(size.x, size.y, size.z);
    return model;
}

/// A component's part of the cube.
[[nodiscard]] SceneObject part(const Uuid& component, const Matrix4f& model)
{
    return SceneObject::componentPart(component, ComponentAppearanceRole::PRIMARY, cubeMesh(),
                                      model, Material3D{}, MaterialSubject{});
}

/// A rocket-like scene of hand-made objects: a body tube, an inner tube inside it (never seen), a
/// thin canted fin, the mount's motor sticking out of the aft end, an origin axis in front of
/// everything (not selectable), a light's sun (selectable, of no component) and an object of no
/// vertices.
[[nodiscard]] std::vector<SceneObject> handMadeScene()
{
    std::vector<SceneObject> objects;
    objects.push_back(part(kBody, placed({5.0F, 0.0F, 0.0F}, 0.0F, {10.0F, 1.0F, 1.0F})));
    objects.push_back(part(kInner, placed({5.0F, 0.0F, 0.0F}, 0.0F, {3.0F, 0.6F, 0.6F})));
    objects.push_back(part(kFin, placed({9.0F, 1.25F, 0.0F}, 0.3F, {2.0F, 1.5F, 0.05F})));
    objects.push_back(SceneObject::motorInstance(
        kMount, Test::motorA8(), cubeMesh(), placed({10.5F, 0.0F, 0.0F}, 0.0F, {1.5F, 0.4F, 0.4F}),
        Material3D{}, MaterialSubject{}));
    objects.push_back(SceneObject::originAxis(cubeMesh(), Material3D{}, true));
    objects.back().getModelMatrix().translate(3.0F, 0.0F, 2.0F);
    objects.push_back(
        SceneObject::lightVisualizer(cubeMesh(), Vector3f(12.0F, 3.0F, 0.0F), Material3D{}, true));
    objects.push_back(SceneObject::componentPart(kBody, ComponentAppearanceRole::SECONDARY,
                                                 std::make_shared<const Mesh>(), Matrix4f{},
                                                 Material3D{}, MaterialSubject{}));
    return objects;
}

/// The design view's camera (FOV 10 degrees, aspect 2) fitted to the scene at the yaw @p yaw and
/// the pitch @p pitch.
[[nodiscard]] Camera sceneCamera(float yaw, float pitch)
{
    Camera camera = Camera::builder()
                        .withFieldOfView(MathUtil::javaToRadians(10.0))
                        .withAspectRatio(2.0F)
                        .withClippingPlanes(0.1F, 100.0F)
                        .withFixedCenterOfInterest(false)
                        .build();
    camera.setAngleX(yaw);
    camera.setAngleY(pitch);
    camera.setCenterOfInterest(Vector3f(6.0F, 0.0F, 0.0F));
    camera.fitBounds(Vector3f(14.0F, 6.0F, 2.0F));
    camera.update();
    return camera;
}

/// What a sweep of rays found.
struct SweepCounts
{
    std::size_t rays{0};
    std::size_t hits{0};
    /// Rays whose prefilter left out a selectable object.
    std::size_t filtered{0};
    /// The selectable objects.
    std::size_t              selectable{0};
    std::vector<std::string> differences;
};

/// The pick of @p ray by @p picker against the raycaster over every object.
void compareRay(const ScenePicker& picker, const Raycaster& ray, SweepCounts& counts)
{
    const std::optional<ScenePicker::Pick> pick  = picker.pick(ray);
    const std::optional<Raycaster::Hit>    every = ray.intersect(picker.getObjects());
    ++counts.rays;
    if (pick.has_value())
    {
        ++counts.hits;
    }
    if (picker.candidates(ray).size() < counts.selectable)
    {
        ++counts.filtered;
    }
    const bool same = pick.has_value() == every.has_value() &&
                      (!pick.has_value() || (pick->objectIndex == every->objectIndex &&
                                             pick->distance == every->distance));
    if (!same)
    {
        counts.differences.push_back(std::format("ray {}: another pick", counts.rays));
    }
}

/// Every cell centre of the pins' grid of 40 x 20 cells of 20 pixels, and the points 2 pixels
/// around each, picked by the prefilter and by every object.
[[nodiscard]] SweepCounts sweep(const std::vector<SceneObject>& objects, const Camera& camera)
{
    const ViewportDimensions                    viewport(kWidth, kHeight, kWidth, kHeight);
    const ScenePicker                           picker(objects);
    SweepCounts                                 counts;
    constexpr std::array<std::array<int, 2>, 5> kOffsets{
        {{0, 0}, {-2, 0}, {2, 0}, {0, -2}, {0, 2}}};
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        if (picker.worldBounds(index).has_value())
        {
            ++counts.selectable;
        }
    }
    for (int row = 0; row < 20; ++row)
    {
        for (int column = 0; column < 40; ++column)
        {
            for (const auto& [dx, dy] : kOffsets)
            {
                compareRay(picker,
                           ScenePicker::rayAt(10 + (20 * column) + dx, 10 + (20 * row) + dy,
                                              viewport, camera),
                           counts);
            }
        }
    }
    // The centre of the window: in the side view, a ray parallel to two of the slabs.
    compareRay(picker, ScenePicker::rayAt(kWidth / 2, kHeight / 2, viewport, camera), counts);
    return counts;
}

/// Expects the prefilter to pick what every object picks through @p camera, with hits and misses,
/// though it leaves objects out of most rays.
void expectThePrefilterPicksWhatEveryObjectPicks(const std::vector<SceneObject>& objects,
                                                 const Camera&                   camera)
{
    const SweepCounts counts = sweep(objects, camera);
    EXPECT_EQ(counts.differences, std::vector<std::string>{});
    EXPECT_EQ(counts.selectable, 6U);
    EXPECT_EQ(counts.rays, 4001U);
    EXPECT_GT(counts.hits, 100U);
    EXPECT_LT(counts.hits, counts.rays);
    EXPECT_GT(counts.filtered, counts.rays / 2);
}

// The prefilter picks what every object picks (the same object, the same distance), from the side
// (where the centre ray is parallel to two slabs), from above at an angle and from behind, though
// it leaves objects out of most rays.
TEST(ScenePicker, ThePrefilterPicksWhatEveryObjectPicks)
{
    const std::vector<SceneObject> objects = handMadeScene();
    expectThePrefilterPicksWhatEveryObjectPicks(objects, sceneCamera(0.0F, 0.0F));
    expectThePrefilterPicksWhatEveryObjectPicks(objects, sceneCamera(0.4F, 0.3F));
    expectThePrefilterPicksWhatEveryObjectPicks(objects, sceneCamera(2.0F, -0.5F));
}

// In the side view the centre ray is parallel to the x and y slabs: an object it meets is a
// candidate, one beside it is not.
TEST(ScenePicker, TheSideViewsCentreRayMeetsWhatItPassesThrough)
{
    const std::vector<SceneObject> objects = handMadeScene();
    const Camera                   camera  = sceneCamera(0.0F, 0.0F);
    const ViewportDimensions       viewport(kWidth, kHeight, kWidth, kHeight);
    const Raycaster ray = ScenePicker::rayAt(kWidth / 2, kHeight / 2, viewport, camera);
    EXPECT_EQ(ray.getRayDirection().x, 0.0F);
    EXPECT_EQ(ray.getRayDirection().y, 0.0F);
    const ScenePicker picker(objects);
    // The body tube and the inner tube lie along the ray at (6, 0); the fin, the motor, the sun
    // and the object of no vertex (its bounds inverted: no parallel ray is inside them) do not.
    EXPECT_EQ(picker.candidates(ray), (std::vector<std::size_t>{0, 1}));
    EXPECT_EQ(pickedOf(picker.pick(ray)), (Picked{0U, kBody}));
}

/// What a click picks at the window point where @p camera sees the world point @p at.
[[nodiscard]] std::optional<ScenePicker::Pick> pickAtWorldPoint(const ScenePicker& picker,
                                                                const Camera&      camera,
                                                                const Vector3f&    at)
{
    const ViewportDimensions viewport(kWidth, kHeight, kWidth, kHeight);
    Matrix4f                 viewProjection;
    camera.getProjectionMatrix().mul(camera.getViewMatrix(), viewProjection);
    Vector3f ndc = at;
    viewProjection.transformProject(ndc);
    const auto x =
        static_cast<int>(MathUtil::javaRound((static_cast<double>(ndc.x) + 1.0) / 2.0 * kWidth));
    const auto y =
        static_cast<int>(MathUtil::javaRound((1.0 - static_cast<double>(ndc.y)) / 2.0 * kHeight));
    return picker.pickAt(x, y, viewport, camera);
}

// A motor's hit selects its mount, a part its component, a light's sun nothing; an inner tube is
// never picked through its body tube; an origin axis is never picked, even in front.
TEST(ScenePicker, APickGivesTheComponentItSelects)
{
    const std::vector<SceneObject> objects = handMadeScene();
    const Camera                   camera  = sceneCamera(0.3F, 0.2F);
    const ScenePicker              picker(objects);

    EXPECT_EQ(pickedOf(pickAtWorldPoint(picker, camera, Vector3f(11.1F, 0.0F, 0.0F))),
              (Picked{3U, kMount}));
    EXPECT_EQ(pickedOf(pickAtWorldPoint(picker, camera, Vector3f(5.0F, 0.0F, 0.0F))),
              (Picked{0U, kBody}));
    EXPECT_EQ(pickedOf(pickAtWorldPoint(picker, camera, Vector3f(12.0F, 3.0F, 0.0F))),
              (Picked{5U, std::nullopt}));
    // The origin axis at (3, 0, 2) stands between the eye and the body tube: the body is picked.
    EXPECT_EQ(pickedOf(pickAtWorldPoint(picker, camera, Vector3f(3.0F, 0.0F, 2.0F))).second, kBody);
    EXPECT_EQ(pickAtWorldPoint(picker, camera, Vector3f(5.0F, 8.0F, 0.0F)), std::nullopt);
}

// The bounds of a selectable object are its vertices through its model matrix, widened by 1e-3
// (1 + the largest absolute coordinate) on each side; an object that is not selectable has none.
TEST(ScenePicker, TheBoundsAreTheWorldVerticesWidenedByAThousandth)
{
    const std::vector<SceneObject> objects = handMadeScene();
    const ScenePicker              picker(objects);
    const float                    margin = 1e-3F * (1.0F + 10.0F);
    const ScenePicker::Bounds      body{0.0F - margin,  -0.5F - margin, -0.5F - margin,
                                        10.0F + margin, 0.5F + margin,  0.5F + margin};
    EXPECT_EQ(picker.worldBounds(0), body);
    EXPECT_EQ(picker.worldBounds(4), std::nullopt);
    EXPECT_EQ(ScenePicker::worldBoundsOf(objects.at(0)), body);
    EXPECT_THROW(static_cast<void>(picker.worldBounds(objects.size())), BugError);

    // No vertex: the extremes of float, widened.
    const ScenePicker::Bounds empty = ScenePicker::worldBoundsOf(objects.at(6));
    constexpr float           kMax  = std::numeric_limits<float>::max();
    const float               widen = 1e-3F * (1.0F + kMax);
    EXPECT_EQ(empty.at(0), kMax - widen);
    EXPECT_EQ(empty.at(3), -kMax + widen);
}

/// A quad in the plane z = 0 over [-1, 1] x [-1, 1] (two triangles), then a triangle with a corner
/// at @p strange (its other corners on the quad), and the same with the strange corner first.
[[nodiscard]] std::shared_ptr<const Mesh> quadWithStrangeCorner(float strange)
{
    std::vector<MeshVertex> vertices{
        vertexAt(-1.0F, -1.0F, 0.0F), vertexAt(1.0F, -1.0F, 0.0F),   vertexAt(1.0F, 1.0F, 0.0F),
        vertexAt(-1.0F, 1.0F, 0.0F),  vertexAt(strange, 0.0F, 0.0F),
    };
    std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3, 0, 1, 4, 4, 2, 3};
    return std::make_shared<const Mesh>(std::move(vertices), std::move(indices));
}

/// Expects the object of the mesh quadWithStrangeCorner(@p strange) to keep the bounds of its
/// finite vertices and to be picked as the raycaster over every object picks it.
void expectAStrangeCornerLeavesTheFiniteBounds(float strange)
{
    std::vector<SceneObject> objects;
    objects.push_back(SceneObject::componentPart(kBody, ComponentAppearanceRole::PRIMARY,
                                                 quadWithStrangeCorner(strange), Matrix4f{},
                                                 Material3D{}, MaterialSubject{}));
    const float               margin = 1e-3F * (1.0F + 1.0F);
    const ScenePicker::Bounds finite{-1.0F - margin, -1.0F - margin, 0.0F - margin,
                                     1.0F + margin,  1.0F + margin,  0.0F + margin};
    EXPECT_EQ(ScenePicker::worldBoundsOf(objects.front()), finite);

    // Looking down on the quad (from +z), off its centre.
    Raycaster ray;
    Camera    camera = Camera::builder().withFixedCenterOfInterest(false).build();
    camera.setAngleX(0.0F);
    camera.setAngleY(0.0F);
    camera.setCenterOfInterest(Vector3f(0.3F, 0.2F, 0.0F));
    camera.update();
    ray.update(static_cast<float>(kWidth) / 2.0F, static_cast<float>(kHeight) / 2.0F, kWidth,
               kHeight, camera);
    const ScenePicker                      picker(objects);
    const std::optional<Raycaster::Hit>    every = ray.intersect(objects);
    const std::optional<ScenePicker::Pick> pick  = picker.pick(ray);
    const auto distanceOf = [](const auto& hit) noexcept { return hit.distance; };
    EXPECT_TRUE(every.has_value());
    EXPECT_EQ(pickedOf(pick), (Picked{0U, kBody}));
    EXPECT_EQ(pick.transform(distanceOf), every.transform(distanceOf));
}

// A vertex whose world position is not finite (NaN or infinite) is left out of the bounds: with
// it the bounds would be NaN, met by no ray, though the object's finite triangles are hit (the
// raycaster over every object hits them; a triangle with such a corner is never hit). So the
// prefilter picks what every object picks for any mesh.
TEST(ScenePicker, AVertexThatIsNotFiniteStaysOutOfTheBounds)
{
    expectAStrangeCornerLeavesTheFiniteBounds(std::numeric_limits<float>::quiet_NaN());
    expectAStrangeCornerLeavesTheFiniteBounds(std::numeric_limits<float>::infinity());
    expectAStrangeCornerLeavesTheFiniteBounds(-std::numeric_limits<float>::infinity());
}

// The slab test: a ray parallel to a slab meets it only from inside it (a NaN never), a ray meets
// a box ahead of it or around its origin, never one behind it.
TEST(ScenePicker, TheSlabTestMeetsTheBoxesAhead)
{
    const ScenePicker::Bounds box{-1.0F, -1.0F, -1.0F, 1.0F, 1.0F, 1.0F};
    const Vector3f            down(0.0F, 0.0F, -1.0F);
    EXPECT_TRUE(ScenePicker::rayMeets(box, Vector3f(0.0F, 0.0F, 5.0F), down));
    EXPECT_FALSE(ScenePicker::rayMeets(box, Vector3f(2.0F, 0.0F, 5.0F), down));
    EXPECT_FALSE(
        ScenePicker::rayMeets(box, Vector3f(0.0F, 0.0F, 5.0F), Vector3f(0.0F, 0.0F, 1.0F)));
    EXPECT_TRUE(ScenePicker::rayMeets(box, Vector3f(0.0F, 0.0F, 0.0F), Vector3f(0.6F, 0.8F, 0.0F)));
    EXPECT_TRUE(
        ScenePicker::rayMeets(box, Vector3f(-5.0F, -3.0F, 0.0F), Vector3f(0.8F, 0.6F, 0.0F)));
    EXPECT_FALSE(
        ScenePicker::rayMeets(box, Vector3f(-5.0F, -3.0F, 0.0F), Vector3f(0.8F, -0.6F, 0.0F)));
    EXPECT_FALSE(ScenePicker::rayMeets(
        box, Vector3f(std::numeric_limits<float>::quiet_NaN(), 0.0F, 5.0F), down));
}

// A click's ray goes through the framebuffer pixel of the window point: at a display scale of 1.25
// the window point (10, 10) is the framebuffer pixel (13, 13) (12.5 rounds up).
TEST(ScenePicker, AClicksRayGoesThroughTheRoundedFramebufferPixel)
{
    const Camera             camera = sceneCamera(0.4F, 0.3F);
    const ViewportDimensions viewport(kWidth, kHeight, 1000, 500);
    Raycaster                expected;
    expected.update(13.0F, 13.0F, 1000, 500, camera);
    const Raycaster ray = ScenePicker::rayAt(10, 10, viewport, camera);
    EXPECT_EQ(ray.getRayOrigin(), expected.getRayOrigin());
    EXPECT_EQ(ray.getRayDirection(), expected.getRayDirection());
}

}  // namespace
}  // namespace QtRocket
