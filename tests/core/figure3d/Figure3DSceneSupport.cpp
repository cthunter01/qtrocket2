#include "figure3d/Figure3DSceneSupport.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"

namespace QtRocket::Test
{
namespace
{

/// What a step of ScenePinsProbe.steps() does.
enum class ProbeAction : std::uint8_t
{
    /// A drag's first movement past the threshold by (dx, dy) with the button
    /// (ScenePinsProbe.drag(): dragJustStarted and the delta, one frame).
    DRAG,
    /// The wheel by dx notches at the window point (x, y) (InputState.addScroll()).
    SCROLL,
    /// The zoom selector at the scale (CameraController.setZoomScale()).
    ZOOM,
    /// Zoom to fit (resetViewAndFocusOnRocket()).
    ZOOM_TO_FIT,
    /// The F key (focusOnRocket()).
    FOCUS,
    /// A resize of the window to x by y at the run's display scale (ScenePinsProbe.resize()).
    RESIZE,
};

/// A step of ScenePinsProbe.steps().
struct ProbeStep
{
    std::string_view   name;
    ProbeAction        action{ProbeAction::DRAG};
    SceneInput::Button button{SceneInput::Button::LEFT};
    float              dx{0.0F};
    float              dy{0.0F};
    int                x{0};
    int                y{0};
    double             scale{1.0};
    /// "Rotate rocket when dragging" turned off before the step.
    bool rotateRocketOff{false};
};

/// ScenePinsProbe.steps(), in its order.
constexpr std::array<ProbeStep, 18> kProbeSteps{{
    {.name = "rocket-drag", .dx = 120.0F, .dy = 40.0F},
    {.name = "light-drag", .button = SceneInput::Button::RIGHT, .dx = 80.0F, .dy = -40.0F},
    {.name = "wheel-out", .action = ProbeAction::SCROLL, .dx = -1.0F, .x = 600, .y = 200},
    {.name = "wheel-in-3", .action = ProbeAction::SCROLL, .dx = 3.0F, .x = 600, .y = 200},
    {.name = "pan", .button = SceneInput::Button::MIDDLE, .dx = 50.0F, .dy = -30.0F},
    {.name = "rocket-drag-zoomed", .dx = 60.0F, .dy = 25.0F},
    {.name = "zoom-2", .action = ProbeAction::ZOOM, .scale = 2.0},
    {.name = "zoom-0.01", .action = ProbeAction::ZOOM, .scale = 0.01},
    {.name = "zoom-100", .action = ProbeAction::ZOOM, .scale = 100.0},
    {.name = "wheel-in-at-limit", .action = ProbeAction::SCROLL, .dx = 1.0F, .x = 200, .y = 100},
    {.name = "zoom-to-fit", .action = ProbeAction::ZOOM_TO_FIT},
    {.name = "camera-orbit", .dx = 100.0F, .dy = 50.0F, .rotateRocketOff = true},
    {.name = "camera-orbit-pole", .dx = -30.0F, .dy = 120.0F},
    {.name = "focus-F", .action = ProbeAction::FOCUS},
    {.name = "zoom-1.5", .action = ProbeAction::ZOOM, .scale = 1.5},
    {.name = "resize-600x400-unfitted", .action = ProbeAction::RESIZE, .x = 600, .y = 400},
    {.name = "zoom-1", .action = ProbeAction::ZOOM, .scale = 1.0},
    {.name = "resize-400x400", .action = ProbeAction::RESIZE, .x = 400, .y = 400},
}};

/// @p step on @p orchestrator, a run that started in @p runViewport, then a frame.
void applyProbeStep(Scene3DOrchestrator& orchestrator, const ProbeStep& step,
                    const std::array<int, 4>& runViewport)
{
    if (step.rotateRocketOff)
    {
        orchestrator.getRenderingConfiguration().getVisualEffects().setRotateRocketOnDrag(false);
    }
    switch (step.action)
    {
        case ProbeAction::DRAG:
            orchestrator.getInput().drag(
                step.dx, step.dy, SceneInput::dragModeOf(step.button, false, false, false), true);
            return;
        case ProbeAction::SCROLL:
            orchestrator.getInput().scroll(step.dx, step.x, step.y);
            return;
        case ProbeAction::ZOOM:
            orchestrator.getCameraController().setZoomScale(step.scale);
            orchestrator.update();
            return;
        case ProbeAction::ZOOM_TO_FIT:
            orchestrator.resetViewAndFocusOnRocket();
            return;
        case ProbeAction::FOCUS:
            orchestrator.getInput().focusOnRocket();
            return;
        case ProbeAction::RESIZE:
            // The framebuffer at the run's display scale (exact for the sizes of the steps).
            orchestrator.resize(step.x, step.y, step.x * runViewport[2] / kSceneRunWindowWidth,
                                step.y * runViewport[3] / kSceneRunWindowHeight);
            orchestrator.update();
            return;
    }
}

}  // namespace

std::array<float, 3> sceneArrayOf(const Vector3f& v) noexcept
{
    return {v.x, v.y, v.z};
}

SceneCameraValues sceneCameraValuesOf(const ViewportDimensions& viewport, const Camera& camera,
                                      const CameraController&       controller,
                                      const RenderingConfiguration& configuration,
                                      const RocketRotation& rotation, const SceneInput& input,
                                      const LightModel& lights)
{
    SceneCameraValues values;
    values.viewport           = {viewport.getWindowWidth(), viewport.getWindowHeight(),
                                 viewport.getFramebufferWidth(), viewport.getFramebufferHeight()};
    values.angleX             = camera.getAngleX();
    values.angleY             = camera.getAngleY();
    values.distance           = camera.getDistance();
    values.fov                = camera.getFieldOfView();
    values.aspect             = camera.getAspectRatio();
    values.nearPlane          = camera.getEffectiveNearPlane();
    values.farPlane           = camera.getEffectiveFarPlane();
    values.minZoom            = camera.getMinZoom();
    values.maxZoom            = camera.getMaxZoom();
    values.centerOfInterest   = sceneArrayOf(camera.getCenterOfInterest());
    values.viewOffset         = sceneArrayOf(camera.getViewOffset());
    values.lookAt             = sceneArrayOf(camera.getEffectiveLookAt());
    values.position           = sceneArrayOf(camera.getPosition());
    values.view               = camera.getViewMatrix().data();
    values.projection         = camera.getProjectionMatrix().data();
    values.zoomScale          = static_cast<float>(controller.getZoomScale());
    values.focusedDistance    = controller.getFocusedDistance();
    values.fitting            = controller.isZoomFitting();
    values.rotateRocketOnDrag = configuration.getVisualEffects().isRotateRocketOnDrag();
    values.rocketYaw          = rotation.getYaw();
    values.rocketRoll         = rotation.getRoll();
    Matrix4f transform;
    rotation.getRocketRotationTransform(transform);
    values.rocketTransform = transform.data();
    values.pivot           = sceneArrayOf(rotation.getRocketRotationPivot());
    values.marker          = sceneArrayOf(input.getMarkerPosition());
    values.light           = sceneArrayOf(lights.getLight(0).getDirection());
    return values;
}

SceneCameraValues sceneCameraValuesOf(const Scene3DOrchestrator& orchestrator)
{
    return sceneCameraValuesOf(
        orchestrator.getViewport(), orchestrator.getCamera(), orchestrator.getCameraController(),
        orchestrator.getRenderingConfiguration(), orchestrator.getRocketRotation(),
        orchestrator.getInput(), orchestrator.getLightModel());
}

const std::vector<std::string>& sceneProbeStepNames()
{
    static const std::vector<std::string> kNames = [] {
        std::vector<std::string> names{"initial"};
        for (const ProbeStep& step : kProbeSteps)
        {
            names.emplace_back(step.name);
        }
        return names;
    }();
    return kNames;
}

bool applySceneProbeStep(Scene3DOrchestrator& orchestrator, std::string_view step,
                         const std::array<int, 4>& runViewport)
{
    for (const ProbeStep& probeStep : kProbeSteps)
    {
        if (probeStep.name == step)
        {
            applyProbeStep(orchestrator, probeStep, runViewport);
            return true;
        }
    }
    return false;
}

std::array<int, 2> scenePickCellCentre(std::size_t row, std::size_t column) noexcept
{
    return {(kScenePickCell / 2) + (kScenePickCell * static_cast<int>(column)),
            (kScenePickCell / 2) + (kScenePickCell * static_cast<int>(row))};
}

std::vector<std::string> scenePickRaysDifferences(const Scene3DOrchestrator& orchestrator,
                                                  const ScenePickPin& pick, std::string_view what)
{
    std::vector<std::string> out;
    for (const ScenePickRayPin& ray : pick.rays)
    {
        const auto [x, y]                        = scenePickCellCentre(ray.row, ray.column);
        const Raycaster                raycaster = orchestrator.rayAt(x, y);
        const std::vector<std::string> found =
            scenePickRayDifferences(ray, sceneArrayOf(raycaster.getRayOrigin()),
                                    sceneArrayOf(raycaster.getRayDirection()), what);
        out.insert(out.end(), found.begin(), found.end());
    }
    return out;
}

}  // namespace QtRocket::Test
