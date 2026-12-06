#pragma once

#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

/// The quality and cost trade-offs of a 3D view's meshes and rendering (OpenRocket's
/// figure3d/scene/properties/GraphicsQualitySettings): the quality tier, the x-ray opacity, back
/// face culling and the switches of the optional effects (procedural surface roughness, FXAA, MSAA,
/// shadows, ambient occlusion, fewer effects while the user drags), and what the renderer derives
/// from them per tier. A plain value: a view's RenderingConfiguration holds one; View3DPreferences
/// fills it from the application's and the document's preferences.
///
/// The quality tier is Java's nested enum GraphicsQualitySettings.RenderQuality, here the
/// standalone RenderQuality (figure3d/RenderQuality.h).
///
/// Threads: Java marks the MSAA and reduce-effects flags volatile, as its preferences listener
/// writes them on the event thread while its render thread reads them; QtRocket renders on the GUI
/// thread (no render thread), so every member is a plain value of the GUI thread.
///
/// Each method that switches on the quality throws BugError for a RenderQuality outside LOW,
/// MEDIUM and HIGH (a cast of another value is a programming error; Java's enum has no such value).
class GraphicsQualitySettings
{
public:
    /// DEFAULT_QUALITY
    static constexpr RenderQuality kDefaultQuality = RenderQuality::HIGH;
    /// DEFAULT_XRAY_OPACITY: the opacity of the see-through components in the "3D Figure" view.
    static constexpr float kDefaultXrayOpacity = 0.1F;
    /// DEFAULT_BACKFACE_CULLING
    static constexpr bool kDefaultBackfaceCulling = true;
    /// DEFAULT_ROUGHNESS_BUMP
    static constexpr bool kDefaultRoughnessBump = true;
    /// DEFAULT_FXAA
    static constexpr bool kDefaultFxaa = true;
    /// DEFAULT_MSAA
    static constexpr bool kDefaultMsaa = true;
    /// DEFAULT_SHADOWS
    static constexpr bool kDefaultShadows = false;
    /// DEFAULT_AMBIENT_OCCLUSION
    static constexpr bool kDefaultAmbientOcclusion = false;
    /// DEFAULT_REDUCE_EFFECTS_DURING_INTERACTION
    static constexpr bool kDefaultReduceEffectsDuringInteraction = false;

    /// MAX_ROUGHNESS_STRENGTH: the bump strength of the roughest finish (the smoothest is 0).
    static constexpr float kMaxRoughnessStrength = 1.2F;
    /// SOFT_ROUGHNESS_EXPONENT: how the strength grows with the roughness below HIGH. The finishes
    /// are not spread evenly over the range (polished to regular paint sit in its first eighth), so
    /// an exponent above 1 leaves the roughest alone and pulls the fine ones down.
    static constexpr double kSoftRoughnessExponent = 1.25;
    /// SOFT_FINE_FREQUENCY: the grain frequency of the smoothest finish below HIGH, in noise cells
    /// per world unit (1 unit = 50 mm).
    static constexpr float kSoftFineFrequency = 14.0F;
    /// SOFT_COARSE_FREQUENCY: the grain frequency of the roughest finish below HIGH.
    static constexpr float kSoftCoarseFrequency = 8.0F;
    /// DETAILED_MAX_FREQUENCY: the grain frequency of the roughest finish at HIGH.
    static constexpr float kDetailedMaxFrequency = 300.0F;

    /// The defaults above (Java's field initializers).
    GraphicsQualitySettings() = default;

    [[nodiscard]] RenderQuality getQuality() const noexcept { return m_quality; }
    void                        setQuality(RenderQuality quality) noexcept { m_quality = quality; }

    /// The opacity of the see-through components in the x-ray mode (TransparencyPolicy).
    [[nodiscard]] float getXrayOpacity() const noexcept { return m_xrayOpacity; }
    void                setXrayOpacity(float xrayOpacity) noexcept { m_xrayOpacity = xrayOpacity; }

    [[nodiscard]] bool isBackfaceCullingEnabled() const noexcept { return m_useBackfaceCulling; }
    void setBackfaceCullingEnabled(bool enabled) noexcept { m_useBackfaceCulling = enabled; }

    /// The user's "Surface roughness" switch; whether the bump is drawn is
    /// isRoughnessBumpRendered().
    [[nodiscard]] bool isRoughnessBumpEnabled() const noexcept { return m_enableRoughnessBump; }
    void setRoughnessBumpEnabled(bool enabled) noexcept { m_enableRoughnessBump = enabled; }

    /// Java: isFXAAEnabled() (Fast Approximate Anti-Aliasing, a post pass).
    [[nodiscard]] bool isFxaaEnabled() const noexcept { return m_enableFxaa; }
    void               setFxaaEnabled(bool enabled) noexcept { m_enableFxaa = enabled; }

    /// Java: isMSAAEnabled() (multisample anti-aliasing of the scene's own framebuffer).
    [[nodiscard]] bool isMsaaEnabled() const noexcept { return m_enableMsaa; }
    void               setMsaaEnabled(bool enabled) noexcept { m_enableMsaa = enabled; }

    /// The quality tier's sample count of the scene's framebuffer, or 0 when MSAA is off: LOW 0,
    /// MEDIUM 2, HIGH 4 (getSceneSampleCount()). The renderer still caps it (GpuMemoryProfile,
    /// GL_MAX_SAMPLES).
    [[nodiscard]] int getSceneSampleCount() const;

    /// The bump strength to draw a surface of the given roughness with, @p roughnessAmount
    /// normalised to 0 (mirror) .. 1 (roughest) and clamped to that range first (a NaN stays NaN,
    /// as MathUtil.clamp leaves it): at HIGH kMaxRoughnessStrength * amount in float, below it
    /// (float) (kMaxRoughnessStrength * Math.pow(amount, kSoftRoughnessExponent)) in double. The
    /// second goes through pow, whose last bit is the math library's.
    [[nodiscard]] float getRoughnessStrength(float roughnessAmount) const;

    /// The grain frequency, in noise cells per world unit, of a surface of the given roughness
    /// (clamped as above): at HIGH kDetailedMaxFrequency * amount (a finer, denser grain that reads
    /// as more detailed up close, though it inverts the physical relationship), below it
    /// kSoftFineFrequency + (kSoftCoarseFrequency - kSoftFineFrequency) * amount (coarser as the
    /// surface gets rougher). Float arithmetic, as Java's.
    [[nodiscard]] float getRoughnessFrequency(float roughnessAmount) const;

    /// Whether the procedural roughness bump is drawn: wanted (isRoughnessBumpEnabled()) and above
    /// LOW, which skips the shader's most expensive per-fragment work whatever the user's choice.
    [[nodiscard]] bool isRoughnessBumpRendered() const noexcept;

    /// The shadow map's resolution scale: LOW 0.6, MEDIUM 1.0, HIGH 1.4.
    [[nodiscard]] float getShadowResolutionScale() const;

    [[nodiscard]] bool isShadowsEnabled() const noexcept { return m_shadowsEnabled; }
    void               setShadowsEnabled(bool enabled) noexcept { m_shadowsEnabled = enabled; }

    [[nodiscard]] bool isAmbientOcclusionEnabled() const noexcept
    {
        return m_ambientOcclusionEnabled;
    }
    void setAmbientOcclusionEnabled(bool enabled) noexcept { m_ambientOcclusionEnabled = enabled; }

    /// Whether shadows and the post passes pause while the user drags or turns the wheel.
    [[nodiscard]] bool shouldReduceEffectsDuringInteraction() const noexcept
    {
        return m_reduceEffectsDuringInteraction;
    }
    void setReduceEffectsDuringInteraction(bool reduce) noexcept
    {
        m_reduceEffectsDuringInteraction = reduce;
    }

    /// The SSAO kernel's sample count: LOW 12, MEDIUM 24, HIGH 32.
    [[nodiscard]] int getAmbientOcclusionSampleCount() const;
    /// The screen-space AO radius in view-space units: LOW 0.30, MEDIUM 0.40, HIGH 0.50.
    [[nodiscard]] float getAmbientOcclusionRadius() const;
    /// The AO intensity multiplier: LOW 0.70, MEDIUM 0.85, HIGH 1.0.
    [[nodiscard]] float getAmbientOcclusionStrength() const;
    /// The depth bias that limits AO self-occlusion: 0.015 at every tier.
    [[nodiscard]] static float getAmbientOcclusionBias() noexcept { return 0.015F; }

    /// Restores every default above.
    void resetToDefaults() noexcept;

private:
    RenderQuality m_quality{kDefaultQuality};
    float         m_xrayOpacity{kDefaultXrayOpacity};
    bool          m_useBackfaceCulling{kDefaultBackfaceCulling};
    bool          m_enableRoughnessBump{kDefaultRoughnessBump};
    bool          m_enableFxaa{kDefaultFxaa};
    bool          m_enableMsaa{kDefaultMsaa};
    bool          m_shadowsEnabled{kDefaultShadows};
    bool          m_ambientOcclusionEnabled{kDefaultAmbientOcclusion};
    bool          m_reduceEffectsDuringInteraction{kDefaultReduceEffectsDuringInteraction};
};

}  // namespace QtRocket
