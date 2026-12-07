#pragma once

#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

class Preferences;
class Rocket;

/// The CPU half of one 3D design view (OpenRocket's
/// figure3d/scene/orchestration/Scene3DOrchestrator without its renderer): the viewport, the
/// design view's camera, its rendering configuration, the rocket's drag rotation, the lights, the
/// camera controller, the input and the scene's objects, made and tied together as
/// Scene3DOrchestrator.create() and its constructor make them, with its fit, resize and frame
/// rules, and the click's pick. Qt-free; run 3's 3D host (H1, the widget's owner) owns one per
/// view and adds the renderer, the synchronizer (H2) and the interaction (H3) around it.
///
/// Made (create():305-320 and the constructor :335-369):
/// - the viewport of the window's and the framebuffer's sizes;
/// - the camera, Camera::builder() with a field of view of 10 degrees
///   (MathUtil::javaToRadians(10.0)), the framebuffer's aspect, the clipping planes 0.1 and 100
///   and a free centre of interest;
/// - the configuration: View3DPreferences::applyDefaults() of the rocket's document's preferences
///   and the application's @p preferences (Figure3DPreferences.applyDefaults(config, docprefs,
///   prefs): the design's 3D settings, else the application's), read once (run 3's live refresh
///   changes getRenderingConfiguration() itself);
/// - the lights, LightModel(the configuration's visual effects): the one directional light of
///   Scene's constructor, its visualizer shown as the configuration says;
/// - the rocket's drag rotation (unrotated) and the controller over the camera, the rotation, the
///   configuration and the rocket's bounds (Rocket::getBoundingBox(), read at each fit),
///   initialized with the rocket's length (Rocket::getLength()) and the viewport's aspect; a
///   camera change refreshes every light's visualizer while they are shown (the constructor's
///   camera listener, :353-361);
/// - the input (SceneInput) over all of them and the scene's objects (getObjects()), which turn
///   with the rocket.
/// No object yet and no fit: the host then makes the objects (replaceRocketObjects(), from the
/// scene snapshot: GLScenePanel.createScene()'s rebuildRocketScene(false)), calls focusOnRocket()
/// and renders frames.
///
/// The rules:
/// - A frame, update() (:153-158): the controller's update() (the camera's view matrix and eye).
///   Java's frame first processes the input that its AWT thread queued; QtRocket's SceneInput
///   applies each event when it comes and updates the camera itself (getInput(): drag(),
///   scroll(), focusOnRocket(), resetViewAndFocusOnRocket()), so a frame has no input left to
///   process and an extra update() changes nothing.
/// - focusOnRocket() and refitOnRocketBoundsChange() (:86-92): the controller's.
/// - Zoom to fit, resetViewAndFocusOnRocket() (:97-101): the rotation reset (with the rocket
///   objects turned back), the side view, the fit, then a frame (SceneInput's).
/// - resize() (:62-77): whether the camera was fitting, the viewport's four sizes, the camera's
///   aspect (the controller's resize()), and the fit again only while it was fitting (a zoom of
///   the user's survives a resize); no frame (the next update() is the host's). The input reads the
///   viewport at each event, so nothing else follows it.
/// - getDisplayScale() (:108-114): framebuffer pixels per window pixel, (float) framebuffer height
///   / window height, or 1 for a window height of 0 or less (the renderer's outline and carets
///   scale with it).
/// - The objects: replaceRocketObjects() is the object half of RocketSceneSynchronizer's commit
///   (RocketSceneSynchronizer.java:378-418): the rocket objects and origin axes of the list are
///   replaced by the new ones, which come unrotated from the snapshot, and the rocket's drag
///   rotation is applied to them (applyRocketRotationToScene()); the host then restores its
///   selection (SceneSelection::restoreAfterRebuild()) and, after a rebuild that refits while
///   fitting, calls refitOnRocketBoundsChange(), in Java's order. addObject() adds one object (a
///   light's visualizer part, run 4; Scene.addObject()).
/// - A click, pick(): what the window point picks (ScenePicker over getObjects(): the camera's ray
///   through the framebuffer pixel of the point, the nearest selectable object, the component it
///   selects). The host hands the component to RocketPanel's click rules (run 4; SceneSelection's
///   class comment).
///
/// For run 3: H1 (the 3D host) makes the orchestrator with the widget's window and framebuffer
/// sizes (QWidget::width() and height(), times devicePixelRatio() for the framebuffer), calls
/// resize() from resizeGL(), update() before each paint, and keeps it while the view returns to 2D
/// (the camera, the rotation and the selection persist across 2D visits). H3 (the interaction)
/// sends the mouse and the keys to getInput() (SceneInput's class comment says how) and a click to
/// pick(). Nothing here is visible to a user before run 4.
///
/// The rocket and the preferences are the host's: the rocket must outlive the orchestrator (the
/// document's rocket, which keeps its identity through undo and redo: Rocket::loadFrom() replaces
/// its children, not it). No component pointer is kept: the objects hold component ids, and the
/// controller asks the rocket for its bounds when it fits. Identity matters (the controller, the
/// input and the camera listener hold on to the members), so it is neither copied nor moved; it
/// belongs to the GUI thread.
///
/// Deviations from Java: a rocket of no document (a copy, a test's) takes the application's
/// settings alone (View3DPreferences::applyDefaults(config, preferences)), where Java throws a
/// NullPointerException; the particle effects are not ported (Java turns them off here). Not
/// ported (the renderer's and the synchronizer's, run 3, or not at all, O-M6-18): the renderer,
/// its display scale and caret positions, the GL task queue, the decal texture cache, the
/// synchronizer and its rebuilt callback, the particles and the simulation playback.
class Scene3DOrchestrator
{
public:
    /// Scene3DOrchestrator.create(rocket, windowWidth, windowHeight, framebufferWidth,
    /// framebufferHeight) with the application's @p preferences: the design view of @p rocket
    /// (above).
    Scene3DOrchestrator(const Rocket& rocket, const Preferences& preferences, int windowWidth,
                        int windowHeight, int framebufferWidth, int framebufferHeight);
    ~Scene3DOrchestrator() = default;

    Scene3DOrchestrator(const Scene3DOrchestrator&)            = delete;
    Scene3DOrchestrator& operator=(const Scene3DOrchestrator&) = delete;
    Scene3DOrchestrator(Scene3DOrchestrator&&)                 = delete;
    Scene3DOrchestrator& operator=(Scene3DOrchestrator&&)      = delete;

    /// update(): one frame, the controller's update().
    void update() noexcept;

    /// focusOnRocket(): the camera fitted to the rocket (CameraController::focusOnRocket()).
    void focusOnRocket();

    /// refitOnRocketBoundsChange(): fitted again unless the rocket's bounds are those of the last
    /// fit.
    void refitOnRocketBoundsChange();

    /// resetViewAndFocusOnRocket(): zoom to fit (SceneInput::resetViewAndFocusOnRocket()).
    void resetViewAndFocusOnRocket();

    /// resize(newWindowWidth, newWindowHeight, newFramebufferWidth, newFramebufferHeight) (above).
    void resize(int windowWidth, int windowHeight, int framebufferWidth, int framebufferHeight);

    /// getDisplayScale(): framebuffer pixels per window pixel (above).
    [[nodiscard]] float getDisplayScale() const noexcept;

    /// The scene's objects: the rocket objects (component parts, then motors), the origin axes and
    /// the lights' visualizer parts, in the order they were added (Scene.getObjects()).
    [[nodiscard]] std::span<SceneObject>       getObjects() noexcept { return m_objects; }
    [[nodiscard]] std::span<const SceneObject> getObjects() const noexcept { return m_objects; }

    /// The objects of a rebuilt scene snapshot, @p objects (its rocket objects and origin axes,
    /// unrotated), in place of the rocket objects and origin axes of the list, appended after the
    /// objects that stay (the lights' visualizer parts), with the rocket's drag rotation applied to
    /// them (RocketRotation::applyRocketRotationToRocketObjects()).
    void replaceRocketObjects(std::vector<SceneObject> objects);

    /// addObject(object): @p object appended to the list as it is.
    void addObject(SceneObject object);

    /// The ray of a click at the window point (@p windowX, @p windowY) (ScenePicker::rayAt()).
    [[nodiscard]] Raycaster rayAt(int windowX, int windowY) const noexcept;

    /// What a click at the window point (@p windowX, @p windowY) picks (ScenePicker::pickAt() over
    /// getObjects()), or nullopt.
    /// @throws BugError when an object's mesh has an index out of range or an incomplete triangle.
    [[nodiscard]] std::optional<ScenePicker::Pick> pick(int windowX, int windowY) const;

    /// getViewport().
    [[nodiscard]] const ViewportDimensions& getViewport() const noexcept { return m_viewport; }

    /// getRenderingConfiguration(): the view's settings (run 3 changes them live).
    [[nodiscard]] RenderingConfiguration& getRenderingConfiguration() noexcept
    {
        return m_configuration;
    }
    [[nodiscard]] const RenderingConfiguration& getRenderingConfiguration() const noexcept
    {
        return m_configuration;
    }

    /// The camera (Scene.getCamera()).
    [[nodiscard]] Camera&       getCamera() noexcept { return m_camera; }
    [[nodiscard]] const Camera& getCamera() const noexcept { return m_camera; }

    /// getCameraController().
    [[nodiscard]] CameraController&       getCameraController() noexcept { return m_controller; }
    [[nodiscard]] const CameraController& getCameraController() const noexcept
    {
        return m_controller;
    }

    /// The rocket's drag rotation (the scene's). Read-only for a host: the rocket turns through
    /// getInput() (drag(), resetViewAndFocusOnRocket()) and replaceRocketObjects(), which turn the
    /// objects with it; RocketRotation's orbitRocket() or resetRocketRotation() called directly
    /// leave the objects out of step with the yaw, the roll and the carets' transform (Java's
    /// Scene turns them itself).
    [[nodiscard]] RocketRotation&       getRocketRotation() noexcept { return m_rotation; }
    [[nodiscard]] const RocketRotation& getRocketRotation() const noexcept { return m_rotation; }

    /// The lights (Scene.getLightController()).
    [[nodiscard]] LightModel&       getLightModel() noexcept { return m_lights; }
    [[nodiscard]] const LightModel& getLightModel() const noexcept { return m_lights; }

    /// getInputHandler(): the input of the view.
    [[nodiscard]] SceneInput&       getInput() noexcept { return m_input; }
    [[nodiscard]] const SceneInput& getInput() const noexcept { return m_input; }

private:
    /// The camera listener of the constructor: every light's visualizer placed again while they
    /// are shown.
    void refreshLightVisualizers();

    ViewportDimensions     m_viewport;
    RenderingConfiguration m_configuration;
    Camera                 m_camera;
    RocketRotation         m_rotation;
    /// Made after the configuration has the design's settings (its visualizers' visibility).
    LightModel                              m_lights;
    std::vector<SceneObject>                m_objects;
    CameraController                        m_controller;
    SceneInput                              m_input;
    Signal<const Camera&>::ScopedConnection m_cameraConnection;
};

}  // namespace QtRocket
