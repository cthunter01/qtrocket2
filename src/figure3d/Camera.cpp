#include "QtRocket/figure3d/Camera.h"

#include <cmath>

#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// Camera.FIT_MIN_ZOOM_FACTOR: the nearest distance as a fraction of the fitted one (2000 %).
constexpr float kFitMinZoomFactor = 0.05F;
/// Camera.FIT_MAX_ZOOM_FACTOR: the farthest distance as a multiple of the fitted one (5 %).
constexpr float kFitMaxZoomFactor = 20.0F;

/// (float) java.lang.Math.sin(angle): the float widened, the double sine narrowed.
[[nodiscard]] float javaSin(float angle) noexcept
{
    return static_cast<float>(std::sin(static_cast<double>(angle)));
}

/// (float) java.lang.Math.cos(angle).
[[nodiscard]] float javaCos(float angle) noexcept
{
    return static_cast<float>(std::cos(static_cast<double>(angle)));
}

/// MathUtil.clamp(float, float, float): the same comparisons on the widened floats (exact), so the
/// result is one of the three floats.
[[nodiscard]] float clampFloat(float x, float min, float max) noexcept
{
    return static_cast<float>(MathUtil::clamp(static_cast<double>(x), static_cast<double>(min),
                                              static_cast<double>(max)));
}

/// Java's Math.max(float, float): NaN when either is NaN, +0 above -0 (decided before any
/// comparison, so that no optimiser turns it into a maxss that loses either).
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

}  // namespace

Camera::Builder& Camera::Builder::withFieldOfView(double fov) noexcept
{
    m_fov = static_cast<float>(fov);
    return *this;
}

Camera::Builder& Camera::Builder::withAspectRatio(float aspectRatio) noexcept
{
    m_aspectRatio = aspectRatio;
    return *this;
}

Camera::Builder& Camera::Builder::withClippingPlanes(float zNear, float zFar) noexcept
{
    m_zNear = zNear;
    m_zFar  = zFar;
    return *this;
}

Camera::Builder& Camera::Builder::withFixedCenterOfInterest(bool fixed) noexcept
{
    m_fixedCenterOfInterest = fixed;
    return *this;
}

Camera Camera::Builder::build() const noexcept
{
    return {m_fov, m_aspectRatio, m_zNear, m_zFar, m_fixedCenterOfInterest};
}

Camera::Camera(float fov, float aspectRatio, float zNear, float zFar,
               bool fixedCenterOfInterest) noexcept
  : m_fixedCenterOfInterest{fixedCenterOfInterest},
    m_fov{fov},
    m_aspectRatio{aspectRatio},
    m_zNear{zNear},
    m_zFar{zFar}
{
    updateProjectionMatrix();
    updateViewMatrix();
}

void Camera::setAspectRatio(float aspectRatio) noexcept
{
    m_aspectRatio = aspectRatio;
    updateProjectionMatrix();
}

void Camera::setFieldOfView(double fov) noexcept
{
    m_fov = static_cast<float>(fov);
    updateProjectionMatrix();
}

void Camera::updateProjectionMatrix() noexcept
{
    const float nearPlane = getEffectiveNearPlane();
    const float farPlane  = getEffectiveFarPlane();
    m_projectionMatrix.identity().perspective(m_fov, m_aspectRatio, nearPlane, farPlane);
}

float Camera::getEffectiveNearPlane() const noexcept
{
    // Scale the clipping planes with the orbit distance, so that close inspection does not clip
    // the model.
    const float effectiveDistance =
        m_distance > 0.0F ? m_distance : CameraConstants::kDefaultDistance;
    const float dynamicNear = effectiveDistance * CameraConstants::kDynamicZNearDistanceFactor;
    return clampFloat(dynamicNear, CameraConstants::kMinDynamicZNear, m_zNear);
}

float Camera::getEffectiveFarPlane() const noexcept
{
    const float effectiveDistance =
        m_distance > 0.0F ? m_distance : CameraConstants::kDefaultDistance;
    return javaMaxFloat(m_zFar, effectiveDistance * CameraConstants::kDynamicZFarDistanceFactor);
}

void Camera::setSideView() noexcept
{
    m_angleX = 0.0F;
    m_angleY = 0.0F;
}

void Camera::setCenterOfInterest(const Vector3f& centerOfInterest) noexcept
{
    if (m_fixedCenterOfInterest)
    {
        return;
    }
    m_centerOfInterest.set(centerOfInterest);
    updateViewMatrix();
}

void Camera::fitBounds(const Vector3f& boxDimensions) noexcept
{
    // The diagonal in x and z is the largest horizontal extent over every yaw.
    const auto horizontalExtent = static_cast<float>(
        std::hypot(static_cast<double>(boxDimensions.x), static_cast<double>(boxDimensions.z)));
    const float sinPitch   = std::abs(javaSin(m_angleY));
    const float cosPitch   = std::abs(javaCos(m_angleY));
    const float projWidth  = horizontalExtent;
    const float projHeight = (std::abs(boxDimensions.y) * cosPitch) + (horizontalExtent * sinPitch);

    // The distances that fit the projected height in the vertical field of view and the
    // projected width in the horizontal one: a float halved, divided by a double tangent.
    const double halfFovTangent = std::tan(static_cast<double>(m_fov / 2.0F));
    const auto   distanceForHeight =
        static_cast<float>(static_cast<double>(projHeight / 2.0F) / halfFovTangent);
    const auto distanceForWidth =
        static_cast<float>(static_cast<double>(projWidth / 2.0F) /
                           (halfFovTangent * static_cast<double>(m_aspectRatio)));

    float newDistance = javaMaxFloat(distanceForHeight, distanceForWidth);
    newDistance *= CameraConstants::kZoomPaddingFactor;

    const float fittedDistance = javaMaxFloat(CameraConstants::kMinDistance, newDistance);
    m_minZoom  = javaMaxFloat(CameraConstants::kMinDistance, fittedDistance * kFitMinZoomFactor);
    m_maxZoom  = javaMaxFloat(m_minZoom * kFitMaxZoomFactor, fittedDistance * kFitMaxZoomFactor);
    m_distance = clampFloat(fittedDistance, m_minZoom, m_maxZoom);

    updateProjectionMatrix();
    updateViewMatrix();
}

void Camera::orbit(float dx, float dy, float sensitivity) noexcept
{
    // The drag is inverted so that the rocket follows the cursor.
    m_angleX -= dx * sensitivity;
    m_angleY += dy * sensitivity;
    if (m_pitchClampingEnabled)
    {
        m_angleY =
            clampFloat(m_angleY, CameraConstants::kMinPitchAngle, CameraConstants::kMaxPitchAngle);
    }
}

void Camera::pan(float dx, float dy, int viewportWidth, int viewportHeight) noexcept
{
    if (m_fixedCenterOfInterest)
    {
        return;
    }
    if (viewportWidth <= 0 || viewportHeight <= 0)
    {
        return;
    }
    Vector3f right;
    m_viewMatrix.positiveX(right);
    Vector3f up;
    m_viewMatrix.positiveY(up);

    const float effectiveDistance =
        m_distance > 0.0F ? m_distance : CameraConstants::kDefaultDistance;
    const float halfHeight =
        effectiveDistance * static_cast<float>(std::tan(static_cast<double>(m_fov / 2.0F)));
    const float halfWidth            = halfHeight * m_aspectRatio;
    const float worldUnitsPerPixelX  = (halfWidth * 2.0F) / static_cast<float>(viewportWidth);
    const float worldUnitsPerPixelY  = (halfHeight * 2.0F) / static_cast<float>(viewportHeight);
    const float horizontalPixelWorld = -dx * worldUnitsPerPixelX;
    const float verticalPixelWorld   = dy * worldUnitsPerPixelY;

    // The whole movement in the world.
    const float moveX = (right.x * horizontalPixelWorld) + (up.x * verticalPixelWorld);
    const float moveY = (right.y * horizontalPixelWorld) + (up.y * verticalPixelWorld);
    const float moveZ = (right.z * horizontalPixelWorld) + (up.z * verticalPixelWorld);

    // The horizontal part moves the orbit pivot (the rocket lies along the world's x); the rest
    // shifts the view offset without touching the pivot.
    m_centerOfInterest.x += moveX;
    m_viewOffset.y += moveY;
    m_viewOffset.z += moveZ;
}

Vector3f Camera::getEffectiveLookAt() const noexcept
{
    Vector3f lookAt(m_centerOfInterest);
    lookAt.add(m_viewOffset);
    return lookAt;
}

void Camera::dolly(float scrollAmount) noexcept
{
    m_distance -= scrollAmount;
    m_distance = clampFloat(m_distance, m_minZoom, m_maxZoom);

    updateProjectionMatrix();
}

void Camera::setDistance(float distance) noexcept
{
    m_distance = clampFloat(distance, m_minZoom, m_maxZoom);
    updateProjectionMatrix();
    updateViewMatrix();
}

void Camera::setZoomLimits(float minZoom, float maxZoom)
{
    if (minZoom < 0.0F)
    {
        bug("minZoom must be >= 0");
    }
    if (maxZoom <= minZoom)
    {
        bug("maxZoom must be > minZoom");
    }
    m_minZoom  = minZoom;
    m_maxZoom  = maxZoom;
    m_distance = clampFloat(m_distance, minZoom, maxZoom);
    updateProjectionMatrix();
    updateViewMatrix();
}

void Camera::updateViewMatrix() noexcept
{
    const float sinYaw   = javaSin(m_angleX);
    const float cosYaw   = javaCos(m_angleX);
    const float sinPitch = javaSin(m_angleY);
    const float cosPitch = javaCos(m_angleY);

    const float camX = m_distance * sinYaw * cosPitch;
    const float camY = m_distance * sinPitch;
    const float camZ = m_distance * cosYaw * cosPitch;
    // The eye is shifted by the view offset, so that vertical panning moves the whole rig.
    m_position.set(m_centerOfInterest.x + m_viewOffset.x + camX,
                   m_centerOfInterest.y + m_viewOffset.y + camY,
                   m_centerOfInterest.z + m_viewOffset.z + camZ);

    // The orbit's up vector, continuous across +-90 degrees of pitch (Java's fixed world up of the
    // Photo Studio, setForceFixedUp(), is not ported).
    Vector3f up(-sinYaw * sinPitch, cosPitch, -cosYaw * sinPitch);
    up.normalize();

    // The look-at target is the orbit pivot shifted by the same offset.
    Vector3f lookAt(m_centerOfInterest);
    lookAt.add(m_viewOffset);
    m_viewMatrix.identity().lookAt(m_position, lookAt, up);
}

}  // namespace QtRocket
