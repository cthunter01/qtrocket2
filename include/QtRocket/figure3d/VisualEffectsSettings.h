#pragma once

namespace QtRocket
{

/// The helpers and interaction tuning of a 3D view (OpenRocket's
/// figure3d/scene/properties/VisualEffectsSettings), the part the design view reads: the origin
/// axes, the light visualizers, the rotation pivot marker, the CG/CP carets and their scaling, what
/// a drag does and how fast, and the ambient light. A plain value of the GUI thread; a view's
/// RenderingConfiguration holds one, and View3DPreferences fills the six stored ones.
///
/// Not ported (Photo Studio and the particles are not, U-M6-1; the design view never turns them
/// on, Scene3DOrchestrator.java:316): the motion blur pair (DEFAULT_MOTION_BLUR_ENABLED false,
/// DEFAULT_MOTION_BLUR_FACTOR 5), the particle switches (particleEffectsEnabled, staticParticles,
/// particleTime, spark/smoke/flame particles) and the smoke and flame colours, opacity and scales
/// (exhaustScale, flameAspectRatio, sparkConcentration, sparkWeight, particleLengthScale,
/// smokeLengthScale, flameExposureScale, sparkLengthScale, sparkSpreadScale).
class VisualEffectsSettings
{
public:
    /// DEFAULT_ORIGIN_AXES_VISIBLE
    static constexpr bool kDefaultOriginAxesVisible = false;
    /// DEFAULT_LIGHT_VISUALIZERS_VISIBLE
    static constexpr bool kDefaultLightVisualizersVisible = false;
    /// DEFAULT_CAMERA_POINT_OF_INTEREST_VISIBLE (View settings' "Show rotation pivot")
    static constexpr bool kDefaultCameraPointOfInterestVisible = false;
    /// DEFAULT_CARETS_VISIBLE
    static constexpr bool kDefaultCaretsVisible = true;
    /// DEFAULT_ROTATE_ROCKET_ON_DRAG
    static constexpr bool kDefaultRotateRocketOnDrag = true;
    /// DEFAULT_DRAG_ROTATION_SENSITIVITY: Java's
    /// CameraConstants.DEFAULT_ROTATION_SENSITIVITY_FACTOR (1.0f), which the camera's port must
    /// give the same value.
    static constexpr float kDefaultDragRotationSensitivity = 1.0F;
    /// DEFAULT_CARET_SCALE_WITH_VIEW
    static constexpr bool kDefaultCaretScaleWithView = false;
    /// DEFAULT_AMBIENT_LIGHT_FACTOR (SceneLighting's ambient term)
    static constexpr float kDefaultAmbientLightFactor = 0.1F;
    /// The smallest drag sensitivity setDragRotationSensitivity() keeps (Java's literal 0.05f).
    static constexpr float kMinDragRotationSensitivity = 0.05F;

    /// The defaults above (Java's field initializers).
    VisualEffectsSettings() = default;

    [[nodiscard]] bool isOriginAxesVisible() const noexcept { return m_originAxesVisible; }
    void setOriginAxesVisible(bool visible) noexcept { m_originAxesVisible = visible; }

    [[nodiscard]] bool areLightVisualizersVisible() const noexcept
    {
        return m_lightVisualizersVisible;
    }
    void setLightVisualizersVisible(bool visible) noexcept { m_lightVisualizersVisible = visible; }

    [[nodiscard]] bool isCameraPointOfInterestVisible() const noexcept
    {
        return m_cameraPointOfInterestVisible;
    }
    void setCameraPointOfInterestVisible(bool visible) noexcept
    {
        m_cameraPointOfInterestVisible = visible;
    }

    [[nodiscard]] bool areCaretsVisible() const noexcept { return m_caretsVisible; }
    void               setCaretsVisible(bool visible) noexcept { m_caretsVisible = visible; }

    /// Whether a left drag rotates the rocket (true) or orbits the camera (false).
    [[nodiscard]] bool isRotateRocketOnDrag() const noexcept { return m_rotateRocketOnDrag; }
    void setRotateRocketOnDrag(bool rotate) noexcept { m_rotateRocketOnDrag = rotate; }

    /// The multiplier of the camera orbit and the rocket rotation per dragged pixel.
    [[nodiscard]] float getDragRotationSensitivity() const noexcept
    {
        return m_dragRotationSensitivity;
    }
    /// Keeps Math.max(0.05f, @p sensitivity) in Java's float semantics: no upper bound, a NaN kept
    /// as NaN (Math.max of a NaN is NaN), -0.0 and anything below 0.05 raised to 0.05.
    void setDragRotationSensitivity(float sensitivity) noexcept;

    [[nodiscard]] bool isCaretScaleWithView() const noexcept { return m_caretScaleWithView; }
    void               setCaretScaleWithView(bool scaleWithView) noexcept
    {
        m_caretScaleWithView = scaleWithView;
    }

    [[nodiscard]] float getAmbientLightFactor() const noexcept { return m_ambientLightFactor; }
    /// Keeps Math.max(0.0f, @p factor): no upper bound, NaN kept, -0.0 made 0.0.
    void setAmbientLightFactor(float factor) noexcept;

    /// Restores every default above.
    void resetToDefaults() noexcept;

private:
    bool  m_originAxesVisible{kDefaultOriginAxesVisible};
    bool  m_lightVisualizersVisible{kDefaultLightVisualizersVisible};
    bool  m_cameraPointOfInterestVisible{kDefaultCameraPointOfInterestVisible};
    bool  m_caretsVisible{kDefaultCaretsVisible};
    bool  m_rotateRocketOnDrag{kDefaultRotateRocketOnDrag};
    float m_dragRotationSensitivity{kDefaultDragRotationSensitivity};
    bool  m_caretScaleWithView{kDefaultCaretScaleWithView};
    float m_ambientLightFactor{kDefaultAmbientLightFactor};
};

}  // namespace QtRocket
