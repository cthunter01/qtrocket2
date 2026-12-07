#include "QtRocket/figure3d/Camera.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// Whether every entry of @p matrix is finite (JOML's Matrix4f.isFinite()).
[[nodiscard]] bool isFinite(const Matrix4f& matrix)
{
    return std::ranges::all_of(matrix.data(), [](float value) { return std::isfinite(value); });
}

/// The design view's camera (Scene3DOrchestrator.create()) of an 800 x 400 view.
[[nodiscard]] Camera designViewCamera()
{
    return Camera::builder()
        .withFieldOfView(MathUtil::javaToRadians(10.0))
        .withAspectRatio(2.0F)
        .withClippingPlanes(0.1F, 100.0F)
        .withFixedCenterOfInterest(false)
        .build();
}

// Port of CameraTest (OpenRocket's swing tests, figure3d/scene/graph). Not ported:
// getPositionReturnsDefensiveCopy (getPosition() returns a value: a C++ copy cannot move the eye).

TEST(Camera, FitBoundsUpdatesMinimumZoomForSmallBounds)
{
    // Port of CameraTest.fitBoundsUpdatesMinimumZoomForSmallBounds.
    Camera camera = Camera::builder().build();
    camera.setZoomLimits(CameraConstants::kDefaultMinZoom, CameraConstants::kDefaultMaxZoom);

    camera.fitBounds(Vector3f(0.01F, 0.01F, 0.01F));

    EXPECT_LT(camera.getDistance(), CameraConstants::kDefaultMinZoom)
        << "Small fitted bounds should not be clamped by the stale default minimum zoom";
}

TEST(Camera, FitBoundsAllowsZoomingOutToFivePercentScale)
{
    // Port of CameraTest.fitBoundsAllowsZoomingOutToFivePercentScale.
    Camera camera = Camera::builder().build();
    camera.fitBounds(Vector3f(10.0F, 2.0F, 2.0F));
    const float fittedDistance = camera.getDistance();

    camera.setDistance(std::numeric_limits<float>::max());

    EXPECT_NEAR(fittedDistance * 20.0F, camera.getDistance(), fittedDistance * 0.001F);
    EXPECT_NEAR(0.05F, fittedDistance / camera.getDistance(), 0.0001F)
        << "The 3D camera should support the zoom selector's smaller scales";
}

TEST(Camera, FittedDistanceDoesNotDependOnYaw)
{
    // Port of CameraTest.fittedDistanceDoesNotDependOnYaw.
    Camera         camera = Camera::builder().build();
    const Vector3f dimensions(10.0F, 2.0F, 1.0F);
    camera.setAngleY(0.35F);

    camera.setAngleX(0.0F);
    camera.update();
    camera.fitBounds(dimensions);
    const float sideDistance = camera.getDistance();

    camera.setAngleX(JomlMath::kPi / 2.0F);
    camera.update();
    camera.fitBounds(dimensions);
    const float endDistance = camera.getDistance();

    camera.setAngleX(JomlMath::kPi / 4.0F);
    camera.update();
    camera.fitBounds(dimensions);

    EXPECT_NEAR(sideDistance, endDistance, sideDistance * 0.0001F);
    EXPECT_NEAR(sideDistance, camera.getDistance(), sideDistance * 0.0001F);
}

TEST(Camera, OrbitCanCrossVerticalPolesByDefault)
{
    // Port of CameraTest.orbitCanCrossVerticalPolesByDefault.
    Camera camera = Camera::builder().build();
    camera.setSideView();

    camera.orbit(0.0F, static_cast<float>(MathUtil::javaToRadians(100.0)), 1.0F);
    camera.update();

    EXPECT_NEAR(MathUtil::javaToRadians(100.0), camera.getAngleY(), 0.0001);
    EXPECT_LT(camera.getPosition().z, 0.0F)
        << "Crossing 90 degrees should move the camera beyond the vertical pole";
    EXPECT_TRUE(isFinite(camera.getViewMatrix()))
        << "Crossing a vertical pole should keep the view transform valid";
}

TEST(Camera, OrbitHonorsExplicitPitchClamping)
{
    // Port of CameraTest.orbitHonorsExplicitPitchClamping.
    Camera camera = Camera::builder().build();
    camera.setSideView();
    camera.setPitchClampingEnabled(true);

    camera.orbit(0.0F, static_cast<float>(MathUtil::javaToRadians(100.0)), 1.0F);

    EXPECT_NEAR(CameraConstants::kMaxPitchAngle, camera.getAngleY(), 0.0001F);
}

// QtRocket's own tests of the port.

TEST(Camera, TheBuildersDefaultsAreCameraConstants)
{
    const Camera camera = Camera::builder().build();
    EXPECT_EQ(camera.getFieldOfView(), CameraConstants::kDefaultFieldOfView);
    EXPECT_EQ(camera.getAspectRatio(), 1.0F);
    EXPECT_EQ(camera.getDistance(), CameraConstants::kDefaultDistance);
    EXPECT_EQ(camera.getMinZoom(), CameraConstants::kDefaultMinZoom);
    EXPECT_EQ(camera.getMaxZoom(), CameraConstants::kDefaultMaxZoom);
    EXPECT_EQ(camera.getAngleX(), CameraConstants::kDefaultAngleX);
    EXPECT_EQ(camera.getAngleY(), CameraConstants::kDefaultAngleY);
    EXPECT_EQ(camera.getCenterOfInterest(), Vector3f());
    EXPECT_EQ(camera.getViewOffset(), Vector3f());
    // clamp(8 * 0.02, 0.002, 0.1) and max(100, 8 * 25).
    EXPECT_EQ(camera.getEffectiveNearPlane(), 0.1F);
    EXPECT_EQ(camera.getEffectiveFarPlane(), 200.0F);
    // The eye at distance 8 along (sin 25 cos 30, sin 30, cos 25 cos 30).
    const Vector3f eye = camera.getPosition();
    EXPECT_NEAR(
        eye.x,
        8.0 * std::sin(MathUtil::javaToRadians(25.0)) * std::cos(MathUtil::javaToRadians(30.0)),
        1e-5);
    EXPECT_NEAR(eye.y, 4.0, 1e-5);
    EXPECT_NEAR(
        eye.z,
        8.0 * std::cos(MathUtil::javaToRadians(25.0)) * std::cos(MathUtil::javaToRadians(30.0)),
        1e-5);
}

TEST(Camera, AFixedCentreOfInterestNeitherMovesNorPans)
{
    Camera camera = Camera::builder().build();
    camera.setCenterOfInterest(Vector3f(1.0F, 2.0F, 3.0F));
    camera.pan(50.0F, 50.0F, 800, 400);
    EXPECT_EQ(camera.getCenterOfInterest(), Vector3f());
    EXPECT_EQ(camera.getViewOffset(), Vector3f());

    Camera freeCentre = Camera::builder().withFixedCenterOfInterest(false).build();
    freeCentre.setCenterOfInterest(Vector3f(1.0F, 2.0F, 3.0F));
    EXPECT_EQ(freeCentre.getCenterOfInterest(), Vector3f(1.0F, 2.0F, 3.0F));
    EXPECT_EQ(freeCentre.getEffectiveLookAt(), Vector3f(1.0F, 2.0F, 3.0F));
}

TEST(Camera, TheClippingPlanesFollowTheDistance)
{
    Camera camera = designViewCamera();
    camera.setZoomLimits(0.01F, 10000.0F);
    camera.setDistance(1.0F);
    EXPECT_EQ(camera.getEffectiveNearPlane(), 0.02F);
    EXPECT_EQ(camera.getEffectiveFarPlane(), 100.0F);
    camera.setDistance(0.05F);
    EXPECT_EQ(camera.getEffectiveNearPlane(), 0.002F) << "the near plane's lower bound";
    camera.setDistance(1000.0F);
    EXPECT_EQ(camera.getEffectiveNearPlane(), 0.1F) << "the near plane given";
    EXPECT_EQ(camera.getEffectiveFarPlane(), 25000.0F);
    // The projection is JOML's perspective of those planes: m22 = (far + near) / (near - far).
    EXPECT_FLOAT_EQ(camera.getProjectionMatrix().m22(), (25000.1F) / (0.1F - 25000.0F));
}

TEST(Camera, TheViewMatrixChangesOnlyInUpdate)
{
    // Java's orbit() and pan() change the angles, the centre and the offset, dolly() the
    // projection: the eye and the view matrix wait for update() (the pins hold that: a pan moves
    // along the last update's axes).
    Camera camera = designViewCamera();
    camera.setSideView();
    camera.update();
    const Matrix4f view       = camera.getViewMatrix();
    const Matrix4f projection = camera.getProjectionMatrix();
    const Vector3f eye        = camera.getPosition();

    camera.orbit(10.0F, 5.0F, 0.01F);
    camera.pan(20.0F, -10.0F, 800, 400);
    EXPECT_EQ(camera.getViewMatrix(), view);
    EXPECT_EQ(camera.getPosition(), eye);
    camera.dolly(1.0F);
    EXPECT_EQ(camera.getViewMatrix(), view);
    EXPECT_NE(camera.getProjectionMatrix(), projection);

    camera.update();
    EXPECT_NE(camera.getViewMatrix(), view);
    EXPECT_NE(camera.getPosition(), eye);
    // Java's float arithmetic: 10 * 0.01f is a tie that rounds below 0.1f.
    EXPECT_EQ(camera.getAngleX(), 0.0F - (10.0F * 0.01F));
    EXPECT_EQ(camera.getAngleY(), 0.0F + (5.0F * 0.01F));
}

TEST(Camera, APanMovesTheCentreAlongTheRocketAndTheOffsetAcross)
{
    // From the side, the view's right is +x and its up +y: a drag to the right moves the rig left
    // (-x, the centre) and a drag down moves it up (+y, the offset).
    Camera camera = designViewCamera();
    camera.setSideView();
    camera.setCenterOfInterest(Vector3f(4.0F, 0.0F, 0.0F));
    camera.setZoomLimits(1.0F, 100.0F);
    camera.setDistance(30.0F);
    camera.pan(80.0F, 40.0F, 800, 400);
    // One pixel is 2 * 30 * tan(5 degrees) / 400 world units in both directions.
    const double perPixel = 2.0 * 30.0 * std::tan(MathUtil::javaToRadians(10.0) / 2.0) / 400.0;
    EXPECT_NEAR(camera.getCenterOfInterest().x, 4.0 - (80.0 * perPixel), 1e-5);
    EXPECT_EQ(camera.getCenterOfInterest().y, 0.0F);
    EXPECT_NEAR(camera.getViewOffset().y, 40.0 * perPixel, 1e-5);
    EXPECT_NEAR(camera.getViewOffset().z, 0.0, 1e-6);
    EXPECT_NEAR(camera.getEffectiveLookAt().y, 40.0 * perPixel, 1e-5);

    // An empty viewport pans nothing.
    const Vector3f centre = camera.getCenterOfInterest();
    camera.pan(80.0F, 40.0F, 0, 400);
    EXPECT_EQ(camera.getCenterOfInterest(), centre);
}

TEST(Camera, DollyAndSetDistanceStayWithinTheZoomLimits)
{
    Camera camera = designViewCamera();
    camera.setZoomLimits(2.0F, 40.0F);
    camera.setDistance(10.0F);
    camera.dolly(3.0F);
    EXPECT_EQ(camera.getDistance(), 7.0F);
    camera.dolly(-0.5F);
    EXPECT_EQ(camera.getDistance(), 7.5F) << "a fraction of a notch is a fraction of a step";
    camera.dolly(100.0F);
    EXPECT_EQ(camera.getDistance(), 2.0F);
    camera.setDistance(1000.0F);
    EXPECT_EQ(camera.getDistance(), 40.0F);
    camera.setZoomLimits(5.0F, 20.0F);
    EXPECT_EQ(camera.getDistance(), 20.0F) << "the distance follows the new limits";
}

TEST(Camera, RefusesZoomLimitsThatAreNoRange)
{
    // Java throws IllegalArgumentException: a programming error.
    Camera camera = designViewCamera();
    EXPECT_THROW(camera.setZoomLimits(-1.0F, 10.0F), BugError);
    EXPECT_THROW(camera.setZoomLimits(5.0F, 5.0F), BugError);
    EXPECT_THROW(camera.setZoomLimits(5.0F, 4.0F), BugError);
    EXPECT_EQ(camera.getMinZoom(), CameraConstants::kDefaultMinZoom);
    EXPECT_EQ(camera.getMaxZoom(), CameraConstants::kDefaultMaxZoom);
}

TEST(Camera, FitsTheBoxAtTheCurrentPitch)
{
    // A box 10 long, 2 high and 1 deep at a pitch of 0: the width's fit, sqrt(101) / 2 over
    // tan(5 degrees) * 2, wins over the height's, times 1.2.
    Camera camera = designViewCamera();
    camera.setSideView();
    camera.fitBounds(Vector3f(10.0F, 2.0F, 1.0F));
    const double tangent  = std::tan(MathUtil::javaToRadians(10.0) / 2.0);
    const double expected = std::sqrt(101.0) / 2.0 / (tangent * 2.0) * 1.2;
    EXPECT_NEAR(camera.getDistance(), expected, 1e-4);
    EXPECT_NEAR(camera.getMinZoom(), expected * 0.05, 1e-5);
    EXPECT_NEAR(camera.getMaxZoom(), expected * 20.0, 1e-3);

    // Seen from above (a pitch of 90 degrees) the height's fit takes the horizontal extent.
    camera.setAngleY(JomlMath::kPi / 2.0F);
    camera.fitBounds(Vector3f(10.0F, 2.0F, 1.0F));
    const double fromAbove = std::sqrt(101.0) / 2.0 / tangent * 1.2;
    EXPECT_NEAR(camera.getDistance(), fromAbove, 1e-3);

    // Nothing at all fits at the smallest distance.
    camera.fitBounds(Vector3f());
    EXPECT_EQ(camera.getDistance(), CameraConstants::kMinDistance);
    EXPECT_EQ(camera.getMinZoom(), CameraConstants::kMinDistance);
    EXPECT_EQ(camera.getMaxZoom(), CameraConstants::kMinDistance * 20.0F);
}

TEST(Camera, TheViewMatrixLooksFromTheEyeAtTheTarget)
{
    Camera camera = designViewCamera();
    camera.setAngleX(0.3F);
    camera.setAngleY(-0.2F);
    camera.setCenterOfInterest(Vector3f(4.0F, 0.5F, -0.25F));
    camera.update();
    // The eye goes to the origin and the target to (0, 0, -distance).
    Vector3f eye = camera.getPosition();
    camera.getViewMatrix().transformPosition(eye);
    EXPECT_NEAR(eye.x, 0.0, 1e-5);
    EXPECT_NEAR(eye.y, 0.0, 1e-5);
    EXPECT_NEAR(eye.z, 0.0, 1e-5);
    Vector3f target = camera.getEffectiveLookAt();
    camera.getViewMatrix().transformPosition(target);
    EXPECT_NEAR(target.x, 0.0, 1e-5);
    EXPECT_NEAR(target.y, 0.0, 1e-5);
    EXPECT_NEAR(target.z, -camera.getDistance(), 1e-5);
}

}  // namespace
}  // namespace QtRocket
