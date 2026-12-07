// QtRocket's 3D camera, its controller, the rocket's drag rotation and the scene input against the
// gui-pins family figure3d-scene (README.md, "figure3d-scene"): the design view's camera as
// OpenRocket makes it (Scene3DOrchestrator.create(), CameraController.initialize(),
// focusOnRocket(), a frame) on the pinned bounds of every design and case, and the camera through
// the family's 19 steps, the probe's input (ScenePinsProbe.steps()) handed to SceneInput as the
// GUI's interaction hands it a QWidget's events (a drag's button, the wheel's notches at a window
// point, F, zoom to fit), which turns the controller, the rocket rotation and the light model as
// OpenRocket's DefaultSceneInputProcessor does; the rotation pivot marker is SceneInput's
// (CameraPointOfInterestPass.getMarkerPosition()). And the two scenes of
// CameraPointOfInterestPassTest (cases.json's markers). The picks, which need the meshes, are
// Figure3DSceneGolden's (part S3).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

using Mismatches = std::vector<std::string>;

/// The window every run starts in (ScenePinsProbe's WIDTH x HEIGHT).
constexpr int kRunWindowWidth  = 800;
constexpr int kRunWindowHeight = 400;

[[nodiscard]] std::array<float, 3> arrayOf(const Vector3f& v) noexcept
{
    return {v.x, v.y, v.z};
}

/// The design view's 3D scene of a run without its objects: the viewport, the camera, the
/// rendering configuration with the run's settings, the rocket rotation, the light and the
/// controller, made and fitted as ScenePinsProbe.run() makes them, and the scene input over them.
class CameraScene
{
public:
    explicit CameraScene(const SceneRunPin& run)
      : m_viewport{kRunWindowWidth, kRunWindowHeight, run.viewport[2], run.viewport[3]},
        m_framebufferWidth{run.viewport[2]},
        m_framebufferHeight{run.viewport[3]},
        m_bounds{Coordinate(run.bounds[0], run.bounds[1], run.bounds[2]),
                 Coordinate(run.bounds[3], run.bounds[4], run.bounds[5])},
        m_camera{Camera::builder()
                     .withFieldOfView(MathUtil::javaToRadians(10.0))
                     .withAspectRatio(m_viewport.getAspectRatio())
                     .withClippingPlanes(0.1F, 100.0F)
                     .withFixedCenterOfInterest(false)
                     .build()},
        m_light{m_configuration.getVisualEffects()},
        m_controller{m_camera, m_rotation, m_configuration, [this] { return m_bounds; }},
        m_input{m_controller, m_rotation, m_light, m_configuration, m_viewport, {}}
    {
        m_configuration.getVisualEffects().setRotateRocketOnDrag(run.settings.rotateRocketOnDrag);
        m_configuration.getVisualEffects().setDragRotationSensitivity(
            static_cast<float>(run.settings.dragSensitivity));
        // CameraController.initialize(rocket, aspect) reads Rocket.getLength(); focusOnRocket()
        // then replaces everything it set (the centre, the pivot, the fitted distance), so the
        // bounds' length stands in for it.
        m_controller.initialize(run.bounds[3] - run.bounds[0], m_viewport.getAspectRatio());
        // GLScenePanel.createScene(): the objects with the rocket rotation applied (none here),
        // focusOnRocket(), then the first frame (no input: the camera's update()).
        m_controller.focusOnRocket();
        m_controller.update();
    }

    /// A left drag, its first movement past GLScenePanel's 5 pixel threshold
    /// (ScenePinsProbe.drag(): dragJustStarted and the delta, one frame).
    void drag(float dx, float dy)
    {
        m_input.drag(dx, dy, SceneInput::dragModeOf(SceneInput::Button::LEFT, false, false, false),
                     true);
    }

    /// A right drag (or an Alt drag): the main light turns (isLightDragging).
    void lightDrag(float dx, float dy)
    {
        m_input.drag(dx, dy, SceneInput::dragModeOf(SceneInput::Button::RIGHT, false, false, false),
                     true);
    }

    /// A middle drag (or a Ctrl+drag, a drag in the pan mode): the camera pans (isPanning).
    void panDrag(float dx, float dy)
    {
        m_input.drag(dx, dy,
                     SceneInput::dragModeOf(SceneInput::Button::MIDDLE, false, false, false), true);
    }

    /// InputState.addScroll(delta, x, y) at a window point, consumed by one frame.
    void scroll(float delta, int x, int y) { m_input.scroll(delta, x, y); }

    /// The zoom selector (CameraController.setZoomScale()), then a frame.
    void zoom(double scale)
    {
        m_controller.setZoomScale(scale);
        m_controller.update();
    }

    /// Zoom to fit (Scene3DOrchestrator.resetViewAndFocusOnRocket()), then a frame.
    void zoomToFit() { m_input.resetViewAndFocusOnRocket(); }

    /// The F key (focusOnRocket()), then a frame.
    void focus() { m_input.focusOnRocket(); }

    /// "Rotate rocket when dragging".
    void setRotateRocketOnDrag(bool rotate)
    {
        m_configuration.getVisualEffects().setRotateRocketOnDrag(rotate);
    }

    /// Scene3DOrchestrator.resize() at the run's display scale, then a frame
    /// (ScenePinsProbe.resize()).
    void resize(int width, int height)
    {
        const bool wasZoomFitting = m_controller.isZoomFitting();
        m_viewport.update(width, height, width * m_framebufferWidth / kRunWindowWidth,
                          height * m_framebufferHeight / kRunWindowHeight);
        m_controller.resize(m_viewport.getAspectRatio());
        if (wasZoomFitting)
        {
            m_controller.focusOnRocket();
        }
        m_controller.update();
    }

    /// The camera and the scene as ScenePinsProbe.record() writes them.
    [[nodiscard]] SceneCameraValues values() const
    {
        SceneCameraValues values;
        values.viewport  = {m_viewport.getWindowWidth(), m_viewport.getWindowHeight(),
                            m_viewport.getFramebufferWidth(), m_viewport.getFramebufferHeight()};
        values.angleX    = m_camera.getAngleX();
        values.angleY    = m_camera.getAngleY();
        values.distance  = m_camera.getDistance();
        values.fov       = m_camera.getFieldOfView();
        values.aspect    = m_camera.getAspectRatio();
        values.nearPlane = m_camera.getEffectiveNearPlane();
        values.farPlane  = m_camera.getEffectiveFarPlane();
        values.minZoom   = m_camera.getMinZoom();
        values.maxZoom   = m_camera.getMaxZoom();
        values.centerOfInterest   = arrayOf(m_camera.getCenterOfInterest());
        values.viewOffset         = arrayOf(m_camera.getViewOffset());
        values.lookAt             = arrayOf(m_camera.getEffectiveLookAt());
        values.position           = arrayOf(m_camera.getPosition());
        values.view               = m_camera.getViewMatrix().data();
        values.projection         = m_camera.getProjectionMatrix().data();
        values.zoomScale          = static_cast<float>(m_controller.getZoomScale());
        values.focusedDistance    = m_controller.getFocusedDistance();
        values.fitting            = m_controller.isZoomFitting();
        values.rotateRocketOnDrag = m_configuration.getVisualEffects().isRotateRocketOnDrag();
        values.rocketYaw          = m_rotation.getYaw();
        values.rocketRoll         = m_rotation.getRoll();
        Matrix4f transform;
        m_rotation.getRocketRotationTransform(transform);
        values.rocketTransform = transform.data();
        values.pivot           = arrayOf(m_rotation.getRocketRotationPivot());
        values.marker          = arrayOf(m_input.getMarkerPosition());
        values.light           = arrayOf(m_light.getLight(0).getDirection());
        return values;
    }

private:
    ViewportDimensions     m_viewport;
    int                    m_framebufferWidth;
    int                    m_framebufferHeight;
    BoundingBox            m_bounds;
    RenderingConfiguration m_configuration;
    Camera                 m_camera;
    RocketRotation         m_rotation;
    LightModel             m_light;
    CameraController       m_controller;
    SceneInput             m_input;
};

/// Every run of the family with its name: the designs' and the cases' (the scaled one and the
/// sensitivities too).
[[nodiscard]] std::vector<std::pair<std::string, const SceneRunPin*>> everyRun(
    const Figure3DScenePins& pins)
{
    std::vector<std::pair<std::string, const SceneRunPin*>> runs;
    runs.reserve(pins.documents.size() + pins.cases.size());
    for (const auto& [name, design] : pins.documents)
    {
        runs.emplace_back(name, &design.run);
    }
    for (const SceneCasePin& pin : pins.cases)
    {
        if (pin.run.has_value())
        {
            runs.emplace_back("case " + pin.name, &*pin.run);
        }
    }
    return runs;
}

/// The differences of the scene's camera from the run's step @p step.
void compareStep(const CameraScene& scene, const SceneRunPin& run, std::string_view step,
                 const std::string& name, Mismatches& out)
{
    const SceneCameraPin* const pin = run.step(step);
    if (pin == nullptr)
    {
        out.push_back(std::format("{}: no step {}", name, step));
        return;
    }
    const Mismatches found =
        sceneCameraDifferences(*pin, scene.values(), std::format("{} {}", name, step));
    out.insert(out.end(), found.begin(), found.end());
}

/// The differences of every run's first camera, the fitted one, from the pins.
[[nodiscard]] Mismatches initialMismatches(const Figure3DScenePins& pins)
{
    Mismatches out;
    for (const auto& [name, run] : everyRun(pins))
    {
        const CameraScene scene(*run);
        compareStep(scene, *run, "initial", name, out);
    }
    return out;
}

/// One of ScenePinsProbe.steps(): its name and what it does.
using Step = std::pair<std::string_view, std::function<void(CameraScene&)>>;

/// ScenePinsProbe.steps(), in the order of the family's constants.
[[nodiscard]] std::vector<Step> probeSteps()
{
    return {
        {"rocket-drag", [](CameraScene& s) { s.drag(120.0F, 40.0F); }},
        {"light-drag", [](CameraScene& s) { s.lightDrag(80.0F, -40.0F); }},
        {"wheel-out", [](CameraScene& s) { s.scroll(-1.0F, 600, 200); }},
        {"wheel-in-3", [](CameraScene& s) { s.scroll(3.0F, 600, 200); }},
        {"pan", [](CameraScene& s) { s.panDrag(50.0F, -30.0F); }},
        {"rocket-drag-zoomed", [](CameraScene& s) { s.drag(60.0F, 25.0F); }},
        {"zoom-2", [](CameraScene& s) { s.zoom(2.0); }},
        {"zoom-0.01", [](CameraScene& s) { s.zoom(0.01); }},
        {"zoom-100", [](CameraScene& s) { s.zoom(100.0); }},
        {"wheel-in-at-limit", [](CameraScene& s) { s.scroll(1.0F, 200, 100); }},
        {"zoom-to-fit", [](CameraScene& s) { s.zoomToFit(); }},
        {"camera-orbit",
         [](CameraScene& s) {
             s.setRotateRocketOnDrag(false);
             s.drag(100.0F, 50.0F);
         }},
        {"camera-orbit-pole", [](CameraScene& s) { s.drag(-30.0F, 120.0F); }},
        {"focus-F", [](CameraScene& s) { s.focus(); }},
        {"zoom-1.5", [](CameraScene& s) { s.zoom(1.5); }},
        {"resize-600x400-unfitted", [](CameraScene& s) { s.resize(600, 400); }},
        {"zoom-1", [](CameraScene& s) { s.zoom(1.0); }},
        {"resize-400x400", [](CameraScene& s) { s.resize(400, 400); }},
    };
}

/// The differences of every run's cameras through every step from the pins.
[[nodiscard]] Mismatches stepMismatches(const Figure3DScenePins& pins)
{
    Mismatches              out;
    const std::vector<Step> steps = probeSteps();
    for (const auto& [name, run] : everyRun(pins))
    {
        if (run->steps.size() != steps.size() + 1)
        {
            out.push_back(std::format("{}: {} steps", name, run->steps.size()));
            continue;
        }
        CameraScene scene(*run);
        compareStep(scene, *run, "initial", name, out);
        for (const auto& [step, action] : steps)
        {
            action(scene);
            compareStep(scene, *run, step, name, out);
        }
    }
    return out;
}

/// The names of ScenePinsProbe.steps() with "initial" first.
[[nodiscard]] std::vector<std::string> stepNames()
{
    std::vector<std::string> names{"initial"};
    for (const auto& [step, action] : probeSteps())
    {
        names.emplace_back(step);
    }
    return names;
}

/// The family, or a failure.
[[nodiscard]] const Figure3DScenePins* family()
{
    const Result<Figure3DScenePins>& pins = figure3DScenePins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

TEST(Figure3DSceneCameraGolden, EveryRunsFittedCameraIsJavas)
{
    // The design view's camera fitted to the pinned bounds of each of the 50 designs' runs and
    // the 9 cases' (a scaled framebuffer, two drag sensitivities): FOV 10 degrees, clipping 0.1 to
    // 100 widened by the distance, the side view, the distance of hypot(x, z) and the height at
    // the pitch times 1.2, the zoom limits 5 % and 2000 %, the pivot at the centre.
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(everyRun(*pins).size(), 59U);
    EXPECT_EQ(initialMismatches(*pins), Mismatches{});
}

TEST(Figure3DSceneCameraGolden, TheControllerFollowsEveryStep)
{
    // The 19 steps of every run: the rocket drag about the pivot, the light drag, the wheel
    // towards the cursor (the old view matrix with the new projection), the pan along the last
    // update's axes, the zoom selector and its limits, zoom to fit, the camera's orbit across the
    // pole, F, and resizes that fit again only while fitting.
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(stepNames(), pins->constants.steps);
    EXPECT_EQ(stepMismatches(*pins), Mismatches{});
}

/// The "marker" cases of cases.json, read alone (not the whole family), or a failure.
[[nodiscard]] std::vector<SceneCasePin> markerCases()
{
    const Result<nlohmann::json> document = loadGoldenJson("gui/figure3d-scene/cases.json");
    if (!document.has_value())
    {
        ADD_FAILURE() << document.error().message;
        return {};
    }
    auto cases = parseFigure3DSceneCases(*document);
    if (!cases.has_value())
    {
        ADD_FAILURE() << cases.error().message;
        return {};
    }
    std::vector<SceneCasePin> markers;
    for (SceneCasePin& pin : cases->first)
    {
        if (pin.marker.has_value())
        {
            markers.push_back(std::move(pin));
        }
    }
    return markers;
}

/// The differences of QtRocket's float values @p actual from the pinned @p expected, each within
/// kSceneValueTolerance max(1, |pin|).
void appendValueDifferences(std::span<const double> expected, std::span<const float> actual,
                            std::string_view what, Mismatches& out)
{
    if (expected.size() != actual.size())
    {
        out.push_back(
            std::format("{}: {} values instead of {}", what, actual.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const double pin = expected[i];
        if (std::abs(static_cast<double>(actual[i]) - pin) >
            kSceneValueTolerance * std::max(1.0, std::abs(pin)))
        {
            out.push_back(std::format("{}[{}]: {} instead of {}", what, i, actual[i], pin));
        }
    }
}

/// The differences of QtRocket's scene of the marker case @p pin from OpenRocket's
/// (ScenePinsProbe.markerCases(), the scenes of CameraPointOfInterestPassTest): Camera.builder()'s
/// camera of aspect 1.6 with a free centre, the centre (5, 0, 0), in the rotation case the pivot
/// taken from the camera, a pan of (0, 100) in a viewport of 1000 x 500 (along the axes of
/// setCenterOfInterest()'s update) and, in the rotation case, the camera's update(); then the
/// pivot, the look-at target and the marker in both drag modes (sceneMarkerDifferences()), and the
/// camera they come from: its centre, its offset, its eye and its view matrix.
[[nodiscard]] Mismatches markerCaseMismatches(const SceneCasePin& pin)
{
    if (!pin.marker.has_value())
    {
        return {std::format("{}: no marker scene", pin.name)};
    }
    const SceneMarkerPin& expected = *pin.marker;
    const bool            rotation = pin.name.starts_with("rocket-rotation");
    Camera                camera =
        Camera::builder().withAspectRatio(1.6F).withFixedCenterOfInterest(false).build();
    RocketRotation rocketRotation;
    camera.setCenterOfInterest(Vector3f(5.0F, 0.0F, 0.0F));
    if (rotation)
    {
        rocketRotation.updateRocketPivotFromCamera(camera);
    }
    camera.pan(0.0F, 100.0F, 1000, 500);
    if (rotation)
    {
        camera.update();
    }

    const SceneMarkerValues values{
        .pivot              = arrayOf(rocketRotation.getRocketRotationPivot()),
        .lookAt             = arrayOf(camera.getEffectiveLookAt()),
        .markerRotateRocket = arrayOf(SceneInput::markerPosition(rocketRotation, camera, true)),
        .markerOrbitCamera  = arrayOf(SceneInput::markerPosition(rocketRotation, camera, false)),
    };
    Mismatches out = sceneMarkerDifferences(expected, values, pin.name);
    appendValueDifferences(expected.centerOfInterest, arrayOf(camera.getCenterOfInterest()),
                           pin.name + " centerOfInterest", out);
    appendValueDifferences(expected.viewOffset, arrayOf(camera.getViewOffset()),
                           pin.name + " viewOffset", out);
    appendValueDifferences(expected.position, arrayOf(camera.getPosition()), pin.name + " position",
                           out);
    appendValueDifferences(expected.view, camera.getViewMatrix().data(), pin.name + " view", out);
    return out;
}

TEST(Figure3DSceneMarkerGolden, TheMarkerScenesAreJavas)
{
    // Port of CameraPointOfInterestPassTest.rocketRotationModeUsesScenePivot and
    // cameraOrbitModeUsesEffectiveLookAtTarget against OpenRocket's own values (the family's two
    // "marker" cases): with "Rotate rocket when dragging" the marker stands at the rocket's pivot,
    // (5, 0, 0) where it was taken, (0, 0, 0) where it never was; else at the camera's look-at
    // target, which a vertical pan moved off the rocket's axis. (The third case, the Photo
    // Studio's pivot override, is not ported.)
    const std::vector<SceneCasePin> cases = markerCases();
    ASSERT_EQ(cases.size(), 2U);
    EXPECT_EQ(cases.front().name, "rocket-rotation-mode-uses-scene-pivot");
    EXPECT_EQ(cases.back().name, "camera-orbit-mode-uses-effective-look-at-target");
    EXPECT_EQ(markerCaseMismatches(cases.front()), Mismatches{});
    EXPECT_EQ(markerCaseMismatches(cases.back()), Mismatches{});
}

}  // namespace
}  // namespace QtRocket::Test
