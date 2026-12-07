#pragma once

#include <span>

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

class Camera;
class SceneObject;

/// The rocket's drag rotation in the 3D view: the part of OpenRocket's
/// figure3d/scene/graph/Scene that turns the rocket when "Rotate rocket when dragging" is on
/// (the default). A left drag turns the rocket about a pivot on its axis while the camera and the
/// lights stay; the CG and CP carets follow it (transformRocketPoint()).
///
/// The state is a yaw (about the world's y) and a roll (about the world's x), accumulated in float
/// by orbitRocket(), the rotation R = identity().rotateY(yaw).rotateX(roll) and the pivot, whose x
/// is the camera's centre of interest at the times Java takes it (updateRocketPivotFromCamera():
/// the controller's initialize(), focusOnRocket(), resetView() and handlePan(), and the start of
/// each rotation drag), but only while the rocket is unrotated (|yaw| and |roll| at most 1e-4: with
/// R the identity any pivot gives the same transform). The rocket's transform is T(pivot) * R *
/// T(-pivot), JOML's chain `identity().translate(pivot).mul(R).translate(-pivot)`
/// (getRocketRotationTransform()).
///
/// Java applies the rotation to the scene objects' model matrices itself: each orbitRocket() and
/// resetRocketRotation() premultiplies every rocket object's matrix by the increment T(pivot) *
/// R_new * R_old^-1 * T(-pivot), and applyRocketRotationToRocketObjects() premultiplies a rebuilt
/// object's by the whole transform. Here the scene objects are not this class's (the host's list):
/// orbitRocket() says whether it changed the rotation, getIncrementalTransform() holds the
/// increment it (or resetRocketRotation()) computed, and applyIncrementalTransformTo() and
/// applyRocketTransformTo() are Java's two loop bodies for one model matrix (Matrix4f's set() and
/// mul() as Java chains them); applyIncrementToRocketObjects() and
/// applyRocketRotationToRocketObjects() are the two loops over a list of scene objects, which turn
/// the rocket objects alone (SceneObject::isRocketObject(): Java's getRocketComponent() != null)
/// and leave the origin axes and the light visualizers. QtRocket applies the rotation as Java
/// does, incrementally (SceneInput does it after each rotation drag and the reset); composing the
/// whole transform with each object's unrotated matrix instead would be within the figure3d-scene
/// pins' tolerances (README.md, "figure3d-scene"), but the objects keep no unrotated matrix.
///
/// Not ported: the Photo Studio's pivot override (setRocketRotationPivotOverride(),
/// clearRocketRotationPivotOverride()) and with it CameraPointOfInterestPassTest's third case.
class RocketRotation
{
public:
    /// Unrotated, the pivot at the origin (a new Scene).
    RocketRotation() noexcept = default;

    /// orbitRocket(float, float, float): yaw += @p dx * @p sensitivity and roll += @p dy *
    /// @p sensitivity in float, the roll's direction flipped while (float)
    /// MathUtil.reduce2Pi(yaw) lies strictly between (float) Math.PI / 2 and (float) (3 pi / 2)
    /// (the rocket faces away: a drag up still turns its near side up), then the rotation and the
    /// increment again. Nothing, and false, when both deltas are 0 (Java returns before anything);
    /// true otherwise: the caller premultiplies every rocket object's model matrix by
    /// getIncrementalTransform() (applyIncrementToRocketObjects()), as Java's applyRocketRotation()
    /// does; a caller that drops the result leaves the objects out of step with the yaw, the roll
    /// and the carets' transform (hence [[nodiscard]]: a host turns the rocket through SceneInput,
    /// which does both).
    [[nodiscard]] bool orbitRocket(float dx, float dy, float sensitivity) noexcept;

    /// resetRocketRotation(): yaw and roll 0, the rotation and the increment again (the caller
    /// applies the increment as after orbitRocket(), applyIncrementToRocketObjects(): it undoes
    /// the rotation; SceneInput::resetViewAndFocusOnRocket() does both).
    void resetRocketRotation() noexcept;

    /// updateRocketPivotFromCamera(): the pivot's x becomes @p camera's centre of interest's x,
    /// only while the rocket is unrotated (|yaw| and |roll| at most 1e-4F); with a rotation the
    /// pivot stays, which would otherwise move the rocket.
    void updateRocketPivotFromCamera(const Camera& camera) noexcept;

    /// getRocketRotationPivot(): the pivot (world units).
    [[nodiscard]] Vector3f getRocketRotationPivot() const noexcept { return m_pivot; }

    /// getRocketRotationTransform(Matrix4f): T(pivot) * R * T(-pivot) into @p destination.
    Matrix4f& getRocketRotationTransform(Matrix4f& destination) const noexcept;

    /// transformRocketPoint(Vector3f, Vector3f): @p point (rocket-local world space) through the
    /// rocket's transform into @p destination.
    Vector3f& transformRocketPoint(const Vector3f& point, Vector3f& destination) const noexcept;

    /// The transform the last orbitRocket() that returned true, or the last resetRocketRotation(),
    /// computed for the rocket objects' model matrices: T(pivot) * R_new * R_old^-1 * T(-pivot)
    /// (the identity before either).
    [[nodiscard]] const Matrix4f& getIncrementalTransform() const noexcept
    {
        return m_incrementalTransform;
    }

    /// Java's applyRocketRotation() for one rocket object: @p modelMatrix premultiplied by
    /// getIncrementalTransform() (`scratch.set(increment).mul(model); model.set(scratch)`).
    void applyIncrementalTransformTo(Matrix4f& modelMatrix) const noexcept;

    /// Java's applyRocketRotationToRocketObjects() for one rebuilt rocket object: @p modelMatrix
    /// premultiplied by getRocketRotationTransform().
    void applyRocketTransformTo(Matrix4f& modelMatrix) const noexcept;

    /// The loop of Java's applyRocketRotation() (Scene.java:414-420), after orbitRocket() returned
    /// true or after resetRocketRotation(): the model matrix of every object of @p objects that
    /// isRocketObject() (a component's part or a motor) premultiplied by getIncrementalTransform()
    /// (applyIncrementalTransformTo()), in place; the other objects (the origin axes, the light
    /// visualizers) stay where they are.
    void applyIncrementToRocketObjects(std::span<SceneObject> objects) const noexcept;

    /// applyRocketRotationToRocketObjects() (Scene.java:174-183): after a rebuild made the rocket
    /// objects of @p objects again, unrotated, the model matrix of every object that
    /// isRocketObject() premultiplied by getRocketRotationTransform() (computed once, as Java), in
    /// place; the other objects stay. (Java calls it before the first fit too, where the rotation
    /// is the identity.)
    void applyRocketRotationToRocketObjects(std::span<SceneObject> objects) const noexcept;

    /// The accumulated yaw (Java's rocketDragYaw), radians.
    [[nodiscard]] float getYaw() const noexcept { return m_yaw; }
    /// The accumulated roll (rocketDragRoll), radians.
    [[nodiscard]] float getRoll() const noexcept { return m_roll; }
    /// The rotation R alone (rocketRotationMatrix; the identity before the first change).
    [[nodiscard]] const Matrix4f& getRotationMatrix() const noexcept { return m_rotationMatrix; }

private:
    /// applyRocketRotation(): R again from the yaw and the roll, and the increment.
    void applyRocketRotation() noexcept;
    /// getRocketTransformMatrix(rotation, destination): T(pivot) * @p rotation * T(-pivot).
    Matrix4f& rocketTransform(const Matrix4f& rotation, Matrix4f& destination) const noexcept;

    Matrix4f m_rotationMatrix;
    Matrix4f m_incrementalTransform;
    Vector3f m_pivot;
    float    m_yaw{0.0F};
    float    m_roll{0.0F};
};

}  // namespace QtRocket
