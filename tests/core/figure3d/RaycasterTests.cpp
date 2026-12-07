#include "QtRocket/figure3d/Raycaster.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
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
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

// Raycaster: OpenRocket's DefaultRaycaster, the pick ray through a framebuffer pixel and
// Moller-Trumbore over the selectable objects' meshes. Port of DefaultRaycasterTest, and the
// rules the port adds (the distance, both faces, the ties, the prefilter's candidates, the
// programming errors).

namespace QtRocket
{
namespace
{

constexpr Uuid kTriangle{0, 1};

/// DefaultRaycasterTest.vertex(): a vertex at (@p x, @p y, 0) facing +z.
[[nodiscard]] MeshVertex vertexAt(float x, float y) noexcept
{
    MeshVertex vertex;
    vertex.position = Vector3f(x, y, 0.0F);
    vertex.normal   = Vector3f(0.0F, 0.0F, 1.0F);
    return vertex;
}

/// The triangle of DefaultRaycasterTest.createTriangle(): (-1, -1, 0), (1, -1, 0), (0, 1, 0),
/// counter-clockwise seen from +z (or the other way round with @p reversed).
[[nodiscard]] std::shared_ptr<const Mesh> triangleMesh(bool reversed = false)
{
    std::vector<std::uint32_t> indices{0, 1, 2};
    if (reversed)
    {
        indices = {0, 2, 1};
    }
    return std::make_shared<const Mesh>(
        std::vector<MeshVertex>{vertexAt(-1.0F, -1.0F), vertexAt(1.0F, -1.0F),
                                vertexAt(0.0F, 1.0F)},
        std::move(indices));
}

/// DefaultRaycasterTest.createTriangle(): a selectable object of the triangle mesh at the origin
/// (Java's SceneObject translates a new matrix by its position, (0, 0, 0)).
[[nodiscard]] SceneObject triangleObject(std::shared_ptr<const Mesh> mesh = triangleMesh())
{
    Matrix4f model;
    model.translate(0.0F, 0.0F, 0.0F);
    return SceneObject::componentPart(kTriangle, ComponentAppearanceRole::PRIMARY, std::move(mesh),
                                      model, Material3D{}, MaterialSubject{});
}

/// @p hit, or a failure and a hit of nothing (bugprone-unchecked-optional-access does not see an
/// ASSERT_TRUE() of has_value()).
[[nodiscard]] Raycaster::Hit hitOrFail(const std::optional<Raycaster::Hit>& hit)
{
    if (!hit.has_value())
    {
        ADD_FAILURE() << "no hit";
        return Raycaster::Hit{.objectIndex = std::numeric_limits<std::size_t>::max(),
                              .distance    = -1.0F};
    }
    return *hit;
}

/// DefaultRaycasterTest.createCenterRay(): Camera.builder()'s camera (field of view 45 degrees, a
/// fixed centre at the origin, distance 8) of aspect 1 in the side view, and the ray through the
/// centre of a framebuffer of 100 x 100.
[[nodiscard]] Raycaster centerRay()
{
    Camera camera = Camera::builder().withAspectRatio(1.0F).build();
    camera.setSideView();
    camera.update();
    Raycaster raycaster;
    raycaster.update(50.0F, 50.0F, 100, 100, camera);
    return raycaster;
}

// Port of DefaultRaycasterTest.centerRayPointsFromCameraTowardOrigin.
TEST(Raycaster, CenterRayPointsFromCameraTowardOrigin)
{
    const Raycaster raycaster = centerRay();
    EXPECT_LT(std::abs(raycaster.getRayDirection().x), 1.0e-6F);
    EXPECT_LT(std::abs(raycaster.getRayDirection().y), 1.0e-6F);
    EXPECT_LT(raycaster.getRayDirection().z, -0.999F);
    EXPECT_GT(raycaster.getRayOrigin().z, 0.0F);
}

// Port of DefaultRaycasterTest.returnsClosestIntersectedObjectAfterModelTransform.
TEST(Raycaster, ReturnsClosestIntersectedObjectAfterModelTransform)
{
    const Raycaster raycaster = centerRay();
    SceneObject     farther   = triangleObject();
    farther.getModelMatrix().translate(0.0F, 0.0F, -2.0F);
    const SceneObject closer = triangleObject();

    const std::vector<SceneObject> objects{farther, closer};
    EXPECT_EQ(raycaster.getIntersectedObject(objects), std::optional<std::size_t>(1));
}

// Port of DefaultRaycasterTest.skipsNonSelectableObjects.
TEST(Raycaster, SkipsNonSelectableObjects)
{
    const Raycaster raycaster = centerRay();
    SceneObject     closer    = triangleObject();
    closer.setSelectable(false);
    SceneObject farther = triangleObject();
    farther.getModelMatrix().translate(0.0F, 0.0F, -2.0F);

    const std::vector<SceneObject> objects{closer, farther};
    EXPECT_EQ(raycaster.getIntersectedObject(objects), std::optional<std::size_t>(1));
}

// The eye is the camera's (0, 0, 8), the centre ray runs down -z: the hit's distance along it is
// the eye's distance from the triangle's plane, through the model matrix.
TEST(Raycaster, GivesTheDistanceOfTheNearestHit)
{
    const Raycaster raycaster = centerRay();
    EXPECT_EQ(raycaster.getRayOrigin(), Vector3f(0.0F, 0.0F, 8.0F));
    SceneObject farther = triangleObject();
    farther.getModelMatrix().translate(0.0F, 0.0F, -2.0F);
    EXPECT_NEAR(raycaster.intersects(*triangleMesh(), Matrix4f{}), 8.0F, 1e-5F);
    EXPECT_NEAR(raycaster.intersects(*triangleMesh(), farther.getModelMatrix()), 10.0F, 1e-5F);

    const std::vector<SceneObject> objects{farther, triangleObject()};
    const Raycaster::Hit           hit = hitOrFail(raycaster.intersect(objects));
    EXPECT_EQ(hit.objectIndex, 1U);
    EXPECT_NEAR(hit.distance, 8.0F, 1e-5F);
}

// Both faces are hit: a triangle seen from behind (clockwise) is picked as one seen from the front.
TEST(Raycaster, HitsBothFaces)
{
    const Raycaster raycaster = centerRay();
    EXPECT_NEAR(raycaster.intersects(*triangleMesh(true), Matrix4f{}), 8.0F, 1e-5F);
    const std::vector<SceneObject> objects{triangleObject(triangleMesh(true))};
    EXPECT_EQ(raycaster.getIntersectedObject(objects), std::optional<std::size_t>(0));
}

// A triangle the ray passes beside, or one behind the eye, is no hit: -1, and nothing picked.
TEST(Raycaster, MissesWhatIsBesideOrBehindTheEye)
{
    const Raycaster raycaster = centerRay();
    SceneObject     beside    = triangleObject();
    beside.getModelMatrix().translate(3.0F, 0.0F, 0.0F);
    SceneObject behind = triangleObject();
    behind.getModelMatrix().translate(0.0F, 0.0F, 10.0F);
    EXPECT_EQ(raycaster.intersects(*triangleMesh(), beside.getModelMatrix()), -1.0F);
    EXPECT_EQ(raycaster.intersects(*triangleMesh(), behind.getModelMatrix()), -1.0F);

    const std::vector<SceneObject> objects{beside, behind};
    EXPECT_EQ(raycaster.getIntersectedObject(objects), std::nullopt);
    EXPECT_EQ(raycaster.getIntersectedObject({}), std::nullopt);
}

// Two objects hit at the same distance: the first in the list wins (a strictly nearer hit
// replaces an earlier one).
TEST(Raycaster, TheFirstObjectWinsATie)
{
    const Raycaster                raycaster = centerRay();
    const std::vector<SceneObject> objects{triangleObject(), triangleObject()};
    EXPECT_EQ(raycaster.getIntersectedObject(objects), std::optional<std::size_t>(0));
}

// The candidates' overload looks at the objects of the indices given alone, in their order.
TEST(Raycaster, LooksAtTheCandidatesAlone)
{
    const Raycaster raycaster = centerRay();
    SceneObject     farther   = triangleObject();
    farther.getModelMatrix().translate(0.0F, 0.0F, -2.0F);
    const std::vector<SceneObject> objects{triangleObject(), farther};

    const std::vector<std::size_t> onlyTheFarther{1};
    const Raycaster::Hit           hit = hitOrFail(raycaster.intersect(objects, onlyTheFarther));
    EXPECT_EQ(hit.objectIndex, 1U);
    EXPECT_NEAR(hit.distance, 10.0F, 1e-5F);
    EXPECT_EQ(raycaster.intersect(objects, std::vector<std::size_t>{}), std::nullopt);
    const std::vector<std::size_t> outOfRange{2};
    EXPECT_THROW(static_cast<void>(raycaster.intersect(objects, outOfRange)), BugError);
}

// The normalized device coordinates: the top left corner of the framebuffer looks up and to the
// left of the centre, the bottom right corner down and to the right; the ray is a unit vector from
// the eye whatever the pixel.
TEST(Raycaster, TheRayGoesThroughTheFramebufferPixel)
{
    Camera camera = Camera::builder().withAspectRatio(2.0F).build();
    camera.setSideView();
    camera.update();
    Raycaster topLeft;
    topLeft.update(0.0F, 0.0F, 200, 100, camera);
    Raycaster bottomRight;
    bottomRight.update(200.0F, 100.0F, 200, 100, camera);

    EXPECT_LT(topLeft.getRayDirection().x, 0.0F);
    EXPECT_GT(topLeft.getRayDirection().y, 0.0F);
    EXPECT_GT(bottomRight.getRayDirection().x, 0.0F);
    EXPECT_LT(bottomRight.getRayDirection().y, 0.0F);
    // The aspect of 2: the horizontal half-angle is twice the vertical one's tangent.
    EXPECT_NEAR(topLeft.getRayDirection().x / topLeft.getRayDirection().z,
                2.0F * topLeft.getRayDirection().y / -topLeft.getRayDirection().z, 1e-5F);
    EXPECT_NEAR(topLeft.getRayDirection().length(), 1.0F, 1e-6F);
    EXPECT_EQ(topLeft.getRayOrigin(), camera.getPosition());
}

// A mesh whose indices end in an incomplete triangle, or name a vertex it does not have, is a
// programming error (Java: IndexOutOfBoundsException).
TEST(Raycaster, RefusesABrokenMesh)
{
    const Raycaster raycaster = centerRay();
    const Mesh incomplete(std::vector<MeshVertex>{vertexAt(-1.0F, -1.0F), vertexAt(1.0F, -1.0F),
                                                  vertexAt(0.0F, 1.0F)},
                          std::vector<std::uint32_t>{0, 1, 2, 0});
    const Mesh outOfRange(std::vector<MeshVertex>{vertexAt(-1.0F, -1.0F), vertexAt(1.0F, -1.0F),
                                                  vertexAt(0.0F, 1.0F)},
                          std::vector<std::uint32_t>{0, 1, 3});
    EXPECT_THROW(static_cast<void>(raycaster.intersects(incomplete, Matrix4f{})), BugError);
    EXPECT_THROW(static_cast<void>(raycaster.intersects(outOfRange, Matrix4f{})), BugError);
}

}  // namespace
}  // namespace QtRocket
