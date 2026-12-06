#include "QtRocket/figure3d/View3DPreferences.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::View3DPreferences
{
namespace
{

namespace Keys = PreferenceKeys;

/// GraphicsQualitySettings.RenderQuality.values().length - 1
constexpr int kMaxQualityIndex = kRenderQualityCount - 1;

/// The lower bound of the stored drag sensitivity: Java's literals 0.05d (getter) and 0.05f
/// (setter).
constexpr double kMinDragSensitivityRead = 0.05;

[[nodiscard]] int ordinal(RenderQuality quality) noexcept
{
    return static_cast<int>(quality);
}

/// RenderQuality.values()[index] for an index already in 0..2.
[[nodiscard]] RenderQuality qualityAt(int index) noexcept
{
    return static_cast<RenderQuality>(index);
}

/// Float.floatToIntBits(): the bits with every NaN made the canonical one.
[[nodiscard]] std::uint32_t floatToIntBits(float value) noexcept
{
    return std::isnan(value) ? 0x7fc00000U : std::bit_cast<std::uint32_t>(value);
}

void putOrRemoveBoolean(DocumentPreferences& documentPreferences, std::string_view key, bool value,
                        bool fallbackValue)
{
    if (value == fallbackValue)
    {
        documentPreferences.removePreference(key);
    }
    else
    {
        documentPreferences.putBoolean(key, value);
    }
}

void putOrRemoveInt(DocumentPreferences& documentPreferences, std::string_view key, int value,
                    int fallbackValue)
{
    if (value == fallbackValue)
    {
        documentPreferences.removePreference(key);
    }
    else
    {
        documentPreferences.putInt(key, value);
    }
}

void applyInteractionEffectPreference(RenderingConfiguration& config,
                                      const Preferences&      preferences)
{
    config.getQuality().setReduceEffectsDuringInteraction(
        shouldReduceEffectsDuringInteraction(preferences));
}

}  // namespace

bool Values::operator==(const Values& other) const noexcept
{
    return renderQuality == other.renderQuality &&
           antiAliasingEnabled == other.antiAliasingEnabled && msaaEnabled == other.msaaEnabled &&
           shadowsEnabled == other.shadowsEnabled &&
           ambientOcclusionEnabled == other.ambientOcclusionEnabled &&
           roughnessBumpEnabled == other.roughnessBumpEnabled &&
           originAxesVisible == other.originAxesVisible &&
           lightVisualizersVisible == other.lightVisualizersVisible &&
           cameraPointOfInterestVisible == other.cameraPointOfInterestVisible &&
           rotateRocketOnDrag == other.rotateRocketOnDrag &&
           floatToIntBits(dragRotationSensitivity) ==
               floatToIntBits(other.dragRotationSensitivity) &&
           caretScaleWithView == other.caretScaleWithView;
}

// ---- a view's configuration

void applyDefaults(RenderingConfiguration& config, const Preferences& preferences)
{
    apply(config, load(preferences));
    applyInteractionEffectPreference(config, preferences);
}

void applyDefaults(RenderingConfiguration& config, const DocumentPreferences& documentPreferences,
                   const Preferences& preferences)
{
    apply(config, load(documentPreferences, preferences));
    applyInteractionEffectPreference(config, preferences);
}

void apply(RenderingConfiguration& config, const Values& values)
{
    GraphicsQualitySettings& quality = config.getQuality();
    quality.setQuality(values.renderQuality);
    quality.setFxaaEnabled(values.antiAliasingEnabled);
    quality.setMsaaEnabled(values.msaaEnabled);
    quality.setShadowsEnabled(values.shadowsEnabled);
    quality.setAmbientOcclusionEnabled(values.ambientOcclusionEnabled);
    quality.setRoughnessBumpEnabled(values.roughnessBumpEnabled);

    VisualEffectsSettings& visualEffects = config.getVisualEffects();
    visualEffects.setOriginAxesVisible(values.originAxesVisible);
    visualEffects.setLightVisualizersVisible(values.lightVisualizersVisible);
    visualEffects.setCameraPointOfInterestVisible(values.cameraPointOfInterestVisible);
    visualEffects.setRotateRocketOnDrag(values.rotateRocketOnDrag);
    visualEffects.setDragRotationSensitivity(values.dragRotationSensitivity);
    visualEffects.setCaretScaleWithView(values.caretScaleWithView);
}

void applyQualityDefaults(RenderingConfiguration& config, const Preferences& preferences)
{
    applyDefaults(config, preferences);
}

void applyVisualDefaults(RenderingConfiguration& config, const Preferences& preferences)
{
    const Values           values        = load(preferences);
    VisualEffectsSettings& visualEffects = config.getVisualEffects();
    visualEffects.setOriginAxesVisible(values.originAxesVisible);
    visualEffects.setLightVisualizersVisible(values.lightVisualizersVisible);
    visualEffects.setCameraPointOfInterestVisible(values.cameraPointOfInterestVisible);
    visualEffects.setRotateRocketOnDrag(values.rotateRocketOnDrag);
    visualEffects.setDragRotationSensitivity(values.dragRotationSensitivity);
    visualEffects.setCaretScaleWithView(values.caretScaleWithView);
}

// ---- the twelve values together

Values load(const Preferences& preferences)
{
    return Values{
        .renderQuality                = getDefaultRenderQuality(preferences),
        .antiAliasingEnabled          = isAntiAliasingEnabled(preferences),
        .msaaEnabled                  = isMsaaEnabled(preferences),
        .shadowsEnabled               = isShadowsEnabled(preferences),
        .ambientOcclusionEnabled      = isAmbientOcclusionEnabled(preferences),
        .roughnessBumpEnabled         = isRoughnessBumpEnabled(preferences),
        .originAxesVisible            = isOriginAxesVisible(preferences),
        .lightVisualizersVisible      = areLightVisualizersVisible(preferences),
        .cameraPointOfInterestVisible = isCameraPointOfInterestVisible(preferences),
        .rotateRocketOnDrag           = isRotateRocketOnDrag(preferences),
        .dragRotationSensitivity      = getDragRotationSensitivity(preferences),
        .caretScaleWithView           = isCaretScaleWithView(preferences),
    };
}

Values load(const DocumentPreferences& documentPreferences, const Preferences& preferences)
{
    return Values{
        .renderQuality           = getRenderQuality(documentPreferences, preferences),
        .antiAliasingEnabled     = isAntiAliasingEnabled(preferences),
        .msaaEnabled             = isMsaaEnabled(preferences),
        .shadowsEnabled          = getShadowsEnabled(documentPreferences, preferences),
        .ambientOcclusionEnabled = getAmbientOcclusionEnabled(documentPreferences, preferences),
        .roughnessBumpEnabled    = getRoughnessBumpEnabled(documentPreferences, preferences),
        .originAxesVisible       = getOriginAxesVisible(documentPreferences, preferences),
        .lightVisualizersVisible = getLightVisualizersVisible(documentPreferences, preferences),
        .cameraPointOfInterestVisible =
            getCameraPointOfInterestVisible(documentPreferences, preferences),
        .rotateRocketOnDrag      = getRotateRocketOnDrag(documentPreferences, preferences),
        .dragRotationSensitivity = getDragRotationSensitivity(preferences),
        .caretScaleWithView      = getCaretScaleWithView(documentPreferences, preferences),
    };
}

void save(Preferences& preferences, const Values& values)
{
    setDefaultRenderQuality(preferences, values.renderQuality);
    setAntiAliasingEnabled(preferences, values.antiAliasingEnabled);
    setMsaaEnabled(preferences, values.msaaEnabled);
    setShadowsEnabled(preferences, values.shadowsEnabled);
    setAmbientOcclusionEnabled(preferences, values.ambientOcclusionEnabled);
    setRoughnessBumpEnabled(preferences, values.roughnessBumpEnabled);
    setOriginAxesVisible(preferences, values.originAxesVisible);
    setLightVisualizersVisible(preferences, values.lightVisualizersVisible);
    setCameraPointOfInterestVisible(preferences, values.cameraPointOfInterestVisible);
    setRotateRocketOnDrag(preferences, values.rotateRocketOnDrag);
    setDragRotationSensitivity(preferences, values.dragRotationSensitivity);
    setCaretScaleWithView(preferences, values.caretScaleWithView);
}

void saveToDocument(DocumentPreferences& documentPreferences, const Preferences& preferences,
                    const Values& values)
{
    putOrRemoveInt(documentPreferences, DocumentPreferences::kPref3DRenderQuality,
                   ordinal(values.renderQuality), ordinal(getDefaultRenderQuality(preferences)));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DShadowsEnabled,
                       values.shadowsEnabled, isShadowsEnabled(preferences));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DAmbientOcclusionEnabled,
                       values.ambientOcclusionEnabled, isAmbientOcclusionEnabled(preferences));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DRoughnessBumpEnabled,
                       values.roughnessBumpEnabled, isRoughnessBumpEnabled(preferences));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DOriginAxesVisible,
                       values.originAxesVisible, isOriginAxesVisible(preferences));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DLightVisualizersVisible,
                       values.lightVisualizersVisible, areLightVisualizersVisible(preferences));
    putOrRemoveBoolean(
        documentPreferences, DocumentPreferences::kPref3DCameraPointOfInterestVisible,
        values.cameraPointOfInterestVisible, isCameraPointOfInterestVisible(preferences));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DRotateRocketOnDrag,
                       values.rotateRocketOnDrag, isRotateRocketOnDrag(preferences));
    putOrRemoveBoolean(documentPreferences, DocumentPreferences::kPref3DCaretScaleWithView,
                       values.caretScaleWithView, isCaretScaleWithView(preferences));
}

// ---- the document values one by one

RenderQuality getRenderQuality(const DocumentPreferences& documentPreferences,
                               const Preferences&         preferences)
{
    const int fallback = ordinal(getDefaultRenderQuality(preferences));
    int choice = documentPreferences.getInt(DocumentPreferences::kPref3DRenderQuality, fallback);
    choice     = MathUtil::clamp(choice, 0, kMaxQualityIndex);
    return qualityAt(choice);
}

bool getShadowsEnabled(const DocumentPreferences& documentPreferences,
                       const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DShadowsEnabled,
                                          isShadowsEnabled(preferences));
}

bool getAmbientOcclusionEnabled(const DocumentPreferences& documentPreferences,
                                const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DAmbientOcclusionEnabled,
                                          isAmbientOcclusionEnabled(preferences));
}

bool getRoughnessBumpEnabled(const DocumentPreferences& documentPreferences,
                             const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DRoughnessBumpEnabled,
                                          isRoughnessBumpEnabled(preferences));
}

bool getOriginAxesVisible(const DocumentPreferences& documentPreferences,
                          const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DOriginAxesVisible,
                                          isOriginAxesVisible(preferences));
}

bool getLightVisualizersVisible(const DocumentPreferences& documentPreferences,
                                const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DLightVisualizersVisible,
                                          areLightVisualizersVisible(preferences));
}

bool getCameraPointOfInterestVisible(const DocumentPreferences& documentPreferences,
                                     const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DCameraPointOfInterestVisible,
                                          isCameraPointOfInterestVisible(preferences));
}

bool getRotateRocketOnDrag(const DocumentPreferences& documentPreferences,
                           const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DRotateRocketOnDrag,
                                          isRotateRocketOnDrag(preferences));
}

bool getCaretScaleWithView(const DocumentPreferences& documentPreferences,
                           const Preferences&         preferences)
{
    return documentPreferences.getBoolean(DocumentPreferences::kPref3DCaretScaleWithView,
                                          isCaretScaleWithView(preferences));
}

// ---- the application values one by one

RenderQuality getDefaultRenderQuality(const Preferences& preferences)
{
    const int choice = preferences.getChoice(Keys::kOpenglRenderQuality, kMaxQualityIndex,
                                             ordinal(RenderQuality::HIGH));
    return qualityAt(choice);
}

void setDefaultRenderQuality(Preferences& preferences, RenderQuality quality)
{
    preferences.putChoice(Keys::kOpenglRenderQuality, ordinal(quality));
}

bool isAntiAliasingEnabled(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglEnableAa, true);
}

void setAntiAliasingEnabled(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglEnableAa, enabled);
}

bool isMsaaEnabled(const Preferences& preferences)
{
    return preferences.isMsaaEnabled();
}

void setMsaaEnabled(Preferences& preferences, bool enabled)
{
    preferences.setMsaaEnabled(enabled);
}

bool isShadowsEnabled(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglEnableShadows, false);
}

bool isAmbientOcclusionEnabled(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglEnableAmbientOcclusion, false);
}

bool shouldReduceEffectsDuringInteraction(const Preferences& preferences)
{
    return preferences.shouldReduceEffectsDuring3DInteraction();
}

bool isRoughnessBumpEnabled(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglEnableRoughnessBump, true);
}

void setShadowsEnabled(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglEnableShadows, enabled);
}

void setAmbientOcclusionEnabled(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglEnableAmbientOcclusion, enabled);
}

void setReduceEffectsDuringInteraction(Preferences& preferences, bool enabled)
{
    preferences.setReduceEffectsDuring3DInteraction(enabled);
}

void setRoughnessBumpEnabled(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglEnableRoughnessBump, enabled);
}

bool isOriginAxesVisible(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglShowOriginAxes, false);
}

void setOriginAxesVisible(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglShowOriginAxes, enabled);
}

bool areLightVisualizersVisible(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglShowLightVisualizers, false);
}

void setLightVisualizersVisible(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglShowLightVisualizers, enabled);
}

bool isCameraPointOfInterestVisible(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglShowCameraPointOfInterest, false);
}

void setCameraPointOfInterestVisible(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglShowCameraPointOfInterest, enabled);
}

bool isRotateRocketOnDrag(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglRotateRocketOnDrag, true);
}

void setRotateRocketOnDrag(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglRotateRocketOnDrag, enabled);
}

float getDragRotationSensitivity(const Preferences& preferences)
{
    const double factor = preferences.getDouble(Keys::kOpenglDragRotationSensitivity,
                                                std::numeric_limits<double>::quiet_NaN());
    if (!std::isnan(factor))
    {
        return static_cast<float>(MathUtil::javaMax(kMinDragSensitivityRead, factor));
    }
    return VisualEffectsSettings::kDefaultDragRotationSensitivity;
}

void setDragRotationSensitivity(Preferences& preferences, float sensitivity)
{
    // Math.max(0.05f, sensitivity) in float, widened to the double putDouble() takes.
    preferences.putDouble(
        Keys::kOpenglDragRotationSensitivity,
        MathUtil::javaMax(static_cast<double>(VisualEffectsSettings::kMinDragRotationSensitivity),
                          static_cast<double>(sensitivity)));
}

bool isCaretScaleWithView(const Preferences& preferences)
{
    return preferences.getBoolean(Keys::kOpenglScaleCaretsWithView, false);
}

void setCaretScaleWithView(Preferences& preferences, bool enabled)
{
    preferences.putBoolean(Keys::kOpenglScaleCaretsWithView, enabled);
}

}  // namespace QtRocket::View3DPreferences
