#include "QtRocket/figure3d/CameraController.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{
namespace
{

/// CameraControllerTest.createContext(): a free camera of aspect 1.6 (the builder's field of view
/// of 45 degrees), a scene of a rocket whose bounds the test changes, the controller initialized
/// (the test's mocked rocket has a length of 0).
class ControllerContext
{
public:
    explicit ControllerContext(const BoundingBox& initialBounds)
      : bounds{initialBounds},
        camera{Camera::builder().withAspectRatio(1.6F).withFixedCenterOfInterest(false).build()},
        controller{camera, rotation, configuration, [this] { return bounds; }}
    {
        controller.initialize(0.0, 1.6F);
    }

    BoundingBox            bounds;
    Camera                 camera;
    RenderingConfiguration configuration;
    RocketRotation         rotation;
    CameraController       controller;
};

/// The bounds of CameraControllerTest: 10 long, 2 high, 1 deep.
[[nodiscard]] BoundingBox tenMetreBounds()
{
    return {Coordinate(0.0, -1.0, -0.5), Coordinate(10.0, 1.0, 0.5)};
}

/// A provider of the fixed bounds @p bounds.
[[nodiscard]] CameraController::BoundsProvider fixedBounds(const BoundingBox& bounds)
{
    return [bounds] { return bounds; };
}

// Port of CameraControllerTest (OpenRocket's swing tests, figure3d/scene/controllers).

TEST(CameraController, UnchangedModelBoundsDoNotRefitAfterRocketRotation)
{
    // Port of CameraControllerTest.unchangedModelBoundsDoNotRefitAfterRocketRotation.
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    static_cast<void>(context.rotation.orbitRocket(JomlMath::kPi / 4.0F, 0.0F, 1.0F));
    context.camera.setDistance(context.camera.getDistance() * 1.1F);
    const float preservedDistance = context.camera.getDistance();

    context.controller.refitOnRocketBoundsChange();

    EXPECT_NEAR(preservedDistance, context.camera.getDistance(), preservedDistance * 0.0001F);
}

TEST(CameraController, ChangedModelBoundsRefitTheCamera)
{
    // Port of CameraControllerTest.changedModelBoundsRefitTheCamera.
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    const float originalDistance = context.camera.getDistance();
    context.bounds = BoundingBox(Coordinate(0.0, -1.0, -0.5), Coordinate(15.0, 1.0, 0.5));

    context.controller.refitOnRocketBoundsChange();

    EXPECT_GT(context.camera.getDistance(), originalDistance);
}

TEST(CameraController, FittedDistanceDoesNotDependOnRocketYaw)
{
    // Port of CameraControllerTest.fittedDistanceDoesNotDependOnRocketYaw.
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    const float sideDistance = context.camera.getDistance();
    static_cast<void>(context.rotation.orbitRocket(JomlMath::kPi / 4.0F, 0.0F, 1.0F));

    context.controller.focusOnRocket();

    EXPECT_NEAR(sideDistance, context.camera.getDistance(), sideDistance * 0.0001F);
}

TEST(CameraController, ExplicitCameraDistanceCanDisableFitTracking)
{
    // Port of CameraControllerTest.explicitCameraDistanceCanDisableFitTracking.
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    context.controller.setZoomFitting(false);

    EXPECT_FALSE(context.controller.isZoomFitting());
}

// QtRocket's own tests of the port.

TEST(CameraController, InitializeLooksAtTheRocketsMiddleFromTheSide)
{
    Camera camera = Camera::builder().withFixedCenterOfInterest(false).build();
    const RenderingConfiguration configuration;
    RocketRotation               rotation;
    CameraController controller(camera, rotation, configuration, fixedBounds(tenMetreBounds()));
    EXPECT_EQ(controller.getZoomScale(), 1.0) << "before any fit";
    EXPECT_TRUE(controller.isZoomFitting());

    controller.initialize(0.4, 2.0F);
    EXPECT_EQ(camera.getAngleX(), 0.0F);
    EXPECT_EQ(camera.getAngleY(), 0.0F);
    EXPECT_EQ(camera.getAspectRatio(), 2.0F);
    EXPECT_EQ(camera.getCenterOfInterest(), Vector3f(4.0F, 0.0F, 0.0F)) << "0.4 / 2 * 20";
    EXPECT_EQ(controller.getFocusedDistance(), camera.getDistance());
    EXPECT_EQ(rotation.getRocketRotationPivot(), Vector3f(4.0F, 0.0F, 0.0F));
}

TEST(CameraController, FocusingFitsTheBoundsCentre)
{
    ControllerContext context(BoundingBox(Coordinate(0.0, -0.1, -0.2), Coordinate(1.0, 0.3, 0.2)));
    context.controller.setZoomScale(2.0);
    EXPECT_FALSE(context.controller.isZoomFitting());

    context.controller.focusOnRocket();
    // The centre times 20.
    EXPECT_EQ(context.camera.getCenterOfInterest(), Vector3f(10.0F, 2.0F, 0.0F));
    EXPECT_EQ(context.camera.getViewOffset(), Vector3f());
    EXPECT_EQ(context.controller.getFocusedDistance(), context.camera.getDistance());
    EXPECT_EQ(context.controller.getZoomScale(), 1.0);
    EXPECT_TRUE(context.controller.isZoomFitting());
    EXPECT_EQ(context.rotation.getRocketRotationPivot(), Vector3f(10.0F, 0.0F, 0.0F));
}

TEST(CameraController, FocusingARotatedRocketCentresOnItsTurnedCentre)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    // The pivot is at x = 100 (the centre); a quarter turn of yaw takes x = 0 to z = 100.
    static_cast<void>(context.rotation.orbitRocket(JomlMath::kPi / 2.0F, 0.0F, 1.0F));
    context.bounds = BoundingBox(Coordinate(0.0, -1.0, -0.5), Coordinate(0.0, 1.0, 0.5));
    context.controller.focusOnRocket();
    const Vector3f centre = context.camera.getCenterOfInterest();
    EXPECT_NEAR(centre.x, 100.0, 1e-4);
    EXPECT_NEAR(centre.z, 100.0, 1e-4);
    EXPECT_EQ(context.rotation.getRocketRotationPivot().x, 100.0F) << "a rotated rocket keeps it";
}

TEST(CameraController, WithoutBoundsNothingIsFitted)
{
    Camera camera = Camera::builder().withFixedCenterOfInterest(false).build();
    const RenderingConfiguration configuration;
    RocketRotation               rotation;
    CameraController             controller(camera, rotation, configuration, {});
    controller.initialize(0.4, 1.0F);
    const float distance = camera.getDistance();
    controller.focusOnRocket();
    controller.refitOnRocketBoundsChange();
    EXPECT_EQ(camera.getDistance(), distance);
    EXPECT_EQ(camera.getCenterOfInterest(), Vector3f(4.0F, 0.0F, 0.0F));

    // An empty box (the core never gives one) is not fitted either.
    ControllerContext context(BoundingBox{});
    const float       initial = context.camera.getDistance();
    context.controller.focusOnRocket();
    EXPECT_EQ(context.camera.getDistance(), initial);
}

TEST(CameraController, TheZoomScaleIsTheFittedDistanceOverTheDistance)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    const float fitted = context.camera.getDistance();

    context.controller.setZoomScale(2.0);
    EXPECT_EQ(context.camera.getDistance(), static_cast<float>(static_cast<double>(fitted) / 2.0));
    EXPECT_EQ(context.controller.getZoomScale(),
              static_cast<double>(fitted / context.camera.getDistance()));
    EXPECT_FALSE(context.controller.isZoomFitting());

    // 5 % and 2000 % are the limits.
    context.controller.setZoomScale(0.01);
    EXPECT_NEAR(context.controller.getZoomScale(), 0.05, 1e-6);
    context.controller.setZoomScale(100.0);
    EXPECT_NEAR(context.controller.getZoomScale(), 20.0, 1e-4);

    // Within 1 % of 100 % fits again.
    context.controller.setZoomScale(1.005);
    EXPECT_TRUE(context.controller.isZoomFitting());

    // A scale that is no positive finite number changes nothing.
    const float distance = context.camera.getDistance();
    context.controller.setZoomScale(0.0);
    context.controller.setZoomScale(-2.0);
    context.controller.setZoomScale(std::numeric_limits<double>::quiet_NaN());
    context.controller.setZoomScale(std::numeric_limits<double>::infinity());
    EXPECT_EQ(context.camera.getDistance(), distance);
}

TEST(CameraController, ZoomingInSlowsTheDragDownToAQuarter)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    EXPECT_EQ(context.controller.computeZoomSensitivityFactor(), 1.0F);
    context.controller.setZoomScale(0.5);
    EXPECT_EQ(context.controller.computeZoomSensitivityFactor(), 1.0F) << "zoomed out";
    context.controller.setZoomScale(2.0);
    EXPECT_NEAR(context.controller.computeZoomSensitivityFactor(), 0.5, 1e-6);
    context.controller.setZoomScale(10.0);
    EXPECT_EQ(context.controller.computeZoomSensitivityFactor(), 0.25F);
}

TEST(CameraController, TheOrbitTakesTheSensitivityAndTheZoomFactor)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    context.configuration.getVisualEffects().setDragRotationSensitivity(2.0F);
    context.controller.handleOrbit(10.0F, 5.0F);
    EXPECT_EQ(context.camera.getAngleX(), 0.0F - (10.0F * (0.01F * 2.0F)));
    EXPECT_EQ(context.camera.getAngleY(), 0.0F + (5.0F * (0.01F * 2.0F)));

    context.controller.setZoomScale(2.0);
    const float factor = context.controller.computeZoomSensitivityFactor();
    const float before = context.camera.getAngleX();
    context.controller.handleOrbit(10.0F, 0.0F);
    EXPECT_EQ(context.camera.getAngleX(), before - (10.0F * (0.01F * 2.0F * factor)));
}

TEST(CameraController, ThePanMovesThePivotWhileTheRocketIsUnrotated)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    context.controller.update();
    context.controller.handlePan(100.0F, 0.0F, 800, 500);
    const float centreX = context.camera.getCenterOfInterest().x;
    EXPECT_LT(centreX, 100.0F) << "a drag to the right moves the view left";
    EXPECT_EQ(context.rotation.getRocketRotationPivot().x, centreX);

    static_cast<void>(context.rotation.orbitRocket(10.0F, 0.0F, 0.01F));
    context.controller.update();
    context.controller.handlePan(100.0F, 0.0F, 800, 500);
    EXPECT_LT(context.camera.getCenterOfInterest().x, centreX);
    EXPECT_EQ(context.rotation.getRocketRotationPivot().x, centreX) << "a rotated rocket keeps it";
}

TEST(CameraController, TheWheelMovesTowardsThePointUnderTheCursor)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    context.controller.update();
    const float fitted = context.camera.getDistance();

    // At the window's centre the point is the look-at target: the centre stays.
    context.controller.handleScroll(5.0F, 400, 250, 800, 500);
    EXPECT_EQ(context.camera.getDistance(), fitted - 5.0F);
    EXPECT_NEAR(context.camera.getCenterOfInterest().x, 100.0, 1e-3);
    EXPECT_FALSE(context.controller.isZoomFitting());

    // To the right, closer: the centre moves right by (1 - new / old) of the way.
    context.controller.update();
    context.controller.handleScroll(5.0F, 700, 250, 800, 500);
    EXPECT_GT(context.camera.getCenterOfInterest().x, 100.0F);

    // Without a window, or at a zoom limit, it stays.
    context.controller.update();
    float centreX = context.camera.getCenterOfInterest().x;
    context.controller.handleScroll(1.0F, 700, 250, 0, 0);
    EXPECT_EQ(context.camera.getCenterOfInterest().x, centreX);
    context.controller.setZoomScale(100.0);
    context.controller.update();
    centreX = context.camera.getCenterOfInterest().x;
    context.controller.handleScroll(1.0F, 700, 250, 800, 500);
    EXPECT_EQ(context.camera.getCenterOfInterest().x, centreX);

    // The plain wheel only dollies.
    context.controller.handleScroll(-2.0F);
    EXPECT_EQ(context.camera.getCenterOfInterest().x, centreX);
}

TEST(CameraController, ResetViewTurnsToTheSideAndKeepsTheDistance)
{
    ControllerContext context(tenMetreBounds());
    context.controller.focusOnRocket();
    context.controller.update();
    context.controller.handleOrbit(30.0F, 20.0F);
    context.controller.handlePan(0.0F, 40.0F, 800, 500);
    const float distance = context.camera.getDistance();

    context.controller.resetView();
    EXPECT_EQ(context.camera.getAngleX(), 0.0F);
    EXPECT_EQ(context.camera.getAngleY(), 0.0F);
    EXPECT_EQ(context.camera.getViewOffset(), Vector3f());
    EXPECT_EQ(context.camera.getDistance(), distance);
    // update() ran: the eye is on the side again.
    EXPECT_NEAR(context.camera.getPosition().x, context.camera.getCenterOfInterest().x, 1e-4);
}

TEST(CameraController, TellsItsListenersOfEveryChange)
{
    ControllerContext                             context(tenMetreBounds());
    int                                           changes = 0;
    const Signal<const Camera&>::ScopedConnection connection{
        context.controller.cameraChanged().connect([&changes, &context](const Camera& camera) {
            EXPECT_EQ(&camera, &context.camera);
            ++changes;
        })};
    context.controller.focusOnRocket();
    EXPECT_EQ(changes, 1);
    context.controller.refitOnRocketBoundsChange();
    EXPECT_EQ(changes, 1) << "the same bounds";
    context.controller.handleScroll(1.0F);
    context.controller.handleScroll(1.0F, 400, 250, 800, 500);
    context.controller.handleOrbit(1.0F, 1.0F);
    context.controller.handlePan(1.0F, 1.0F, 800, 500);
    context.controller.setZoomScale(1.5);
    context.controller.resetView();
    EXPECT_EQ(changes, 7);
    context.controller.resize(1.0F);
    context.controller.update();
    context.controller.setZoomScale(-1.0);
    context.controller.setZoomFitting(true);
    EXPECT_EQ(changes, 7) << "resize(), update() and refused or silent changes do not tell";
}

// CameraController.initialize() changes the camera (the side view, the aspect, the centre of
// interest) and tells no listener, as Java's.
TEST(CameraController, InitializingTellsNoListener)
{
    ControllerContext                             context(tenMetreBounds());
    int                                           changes = 0;
    const Signal<const Camera&>::ScopedConnection connection{
        context.controller.cameraChanged().connect([&changes](const Camera&) { ++changes; })};
    context.controller.initialize(5.0, 2.0F);
    EXPECT_EQ(context.camera.getCenterOfInterest().x, static_cast<float>(5.0 / 2.0 * 20.0));
    EXPECT_EQ(context.camera.getAspectRatio(), 2.0F);
    EXPECT_EQ(changes, 0);
}

}  // namespace
}  // namespace QtRocket
