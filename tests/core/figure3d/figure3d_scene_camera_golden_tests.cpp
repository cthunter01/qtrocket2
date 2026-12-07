// QtRocket's 3D camera, its controller and the rocket's drag rotation against the gui-pins family
// figure3d-scene (README.md, "figure3d-scene"): the design view's camera as OpenRocket makes it
// (Scene3DOrchestrator.create(), CameraController.initialize(), focusOnRocket(), a frame) on the
// pinned bounds of every design and case, and the camera through the family's 19 steps, driven
// as OpenRocket's DefaultSceneInputProcessor hands the input to the controller and the scene.
//
// The driver below stands in for the scene input of Milestone 6's run 2 (part S2, SceneInput):
// it calls the controller, the rocket rotation and the light model exactly as
// DefaultSceneInputProcessor.processInput() does with the probe's input (ScenePinsProbe.steps()),
// and the rotation pivot marker is CameraPointOfInterestPass.getMarkerPosition()'s rule (the pivot
// with "Rotate rocket when dragging", else the look-at target). The picks, which need the
// meshes, are Figure3DSceneGolden's (part S3).

#include <array>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"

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
/// controller, made and fitted as ScenePinsProbe.run() makes them, with the input of
/// DefaultSceneInputProcessor and InputState.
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
        m_controller{m_camera, m_rotation, m_configuration, [this] { return m_bounds; }}
    {
        m_configuration.getVisualEffects().setRotateRocketOnDrag(run.settings.rotateRocketOnDrag);
        m_configuration.getVisualEffects().setDragRotationSensitivity(
            static_cast<float>(run.settings.dragSensitivity));
        // CameraController.initialize(rocket, aspect) reads Rocket.getLength(); focusOnRocket()
        // then replaces everything it set (the centre, the pivot, the fitted distance), so the
        // bounds' length stands in for it.
        m_controller.initialize(run.bounds[3] - run.bounds[0], m_viewport.getAspectRatio());
        // GLScenePanel.createScene(): the objects with the rocket rotation applied (none here),
        // focusOnRocket(), then the first frame.
        m_controller.focusOnRocket();
        frame();
    }

    /// Scene3DOrchestrator.update(): DefaultSceneInputProcessor.processInput(), then the
    /// controller's update().
    void frame()
    {
        processScrollInput();
        processMouseDragInput();
        m_controller.update();
    }

    /// A drag past GLScenePanel's 5 pixel threshold, consumed by one frame (ScenePinsProbe.drag()).
    void drag(float dx, float dy)
    {
        m_dragJustStarted = true;
        m_dragX += dx;
        m_dragY += dy;
        frame();
    }

    /// A right (or Alt) drag: the main light turns.
    void lightDrag(float dx, float dy)
    {
        m_lightDragging = true;
        drag(dx, dy);
        m_lightDragging = false;
    }

    /// A middle drag, a Ctrl+drag or a drag in the pan mode.
    void panDrag(float dx, float dy)
    {
        m_panning = true;
        drag(dx, dy);
        m_panning = false;
    }

    /// InputState.addScroll(delta, x, y) at a window point, then a frame.
    void scroll(float delta, int x, int y)
    {
        m_scrollDelta += delta;
        m_scrollX = x;
        m_scrollY = y;
        frame();
    }

    /// The zoom selector, then a frame.
    void zoom(double scale)
    {
        m_controller.setZoomScale(scale);
        frame();
    }

    /// Zoom to fit (Scene3DOrchestrator.resetViewAndFocusOnRocket()), then a frame.
    void zoomToFit()
    {
        m_rotation.resetRocketRotation();
        m_controller.resetView();
        m_controller.focusOnRocket();
        frame();
    }

    /// The F key (focusOnRocket()), then a frame.
    void focus()
    {
        m_controller.focusOnRocket();
        frame();
    }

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
        frame();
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
        // CameraPointOfInterestPass.getMarkerPosition().
        values.marker = values.rotateRocketOnDrag ? values.pivot : values.lookAt;
        values.light  = arrayOf(m_light.getLight(0).getDirection());
        return values;
    }

private:
    /// DefaultSceneInputProcessor.processScrollInput(): the window's size and coordinates.
    void processScrollInput()
    {
        const float scrollDelta = std::exchange(m_scrollDelta, 0.0F);
        if (scrollDelta != 0.0F)
        {
            m_controller.handleScroll(scrollDelta, m_scrollX, m_scrollY,
                                      m_viewport.getWindowWidth(), m_viewport.getWindowHeight());
        }
    }

    /// DefaultSceneInputProcessor.processMouseDragInput().
    void processMouseDragInput()
    {
        const bool  isNewDrag = std::exchange(m_dragJustStarted, false);
        const float dx        = std::exchange(m_dragX, 0.0F);
        const float dy        = std::exchange(m_dragY, 0.0F);
        if (dx == 0.0F && dy == 0.0F)
        {
            return;
        }
        const bool  rotateRocketOnDrag = m_configuration.getVisualEffects().isRotateRocketOnDrag();
        const float sensitivity = CameraConstants::kBaseRocketRotationSensitivity *
                                  m_configuration.getVisualEffects().getDragRotationSensitivity() *
                                  m_controller.computeZoomSensitivityFactor();
        if (m_lightDragging)
        {
            m_light.rotateMainLight(dx, dy);
        }
        else if (m_panning)
        {
            m_controller.handlePan(dx, dy, m_viewport.getWindowWidth(),
                                   m_viewport.getWindowHeight());
        }
        else if (rotateRocketOnDrag)
        {
            if (isNewDrag)
            {
                m_rotation.updateRocketPivotFromCamera(m_camera);
            }
            m_rotation.orbitRocket(dx, dy, sensitivity);
        }
        else
        {
            m_controller.handleOrbit(dx, dy);
        }
    }

    ViewportDimensions     m_viewport;
    int                    m_framebufferWidth;
    int                    m_framebufferHeight;
    BoundingBox            m_bounds;
    RenderingConfiguration m_configuration;
    Camera                 m_camera;
    RocketRotation         m_rotation;
    LightModel             m_light;
    CameraController       m_controller;
    float                  m_scrollDelta{0.0F};
    int                    m_scrollX{-1};
    int                    m_scrollY{-1};
    float                  m_dragX{0.0F};
    float                  m_dragY{0.0F};
    bool                   m_dragJustStarted{false};
    bool                   m_panning{false};
    bool                   m_lightDragging{false};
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

}  // namespace
}  // namespace QtRocket::Test
