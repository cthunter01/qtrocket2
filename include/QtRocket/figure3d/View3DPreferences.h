#pragma once

#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"

namespace QtRocket
{

class DocumentPreferences;
class Preferences;
class RenderingConfiguration;

/// The 3D view's settings in the application's and the document's preferences (OpenRocket's
/// figure3d/scene/properties/Figure3DPreferences, ported line by line as free functions): the
/// application defaults under the keys of PreferenceKeys.h (kOpenglRenderQuality ...
/// kOpenglScaleCaretsWithView), a design's own choices under DocumentPreferences' kPref3D... keys
/// (the .ork's `<docprefs>`), and how both reach a view's RenderingConfiguration.
///
/// The rules (pinned by the probe tools/openrocket-probes/figure3d-preferences):
/// - The application's quality is getChoice(kOpenglRenderQuality, 2, HIGH): a stored value outside
///   0..2, or one that does not parse as an int, is HIGH. A document's quality is its integer
///   kPref3DRenderQuality (the application's quality when absent) clamped to 0..2: 9 is HIGH, -3 is
///   LOW.
/// - The drag sensitivity is the application's only (no document key): absent or a NaN is
///   kDefaultDragRotationSensitivity (1.0f), anything else (float) Math.max(0.05, value) in double,
///   with no upper bound (9.0 stays 9.0, Infinity stays Infinity); it is stored as the widened
///   float, (double) Math.max(0.05f, value) (1.1f is stored as 1.100000023841858).
/// - MSAA, FXAA (antiAliasingEnabled) and the drag sensitivity come from the application even for
///   a document; the other nine values from the document when it holds them.
/// - saveToDocument() writes each of the nine document values relative to the application default
///   AT THE TIME OF THE CALL: a value equal to it is removed from the document, any other stored
///   (Figure3DPreferences.java:112-132, 312-327).
/// - "Disable shadows and post-processing during 3D interaction"
///   (Preferences::shouldReduceEffectsDuring3DInteraction()) is no part of Values: applyDefaults()
///   sets it on the configuration separately, and only from the application.
///
/// OpenRocket bugs these rules meet are fixed where they surface, not here, so this stays Java's:
/// bug 122 (View settings' Cancel calls saveToDocument() with the values it found, which strips
/// the document values that equal this computer's defaults and leaves the design changed) is fixed
/// in View settings' Cancel, which puts back the stored values themselves; bug 124 (a stored drag
/// sensitivity above 5, which getDragRotationSensitivity() returns unclamped, makes the Graphics
/// page's spinner model throw) is fixed in the Graphics page.
///
/// Differences from Java: a document value of another type than the getter reads (a string
/// "true" under kPref3DShadowsEnabled, a double under kPref3DRenderQuality) gives the default here,
/// as DocumentPreferences' getters do, where Java throws ClassCastException; the store's text of a
/// saved double is the shortest that reads back (Java's Double.toString may print more digits),
/// which reads back as the same double.
///
/// Not ported: nothing (applyQualityDefaults() and applyVisualDefaults() have no caller in
/// OpenRocket; they are ported all the same). Whether 3D is enabled at all (kOpenglEnabled,
/// RocketFigure3d.is3dEnabled()) is no part of Figure3DPreferences: its reader reads the key
/// itself.
namespace View3DPreferences
{

/// Java's record Figure3DPreferences.Values: the twelve settings a save writes to the application
/// (or nine of them to a document). The member initializers are what load() gives over an empty
/// store (OpenRocket's defaults), so a designated initializer may name only what differs.
struct Values
{
    RenderQuality renderQuality{RenderQuality::HIGH};
    bool          antiAliasingEnabled{true};
    bool          msaaEnabled{true};
    bool          shadowsEnabled{false};
    bool          ambientOcclusionEnabled{false};
    bool          roughnessBumpEnabled{true};
    bool          originAxesVisible{false};
    bool          lightVisualizersVisible{false};
    bool          cameraPointOfInterestVisible{false};
    bool          rotateRocketOnDrag{true};
    float         dragRotationSensitivity{VisualEffectsSettings::kDefaultDragRotationSensitivity};
    bool          caretScaleWithView{false};

    /// Java's record equals(): every field the same, the float compared as Float.compare() does
    /// (bit for bit after NaNs are made one: NaN equals NaN, 0.0f differs from -0.0f).
    [[nodiscard]] bool operator==(const Values& other) const noexcept;
};

// ---- a view's configuration

/// applyDefaults(config, preferences): apply(load(@p preferences)) and the application's
/// reduce-effects flag.
void applyDefaults(RenderingConfiguration& config, const Preferences& preferences);

/// applyDefaults(config, documentPreferences, preferences): apply(load(@p documentPreferences,
/// @p preferences)) and the application's reduce-effects flag (what a new 3D view of a design
/// starts with, Scene3DOrchestrator.java:316-319).
void applyDefaults(RenderingConfiguration& config, const DocumentPreferences& documentPreferences,
                   const Preferences& preferences);

/// apply(config, values): the six quality values into the configuration's GraphicsQualitySettings
/// and the six visual ones into its VisualEffectsSettings (the drag sensitivity through
/// VisualEffectsSettings::setDragRotationSensitivity(), which raises it to 0.05 at least). The
/// x-ray opacity, back face culling, reduce-effects, the carets' visibility, the ambient light and
/// the display settings are left as they are.
void apply(RenderingConfiguration& config, const Values& values);

/// applyQualityDefaults(): applyDefaults(@p config, @p preferences) (no caller in OpenRocket).
void applyQualityDefaults(RenderingConfiguration& config, const Preferences& preferences);

/// applyVisualDefaults(): the six visual values of load(@p preferences) alone (no caller in
/// OpenRocket).
void applyVisualDefaults(RenderingConfiguration& config, const Preferences& preferences);

// ---- the twelve values together

/// load(preferences): the application's twelve values.
[[nodiscard]] Values load(const Preferences& preferences);

/// load(documentPreferences, preferences): the document's nine values where it holds them (the
/// application's otherwise), with the application's FXAA, MSAA and drag sensitivity.
[[nodiscard]] Values load(const DocumentPreferences& documentPreferences,
                          const Preferences&         preferences);

/// save(preferences, values): stores all twelve in the application's preferences (the quality
/// with putChoice(), MSAA with Preferences::setMsaaEnabled(), which emits changed() when it
/// changes; the others with the plain putters, which do not).
void save(Preferences& preferences, const Values& values);

/// saveToDocument(documentPreferences, preferences, values): the nine document values of
/// @p values, each removed from @p documentPreferences when it equals the application's current
/// default and stored otherwise (the quality as an integer, the others as booleans).
/// DocumentPreferences emits changed() for each value it stores anew or removes.
void saveToDocument(DocumentPreferences& documentPreferences, const Preferences& preferences,
                    const Values& values);

// ---- the document values one by one (each the application's when the document lacks it)

[[nodiscard]] RenderQuality getRenderQuality(const DocumentPreferences& documentPreferences,
                                             const Preferences&         preferences);
[[nodiscard]] bool          getShadowsEnabled(const DocumentPreferences& documentPreferences,
                                              const Preferences&         preferences);
[[nodiscard]] bool getAmbientOcclusionEnabled(const DocumentPreferences& documentPreferences,
                                              const Preferences&         preferences);
[[nodiscard]] bool getRoughnessBumpEnabled(const DocumentPreferences& documentPreferences,
                                           const Preferences&         preferences);
[[nodiscard]] bool getOriginAxesVisible(const DocumentPreferences& documentPreferences,
                                        const Preferences&         preferences);
[[nodiscard]] bool getLightVisualizersVisible(const DocumentPreferences& documentPreferences,
                                              const Preferences&         preferences);
[[nodiscard]] bool getCameraPointOfInterestVisible(const DocumentPreferences& documentPreferences,
                                                   const Preferences&         preferences);
[[nodiscard]] bool getRotateRocketOnDrag(const DocumentPreferences& documentPreferences,
                                         const Preferences&         preferences);
[[nodiscard]] bool getCaretScaleWithView(const DocumentPreferences& documentPreferences,
                                         const Preferences&         preferences);

// ---- the application values one by one (key: default)

/// kOpenglRenderQuality: getChoice(key, 2, HIGH).
[[nodiscard]] RenderQuality getDefaultRenderQuality(const Preferences& preferences);
/// putChoice(kOpenglRenderQuality, the ordinal).
void setDefaultRenderQuality(Preferences& preferences, RenderQuality quality);

/// kOpenglEnableAa: true (the Graphics page's "Enable Anti-aliasing (FXAA)").
[[nodiscard]] bool isAntiAliasingEnabled(const Preferences& preferences);
void               setAntiAliasingEnabled(Preferences& preferences, bool enabled);

/// kOpenglEnableMsaa: Preferences::isMsaaEnabled() (true); the setter emits changed() on a change.
[[nodiscard]] bool isMsaaEnabled(const Preferences& preferences);
void               setMsaaEnabled(Preferences& preferences, bool enabled);

/// kOpenglEnableShadows: false.
[[nodiscard]] bool isShadowsEnabled(const Preferences& preferences);
void               setShadowsEnabled(Preferences& preferences, bool enabled);

/// kOpenglEnableAmbientOcclusion: false.
[[nodiscard]] bool isAmbientOcclusionEnabled(const Preferences& preferences);
void               setAmbientOcclusionEnabled(Preferences& preferences, bool enabled);

/// kOpenglReduceEffectsDuringInteraction: Preferences::shouldReduceEffectsDuring3DInteraction()
/// (false); the setter emits changed() on a change.
[[nodiscard]] bool shouldReduceEffectsDuringInteraction(const Preferences& preferences);
void               setReduceEffectsDuringInteraction(Preferences& preferences, bool enabled);

/// kOpenglEnableRoughnessBump: true.
[[nodiscard]] bool isRoughnessBumpEnabled(const Preferences& preferences);
void               setRoughnessBumpEnabled(Preferences& preferences, bool enabled);

/// kOpenglShowOriginAxes: false.
[[nodiscard]] bool isOriginAxesVisible(const Preferences& preferences);
void               setOriginAxesVisible(Preferences& preferences, bool enabled);

/// kOpenglShowLightVisualizers: false.
[[nodiscard]] bool areLightVisualizersVisible(const Preferences& preferences);
void               setLightVisualizersVisible(Preferences& preferences, bool enabled);

/// kOpenglShowCameraPointOfInterest: false.
[[nodiscard]] bool isCameraPointOfInterestVisible(const Preferences& preferences);
void               setCameraPointOfInterestVisible(Preferences& preferences, bool enabled);

/// kOpenglRotateRocketOnDrag: true.
[[nodiscard]] bool isRotateRocketOnDrag(const Preferences& preferences);
void               setRotateRocketOnDrag(Preferences& preferences, bool enabled);

/// kOpenglDragRotationSensitivity: getDouble(key, NaN); a NaN (absent, unparsable or "NaN") gives
/// 1.0f, anything else (float) Math.max(0.05, value), with no upper bound.
[[nodiscard]] float getDragRotationSensitivity(const Preferences& preferences);
/// Stores (double) Math.max(0.05f, @p sensitivity) (a NaN is stored as NaN, and reads back as
/// 1.0f).
void setDragRotationSensitivity(Preferences& preferences, float sensitivity);

/// kOpenglScaleCaretsWithView: false.
[[nodiscard]] bool isCaretScaleWithView(const Preferences& preferences);
void               setCaretScaleWithView(Preferences& preferences, bool enabled);

}  // namespace View3DPreferences

}  // namespace QtRocket
