#pragma once

#include "QtRocket/figure3d/CameraConstants.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

/// The 3D view's orbit camera (OpenRocket's figure3d/scene/graph/Camera): a perspective camera
/// that looks at its centre of interest from a distance, at a yaw (getAngleX()) and a pitch
/// (getAngleY()), the whole rig shifted by a view offset.
///
/// World units are RenderingConstants::kWorldScale (20) per metre; the rocket lies along +x, y is
/// up. The eye is at the effective look-at target (the centre of interest plus the view offset)
/// plus the distance along (sin yaw cos pitch, sin pitch, cos yaw cos pitch); the up vector is
/// normalize(-sin yaw sin pitch, cos pitch, -cos yaw sin pitch), which stays continuous across the
/// poles (the design view's camera never clamps its pitch). The projection is JOML's perspective
/// with the effective clipping planes, which follow the distance: near = clamp(0.02 d, 0.002, the
/// near plane given), far = max(the far plane given, 25 d).
///
/// The view matrix and the eye change ONLY in update() (once per frame) and in the constructor,
/// setCenterOfInterest(), fitBounds(), setDistance() and setZoomLimits(), as in Java: orbit() and
/// pan() change the angles, the centre and the offset without them, dolly() updates the projection
/// alone. So a pan moves along the axes of the last update's view matrix, and the controller's
/// wheel combines the projection of the new distance with the view matrix and the eye of the last
/// update (the figure3d-scene pins hold exactly that).
///
/// Every formula keeps Java's float arithmetic and its choice of double (fitBounds() divides by a
/// double tangent; the angles' sines and cosines are (float) Math.sin of the float widened),
/// through figure3d's JOML math (lookAt, perspective, positiveX/Y) in Java's chains. sin, cos, tan
/// and hypot are libm's in their last bits.
///
/// A camera is made by builder() (Java's constructor is private): the builder's defaults are
/// CameraConstants' (a field of view of 45 degrees, clipping planes 0.1 and 100, a fixed centre of
/// interest), a new camera's distance 8, its zoom limits 0.5 to 30, its yaw 25 and its pitch 30
/// degrees. The design view's camera (Scene3DOrchestrator.create()) is
/// `builder().withFieldOfView(MathUtil::javaToRadians(10)).withAspectRatio(viewport aspect)
/// .withClippingPlanes(0.1F, 100.0F).withFixedCenterOfInterest(false).build()`.
///
/// A plain value (Java's getPosition() returned a copy so that a caller could not move the eye: a
/// C++ copy does that). Not ported: setForceFixedUp() (the legacy fixed up vector of the Photo
/// Studio, which is not ported) and getPosition(Vector3f) (getPosition() returns a value).
class Camera
{
public:
    /// The settings a camera is made with (Camera.Builder), CameraConstants' by default.
    class Builder
    {
    public:
        /// withFieldOfView(double): the vertical field of view in radians, narrowed to float.
        Builder& withFieldOfView(double fov) noexcept;
        /// withAspectRatio(float): width over height (default 1).
        Builder& withAspectRatio(float aspectRatio) noexcept;
        /// withClippingPlanes(float, float): the near and far planes the effective ones are bound
        /// by (default 0.1 and 100).
        Builder& withClippingPlanes(float zNear, float zFar) noexcept;
        /// withFixedCenterOfInterest(boolean): whether setCenterOfInterest() and pan() do nothing
        /// (default true; the design view's camera is free).
        Builder& withFixedCenterOfInterest(bool fixed) noexcept;

        /// build(): a camera of these settings.
        [[nodiscard]] Camera build() const noexcept;

    private:
        float m_fov{CameraConstants::kDefaultFieldOfView};
        float m_aspectRatio{1.0F};
        float m_zNear{CameraConstants::kDefaultZNear};
        float m_zFar{CameraConstants::kDefaultZFar};
        bool  m_fixedCenterOfInterest{true};
    };

    /// builder(): a builder with CameraConstants' defaults.
    [[nodiscard]] static Builder builder() noexcept { return {}; }

    /// getAngleX(): the yaw in radians.
    [[nodiscard]] float getAngleX() const noexcept { return m_angleX; }
    /// setAngleX(float) (the view matrix follows at the next update()).
    void setAngleX(float angleX) noexcept { m_angleX = angleX; }
    /// getAngleY(): the pitch in radians.
    [[nodiscard]] float getAngleY() const noexcept { return m_angleY; }
    /// setAngleY(float) (the view matrix follows at the next update()).
    void setAngleY(float angleY) noexcept { m_angleY = angleY; }

    /// setAspectRatio(float): width over height, and the projection again.
    void setAspectRatio(float aspectRatio) noexcept;
    /// The aspect ratio (a field of Java's, which the pins and the renderer read).
    [[nodiscard]] float getAspectRatio() const noexcept { return m_aspectRatio; }

    /// getFieldOfView(): the vertical field of view in radians.
    [[nodiscard]] float getFieldOfView() const noexcept { return m_fov; }
    /// setFieldOfView(double): narrowed to float, and the projection again.
    void setFieldOfView(double fov) noexcept;

    /// The near clipping plane of the projection (Java's private getEffectiveNearPlane()):
    /// clamp(d * 0.02, 0.002, the near plane given) for the distance d, or for 8 while the distance
    /// is not positive.
    [[nodiscard]] float getEffectiveNearPlane() const noexcept;
    /// The far clipping plane (getEffectiveFarPlane()): max(the far plane given, d * 25).
    [[nodiscard]] float getEffectiveFarPlane() const noexcept;

    /// setSideView(): yaw and pitch 0 (the view matrix follows at the next update()).
    void setSideView() noexcept;

    /// setCenterOfInterest(Vector3f): the point the camera orbits and looks at (before the view
    /// offset), and the view matrix again; nothing while the centre is fixed.
    void setCenterOfInterest(const Vector3f& centerOfInterest) noexcept;
    /// getCenterOfInterest().
    [[nodiscard]] Vector3f getCenterOfInterest() const noexcept { return m_centerOfInterest; }

    /// fitBounds(Vector3f): the distance at which a box of @p boxDimensions (world units) fits the
    /// view at the current pitch and every yaw (its horizontal extent is hypot(x, z), its
    /// projected height |y| cos(pitch) + extent |sin(pitch)|; the larger of the two fields of
    /// view's distances times 1.2, at least 0.1), with the zoom limits 5 % and 2000 % of it
    /// (max(0.1, 0.05 f) and max(20 min, 20 f)); then the projection and the view matrix again.
    void fitBounds(const Vector3f& boxDimensions) noexcept;

    /// orbit(float, float, float): yaw -= dx * sensitivity, pitch += dy * sensitivity (clamped to
    /// +-89 degrees only while setPitchClampingEnabled(true)); the view matrix follows at the next
    /// update().
    void orbit(float dx, float dy, float sensitivity) noexcept;

    /// pan(float, float, int, int): moves the rig parallel to the view plane by (dx, dy) pixels of
    /// a viewport of @p viewportWidth x @p viewportHeight (the window's logical size, never the
    /// framebuffer's), along the axes of the last update's view matrix: the horizontal (world x)
    /// part moves the centre of interest, the rest the view offset. Nothing while the centre is
    /// fixed or the viewport is empty; the view matrix follows at the next update().
    void pan(float dx, float dy, int viewportWidth, int viewportHeight) noexcept;

    /// resetViewOffset(): the view offset back to zero.
    void resetViewOffset() noexcept { m_viewOffset.zero(); }
    /// The view offset (a field of Java's, which vertical panning moves).
    [[nodiscard]] Vector3f getViewOffset() const noexcept { return m_viewOffset; }
    /// getEffectiveLookAt(): the centre of interest plus the view offset.
    [[nodiscard]] Vector3f getEffectiveLookAt() const noexcept;

    /// dolly(float): the distance less @p scrollAmount world units (positive moves closer),
    /// clamped to the zoom limits, and the projection again (not the view matrix: update()).
    void dolly(float scrollAmount) noexcept;

    /// setDistance(float): the distance, clamped to the zoom limits, the projection and the view
    /// matrix again.
    void setDistance(float distance) noexcept;
    /// getDistance(): the distance from the centre of interest.
    [[nodiscard]] float getDistance() const noexcept { return m_distance; }

    /// setZoomLimits(float, float): the distance's limits, the distance clamped to them, the
    /// projection and the view matrix again.
    /// @throws BugError when @p minZoom is negative or @p maxZoom not above it (Java:
    ///         IllegalArgumentException).
    void setZoomLimits(float minZoom, float maxZoom);
    /// The lower zoom limit (a field of Java's: the nearest distance).
    [[nodiscard]] float getMinZoom() const noexcept { return m_minZoom; }
    /// The upper zoom limit (the farthest distance).
    [[nodiscard]] float getMaxZoom() const noexcept { return m_maxZoom; }

    /// setPitchClampingEnabled(boolean): whether orbit() keeps the pitch within +-89 degrees
    /// (off by default, and in the design view).
    void setPitchClampingEnabled(bool enabled) noexcept { m_pitchClampingEnabled = enabled; }

    /// update(): the eye and the view matrix from the angles, the distance, the centre and the
    /// offset (once per frame).
    void update() noexcept { updateViewMatrix(); }

    /// getViewMatrix(): the view matrix of the last update.
    [[nodiscard]] const Matrix4f& getViewMatrix() const noexcept { return m_viewMatrix; }
    /// getProjectionMatrix().
    [[nodiscard]] const Matrix4f& getProjectionMatrix() const noexcept
    {
        return m_projectionMatrix;
    }
    /// getPosition(): the eye of the last update (world units).
    [[nodiscard]] Vector3f getPosition() const noexcept { return m_position; }

private:
    Camera(float fov, float aspectRatio, float zNear, float zFar,
           bool fixedCenterOfInterest) noexcept;

    void updateProjectionMatrix() noexcept;
    void updateViewMatrix() noexcept;

    Vector3f m_position;
    bool     m_fixedCenterOfInterest;
    Vector3f m_centerOfInterest;
    /// Shifts the whole rig (eye and look-at target) without moving the orbit pivot: horizontal
    /// panning goes to the centre's x, vertical panning here.
    Vector3f m_viewOffset;
    float    m_distance{CameraConstants::kDefaultDistance};
    float    m_angleX{CameraConstants::kDefaultAngleX};
    float    m_angleY{CameraConstants::kDefaultAngleY};
    bool     m_pitchClampingEnabled{false};
    float    m_minZoom{CameraConstants::kDefaultMinZoom};
    float    m_maxZoom{CameraConstants::kDefaultMaxZoom};
    Matrix4f m_projectionMatrix;
    Matrix4f m_viewMatrix;
    float    m_fov;
    float    m_aspectRatio;
    float    m_zNear;
    float    m_zFar;
};

}  // namespace QtRocket
