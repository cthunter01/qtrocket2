#pragma once

// QtRocket's 3D design view driven as the gui-pins family figure3d-scene's probe drives
// OpenRocket's (tools/openrocket-gui-pins/figure3d-scene/probe/ScenePinsProbe.java; README.md,
// "figure3d-scene"), and its values as the family records them (Milestone 6, run 2, part S3):
// - the camera and the scene after a step as SceneCameraValues (Figure3DScenePinChecks.h), from
//   the parts of a view (the controller-level suite Figure3DSceneCameraGolden builds them alone) or
//   from a Scene3DOrchestrator (Figure3DSceneGolden);
// - the probe's steps (ScenePinsProbe.steps()) on an orchestrator, each handed over as the GUI's
//   interaction hands a QWidget's events to SceneInput (a drag's first movement past the 5 pixel
//   threshold, the wheel's notches at a window point, F, the zoom selector, zoom to fit, a resize
//   at the run's display scale), then a frame;
// - the ray of a pick cell's centre (ScenePinsProbe.cast(): the window point (10 + 20 c, 10 + 20 r)
//   through the framebuffer).
// Test-only, Qt-free: QtRocket_test_support.

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/Vector3f.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"

namespace QtRocket
{
class Camera;
class CameraController;
class LightModel;
class RenderingConfiguration;
class RocketRotation;
class Scene3DOrchestrator;
class SceneInput;
class ViewportDimensions;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// The window every run of the family starts in (ScenePinsProbe's WIDTH x HEIGHT).
inline constexpr int kSceneRunWindowWidth  = 800;
inline constexpr int kSceneRunWindowHeight = 400;

/// @p v as the checks' three floats.
[[nodiscard]] std::array<float, 3> sceneArrayOf(const Vector3f& v) noexcept;

/// The camera and the scene of a 3D view's parts as ScenePinsProbe.record() writes them: the
/// viewport, the camera's angles, distance, field of view, aspect, effective planes, zoom limits,
/// centre, offset, look-at target, eye and matrices, the controller's zoom scale, fitted distance
/// and fitting, the configuration's "Rotate rocket when dragging", the rocket's yaw, roll,
/// transform and pivot, the input's marker and the main light's direction.
[[nodiscard]] SceneCameraValues sceneCameraValuesOf(
    const ViewportDimensions& viewport, const Camera& camera, const CameraController& controller,
    const RenderingConfiguration& configuration, const RocketRotation& rotation,
    const SceneInput& input, const LightModel& lights);

/// sceneCameraValuesOf() of @p orchestrator's parts.
[[nodiscard]] SceneCameraValues sceneCameraValuesOf(const Scene3DOrchestrator& orchestrator);

/// The steps of a run, "initial" (the scene made) first (ScenePinsProbe.STEPS).
[[nodiscard]] const std::vector<std::string>& sceneProbeStepNames();

/// ScenePinsProbe.steps()' step @p step (any of sceneProbeStepNames() but "initial") on
/// @p orchestrator, the design view of a run that started in the viewport @p runViewport (window
/// width and height, framebuffer width and height: SceneRunPin::viewport, whose framebuffer over
/// the window is the display scale a resize keeps), then a frame: a drag of the left (rotate),
/// right (light) or middle (pan) button by its first movement (SceneInput::drag() with newDrag),
/// the wheel (SceneInput::scroll()), F (SceneInput::focusOnRocket()), the zoom selector
/// (CameraController::setZoomScale(), then update()), zoom to fit
/// (Scene3DOrchestrator::resetViewAndFocusOnRocket()), "Rotate rocket when dragging" turned off
/// before "camera-orbit", a resize (Scene3DOrchestrator::resize(), then update()). False, with
/// nothing done, for a step of another name.
bool applySceneProbeStep(Scene3DOrchestrator& orchestrator, std::string_view step,
                         const std::array<int, 4>& runViewport);

/// The window point of the centre of the pick cell (@p row, @p column) (ScenePinsProbe.cast():
/// kScenePickCell / 2 + kScenePickCell * index).
[[nodiscard]] std::array<int, 2> scenePickCellCentre(std::size_t row, std::size_t column) noexcept;

/// The differences of @p orchestrator's rays of @p pick's cells (Scene3DOrchestrator::rayAt() of
/// each cell's centre, through the framebuffer) from the pinned rays (scenePickRayDifferences());
/// @p what names the run and the step in the texts.
[[nodiscard]] std::vector<std::string> scenePickRaysDifferences(
    const Scene3DOrchestrator& orchestrator, const ScenePickPin& pick, std::string_view what);

}  // namespace QtRocket::Test
