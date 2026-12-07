#include "QtRocket/figure3d/RocketRotation.h"

#include <cmath>
#include <numbers>
#include <span>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// The rotation below which the pivot may move: Java's 1e-4f on |yaw| and |roll|.
constexpr float kUnrotatedLimit = 1e-4F;

/// (float) Math.PI / 2.0f: the yaw past which the rocket faces away.
constexpr float kQuarterTurn = JomlMath::kPi / 2.0F;

/// (float) (3.0 * Math.PI / 2.0): the yaw past which it faces the viewer again.
constexpr float kThreeQuarterTurns = static_cast<float>(3.0 * std::numbers::pi / 2.0);

}  // namespace

bool RocketRotation::orbitRocket(float dx, float dy, float sensitivity) noexcept
{
    if (dx == 0.0F && dy == 0.0F)
    {
        return false;
    }

    m_yaw += dx * sensitivity;

    const auto normalizedYaw = static_cast<float>(MathUtil::reduce2Pi(static_cast<double>(m_yaw)));
    float      adjustedDy    = dy;
    if (normalizedYaw > kQuarterTurn && normalizedYaw < kThreeQuarterTurns)
    {
        adjustedDy = -adjustedDy;
    }
    m_roll += adjustedDy * sensitivity;
    applyRocketRotation();
    return true;
}

void RocketRotation::resetRocketRotation() noexcept
{
    m_yaw  = 0.0F;
    m_roll = 0.0F;
    applyRocketRotation();
}

void RocketRotation::updateRocketPivotFromCamera(const Camera& camera) noexcept
{
    // T(P) * I * T(-P) is the identity for any P, so the pivot may change only while the rocket is
    // unrotated; with a rotation the two pivots' transforms differ and the rocket would jump.
    if (std::abs(m_yaw) > kUnrotatedLimit || std::abs(m_roll) > kUnrotatedLimit)
    {
        return;
    }
    m_pivot.x = camera.getCenterOfInterest().x;
}

Matrix4f& RocketRotation::getRocketRotationTransform(Matrix4f& destination) const noexcept
{
    return rocketTransform(m_rotationMatrix, destination);
}

Vector3f& RocketRotation::transformRocketPoint(const Vector3f& point,
                                               Vector3f&       destination) const noexcept
{
    Matrix4f transform;
    rocketTransform(m_rotationMatrix, transform);
    return transform.transformPosition(point, destination);
}

void RocketRotation::applyIncrementalTransformTo(Matrix4f& modelMatrix) const noexcept
{
    Matrix4f product;
    product.set(m_incrementalTransform).mul(modelMatrix);
    modelMatrix.set(product);
}

void RocketRotation::applyRocketTransformTo(Matrix4f& modelMatrix) const noexcept
{
    Matrix4f transform;
    rocketTransform(m_rotationMatrix, transform);
    Matrix4f product;
    product.set(transform).mul(modelMatrix);
    modelMatrix.set(product);
}

void RocketRotation::applyIncrementToRocketObjects(std::span<SceneObject> objects) const noexcept
{
    for (SceneObject& object : objects)
    {
        if (!object.isRocketObject())
        {
            continue;
        }
        applyIncrementalTransformTo(object.getModelMatrix());
    }
}

void RocketRotation::applyRocketRotationToRocketObjects(
    std::span<SceneObject> objects) const noexcept
{
    Matrix4f transform;
    rocketTransform(m_rotationMatrix, transform);
    for (SceneObject& object : objects)
    {
        if (!object.isRocketObject())
        {
            continue;
        }
        Matrix4f product;
        product.set(transform).mul(object.getModelMatrix());
        object.getModelMatrix().set(product);
    }
}

void RocketRotation::applyRocketRotation() noexcept
{
    Matrix4f previousRotation;
    previousRotation.set(m_rotationMatrix);
    m_rotationMatrix.identity().rotateY(m_yaw).rotateX(m_roll);

    Matrix4f inverseRotation;
    inverseRotation.set(previousRotation).invert();
    Matrix4f rotation;
    rotation.set(m_rotationMatrix).mul(inverseRotation);

    rocketTransform(rotation, m_incrementalTransform);
}

Matrix4f& RocketRotation::rocketTransform(const Matrix4f& rotation,
                                          Matrix4f&       destination) const noexcept
{
    // Java's updateRocketRotationPivot() only applies the Photo Studio's override (not ported):
    // the pivot is taken explicitly (updateRocketPivotFromCamera()), never read here.
    return destination.identity().translate(m_pivot).mul(rotation).translate(-m_pivot.x, -m_pivot.y,
                                                                             -m_pivot.z);
}

}  // namespace QtRocket
