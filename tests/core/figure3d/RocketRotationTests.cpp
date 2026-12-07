#include "QtRocket/figure3d/RocketRotation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
namespace
{

/// A free camera looking at (@p x, 0, 0).
[[nodiscard]] Camera cameraAt(float x)
{
    Camera camera = Camera::builder().withFixedCenterOfInterest(false).build();
    camera.setCenterOfInterest(Vector3f(x, 0.0F, 0.0F));
    return camera;
}

/// The largest difference between two matrices' entries.
[[nodiscard]] float largestDifference(const Matrix4f& a, const Matrix4f& b)
{
    float largest = 0.0F;
    for (std::size_t i = 0; i < a.data().size(); ++i)
    {
        largest = std::max(largest, std::abs(a.data().at(i) - b.data().at(i)));
    }
    return largest;
}

/// The largest difference between two matrices' entries relative to the second's (at least 1):
/// the world-scaled model matrices hold entries of 20, whose floats are 2e-6 apart.
[[nodiscard]] float largestRelativeDifference(const Matrix4f& a, const Matrix4f& b)
{
    float largest = 0.0F;
    for (std::size_t i = 0; i < a.data().size(); ++i)
    {
        const float scale = std::max(1.0F, std::abs(b.data().at(i)));
        largest           = std::max(largest, std::abs(a.data().at(i) - b.data().at(i)) / scale);
    }
    return largest;
}

/// A rocket's objects as the scene holds them: a component's part at (2, 0, 0), its mount's motor
/// at (9, 0, 0), then an origin axis and a light's visualizer, which are not the rocket's.
[[nodiscard]] std::vector<SceneObject> rocketObjects()
{
    const std::shared_ptr<const Mesh> mesh = std::make_shared<const Mesh>();
    Matrix4f                          part;
    part.translate(2.0F, 0.0F, -0.5F).rotateX(-0.25F).scale(20.0F);
    Matrix4f motor;
    motor.translate(9.0F, 0.0F, 0.0F).scale(20.0F);
    std::vector<SceneObject> objects;
    objects.push_back(SceneObject::componentPart(Uuid::fromSigned(1, 1),
                                                 ComponentAppearanceRole::PRIMARY, mesh, part,
                                                 Material3D{}, MaterialSubject{}));
    objects.push_back(SceneObject::motorInstance(Uuid::fromSigned(2, 2), Test::motorA8(), mesh,
                                                 motor, Material3D{}, MaterialSubject{}));
    objects.push_back(SceneObject::originAxis(mesh, Material3D{}, true));
    objects.push_back(
        SceneObject::lightVisualizer(mesh, Vector3f(1.0F, 2.0F, 3.0F), Material3D{}, true));
    return objects;
}

/// The object indices of rocketObjects().
constexpr std::size_t kPartObject       = 0;
constexpr std::size_t kMotorObject      = 1;
constexpr std::size_t kAxisObject       = 2;
constexpr std::size_t kVisualizerObject = 3;

TEST(RocketRotation, StartsUnrotatedAboutTheOrigin)
{
    const RocketRotation rotation;
    EXPECT_EQ(rotation.getYaw(), 0.0F);
    EXPECT_EQ(rotation.getRoll(), 0.0F);
    EXPECT_EQ(rotation.getRocketRotationPivot(), Vector3f());
    EXPECT_EQ(rotation.getRotationMatrix(), Matrix4f());
    EXPECT_EQ(rotation.getIncrementalTransform(), Matrix4f());
    Vector3f point;
    rotation.transformRocketPoint(Vector3f(1.0F, 2.0F, 3.0F), point);
    EXPECT_EQ(point, Vector3f(1.0F, 2.0F, 3.0F));
}

TEST(RocketRotation, ANullDragChangesNothing)
{
    RocketRotation rotation;
    EXPECT_FALSE(rotation.orbitRocket(0.0F, 0.0F, 0.01F));
    EXPECT_FALSE(rotation.orbitRocket(-0.0F, 0.0F, 0.01F));
    EXPECT_EQ(rotation.getYaw(), 0.0F);
    EXPECT_EQ(rotation.getRotationMatrix(), Matrix4f()) << "not even recomputed";
    EXPECT_TRUE(rotation.orbitRocket(1.0F, 0.0F, 0.0F)) << "Java tests the deltas alone";
}

TEST(RocketRotation, AccumulatesTheYawAndTheRollInFloat)
{
    RocketRotation rotation;
    EXPECT_TRUE(rotation.orbitRocket(120.0F, 40.0F, 0.01F));
    EXPECT_EQ(rotation.getYaw(), 120.0F * 0.01F);
    EXPECT_EQ(rotation.getRoll(), 40.0F * 0.01F);
    EXPECT_TRUE(rotation.orbitRocket(-20.0F, 10.0F, 0.01F));
    EXPECT_EQ(rotation.getYaw(), (120.0F * 0.01F) + (-20.0F * 0.01F));
    EXPECT_EQ(rotation.getRoll(), (40.0F * 0.01F) + (10.0F * 0.01F));
}

TEST(RocketRotation, TheRollTurnsBackWhileTheRocketFacesAway)
{
    // The pinned sensitivity case: 120 x 40 pixels at 0.01 * 2.5 give a yaw of 3, past pi / 2,
    // so the roll is -1 (figure3d-scene's sensitivity-2.5).
    RocketRotation fast;
    EXPECT_TRUE(fast.orbitRocket(120.0F, 40.0F, 0.01F * 2.5F));
    EXPECT_NEAR(fast.getYaw(), 3.0, 1e-6);
    EXPECT_NEAR(fast.getRoll(), -1.0, 1e-6);

    // A yaw just past 3 pi / 2 faces the viewer again; one below -pi / 2 faces away (reduce2Pi
    // takes it to (pi, 3 pi / 2)).
    RocketRotation round;
    EXPECT_TRUE(round.orbitRocket(4.8F, 1.0F, 1.0F));
    EXPECT_EQ(round.getRoll(), 1.0F);
    RocketRotation negative;
    EXPECT_TRUE(negative.orbitRocket(-2.0F, 1.0F, 1.0F));
    EXPECT_EQ(negative.getRoll(), -1.0F);
    // Exactly (float) pi / 2 is not past it.
    RocketRotation quarter;
    EXPECT_TRUE(quarter.orbitRocket(JomlMath::kPi / 2.0F, 1.0F, 1.0F));
    EXPECT_EQ(quarter.getRoll(), 1.0F);
}

TEST(RocketRotation, TheTransformTurnsAboutThePivot)
{
    RocketRotation rotation;
    const Camera   camera = cameraAt(4.0F);
    rotation.updateRocketPivotFromCamera(camera);
    EXPECT_EQ(rotation.getRocketRotationPivot(), Vector3f(4.0F, 0.0F, 0.0F));

    // A quarter turn of yaw about the pivot: +x (along the rocket) becomes -z.
    EXPECT_TRUE(rotation.orbitRocket(std::numbers::pi_v<float> / 2.0F, 0.0F, 1.0F));
    Vector3f pivot;
    rotation.transformRocketPoint(Vector3f(4.0F, 0.0F, 0.0F), pivot);
    EXPECT_NEAR(pivot.x, 4.0, 1e-6);
    EXPECT_NEAR(pivot.z, 0.0, 1e-6);
    Vector3f tip;
    rotation.transformRocketPoint(Vector3f(6.0F, 0.0F, 0.0F), tip);
    EXPECT_NEAR(tip.x, 4.0, 1e-6);
    EXPECT_NEAR(tip.y, 0.0, 1e-6);
    EXPECT_NEAR(tip.z, -2.0, 1e-6);

    // The transform is T(pivot) * Ry(yaw) * Rx(roll) * T(-pivot).
    Matrix4f expected;
    expected.translation(4.0F, 0.0F, 0.0F)
        .rotateY(rotation.getYaw())
        .rotateX(rotation.getRoll())
        .translate(-4.0F, 0.0F, 0.0F);
    Matrix4f transform;
    rotation.getRocketRotationTransform(transform);
    EXPECT_LT(largestDifference(expected, transform), 1e-6F);
}

TEST(RocketRotation, ThePivotFollowsTheCameraOnlyWhileUnrotated)
{
    RocketRotation rotation;
    rotation.updateRocketPivotFromCamera(cameraAt(4.0F));
    EXPECT_TRUE(rotation.orbitRocket(5.0F, 0.0F, 0.01F));
    rotation.updateRocketPivotFromCamera(cameraAt(9.0F));
    EXPECT_EQ(rotation.getRocketRotationPivot().x, 4.0F) << "a rotation keeps its pivot";

    // At most 1e-4 of yaw and roll counts as unrotated.
    RocketRotation slight;
    EXPECT_TRUE(slight.orbitRocket(1e-4F, -1e-4F, 1.0F));
    slight.updateRocketPivotFromCamera(cameraAt(9.0F));
    EXPECT_EQ(slight.getRocketRotationPivot().x, 9.0F);

    rotation.resetRocketRotation();
    rotation.updateRocketPivotFromCamera(cameraAt(9.0F));
    EXPECT_EQ(rotation.getRocketRotationPivot(), Vector3f(9.0F, 0.0F, 0.0F));
}

TEST(RocketRotation, TheIncrementsComposeToTheTransform)
{
    // Java premultiplies every rocket object's model matrix by each drag's increment; the
    // product is the whole transform of the unrotated matrix.
    RocketRotation rotation;
    rotation.updateRocketPivotFromCamera(cameraAt(3.0F));
    Matrix4f model;
    model.translation(1.0F, 0.5F, -0.25F).rotateX(0.3F);
    const Matrix4f unrotated = model;
    Matrix4f       incremental(unrotated);

    EXPECT_TRUE(rotation.orbitRocket(40.0F, 15.0F, 0.01F));
    rotation.applyIncrementalTransformTo(incremental);
    EXPECT_TRUE(rotation.orbitRocket(-70.0F, 30.0F, 0.01F));
    rotation.applyIncrementalTransformTo(incremental);
    EXPECT_TRUE(rotation.orbitRocket(200.0F, -5.0F, 0.01F));
    rotation.applyIncrementalTransformTo(incremental);

    Matrix4f whole(unrotated);
    rotation.applyRocketTransformTo(whole);
    EXPECT_LT(largestDifference(incremental, whole), 1e-5F);

    // Resetting applies the inverse: the matrix comes back.
    rotation.resetRocketRotation();
    rotation.applyIncrementalTransformTo(incremental);
    EXPECT_LT(largestDifference(incremental, unrotated), 1e-5F);
    EXPECT_EQ(rotation.getYaw(), 0.0F);
    EXPECT_EQ(rotation.getRoll(), 0.0F);
    Matrix4f transform;
    rotation.getRocketRotationTransform(transform);
    EXPECT_LT(largestDifference(transform, Matrix4f()), 1e-6F);
}

TEST(RocketRotation, AnIncrementTurnsTheRocketObjectsAlone)
{
    // Scene.applyRocketRotation()'s loop: the objects of a component (Java's getRocketComponent()
    // != null: a part, a motor grouped with its mount) premultiplied by the increment; the origin
    // axes and the light visualizers stay.
    RocketRotation rotation;
    rotation.updateRocketPivotFromCamera(cameraAt(5.0F));
    std::vector<SceneObject>       objects   = rocketObjects();
    const std::vector<SceneObject> unrotated = rocketObjects();
    ASSERT_TRUE(rotation.orbitRocket(40.0F, 15.0F, 0.01F));

    rotation.applyIncrementToRocketObjects(objects);

    Matrix4f part(unrotated.at(kPartObject).getModelMatrix());
    rotation.applyIncrementalTransformTo(part);
    Matrix4f motor(unrotated.at(kMotorObject).getModelMatrix());
    rotation.applyIncrementalTransformTo(motor);
    EXPECT_EQ(objects.at(kPartObject).getModelMatrix(), part);
    EXPECT_EQ(objects.at(kMotorObject).getModelMatrix(), motor);
    EXPECT_NE(part, unrotated.at(kPartObject).getModelMatrix());
    EXPECT_EQ(objects.at(kAxisObject).getModelMatrix(), unrotated.at(kAxisObject).getModelMatrix());
    EXPECT_EQ(objects.at(kVisualizerObject).getModelMatrix(),
              unrotated.at(kVisualizerObject).getModelMatrix());
}

TEST(RocketRotation, ARebuildTakesTheWholeTransform)
{
    // applyRocketRotationToRocketObjects(): the rebuilt (unrotated) rocket objects premultiplied
    // by the whole transform, within a relative 1e-5 of the increments the earlier objects got
    // (the figure3d-scene pins' tolerance of a matrix); the origin axes and the light visualizers
    // stay.
    RocketRotation rotation;
    rotation.updateRocketPivotFromCamera(cameraAt(5.0F));
    std::vector<SceneObject> incremental = rocketObjects();
    EXPECT_TRUE(rotation.orbitRocket(40.0F, 15.0F, 0.01F));
    rotation.applyIncrementToRocketObjects(incremental);
    EXPECT_TRUE(rotation.orbitRocket(-70.0F, 30.0F, 0.01F));
    rotation.applyIncrementToRocketObjects(incremental);
    EXPECT_TRUE(rotation.orbitRocket(200.0F, -5.0F, 0.01F));
    rotation.applyIncrementToRocketObjects(incremental);

    std::vector<SceneObject> rebuilt = rocketObjects();
    rotation.applyRocketRotationToRocketObjects(rebuilt);

    const std::vector<SceneObject> unrotated = rocketObjects();
    Matrix4f                       part(unrotated.at(kPartObject).getModelMatrix());
    rotation.applyRocketTransformTo(part);
    EXPECT_EQ(rebuilt.at(kPartObject).getModelMatrix(), part);
    EXPECT_LT(largestRelativeDifference(incremental.at(kPartObject).getModelMatrix(),
                                        rebuilt.at(kPartObject).getModelMatrix()),
              1e-5F);
    EXPECT_LT(largestRelativeDifference(incremental.at(kMotorObject).getModelMatrix(),
                                        rebuilt.at(kMotorObject).getModelMatrix()),
              1e-5F);
    EXPECT_GT(largestDifference(rebuilt.at(kMotorObject).getModelMatrix(),
                                unrotated.at(kMotorObject).getModelMatrix()),
              1.0F);
    EXPECT_EQ(rebuilt.at(kAxisObject).getModelMatrix(), unrotated.at(kAxisObject).getModelMatrix());
    EXPECT_EQ(rebuilt.at(kVisualizerObject).getModelMatrix(),
              unrotated.at(kVisualizerObject).getModelMatrix());
}

}  // namespace
}  // namespace QtRocket
