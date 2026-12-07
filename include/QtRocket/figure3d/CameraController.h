#pragma once

#include <functional>
#include <optional>

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

class Camera;
class RenderingConfiguration;
class RocketRotation;

/// What the 3D view's camera does with the user's input and the rocket (OpenRocket's
/// figure3d/scene/controllers/CameraController with its interface CameraControls): the side view
/// and the fit to the rocket, the wheel towards the cursor, the camera's orbit and pan, the zoom
/// selector's scale and whether the camera follows the fitted distance.
///
/// It holds no Rocket (no component pointer outlives a tree change): the host gives the rocket's
/// length to initialize() and its aerodynamic bounds through a BoundsProvider (Java's
/// Rocket.getBoundingBox(), the selected configuration's, never empty: QtRocket's
/// Rocket::getBoundingBox()). It turns the camera and reads the rocket's drag rotation (Java's
/// scene, of which RocketRotation is the part the controller calls), both the host's, and the
/// drag sensitivity of the host's rendering configuration; all of them must outlive it.
///
/// - focusOnRocket() fits the UNROTATED bounds times 20 (world units) at the camera's current
///   pitch and puts the centre of interest at the rocket transform of the bounds' centre, so a
///   rocket drag never changes the distance of 100 %; it resets the view offset, remembers the
///   fitted distance (getFocusedDistance()) and the bounds, and fits from then on
///   (isZoomFitting()). refitOnRocketBoundsChange() fits again only when the bounds differ by more
///   than MathUtil::equals() (a relative 1e-8).
/// - handleScroll(delta, x, y, w, h): the wheel, @p delta world units closer per notch (U-M6-2:
///   the fixed step is kept; fractional notches are accepted), then the centre's x moves by (1 -
///   new / old) of the way to the world point under the cursor on the plane through the look-at
///   target. The cursor and the size are the window's (logical pixels), never the framebuffer's;
///   the plane comes from the new distance's projection and the last update's view matrix and eye
///   (Camera: the view matrix changes only in update()).
/// - handlePan(): the camera's pan with the window's size, then the rocket's pivot follows the
///   centre's x while the rocket is unrotated.
/// - handleOrbit(): the camera orbits by 0.01 * the drag sensitivity *
/// computeZoomSensitivityFactor()
///   radians per pixel (with "Rotate rocket when dragging" off).
/// - getZoomScale() is the zoom selector's scale, the fitted distance over the distance (a float
///   quotient widened); setZoomScale() sets the distance to (float) (fitted / scale), clamped to
///   the camera's zoom limits (5 % to 2000 %), and fits from then on only when |scale - 1| < 0.01.
///
/// The camera's listeners (Java's addCameraChangeListener()) are cameraChanged(), emitted after
/// every change the controller makes but initialize(), resize() and update(), and not after a
/// refused one (a fit without a provider, of empty bounds or of the last fit's bounds, an invalid
/// setZoomScale()), as in Java (the light visualizers follow the camera through it,
/// Scene3DOrchestrator's constructor).
///
/// Identity matters (the listeners hold on to it), so a controller is neither copied nor moved. It
/// belongs to the GUI thread (Signal is not thread-safe; QtRocket has no render thread).
///
/// Deviations from Java: CameraControls, an interface with this one implementation, is not ported
/// (its default method computeZoomSensitivityFactor() is a member here, and its default
/// handleScroll(delta, x, y, w, h) is this class's own); initialize() takes the rocket's length
/// instead of the rocket; zoomFitting is no volatile (one thread); getFocusedDistance() is new (a
/// field of Java's, which the pins and the GUI's zoom model read).
class CameraController
{
public:
    /// The rocket's aerodynamic bounds (m) at the time of the call (Java's
    /// Rocket.getBoundingBox()).
    using BoundsProvider = std::function<BoundingBox()>;

    /// CameraController(rocket, camera, scene, configuration): a controller of @p camera and
    /// @p rotation that reads the drag sensitivity of @p configuration and the rocket's bounds
    /// through @p bounds (an empty provider is Java's null rocket: the fits do nothing).
    CameraController(Camera& camera, RocketRotation& rotation,
                     const RenderingConfiguration& configuration, BoundsProvider bounds);
    ~CameraController() = default;

    CameraController(const CameraController&)            = delete;
    CameraController& operator=(const CameraController&) = delete;
    CameraController(CameraController&&)                 = delete;
    CameraController& operator=(CameraController&&)      = delete;

    /// initialize(Rocket, float): the side view at @p aspectRatio, the centre of interest at
    /// (@p rocketLength / 2 * 20, 0, 0) (Rocket.getLength() in metres, halved in double), the
    /// fitted distance the camera's distance, and the rocket's pivot from the camera.
    void initialize(double rocketLength, float aspectRatio);

    /// focusOnRocket(): fits the rocket's bounds (above); nothing without a provider or for empty
    /// bounds.
    void focusOnRocket();

    /// refitOnRocketBoundsChange(): focusOnRocket() unless the bounds are those of the last fit.
    void refitOnRocketBoundsChange();

    /// resetView(): the side view without a view offset, the view matrix again (update()), and the
    /// rocket's pivot from the camera. "Zoom to fit" is Scene3DOrchestrator::
    /// resetViewAndFocusOnRocket() (SceneInput::resetViewAndFocusOnRocket()):
    /// RocketRotation::resetRocketRotation() with RocketRotation::applyIncrementToRocketObjects()
    /// over the scene's objects (Java's Scene.resetRocketRotation() turns them back), resetView(),
    /// focusOnRocket(), then update(); never the controller's and the rotation's calls alone, which
    /// would leave the rocket objects turned.
    void resetView();

    /// handleScroll(float): the camera's dolly() by @p scrollDelta; fitting stops.
    void handleScroll(float scrollDelta);

    /// handleScroll(float, int, int, int, int): the wheel towards the cursor (@p mouseX, @p mouseY
    /// of a window of @p viewportWidth x @p viewportHeight logical pixels; above); fitting stops.
    void handleScroll(float scrollDelta, int mouseX, int mouseY, int viewportWidth,
                      int viewportHeight);

    /// handleOrbit(float, float): the camera orbits by (@p dx, @p dy) pixels (above).
    void handleOrbit(float dx, float dy);

    /// handlePan(float, float, int, int): the camera pans by (@p dx, @p dy) pixels of a window of
    /// @p viewportWidth x @p viewportHeight logical pixels, and the pivot follows (above).
    void handlePan(float dx, float dy, int viewportWidth, int viewportHeight);

    /// update(): the camera's update() (once per frame).
    void update() noexcept;

    /// getZoomScale(): the fitted distance over the distance (float, widened), or 1 before any fit
    /// (a fitted distance not above 0).
    [[nodiscard]] double getZoomScale() const noexcept;

    /// setZoomScale(double): the distance (float) (fitted / @p scale), clamped to the zoom limits;
    /// fitting only when |@p scale - 1| < 0.01. Nothing for a scale that is not finite and
    /// positive, or before any fit.
    void setZoomScale(double scale);

    /// isZoomFitting(): whether resizes and bounds changes fit the camera again (true before any
    /// fit).
    [[nodiscard]] bool isZoomFitting() const noexcept;

    /// setZoomFitting(boolean): an explicit distance turns fitting off, so that a resize changes
    /// the aspect alone.
    void setZoomFitting(bool zoomFitting) noexcept { m_zoomFitting = zoomFitting; }

    /// resize(float): the camera's aspect ratio. (A resize while fitting also calls
    /// focusOnRocket(): Scene3DOrchestrator.resize().)
    void resize(float newAspectRatio) noexcept;

    /// computeZoomSensitivityFactor() (CameraControls' default method): (float) max(0.25, 1 /
    /// getZoomScale()) in double while the scale is above 1 (zoomed in: a drag turns less), else
    /// 1; also 1 for a scale that is NaN or infinite.
    [[nodiscard]] float computeZoomSensitivityFactor() const noexcept;

    /// The distance of the last fit (Java's focusedDistance; the camera's distance after
    /// initialize()).
    [[nodiscard]] float getFocusedDistance() const noexcept { return m_focusedDistance; }

    /// getCamera().
    [[nodiscard]] Camera&       getCamera() noexcept { return m_camera; }
    [[nodiscard]] const Camera& getCamera() const noexcept { return m_camera; }

    /// The camera's listeners (addCameraChangeListener()/removeCameraChangeListener()), called
    /// with the camera after each change but initialize(), resize(), update() and a refused one
    /// (above).
    [[nodiscard]] Signal<const Camera&>& cameraChanged() noexcept { return m_cameraChanged; }

private:
    /// focusOnRocket(BoundingBox).
    void focusOnRocket(const BoundingBox& bounds);
    /// unprojectToCoIPlane(): the world point under the window point (@p mouseX, @p mouseY) on the
    /// plane through the effective look-at target, perpendicular to the view, or nothing when the
    /// ray runs nearly parallel to it or meets it behind the camera.
    [[nodiscard]] std::optional<Vector3f> unprojectToCoIPlane(int mouseX, int mouseY,
                                                              int viewportWidth,
                                                              int viewportHeight) const noexcept;
    void                                  notifyCameraChanged() const;

    Camera&                       m_camera;
    RocketRotation&               m_rotation;
    const RenderingConfiguration& m_configuration;
    BoundsProvider                m_bounds;
    Signal<const Camera&>         m_cameraChanged;
    float                         m_focusedDistance{0.0F};
    /// The bounds of the last fit (Java's lastFittedRocketBounds, null before the first).
    std::optional<BoundingBox> m_lastFittedRocketBounds;
    /// Whether the camera follows the fitted distance: a state of its own rather than "the
    /// distance is the fitted one", so that a fit after a resize cannot undo a zoom made in
    /// between.
    bool m_zoomFitting{true};
};

}  // namespace QtRocket
