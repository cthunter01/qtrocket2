#include "QtRocket/figure3d/CameraController.h"

#include <cmath>
#include <optional>
#include <utility>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// CameraController.sameBounds() of the last fit's bounds and the rocket's: false before the first
/// fit (Java's null against the rocket's box), else both empty, or every corner coordinate equal
/// within MathUtil.equals()'s relative 1e-8.
[[nodiscard]] bool sameBounds(const std::optional<BoundingBox>& first, const BoundingBox& second)
{
    if (!first.has_value())
    {
        return false;
    }
    if (first->isEmpty() || second.isEmpty())
    {
        return first->isEmpty() == second.isEmpty();
    }
    return MathUtil::equals(first->min().x, second.min().x) &&
           MathUtil::equals(first->min().y, second.min().y) &&
           MathUtil::equals(first->min().z, second.min().z) &&
           MathUtil::equals(first->max().x, second.max().x) &&
           MathUtil::equals(first->max().y, second.max().y) &&
           MathUtil::equals(first->max().z, second.max().z);
}

/// The smallest change of distance for which the wheel moves the centre (Java's 1e-6f).
constexpr float kDistanceChangeLimit = 1e-6F;

/// The smallest |cos| between the view and the cursor's ray for which the plane is met (1e-6f).
constexpr float kParallelLimit = 1e-6F;

}  // namespace

CameraController::CameraController(Camera& camera, RocketRotation& rotation,
                                   const RenderingConfiguration& configuration,
                                   BoundsProvider                bounds)
  : m_camera{camera},
    m_rotation{rotation},
    m_configuration{configuration},
    m_bounds{std::move(bounds)}
{
}

void CameraController::initialize(double rocketLength, float aspectRatio)
{
    m_camera.setSideView();
    m_camera.setAspectRatio(aspectRatio);

    // The first centre of interest: half way along the rocket.
    const Vector3f centerOfInterest(
        static_cast<float>(rocketLength / 2.0 *
                           static_cast<double>(RenderingConstants::kWorldScale)),
        0.0F, 0.0F);
    m_camera.setCenterOfInterest(centerOfInterest);
    m_focusedDistance = m_camera.getDistance();
    m_rotation.updateRocketPivotFromCamera(m_camera);
}

void CameraController::focusOnRocket()
{
    if (!m_bounds)
    {
        return;
    }
    focusOnRocket(m_bounds());
}

void CameraController::refitOnRocketBoundsChange()
{
    if (!m_bounds)
    {
        return;
    }
    const BoundingBox bounds = m_bounds();
    if (sameBounds(m_lastFittedRocketBounds, bounds))
    {
        return;
    }
    focusOnRocket(bounds);
}

void CameraController::focusOnRocket(const BoundingBox& bounds)
{
    if (bounds.isEmpty())
    {
        return;
    }
    // bounds.min.multiply(WORLD_SCALE) and bounds.max.multiply(WORLD_SCALE), in double.
    const auto   worldScale = static_cast<double>(RenderingConstants::kWorldScale);
    const double minX       = bounds.min().x * worldScale;
    const double minY       = bounds.min().y * worldScale;
    const double minZ       = bounds.min().z * worldScale;
    const double maxX       = bounds.max().x * worldScale;
    const double maxY       = bounds.max().y * worldScale;
    const double maxZ       = bounds.max().z * worldScale;

    // 1. The centre of interest: the bounds' centre where the rocket's rotation takes it.
    const Vector3f localCenter(static_cast<float>((minX + maxX) * 0.5),
                               static_cast<float>((minY + maxY) * 0.5),
                               static_cast<float>((minZ + maxZ) * 0.5));
    Vector3f       rocketCenter;
    m_rotation.transformRocketPoint(localCenter, rocketCenter);
    m_camera.setCenterOfInterest(rocketCenter);

    // 2. The distance, from the bounds in the rocket's own space, so that a rocket drag cannot
    // change the distance of 100 %.
    const Vector3f dimensions(static_cast<float>(maxX - minX), static_cast<float>(maxY - minY),
                              static_cast<float>(maxZ - minZ));
    m_camera.fitBounds(dimensions);
    m_camera.resetViewOffset();
    m_focusedDistance        = m_camera.getDistance();
    m_lastFittedRocketBounds = bounds;
    m_zoomFitting            = true;
    m_rotation.updateRocketPivotFromCamera(m_camera);
    notifyCameraChanged();
}

void CameraController::resetView()
{
    m_camera.setSideView();
    m_camera.resetViewOffset();
    m_camera.update();
    m_rotation.updateRocketPivotFromCamera(m_camera);
    notifyCameraChanged();
}

void CameraController::handleScroll(float scrollDelta)
{
    m_camera.dolly(scrollDelta);
    m_zoomFitting = false;
    notifyCameraChanged();
}

void CameraController::handleScroll(float scrollDelta, int mouseX, int mouseY, int viewportWidth,
                                    int viewportHeight)
{
    const float previousDistance = m_camera.getDistance();
    m_camera.dolly(scrollDelta);
    m_zoomFitting           = false;
    const float newDistance = m_camera.getDistance();

    // The pivot moves only when the distance changed (not at a zoom limit).
    if (viewportWidth > 0 && viewportHeight > 0 &&
        std::abs(newDistance - previousDistance) > kDistanceChangeLimit)
    {
        const std::optional<Vector3f> cursorWorld =
            unprojectToCoIPlane(mouseX, mouseY, viewportWidth, viewportHeight);
        if (cursorWorld.has_value())
        {
            // Only the centre's x moves: the rocket lies along the world's x, as in the pan.
            const float factor           = 1.0F - (newDistance / previousDistance);
            Vector3f    centerOfInterest = m_camera.getCenterOfInterest();
            centerOfInterest.x += factor * (cursorWorld->x - centerOfInterest.x);
            m_camera.setCenterOfInterest(centerOfInterest);
        }
    }

    notifyCameraChanged();
}

std::optional<Vector3f> CameraController::unprojectToCoIPlane(int mouseX, int mouseY,
                                                              int viewportWidth,
                                                              int viewportHeight) const noexcept
{
    const float ndcX =
        ((2.0F * static_cast<float>(mouseX)) / static_cast<float>(viewportWidth)) - 1.0F;
    // Screen down is NDC up.
    const float ndcY =
        1.0F - ((2.0F * static_cast<float>(mouseY)) / static_cast<float>(viewportHeight));

    Matrix4f inverseViewProjection(m_camera.getProjectionMatrix());
    inverseViewProjection.mul(m_camera.getViewMatrix()).invert();

    Vector4f nearH(ndcX, ndcY, -1.0F, 1.0F);
    inverseViewProjection.transform(nearH);
    Vector4f farH(ndcX, ndcY, 1.0F, 1.0F);
    inverseViewProjection.transform(farH);
    nearH.div(nearH.w);
    farH.div(farH.w);

    const Vector3f rayOrigin(nearH.x, nearH.y, nearH.z);
    Vector3f       rayDirection(farH.x - nearH.x, farH.y - nearH.y, farH.z - nearH.z);
    rayDirection.normalize();

    // The plane through the visible look-at target (the pivot plus the view offset), its normal
    // the camera's forward direction.
    const Vector3f effectiveLookAt = m_camera.getEffectiveLookAt();
    const Vector3f cameraPosition  = m_camera.getPosition();
    Vector3f       planeNormal(effectiveLookAt);
    planeNormal.sub(cameraPosition).normalize();

    const float denominator = planeNormal.dot(rayDirection);
    if (std::abs(denominator) < kParallelLimit)
    {
        return std::nullopt;
    }

    Vector3f toTarget(effectiveLookAt);
    toTarget.sub(rayOrigin);
    const float t = planeNormal.dot(toTarget) / denominator;
    if (t < 0.0F)
    {
        return std::nullopt;
    }

    Vector3f point(rayDirection);
    point.mul(t).add(rayOrigin);
    return point;
}

void CameraController::handleOrbit(float dx, float dy)
{
    const float sensitivity = CameraConstants::kBaseViewRotationSensitivity *
                              m_configuration.getVisualEffects().getDragRotationSensitivity() *
                              computeZoomSensitivityFactor();
    m_camera.orbit(dx, dy, sensitivity);
    notifyCameraChanged();
}

void CameraController::handlePan(float dx, float dy, int viewportWidth, int viewportHeight)
{
    m_camera.pan(dx, dy, viewportWidth, viewportHeight);
    // The rocket's pivot follows the centre panned along the rocket.
    m_rotation.updateRocketPivotFromCamera(m_camera);
    notifyCameraChanged();
}

void CameraController::update() noexcept
{
    m_camera.update();
}

double CameraController::getZoomScale() const noexcept
{
    if (m_focusedDistance <= 0.0F)
    {
        return 1.0;
    }
    return static_cast<double>(m_focusedDistance / m_camera.getDistance());
}

void CameraController::setZoomScale(double scale)
{
    if (m_focusedDistance <= 0.0F || std::isnan(scale) || std::isinf(scale) || scale <= 0.0)
    {
        return;
    }
    m_camera.setDistance(static_cast<float>(static_cast<double>(m_focusedDistance) / scale));
    m_zoomFitting = std::abs(scale - 1.0) < 0.01;
    notifyCameraChanged();
}

bool CameraController::isZoomFitting() const noexcept
{
    if (m_focusedDistance <= 0.0F)
    {
        return true;
    }
    return m_zoomFitting;
}

void CameraController::resize(float newAspectRatio) noexcept
{
    m_camera.setAspectRatio(newAspectRatio);
}

float CameraController::computeZoomSensitivityFactor() const noexcept
{
    const double zoomScale = getZoomScale();
    if (zoomScale <= 1.0 || std::isnan(zoomScale) || std::isinf(zoomScale))
    {
        return 1.0F;
    }
    // Zoomed in, a camera degree spans more pixels: the drag turns less, but at least a quarter.
    return static_cast<float>(MathUtil::javaMax(0.25, 1.0 / zoomScale));
}

void CameraController::notifyCameraChanged() const
{
    m_cameraChanged.emit(m_camera);
}

}  // namespace QtRocket
