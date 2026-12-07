#include "QtRocket/figure3d/SceneInput.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

// SceneInput: the 3D view's mouse and keys (OpenRocket's DefaultSceneInputProcessor) on the
// camera, the rocket's rotation with its scene objects and the main light, and the rotation pivot
// marker's position (CameraPointOfInterestPass.getMarkerPosition()).

namespace QtRocket
{
namespace
{

using Button   = SceneInput::Button;
using DragMode = SceneInput::DragMode;

/// The component whose parts the tests' scene draws, and the mount of its motor.
constexpr Uuid kTube  = Uuid::fromSigned(1, 1);
constexpr Uuid kMount = Uuid::fromSigned(2, 2);

/// The object indices of sceneObjects().
constexpr std::size_t kOuterPart  = 0;
constexpr std::size_t kInnerPart  = 1;
constexpr std::size_t kMotor      = 2;
constexpr std::size_t kAxis       = 3;
constexpr std::size_t kVisualizer = 4;

/// The rocket's aerodynamic bounds in the tests (m): 0.6 long, 4 cm across.
[[nodiscard]] BoundingBox rocketBounds()
{
    return {Coordinate(0.0, -0.02, -0.02), Coordinate(0.6, 0.02, 0.02)};
}

/// A model matrix as the mesh builder makes one, at @p x along the rocket (world units).
[[nodiscard]] Matrix4f partMatrix(float x)
{
    Matrix4f matrix;
    matrix.translate(Vector3f{x, 0.0F, -0.5F}).rotateX(-0.25F).scale(20.0F);
    return matrix;
}

/// The scene's objects in the tests: the outer and inner parts of a component, the motor of its
/// mount (rocket objects), an origin axis and a light's visualizer (not the rocket's).
[[nodiscard]] std::vector<SceneObject> sceneObjects()
{
    const std::shared_ptr<const Mesh> mesh = std::make_shared<const Mesh>();
    std::vector<SceneObject>          objects;
    objects.push_back(SceneObject::componentPart(kTube, ComponentAppearanceRole::PRIMARY, mesh,
                                                 partMatrix(2.0F), Material3D{},
                                                 MaterialSubject{}));
    objects.push_back(SceneObject::componentPart(kTube, ComponentAppearanceRole::SECONDARY, mesh,
                                                 partMatrix(2.0F), Material3D{},
                                                 MaterialSubject{}));
    objects.push_back(SceneObject::motorInstance(kMount, Test::motorA8(), mesh, partMatrix(9.0F),
                                                 Material3D{}, MaterialSubject{}));
    objects.push_back(SceneObject::originAxis(mesh, Material3D{}, true));
    objects.push_back(
        SceneObject::lightVisualizer(mesh, Vector3f{1.0F, 2.0F, 3.0F}, Material3D{}, true));
    return objects;
}

/// The design view's camera (Scene3DOrchestrator.create()) for @p viewport.
[[nodiscard]] Camera designViewCamera(const ViewportDimensions& viewport)
{
    return Camera::builder()
        .withFieldOfView(MathUtil::javaToRadians(10.0))
        .withAspectRatio(viewport.getAspectRatio())
        .withClippingPlanes(0.1F, 100.0F)
        .withFixedCenterOfInterest(false)
        .build();
}

/// The design view's 3D scene as Scene3DOrchestrator and GLScenePanel.createScene() make it, in a
/// window of 800 x 400 whose framebuffer is 1000 x 500 (a display scale of 1.25): the camera,
/// the rotation, the light, the controller (which counts the times it asks for the bounds: every
/// fit asks), the objects of sceneObjects() with the rotation applied, fitted, one frame; and the
/// scene input over them.
class InputScene
{
public:
    InputScene()
      : camera{designViewCamera(viewport)},
        lights{configuration.getVisualEffects()},
        controller{camera, rotation, configuration,
                   [this] {
                       ++boundsRequests;
                       return bounds;
                   }},
        input{controller,    rotation, lights,
              configuration, viewport, [this] { return std::span<SceneObject>(objects); }}
    {
        createScene();
    }

    BoundingBox              bounds{rocketBounds()};
    int                      boundsRequests{0};
    ViewportDimensions       viewport{800, 400, 1000, 500};
    RenderingConfiguration   configuration;
    Camera                   camera;
    RocketRotation           rotation;
    LightModel               lights;
    CameraController         controller;
    std::vector<SceneObject> objects{sceneObjects()};
    SceneInput               input;

private:
    /// CameraController.initialize(), the objects with the rotation (GLScenePanel.createScene()'s
    /// rebuild), focusOnRocket() and the first frame; the bounds' count starts after them.
    void createScene()
    {
        controller.initialize(bounds.max().x - bounds.min().x, viewport.getAspectRatio());
        rotation.applyRocketRotationToRocketObjects(objects);
        controller.focusOnRocket();
        controller.update();
        boundsRequests = 0;
    }
};

/// The largest difference between two matrices' entries relative to the second's (at least 1):
/// the world-scaled model matrices hold entries of 20, whose floats are 2e-6 apart.
[[nodiscard]] float largestRelativeEntryDifference(const Matrix4f& a, const Matrix4f& b)
{
    float largest = 0.0F;
    for (std::size_t i = 0; i < a.data().size(); ++i)
    {
        const float scale = std::max(1.0F, std::abs(b.data().at(i)));
        largest           = std::max(largest, std::abs(a.data().at(i) - b.data().at(i)) / scale);
    }
    return largest;
}

/// Whether the two scenes' objects have the same model matrices, values and properties.
[[nodiscard]] bool sameModelMatrices(std::span<const SceneObject> a, std::span<const SceneObject> b)
{
    return std::ranges::equal(a, b, [](const SceneObject& first, const SceneObject& second) {
        return first.getModelMatrix() == second.getModelMatrix();
    });
}

/// Whether the two cameras are in the same state: the angles, the distance, the centre, the
/// offset, the eye and the matrices.
[[nodiscard]] bool sameCamera(const Camera& a, const Camera& b)
{
    return a.getAngleX() == b.getAngleX() && a.getAngleY() == b.getAngleY() &&
           a.getDistance() == b.getDistance() &&
           a.getCenterOfInterest() == b.getCenterOfInterest() &&
           a.getViewOffset() == b.getViewOffset() && a.getPosition() == b.getPosition() &&
           a.getViewMatrix() == b.getViewMatrix() &&
           a.getProjectionMatrix() == b.getProjectionMatrix();
}

/// The largest relative difference between the model matrices' entries of two scenes' objects.
[[nodiscard]] float largestObjectDifference(std::span<const SceneObject> a,
                                            std::span<const SceneObject> b)
{
    float largest = 0.0F;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
    {
        largest = std::max(
            largest, largestRelativeEntryDifference(a[i].getModelMatrix(), b[i].getModelMatrix()));
    }
    return largest;
}

/// A bounds provider of a controller that counts the times it is asked (every fit asks).
class CountingBounds
{
public:
    explicit CountingBounds(int& requests) noexcept : m_requests{&requests} { }

    [[nodiscard]] BoundingBox operator()() const
    {
        ++*m_requests;
        return rocketBounds();
    }

private:
    int* m_requests;
};

/// A slot that counts its calls.
class CallCounter
{
public:
    explicit CallCounter(int& calls) noexcept : m_calls{&calls} { }

    void operator()(const Camera& /*camera*/) const noexcept { ++*m_calls; }
    void operator()(std::size_t lightIndex) const
    {
        EXPECT_EQ(lightIndex, 0U) << "the main light";
        ++*m_calls;
    }

private:
    int* m_calls;
};

/// The twin's rotation by (@p dx, @p dy) as Java's scene makes it, the pivot taken from the camera
/// first (a new drag), and the increment applied to its rocket objects.
void orbitTwin(InputScene& twin, float dx, float dy, float sensitivity)
{
    twin.rotation.updateRocketPivotFromCamera(twin.camera);
    ASSERT_TRUE(twin.rotation.orbitRocket(dx, dy, sensitivity));
    for (SceneObject& object : twin.objects)
    {
        if (object.isRocketObject())
        {
            twin.rotation.applyIncrementalTransformTo(object.getModelMatrix());
        }
    }
}

// Port of DefaultSceneInputProcessorTest (OpenRocket's swing tests, figure3d/scene/controllers).

TEST(SceneInput, RotatingRocketDoesNotTriggerRefit)
{
    // Port of DefaultSceneInputProcessorTest.rotatingRocketDoesNotTriggerRefit: a new rotation
    // drag of (12, 6) with "Rotate rocket when dragging" on, on the builder's camera of aspect 1
    // with a free centre, never fits the camera again. Java verifies that its mocked controls'
    // focusOnRocket() is never called; here every fit (focusOnRocket(),
    // refitOnRocketBoundsChange()) asks the bounds, which are never asked for. Java's mocked
    // controls give a zoom factor of 0 (Mockito's default), so its rocket does not turn; QtRocket's
    // real controller, never fitted, gives 1.
    RenderingConfiguration configuration;
    configuration.getVisualEffects().setRotateRocketOnDrag(true);
    Camera camera =
        Camera::builder().withAspectRatio(1.0F).withFixedCenterOfInterest(false).build();
    RocketRotation   rotation;
    LightModel       lights(configuration.getVisualEffects());
    int              boundsRequests = 0;
    CameraController controller(camera, rotation, configuration, CountingBounds(boundsRequests));
    // Java's processor was given no viewport (a drag reads it only to pan).
    const ViewportDimensions viewport(0, 0, 0, 0);
    SceneInput               input(controller, rotation, lights, configuration, viewport, {});
    const float              distance = camera.getDistance();

    input.drag(12.0F, 6.0F, DragMode::ROTATE, true);

    EXPECT_EQ(boundsRequests, 0);
    EXPECT_EQ(camera.getDistance(), distance);
    EXPECT_TRUE(controller.isZoomFitting());
    EXPECT_EQ(rotation.getYaw(), 12.0F * (0.01F * 1.0F * 1.0F));
    EXPECT_EQ(rotation.getRoll(), 6.0F * (0.01F * 1.0F * 1.0F));
}

// Port of CameraPointOfInterestPassTest (OpenRocket's swing tests, figure3d/rendering/passes):
// where the rotation pivot marker stands. Its third case, markerReflectsExplicitScenePivotOverride,
// tests the Photo Studio's pivot override, which is not ported.

TEST(SceneInput, RocketRotationModeUsesScenePivot)
{
    // Port of CameraPointOfInterestPassTest.rocketRotationModeUsesScenePivot: the pivot taken from
    // the centre (5, 0, 0), then a vertical pan, which moves the look-at target off the rocket's
    // axis: the marker stays at the pivot.
    Camera camera =
        Camera::builder().withAspectRatio(1.6F).withFixedCenterOfInterest(false).build();
    RocketRotation rotation;
    camera.setCenterOfInterest(Vector3f(5.0F, 0.0F, 0.0F));
    rotation.updateRocketPivotFromCamera(camera);
    camera.pan(0.0F, 100.0F, 1000, 500);
    camera.update();

    const Vector3f markerPosition = SceneInput::markerPosition(rotation, camera, true);

    EXPECT_EQ(rotation.getRocketRotationPivot(), markerPosition);
    EXPECT_NE(camera.getEffectiveLookAt(), markerPosition)
        << "The camera look-at target always projects to screen center and is not the rotation "
           "pivot";
}

TEST(SceneInput, CameraOrbitModeUsesEffectiveLookAtTarget)
{
    // Port of CameraPointOfInterestPassTest.cameraOrbitModeUsesEffectiveLookAtTarget.
    Camera camera =
        Camera::builder().withAspectRatio(1.6F).withFixedCenterOfInterest(false).build();
    const RocketRotation rotation;
    camera.setCenterOfInterest(Vector3f(5.0F, 0.0F, 0.0F));
    camera.pan(0.0F, 100.0F, 1000, 500);

    EXPECT_EQ(camera.getEffectiveLookAt(), SceneInput::markerPosition(rotation, camera, false));
}

TEST(SceneInput, TheMarkerFollowsTheConfigurationsDragMode)
{
    // getMarkerPosition() reads "Rotate rocket when dragging" at each call.
    InputScene scene;
    scene.input.drag(0.0F, -60.0F, DragMode::PAN, true);
    ASSERT_NE(scene.rotation.getRocketRotationPivot(), scene.camera.getEffectiveLookAt());

    EXPECT_EQ(scene.input.getMarkerPosition(), scene.rotation.getRocketRotationPivot());
    scene.configuration.getVisualEffects().setRotateRocketOnDrag(false);
    EXPECT_EQ(scene.input.getMarkerPosition(), scene.camera.getEffectiveLookAt());
}

TEST(SceneInput, TheDragModesFollowTheButtonAndTheModifiers)
{
    // GLScenePanel.CanvasMouseHandler.updateDragMode(): the right button or Alt turns the light,
    // whatever else is held; else the middle button, Ctrl or the pan mode pan; else the left
    // button turns the rocket.
    EXPECT_EQ(SceneInput::dragModeOf(Button::LEFT, false, false, false), DragMode::ROTATE);
    EXPECT_EQ(SceneInput::dragModeOf(Button::MIDDLE, false, false, false), DragMode::PAN);
    EXPECT_EQ(SceneInput::dragModeOf(Button::RIGHT, false, false, false), DragMode::LIGHT);
    EXPECT_EQ(SceneInput::dragModeOf(Button::LEFT, true, false, false), DragMode::LIGHT);
    EXPECT_EQ(SceneInput::dragModeOf(Button::LEFT, false, true, false), DragMode::PAN);
    EXPECT_EQ(SceneInput::dragModeOf(Button::LEFT, false, false, true), DragMode::PAN);
    EXPECT_EQ(SceneInput::dragModeOf(Button::MIDDLE, true, false, false), DragMode::LIGHT);
    EXPECT_EQ(SceneInput::dragModeOf(Button::RIGHT, false, true, true), DragMode::LIGHT);
    EXPECT_EQ(SceneInput::dragModeOf(Button::LEFT, true, true, true), DragMode::LIGHT);
}

TEST(SceneInput, ARotationDragTurnsTheRocketObjectsAlone)
{
    // Scene.orbitRocket(): the yaw and the roll by 0.01 radian per pixel at 100 %, and every
    // rocket object (the component's parts, the motor) premultiplied by the increment; the origin
    // axis and the light's visualizer stay, and so does the camera.
    InputScene                     scene;
    InputScene                     twin;
    const std::vector<SceneObject> unrotated = scene.objects;

    scene.input.drag(120.0F, 40.0F, DragMode::ROTATE, true);
    orbitTwin(twin, 120.0F, 40.0F, 0.01F * 1.0F * 1.0F);

    EXPECT_EQ(scene.rotation.getYaw(), twin.rotation.getYaw());
    EXPECT_EQ(scene.rotation.getRoll(), twin.rotation.getRoll());
    EXPECT_TRUE(sameModelMatrices(scene.objects, twin.objects));
    EXPECT_NE(scene.objects.at(kOuterPart).getModelMatrix(),
              unrotated.at(kOuterPart).getModelMatrix());
    EXPECT_NE(scene.objects.at(kInnerPart).getModelMatrix(),
              unrotated.at(kInnerPart).getModelMatrix());
    EXPECT_NE(scene.objects.at(kMotor).getModelMatrix(), unrotated.at(kMotor).getModelMatrix());
    EXPECT_EQ(scene.objects.at(kAxis).getModelMatrix(), unrotated.at(kAxis).getModelMatrix());
    EXPECT_EQ(scene.objects.at(kVisualizer).getModelMatrix(),
              unrotated.at(kVisualizer).getModelMatrix());
    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));
    EXPECT_TRUE(scene.controller.isZoomFitting());
    EXPECT_EQ(scene.boundsRequests, 0);
}

TEST(SceneInput, OnlyANewDragTakesThePivotFromTheCamera)
{
    // The wheel moves the centre towards the cursor and leaves the pivot; the drag that follows
    // takes the centre as its pivot only when it is a new drag (dragJustStarted).
    InputScene newDrag;
    InputScene continued;
    newDrag.input.scroll(5.0F, 700, 200);
    continued.input.scroll(5.0F, 700, 200);
    const Vector3f fittedPivot = newDrag.rotation.getRocketRotationPivot();
    ASSERT_NE(newDrag.camera.getCenterOfInterest().x, fittedPivot.x);

    newDrag.input.drag(30.0F, 0.0F, DragMode::ROTATE, true);
    continued.input.drag(30.0F, 0.0F, DragMode::ROTATE, false);

    EXPECT_EQ(newDrag.rotation.getRocketRotationPivot(),
              Vector3f(newDrag.camera.getCenterOfInterest().x, 0.0F, 0.0F));
    EXPECT_EQ(continued.rotation.getRocketRotationPivot(), fittedPivot);
    // While the rocket is turned, even a new drag keeps the pivot.
    newDrag.input.scroll(-3.0F, 100, 200);
    const Vector3f turnedPivot = newDrag.rotation.getRocketRotationPivot();
    newDrag.input.drag(30.0F, 0.0F, DragMode::ROTATE, true);
    EXPECT_EQ(newDrag.rotation.getRocketRotationPivot(), turnedPivot);
}

TEST(SceneInput, TheRocketDragSensitivityIsThePreferenceTimesTheZoomFactor)
{
    // 0.01 radian per pixel, times "3D drag sensitivity", times the zoom factor (max(0.25, 1 /
    // scale) above 100 %), in float in that order.
    InputScene scene;
    EXPECT_EQ(scene.input.rocketDragSensitivity(), 0.01F * 1.0F * 1.0F);
    scene.configuration.getVisualEffects().setDragRotationSensitivity(2.5F);
    scene.controller.setZoomScale(2.0);
    const float factor = scene.controller.computeZoomSensitivityFactor();
    EXPECT_NEAR(factor, 0.5F, 1e-6F);
    EXPECT_EQ(scene.input.rocketDragSensitivity(),
              CameraConstants::kBaseRocketRotationSensitivity * 2.5F * factor);

    scene.input.drag(10.0F, -4.0F, DragMode::ROTATE, true);
    EXPECT_EQ(scene.rotation.getYaw(), 0.0F + (10.0F * (0.01F * 2.5F * factor)));
    EXPECT_EQ(scene.rotation.getRoll(), 0.0F + (-4.0F * (0.01F * 2.5F * factor)));
}

TEST(SceneInput, WithoutRocketRotationTheCameraOrbits)
{
    // "Rotate rocket when dragging" off: CameraController.handleOrbit(), then the frame's update();
    // the rocket and its objects stay.
    InputScene scene;
    InputScene twin;
    scene.configuration.getVisualEffects().setRotateRocketOnDrag(false);
    twin.configuration.getVisualEffects().setRotateRocketOnDrag(false);

    scene.input.drag(100.0F, 50.0F, DragMode::ROTATE, true);
    twin.controller.handleOrbit(100.0F, 50.0F);
    twin.controller.update();

    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));
    EXPECT_NE(scene.camera.getAngleX(), 0.0F);
    EXPECT_EQ(scene.rotation.getYaw(), 0.0F);
    EXPECT_EQ(scene.rotation.getRoll(), 0.0F);
    EXPECT_TRUE(sameModelMatrices(scene.objects, sceneObjects()));
}

TEST(SceneInput, APanReadsTheWindowsSize)
{
    // CameraController.handlePan() with the window's size (800 x 400), never the framebuffer's
    // (1000 x 500); the pivot follows the centre while the rocket is unrotated.
    InputScene scene;
    InputScene twin;
    InputScene framebuffer;

    scene.input.drag(50.0F, -30.0F, DragMode::PAN, true);
    twin.controller.handlePan(50.0F, -30.0F, 800, 400);
    twin.controller.update();
    framebuffer.controller.handlePan(50.0F, -30.0F, 1000, 500);
    framebuffer.controller.update();

    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));
    EXPECT_FALSE(sameCamera(scene.camera, framebuffer.camera));
    EXPECT_EQ(scene.rotation.getRocketRotationPivot(),
              Vector3f(scene.camera.getCenterOfInterest().x, 0.0F, 0.0F));
    EXPECT_EQ(scene.rotation.getYaw(), 0.0F);
    EXPECT_TRUE(sameModelMatrices(scene.objects, sceneObjects()));
}

TEST(SceneInput, ALightDragTurnsTheMainLightAlone)
{
    // LightModel::rotateMainLight() by the pixels at a fixed 0.01 radian per pixel: neither the
    // drag sensitivity nor the zoom applies, and the camera and the rocket stay.
    InputScene scene;
    InputScene twin;
    scene.configuration.getVisualEffects().setDragRotationSensitivity(2.5F);
    scene.controller.setZoomScale(2.0);
    scene.controller.update();
    twin.controller.setZoomScale(2.0);
    twin.controller.update();
    int                                         changes = 0;
    const Signal<std::size_t>::ScopedConnection connection{
        scene.lights.lightChanged().connect(CallCounter(changes))};

    scene.input.drag(80.0F, -40.0F, DragMode::LIGHT, true);
    twin.lights.rotateMainLight(80.0F, -40.0F);

    EXPECT_EQ(scene.lights.getLight(0).getDirection(), twin.lights.getLight(0).getDirection());
    EXPECT_NE(scene.lights.getLight(0).getDirection(),
              LightModel::designViewLight().getDirection());
    EXPECT_EQ(changes, 1);
    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));
    EXPECT_EQ(scene.rotation.getYaw(), 0.0F);
    EXPECT_TRUE(sameModelMatrices(scene.objects, twin.objects));
}

TEST(SceneInput, ADragOfNoPixelsDoesNothing)
{
    // processMouseDragInput() skips a frame without movement: a light drag of (0, 0) would still
    // renormalize the light and change its last bits (LightModel's rule).
    InputScene       scene;
    const InputScene twin;

    scene.input.drag(0.0F, 0.0F, DragMode::LIGHT, true);
    scene.input.drag(0.0F, -0.0F, DragMode::PAN, true);
    scene.input.drag(0.0F, 0.0F, DragMode::ROTATE, true);
    scene.configuration.getVisualEffects().setRotateRocketOnDrag(false);
    scene.input.drag(-0.0F, 0.0F, DragMode::ROTATE, true);

    EXPECT_EQ(scene.lights.getLight(0).getDirection(), twin.lights.getLight(0).getDirection());
    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));
    EXPECT_EQ(scene.rotation.getRotationMatrix(), twin.rotation.getRotationMatrix());
    EXPECT_TRUE(sameModelMatrices(scene.objects, twin.objects));
}

TEST(SceneInput, ALightDragNeedsALight)
{
    // Java's getLight(0) throws IndexOutOfBoundsException on a scene without lights.
    const RenderingConfiguration configuration;
    Camera                   camera = Camera::builder().withFixedCenterOfInterest(false).build();
    RocketRotation           rotation;
    LightModel               lights;
    CameraController         controller(camera, rotation, configuration, {});
    const ViewportDimensions viewport(800, 400, 800, 400);
    SceneInput               input(controller, rotation, lights, configuration, viewport, {});

    EXPECT_THROW(input.drag(1.0F, 0.0F, DragMode::LIGHT, true), BugError);
    EXPECT_NO_THROW(input.drag(0.0F, 0.0F, DragMode::LIGHT, true));
}

TEST(SceneInput, TheWheelReadsTheWindowsCoordinates)
{
    // CameraController.handleScroll() with the cursor and the size in window pixels: one world
    // unit per notch, a fraction of a notch accepted (U-M6-2); no notch, no change.
    InputScene                                    scene;
    InputScene                                    twin;
    int                                           changes = 0;
    const Signal<const Camera&>::ScopedConnection connection{
        scene.controller.cameraChanged().connect(CallCounter(changes))};

    scene.input.scroll(0.0F, 600, 200);
    EXPECT_EQ(changes, 0);
    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));

    scene.input.scroll(-1.0F, 600, 200);
    twin.controller.handleScroll(-1.0F, 600, 200, 800, 400);
    twin.controller.update();
    EXPECT_EQ(changes, 1);
    EXPECT_TRUE(sameCamera(scene.camera, twin.camera));
    EXPECT_FALSE(scene.controller.isZoomFitting());

    const float distance = scene.camera.getDistance();
    scene.input.scroll(0.5F, 600, 200);
    EXPECT_EQ(scene.camera.getDistance(), distance - 0.5F);
    EXPECT_EQ(scene.boundsRequests, 0);
}

TEST(SceneInput, FRefitsAndKeepsTheAngles)
{
    // The F key: CameraController.focusOnRocket() at the camera's angles, the rocket's rotation
    // kept.
    InputScene scene;
    scene.input.drag(40.0F, 10.0F, DragMode::ROTATE, true);
    scene.configuration.getVisualEffects().setRotateRocketOnDrag(false);
    scene.input.drag(30.0F, -20.0F, DragMode::ROTATE, true);
    scene.input.scroll(3.0F, 600, 200);
    const float    yaw       = scene.camera.getAngleX();
    const float    pitch     = scene.camera.getAngleY();
    const float    rocketYaw = scene.rotation.getYaw();
    const Matrix4f objectMatrix(scene.objects.at(kOuterPart).getModelMatrix());
    ASSERT_FALSE(scene.controller.isZoomFitting());

    scene.input.focusOnRocket();

    EXPECT_EQ(scene.boundsRequests, 1);
    EXPECT_TRUE(scene.controller.isZoomFitting());
    EXPECT_EQ(scene.camera.getDistance(), scene.controller.getFocusedDistance());
    EXPECT_EQ(scene.camera.getAngleX(), yaw);
    EXPECT_EQ(scene.camera.getAngleY(), pitch);
    EXPECT_EQ(scene.rotation.getYaw(), rocketYaw);
    EXPECT_EQ(scene.objects.at(kOuterPart).getModelMatrix(), objectMatrix);
}

TEST(SceneInput, ZoomToFitUndoesTheRotationAndTheView)
{
    // Scene3DOrchestrator.resetViewAndFocusOnRocket(): the rocket turned back (its objects with
    // it), the side view, the camera fitted.
    InputScene                     scene;
    const std::vector<SceneObject> unrotated = scene.objects;
    scene.input.drag(120.0F, 40.0F, DragMode::ROTATE, true);
    scene.input.drag(-35.0F, 70.0F, DragMode::ROTATE, false);
    scene.configuration.getVisualEffects().setRotateRocketOnDrag(false);
    scene.input.drag(100.0F, 50.0F, DragMode::ROTATE, true);
    scene.input.drag(20.0F, -10.0F, DragMode::PAN, true);
    scene.input.scroll(2.0F, 600, 200);

    scene.input.resetViewAndFocusOnRocket();

    EXPECT_EQ(scene.rotation.getYaw(), 0.0F);
    EXPECT_EQ(scene.rotation.getRoll(), 0.0F);
    EXPECT_LT(largestObjectDifference(scene.objects, unrotated), 1e-5F);
    EXPECT_EQ(scene.objects.at(kAxis).getModelMatrix(), unrotated.at(kAxis).getModelMatrix());
    EXPECT_EQ(scene.camera.getAngleX(), 0.0F);
    EXPECT_EQ(scene.camera.getAngleY(), 0.0F);
    EXPECT_EQ(scene.camera.getViewOffset(), Vector3f());
    EXPECT_TRUE(scene.controller.isZoomFitting());
    EXPECT_EQ(scene.boundsRequests, 1);

    // The fitted scene of a new view: the same camera.
    const InputScene fresh;
    EXPECT_TRUE(sameCamera(scene.camera, fresh.camera));
}

TEST(SceneInput, EveryCallIsAFrame)
{
    // Each call ends as Java's frame does, with the camera's update(): the eye and the view
    // matrix follow an orbit at once, and the next pan moves along the new axes.
    InputScene scene;
    scene.configuration.getVisualEffects().setRotateRocketOnDrag(false);
    const Vector3f eye = scene.camera.getPosition();

    scene.input.drag(100.0F, 50.0F, DragMode::ROTATE, true);

    EXPECT_NE(scene.camera.getPosition(), eye);
    Camera updated = scene.camera;
    updated.update();
    EXPECT_TRUE(sameCamera(scene.camera, updated));
}

}  // namespace
}  // namespace QtRocket
