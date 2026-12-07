#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

class Camera;
class CameraController;
class LightModel;
class RenderingConfiguration;
class RocketRotation;
class SceneObject;
class ViewportDimensions;

/// What the user's mouse and keys do in the 3D view (OpenRocket's
/// figure3d/scene/controllers/DefaultSceneInputProcessor with the drag modes of GLScenePanel's
/// CanvasMouseHandler.updateDragMode()), Qt-free: the GUI's interaction (Milestone 6 run 3) hands
/// it the events a QWidget gets, and it turns the camera (CameraController), the rocket
/// (RocketRotation, with the rocket objects of the scene) and the main light (LightModel).
///
/// - A drag, past the GUI's threshold of 5 pixels (GLScenePanel's CLICK_DRAG_THRESHOLD_SQ, 25:
///   the movement before it is dropped), in the mode dragModeOf() gives for its button and
///   modifiers: LIGHT (the right button, or Alt) turns the main light,
///   LightModel::rotateMainLight() (a fixed 0.01 radian per pixel); PAN (the middle button, Ctrl
///   or the pan mode) pans the camera with the window's size, CameraController::handlePan(); ROTATE
///   (the left button) turns the rocket about its pivot while "Rotate rocket when dragging" is on
///   (VisualEffectsSettings::isRotateRocketOnDrag(), the default): at the drag's first movement the
///   pivot takes the camera's centre (RocketRotation::updateRocketPivotFromCamera()), then
///   RocketRotation::orbitRocket() by rocketDragSensitivity() radians per pixel and the rocket
///   objects' model matrices premultiplied by the increment
///   (RocketRotation::applyIncrementToRocketObjects()); with the option off the camera orbits,
///   CameraController::handleOrbit(). A drag never fits the camera again (no focusOnRocket():
///   DefaultSceneInputProcessorTest).
/// - The wheel, scroll(): CameraController::handleScroll() with the cursor and the size in window
///   (logical) pixels, never the framebuffer's: one world unit closer per notch (U-M6-2: the fixed
///   step kept, fractional notches accepted).
/// - The F key, focusOnRocket(): the camera fitted again, the angles and the rocket's rotation
///   kept (the GUI ignores the key's auto-repeat, as Java's KeyboardHandler).
/// - Zoom to fit, resetViewAndFocusOnRocket() (Scene3DOrchestrator.resetViewAndFocusOnRocket()):
///   the rocket's rotation undone (its objects too), the side view, the camera fitted.
/// - The rotation pivot marker, getMarkerPosition() (CameraPointOfInterestPass.getMarkerPosition(),
///   the CPU half of the pass that draws it): the rocket's pivot while "Rotate rocket when
///   dragging" is on, else the camera's look-at target.
///
/// The points are integer window (logical) pixels, as Java's AWT events give them (e.getX(),
/// e.getY()): the GUI takes QMouseEvent::position().toPoint() and QWheelEvent::position()
/// .toPoint() (rounded to the nearest integer under a fractional display scale, never truncated),
/// and a drag's deltas are the differences of two such integer points (GLScenePanel's
/// `e.getX() - lastPoint.x`), never of the events' fractional positions, so they are whole numbers
/// passed as float. Only the wheel's notches are fractional (angleDelta().y() / 120).
///
/// Each call is one of Java's frames: the input applied (DefaultSceneInputProcessor.processInput())
/// and the camera updated (CameraController::update(): its view matrix and eye, which change only
/// there), so that the next pan or wheel reads the axes and the eye this one left, as the next
/// frame's does in Java.
///
/// It holds the controller (and through it the camera), the rotation, the lights, the rendering
/// configuration and the viewport of its host (all must outlive it; the viewport is read at each
/// call, as Java's processor reads the one updateDimensions() gave it) and asks @c RocketObjects
/// for the scene's objects whenever the rocket turns (the list a rebuild replaces; an empty
/// provider is a scene without objects). Identity matters, so it is neither copied nor moved; it
/// belongs to the GUI thread.
///
/// Deviations from Java: InputState (the hand-over from the AWT thread to the render thread, where
/// a frame's deltas add up and take the mode of the frame's last event) is not ported: QtRocket has
/// no render thread, so each event is applied at once, in its own mode (a drag's newDrag flag is
/// Java's dragJustStarted). The clicks are not this class's: the picker (ScenePicker, Milestone 6
/// run 2) and RocketPanel's 2D click rules (run 4; OpenRocket bugs 119 and 120) handle them, and
/// processDoubleClickInput(), which only logs, is not ported. Not ported either (U-M6-2): the E
/// and Shift+E keys, which wrote the next frame into the process's current directory (a debug
/// export).
class SceneInput
{
public:
    /// The mouse buttons a drag of the 3D view may hold (GLScenePanel's tracked buttons).
    enum class Button : std::uint8_t
    {
        LEFT,
        MIDDLE,
        RIGHT,
    };

    /// What a drag does (GLScenePanel's isLightDragging and isPanning).
    enum class DragMode : std::uint8_t
    {
        /// Turns the rocket, or orbits the camera with "Rotate rocket when dragging" off.
        ROTATE,
        /// Pans the camera.
        PAN,
        /// Turns the main light.
        LIGHT,
    };

    /// The scene's objects at the time of the call (the host's list, which a rebuild replaces).
    using RocketObjects = std::function<std::span<SceneObject>()>;

    /// DefaultSceneInputProcessor(inputState, raycaster, scene, cameraController, configuration)
    /// with updateDimensions(@p viewport): the input of @p controller's camera, @p rotation (whose
    /// rocket objects @p objects gives), @p lights (the scene's; light 0 is the main light) and the
    /// drag settings of @p configuration.
    SceneInput(CameraController& controller, RocketRotation& rotation, LightModel& lights,
               const RenderingConfiguration& configuration, const ViewportDimensions& viewport,
               RocketObjects objects);
    ~SceneInput() = default;

    SceneInput(const SceneInput&)            = delete;
    SceneInput& operator=(const SceneInput&) = delete;
    SceneInput(SceneInput&&)                 = delete;
    SceneInput& operator=(SceneInput&&)      = delete;

    /// GLScenePanel.CanvasMouseHandler.updateDragMode() for a drag of @p button (the button that
    /// started it) with the modifiers of the current event: LIGHT for the right button or
    /// @p altDown; else PAN in @p panMode (the pan button's mode), for @p ctrlDown or the middle
    /// button; else ROTATE. @p ctrlDown is the Control key (Java's CTRL_DOWN_MASK: on macOS the
    /// physical Control key, which Qt reports as Qt::MetaModifier).
    [[nodiscard]] static DragMode dragModeOf(Button button, bool altDown, bool ctrlDown,
                                             bool panMode) noexcept;

    /// One movement of a drag past the threshold by (@p dx, @p dy) window pixels (right and down
    /// positive) in @p mode (processMouseDragInput()): nothing when both are 0; @p newDrag for the
    /// drag's first movement (the one that passed the threshold: Java's dragJustStarted), which
    /// takes the rocket's pivot from the camera before a ROTATE turns the rocket. Then the camera's
    /// update().
    /// @throws BugError for a LIGHT drag when the light model holds no light (Java:
    ///         IndexOutOfBoundsException).
    void drag(float dx, float dy, DragMode mode, bool newDrag);

    /// The wheel by @p notches at the window point (@p windowX, @p windowY)
    /// (processScrollInput()): positive notches move closer (Qt's QWheelEvent::angleDelta().y() /
    /// 120, Java's -getWheelRotation()); nothing for 0. Then the camera's update().
    void scroll(float notches, int windowX, int windowY);

    /// The F key (Scene3DOrchestrator.focusOnRocket()): CameraController::focusOnRocket(), then
    /// the camera's update().
    void focusOnRocket();

    /// Zoom to fit (Scene3DOrchestrator.resetViewAndFocusOnRocket()):
    /// RocketRotation::resetRocketRotation() with its increment applied to the rocket objects,
    /// CameraController::resetView(), CameraController::focusOnRocket(), then the camera's
    /// update().
    void resetViewAndFocusOnRocket();

    /// The radians per pixel of a rocket drag (processMouseDragInput()'s dragRotationSensitivity):
    /// CameraConstants::kBaseRocketRotationSensitivity (0.01) times the drag sensitivity of the
    /// configuration's visual effects times CameraController::computeZoomSensitivityFactor(), in
    /// float in that order.
    [[nodiscard]] float rocketDragSensitivity() const noexcept;

    /// Where the rotation pivot marker stands for the configuration's drag mode
    /// (markerPosition() with VisualEffectsSettings::isRotateRocketOnDrag()).
    [[nodiscard]] Vector3f getMarkerPosition() const noexcept;

    /// CameraPointOfInterestPass.getMarkerPosition(scene, rotateRocketOnDrag): @p rotation's pivot
    /// when @p rotateRocketOnDrag (a rocket drag turns about it), else @p camera's effective
    /// look-at target (the camera orbits it), in world units. The marker is drawn there while
    /// VisualEffectsSettings::isCameraPointOfInterestVisible() (run 4).
    [[nodiscard]] static Vector3f markerPosition(const RocketRotation& rotation,
                                                 const Camera&         camera,
                                                 bool                  rotateRocketOnDrag) noexcept;

private:
    /// The scene's objects now (none without a provider).
    [[nodiscard]] std::span<SceneObject> rocketObjects() const;

    CameraController&             m_controller;
    RocketRotation&               m_rotation;
    LightModel&                   m_lights;
    const RenderingConfiguration& m_configuration;
    const ViewportDimensions&     m_viewport;
    RocketObjects                 m_objects;
};

}  // namespace QtRocket
