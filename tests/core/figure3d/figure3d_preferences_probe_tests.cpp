// figure3d's settings model (GraphicsQualitySettings, VisualEffectsSettings, DisplaySettings,
// ViewportDimensions, RenderingConfiguration and View3DPreferences) against OpenRocket's own: every
// case of the probe tools/openrocket-probes/figure3d-preferences (Figure3DPreferencesProbe), run
// here on the same inputs, printed the same way and compared line by line with what the probe
// printed (Figure3DPreferencesProbeTranscript.h, its expected.txt). A line names its inputs, so a
// case table that drifts from the probe's fails as surely as a result does.
//
// The application store is an InMemoryPreferences (the probe's: an in-memory node that stores no
// default on a read, as swing's ServicesForTesting.PreferencesForTesting); a store a save wrote
// prints the drag sensitivity as the bits of the double it reads back, since Java writes a double
// with Double.toString and QtRocket with the shortest digits. Every value is compared exactly but
// for the roughness strength below HIGH ('~' in the transcript), which goes through Math.pow and is
// compared within 1 ulp.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/DisplaySettings.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "figure3d/Figure3DPreferencesProbeTranscript.h"

namespace QtRocket
{
namespace
{

namespace Keys = PreferenceKeys;
using View3DPreferences::Values;

// ---- the probe's inputs, in its order

using StoredText  = std::pair<std::string_view, std::string_view>;
using StoredTexts = std::span<const StoredText>;

/// A document value as the probe gives it: Boolean, Integer, Double or String.
using DocumentValue = std::variant<bool, int, double, std::string_view>;
using StoredValue   = std::pair<std::string_view, DocumentValue>;
using StoredValues  = std::span<const StoredValue>;

constexpr std::string_view kQuality   = Keys::kOpenglRenderQuality;
constexpr std::string_view kAa        = Keys::kOpenglEnableAa;
constexpr std::string_view kMsaa      = Keys::kOpenglEnableMsaa;
constexpr std::string_view kShadows   = Keys::kOpenglEnableShadows;
constexpr std::string_view kAo        = Keys::kOpenglEnableAmbientOcclusion;
constexpr std::string_view kReduce    = Keys::kOpenglReduceEffectsDuringInteraction;
constexpr std::string_view kRoughness = Keys::kOpenglEnableRoughnessBump;
constexpr std::string_view kAxes      = Keys::kOpenglShowOriginAxes;
constexpr std::string_view kLights    = Keys::kOpenglShowLightVisualizers;
constexpr std::string_view kPivot     = Keys::kOpenglShowCameraPointOfInterest;
constexpr std::string_view kDrag      = Keys::kOpenglDragRotationSensitivity;
constexpr std::string_view kRotate    = Keys::kOpenglRotateRocketOnDrag;
constexpr std::string_view kCarets    = Keys::kOpenglScaleCaretsWithView;

constexpr std::string_view kDocQuality   = DocumentPreferences::kPref3DRenderQuality;
constexpr std::string_view kDocShadows   = DocumentPreferences::kPref3DShadowsEnabled;
constexpr std::string_view kDocAo        = DocumentPreferences::kPref3DAmbientOcclusionEnabled;
constexpr std::string_view kDocRoughness = DocumentPreferences::kPref3DRoughnessBumpEnabled;
constexpr std::string_view kDocAxes      = DocumentPreferences::kPref3DOriginAxesVisible;
constexpr std::string_view kDocLights    = DocumentPreferences::kPref3DLightVisualizersVisible;
constexpr std::string_view kDocPivot     = DocumentPreferences::kPref3DCameraPointOfInterestVisible;
constexpr std::string_view kDocRotate    = DocumentPreferences::kPref3DRotateRocketOnDrag;
constexpr std::string_view kDocCarets    = DocumentPreferences::kPref3DCaretScaleWithView;

constexpr std::array<StoredText, 12> kAppDefaults{{
    {kQuality, "2"},
    {kAa, "true"},
    {kMsaa, "true"},
    {kShadows, "false"},
    {kAo, "false"},
    {kRoughness, "true"},
    {kAxes, "false"},
    {kLights, "false"},
    {kPivot, "false"},
    {kRotate, "true"},
    {kDrag, "1.0"},
    {kCarets, "false"},
}};
constexpr std::array<StoredText, 12> kAppOthers{{
    {kQuality, "0"},
    {kAa, "false"},
    {kMsaa, "false"},
    {kShadows, "true"},
    {kAo, "true"},
    {kRoughness, "false"},
    {kAxes, "true"},
    {kLights, "true"},
    {kPivot, "true"},
    {kRotate, "false"},
    {kDrag, "2.5"},
    {kCarets, "true"},
}};
constexpr std::array<StoredText, 1>  kAppQualitySeven{{{kQuality, "7"}}};
constexpr std::array<StoredText, 13> kAppOthersReduced{{
    {kQuality, "0"},
    {kAa, "false"},
    {kMsaa, "false"},
    {kShadows, "true"},
    {kAo, "true"},
    {kReduce, "true"},
    {kRoughness, "false"},
    {kAxes, "true"},
    {kLights, "true"},
    {kPivot, "true"},
    {kRotate, "false"},
    {kDrag, "2.5"},
    {kCarets, "true"},
}};

constexpr std::array<std::string_view, 14> kQualityTexts{
    "0", "1", "2", "3", "7", "-1", "+1", "-0", "2.0", "abc", "", " 1", "2147483648", "-2147483648"};
constexpr std::array<std::string_view, 10> kShadowsTexts{"true", "TRUE", "True",  "tRuE",  "yes",
                                                         "1",    "",     " true", "false", "FALSE"};
constexpr std::array<std::string_view, 5>  kMsaaTexts{"false", "FALSE", "no", "0", ""};
constexpr std::array<std::string_view, 2>  kRotateTexts{"False", "off"};
constexpr std::array<std::string_view, 25> kDragTexts{"1.0",
                                                      "9.0",
                                                      "5.0",
                                                      "5.000001",
                                                      "0.01",
                                                      "0.05",
                                                      "0.049999999",
                                                      "0.05000000074505806",
                                                      "0",
                                                      "-0.0",
                                                      "-3",
                                                      "abc",
                                                      "NaN",
                                                      "-NaN",
                                                      "Infinity",
                                                      "-Infinity",
                                                      "",
                                                      " 2.5 ",
                                                      "1.100000023841858",
                                                      "1.1",
                                                      "1e-400",
                                                      "1E2",
                                                      "+0.25",
                                                      ".5",
                                                      "5."};

constexpr std::array<StoredValue, 9> kDocOthers{{
    {kDocQuality, 0},
    {kDocShadows, true},
    {kDocAo, true},
    {kDocRoughness, false},
    {kDocAxes, true},
    {kDocLights, true},
    {kDocPivot, true},
    {kDocRotate, false},
    {kDocCarets, true},
}};
constexpr std::array<StoredValue, 9> kDocDefaults{{
    {kDocQuality, 2},
    {kDocShadows, false},
    {kDocAo, false},
    {kDocRoughness, true},
    {kDocAxes, false},
    {kDocLights, false},
    {kDocPivot, false},
    {kDocRotate, true},
    {kDocCarets, false},
}};
constexpr std::array<StoredValue, 4> kDocUnrelated{{
    {DocumentPreferences::kPref3DBackgroundColor, std::string_view{"1,2,3"}},
    {DocumentPreferences::kPrefShowWarnings, false},
    {"RocketPanel.3DDragRotationSensitivity", 3.5},
    {kMsaa, false},
}};
constexpr std::array<StoredValue, 4> kDocScout{{
    {kDocShadows, false},
    {kDocQuality, 2},
    {kDocRoughness, true},
    {kDocAxes, true},
}};
constexpr std::array<StoredValue, 1> kDocShadowsText{{{kDocShadows, std::string_view{"true"}}}};
constexpr std::array<int, 9>         kDocQualities{
    0, 1, 2, 3, 9, -1, -3, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()};

constexpr Values kDefaults{};
constexpr Values kOthers{.renderQuality                = RenderQuality::LOW,
                         .antiAliasingEnabled          = false,
                         .msaaEnabled                  = false,
                         .shadowsEnabled               = true,
                         .ambientOcclusionEnabled      = true,
                         .roughnessBumpEnabled         = false,
                         .originAxesVisible            = true,
                         .lightVisualizersVisible      = true,
                         .cameraPointOfInterestVisible = true,
                         .rotateRocketOnDrag           = false,
                         .dragRotationSensitivity      = 2.5F,
                         .caretScaleWithView           = true};

constexpr float kNaN      = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

constexpr std::array<float, 14> kSavedDrags{1.1F,      0.01F,      0.05F,    0.049999997F, 9.0F,
                                            5.0F,      0.0F,       -0.0F,    -2.0F,        kNaN,
                                            kInfinity, -kInfinity, 1.0e-30F, 3.4028235e38F};
constexpr std::array<float, 15> kAmounts{-1.0F,  -0.0F, 0.0F, 1.0e-3F,   0.0625F,
                                         0.125F, 0.3F,  0.5F, 0.75F,     0.999F,
                                         1.0F,   1.5F,  kNaN, kInfinity, -kInfinity};
constexpr std::array<float, 11> kEffectDrags{1.0F,  0.0F,  0.01F, 0.05F,     0.049999997F, 9.0F,
                                             -1.0F, -0.0F, kNaN,  kInfinity, -kInfinity};
constexpr std::array<float, 8>  kAmbients{0.1F, 0.5F, 0.0F, -0.0F, -1.0F, 2.0F, kNaN, -kInfinity};

constexpr std::array<std::array<int, 4>, 11> kViewports{{
    {800, 600, 800, 600},
    {800, 600, 1600, 1200},
    {801, 601, 1001, 751},
    {640, 480, 960, 720},
    {1280, 720, 1600, 900},
    {100, 100, 175, 175},
    {3, 7, 4, 9},
    {0, 0, 0, 0},
    {640, 0, 800, 0},
    {0, 480, 0, 600},
    {1, 1, 0, 0},
}};
constexpr std::array<int, 15>                kWindowCoordinates{0,   1,   2,    3,  5,  7,  10, 99,
                                                                100, 333, 1000, -1, -3, -5, -7};

constexpr std::array<RenderQuality, 3> kQualities{RenderQuality::LOW, RenderQuality::MEDIUM,
                                                  RenderQuality::HIGH};
constexpr std::array<RenderMode, 3>    kModes{RenderMode::FINISHED, RenderMode::UNFINISHED,
                                              RenderMode::XRAY};
constexpr std::array<bool, 2>          kTrueFalse{true, false};

[[nodiscard]] Values withQuality(Values values, RenderQuality quality)
{
    values.renderQuality = quality;
    return values;
}

[[nodiscard]] Values withShadows(Values values, bool shadows)
{
    values.shadowsEnabled = shadows;
    return values;
}

[[nodiscard]] Values withDrag(Values values, float drag)
{
    values.dragRotationSensitivity = drag;
    return values;
}

// ---- printing, as the probe prints

[[nodiscard]] std::string hexOf(float value)
{
    const std::uint32_t bits =
        std::isnan(value) ? 0x7fc00000U : std::bit_cast<std::uint32_t>(value);
    return std::format("{:08x}", bits);
}

[[nodiscard]] std::string hexOfDouble(double value)
{
    const std::uint64_t bits =
        std::isnan(value) ? 0x7ff8000000000000ULL : std::bit_cast<std::uint64_t>(value);
    return std::format("{:016x}", bits);
}

[[nodiscard]] std::string_view text(bool value)
{
    return value ? "true" : "false";
}

[[nodiscard]] std::string_view nameOf(RenderQuality quality)
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return "LOW";
        case RenderQuality::MEDIUM:
            return "MEDIUM";
        case RenderQuality::HIGH:
            return "HIGH";
    }
    return "?";
}

[[nodiscard]] std::string_view nameOf(RenderMode mode)
{
    switch (mode)
    {
        case RenderMode::FINISHED:
            return "FINISHED";
        case RenderMode::UNFINISHED:
            return "UNFINISHED";
        case RenderMode::XRAY:
            return "XRAY";
    }
    return "?";
}

/// The probe's app(): every key sorted with its stored text; when @p saved, the drag sensitivity as
/// the bits of what getDouble() reads.
[[nodiscard]] std::string appText(const InMemoryPreferences& preferences, bool saved)
{
    std::string result = "app{";
    bool        first  = true;
    for (const std::string& key : preferences.keys())
    {
        result += std::format("{}{}=", first ? "" : " ", key);
        first = false;
        if (saved && key == kDrag)
        {
            result += "d:" + hexOfDouble(preferences.getDouble(
                                 key, std::numeric_limits<double>::quiet_NaN()));
        }
        else
        {
            result += std::format("\"{}\"", preferences.get(key).value_or(""));
        }
    }
    return result + "}";
}

/// The probe's doc(): every key sorted, key=type:value.
[[nodiscard]] std::string docText(const DocumentPreferences& preferences)
{
    std::string result = "doc{";
    bool        first  = true;
    for (const auto& [key, preference] : preferences.preferences())
    {
        result += std::format("{}{}=", first ? "" : " ", key);
        first             = false;
        const auto& value = preference.value();
        if (const auto* boolean = std::get_if<bool>(&value))
        {
            result += std::format("boolean:{}", text(*boolean));
        }
        else if (const auto* integer = std::get_if<int>(&value))
        {
            result += std::format("integer:{}", *integer);
        }
        else if (const auto* number = std::get_if<double>(&value))
        {
            result += "double:" + hexOfDouble(*number);
        }
        else
        {
            result += std::format("string:\"{}\"", std::get<std::string>(value));
        }
    }
    return result + "}";
}

[[nodiscard]] std::string valuesText(const Values& v)
{
    return std::format(
        "Values{{quality={} aa={} msaa={} shadows={} ao={} roughness={} axes={} "
        "lights={} pivot={} rotate={} drag={} carets={}}}",
        nameOf(v.renderQuality), text(v.antiAliasingEnabled), text(v.msaaEnabled),
        text(v.shadowsEnabled), text(v.ambientOcclusionEnabled), text(v.roughnessBumpEnabled),
        text(v.originAxesVisible), text(v.lightVisualizersVisible),
        text(v.cameraPointOfInterestVisible), text(v.rotateRocketOnDrag),
        hexOf(v.dragRotationSensitivity), text(v.caretScaleWithView));
}

[[nodiscard]] std::string qualityText(const GraphicsQualitySettings& q)
{
    return std::format(
        "quality={} xray={} backface={} roughness={} fxaa={} msaa={} shadows={} ao={} reduce={}",
        nameOf(q.getQuality()), hexOf(q.getXrayOpacity()), text(q.isBackfaceCullingEnabled()),
        text(q.isRoughnessBumpEnabled()), text(q.isFxaaEnabled()), text(q.isMsaaEnabled()),
        text(q.isShadowsEnabled()), text(q.isAmbientOcclusionEnabled()),
        text(q.shouldReduceEffectsDuringInteraction()));
}

[[nodiscard]] std::string effectsText(const VisualEffectsSettings& e)
{
    return std::format(
        "axes={} lights={} pivot={} carets={} rotate={} drag={} caretScale={} ambient={}",
        text(e.isOriginAxesVisible()), text(e.areLightVisualizersVisible()),
        text(e.isCameraPointOfInterestVisible()), text(e.areCaretsVisible()),
        text(e.isRotateRocketOnDrag()), hexOf(e.getDragRotationSensitivity()),
        text(e.isCaretScaleWithView()), hexOf(e.getAmbientLightFactor()));
}

[[nodiscard]] std::string displayText(const DisplaySettings& d)
{
    return std::format("mode={} internal={}", nameOf(d.getMode()),
                       text(d.isRenderInternalSurfaces()));
}

[[nodiscard]] std::string configText(const RenderingConfiguration& c)
{
    return std::format("Config{{{} | {} | {}}}", qualityText(c.getQuality()),
                       effectsText(c.getVisualEffects()), displayText(c.getDisplay()));
}

// ---- the stores

void storeTexts(InMemoryPreferences& preferences, StoredTexts stored)
{
    for (const auto& [key, value] : stored)
    {
        preferences.put(key, value);
    }
}

void storeValues(DocumentPreferences& preferences, StoredValues stored)
{
    for (const auto& [key, value] : stored)
    {
        if (const auto* boolean = std::get_if<bool>(&value))
        {
            preferences.putBoolean(key, *boolean);
        }
        else if (const auto* integer = std::get_if<int>(&value))
        {
            preferences.putInt(key, *integer);
        }
        else if (const auto* number = std::get_if<double>(&value))
        {
            preferences.putDouble(key, *number);
        }
        else
        {
            preferences.putString(key, std::get<std::string_view>(value));
        }
    }
}

/// A configuration with every value the probe prints changed from its default (the probe's
/// changedConfiguration()).
void changeEverything(RenderingConfiguration& config)
{
    GraphicsQualitySettings& quality = config.getQuality();
    quality.setQuality(RenderQuality::MEDIUM);
    quality.setXrayOpacity(0.5F);
    quality.setBackfaceCullingEnabled(false);
    quality.setRoughnessBumpEnabled(false);
    quality.setFxaaEnabled(false);
    quality.setMsaaEnabled(false);
    quality.setShadowsEnabled(true);
    quality.setAmbientOcclusionEnabled(true);
    quality.setReduceEffectsDuringInteraction(true);
    VisualEffectsSettings& effects = config.getVisualEffects();
    effects.setOriginAxesVisible(true);
    effects.setLightVisualizersVisible(true);
    effects.setCameraPointOfInterestVisible(true);
    effects.setCaretsVisible(false);
    effects.setRotateRocketOnDrag(false);
    effects.setDragRotationSensitivity(3.0F);
    effects.setCaretScaleWithView(true);
    effects.setAmbientLightFactor(0.3F);
    config.getDisplay().setMode(RenderMode::XRAY);
    config.getDisplay().setRenderInternalSurfaces(false);
}

// ---- the sections, as the probe runs them

using Lines = std::vector<std::string>;

[[nodiscard]] std::string derivedQualityLine(RenderQuality level, bool msaa, bool roughness)
{
    GraphicsQualitySettings q;
    q.setQuality(level);
    q.setMsaaEnabled(msaa);
    q.setRoughnessBumpEnabled(roughness);
    return std::format(
        "quality {} msaa={} roughness={} -> samples={} bump={} shadowScale={} "
        "aoSamples={} aoRadius={} aoStrength={} aoBias={}",
        nameOf(level), text(msaa), text(roughness), q.getSceneSampleCount(),
        text(q.isRoughnessBumpRendered()), hexOf(q.getShadowResolutionScale()),
        q.getAmbientOcclusionSampleCount(), hexOf(q.getAmbientOcclusionRadius()),
        hexOf(q.getAmbientOcclusionStrength()),
        hexOf(GraphicsQualitySettings::getAmbientOcclusionBias()));
}

[[nodiscard]] Lines qualitySettingsLines()
{
    Lines                   lines{"== quality settings"};
    GraphicsQualitySettings settings;
    lines.push_back("quality.defaults -> " + qualityText(settings));
    settings.setQuality(RenderQuality::LOW);
    settings.setXrayOpacity(0.5F);
    settings.setBackfaceCullingEnabled(false);
    settings.setRoughnessBumpEnabled(false);
    settings.setFxaaEnabled(false);
    settings.setMsaaEnabled(false);
    settings.setShadowsEnabled(true);
    settings.setAmbientOcclusionEnabled(true);
    settings.setReduceEffectsDuringInteraction(true);
    lines.push_back("quality.set -> " + qualityText(settings));
    settings.resetToDefaults();
    lines.push_back("quality.reset -> " + qualityText(settings));
    for (const RenderQuality level : kQualities)
    {
        for (const bool msaa : kTrueFalse)
        {
            for (const bool roughness : kTrueFalse)
            {
                lines.push_back(derivedQualityLine(level, msaa, roughness));
            }
        }
    }
    for (const RenderQuality level : kQualities)
    {
        GraphicsQualitySettings q;
        q.setQuality(level);
        for (const float amount : kAmounts)
        {
            lines.push_back(std::format(
                "roughness {} amount={} -> strength{}{} frequency={}", nameOf(level), hexOf(amount),
                level == RenderQuality::HIGH ? '=' : '~', hexOf(q.getRoughnessStrength(amount)),
                hexOf(q.getRoughnessFrequency(amount))));
        }
    }
    return lines;
}

[[nodiscard]] Lines visualEffectsLines()
{
    Lines                 lines{"== visual effects"};
    VisualEffectsSettings settings;
    lines.push_back("effects.defaults -> " + effectsText(settings));
    settings.setOriginAxesVisible(true);
    settings.setLightVisualizersVisible(true);
    settings.setCameraPointOfInterestVisible(true);
    settings.setCaretsVisible(false);
    settings.setRotateRocketOnDrag(false);
    settings.setDragRotationSensitivity(3.0F);
    settings.setCaretScaleWithView(true);
    settings.setAmbientLightFactor(0.3F);
    lines.push_back("effects.set -> " + effectsText(settings));
    settings.resetToDefaults();
    lines.push_back("effects.reset -> " + effectsText(settings));
    for (const float drag : kEffectDrags)
    {
        VisualEffectsSettings e;
        e.setDragRotationSensitivity(drag);
        lines.push_back(std::format("effects.drag {} -> {}", hexOf(drag),
                                    hexOf(e.getDragRotationSensitivity())));
    }
    for (const float ambient : kAmbients)
    {
        VisualEffectsSettings e;
        e.setAmbientLightFactor(ambient);
        lines.push_back(std::format("effects.ambient {} -> {}", hexOf(ambient),
                                    hexOf(e.getAmbientLightFactor())));
    }
    return lines;
}

[[nodiscard]] Lines displaySettingsLines()
{
    Lines           lines{"== display settings"};
    DisplaySettings settings;
    lines.push_back("display.defaults -> " + displayText(settings));
    for (const RenderMode mode : kModes)
    {
        settings.setMode(mode);
        settings.setRenderInternalSurfaces(mode != RenderMode::XRAY);
        lines.push_back(std::format("display.set {} {} -> {}", nameOf(mode),
                                    text(mode != RenderMode::XRAY), displayText(settings)));
    }
    settings.resetToDefaults();
    lines.push_back("display.reset -> " + displayText(settings));
    return lines;
}

[[nodiscard]] std::string viewportText(const ViewportDimensions& viewport)
{
    std::string x;
    std::string y;
    for (const int coordinate : kWindowCoordinates)
    {
        x += std::format("{}{}>{}", x.empty() ? "" : " ", coordinate,
                         viewport.windowToFramebufferX(coordinate));
        y += std::format("{}{}>{}", y.empty() ? "" : " ", coordinate,
                         viewport.windowToFramebufferY(coordinate));
    }
    return std::format(
        "viewport window={}x{} framebuffer={}x{} -> aspect={} hscale={} vscale={} x=[{}] y=[{}]",
        viewport.getWindowWidth(), viewport.getWindowHeight(), viewport.getFramebufferWidth(),
        viewport.getFramebufferHeight(), hexOf(viewport.getAspectRatio()),
        hexOf(viewport.getHorizontalScale()), hexOf(viewport.getVerticalScale()), x, y);
}

[[nodiscard]] Lines viewportLines()
{
    Lines lines{"== viewports"};
    for (const auto& size : kViewports)
    {
        lines.push_back(viewportText(ViewportDimensions(size[0], size[1], size[2], size[3])));
    }
    ViewportDimensions viewport(800, 600, 800, 600);
    viewport.update(801, 601, 1001, 751);
    lines.push_back("viewport.update 801x601 1001x751 -> " + viewportText(viewport));
    lines.push_back(std::format("viewport.equals 801x601 1001x751 -> {}",
                                text(viewport == ViewportDimensions(801, 601, 1001, 751))));
    lines.push_back(std::format("viewport.equals 801x601 1001x750 -> {}",
                                text(viewport == ViewportDimensions(801, 601, 1001, 750))));
    lines.push_back(std::format("viewport.equals 800x601 1001x751 -> {}",
                                text(viewport == ViewportDimensions(800, 601, 1001, 751))));
    return lines;
}

[[nodiscard]] std::string applicationLoadLine(StoredTexts stored)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    return std::format("load {} -> {}", appText(preferences, false),
                       valuesText(View3DPreferences::load(preferences)));
}

void addApplicationLoads(Lines& lines, std::string_view key,
                         std::span<const std::string_view> texts)
{
    for (const std::string_view value : texts)
    {
        const std::array<StoredText, 1> stored{{{key, value}}};
        lines.push_back(applicationLoadLine(stored));
    }
}

[[nodiscard]] Lines applicationLoadLines()
{
    Lines lines{"== application load"};
    lines.push_back(applicationLoadLine({}));
    lines.push_back(applicationLoadLine(kAppDefaults));
    lines.push_back(applicationLoadLine(kAppOthers));
    lines.push_back(applicationLoadLine(kAppOthersReduced));
    addApplicationLoads(lines, kQuality, kQualityTexts);
    addApplicationLoads(lines, kShadows, kShadowsTexts);
    addApplicationLoads(lines, kMsaa, kMsaaTexts);
    addApplicationLoads(lines, kRotate, kRotateTexts);
    addApplicationLoads(lines, kDrag, kDragTexts);
    return lines;
}

[[nodiscard]] std::string documentLoadLine(StoredValues document, StoredTexts stored)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    DocumentPreferences documentPreferences;
    storeValues(documentPreferences, document);
    return std::format("load {} {} -> {}", docText(documentPreferences),
                       appText(preferences, false),
                       valuesText(View3DPreferences::load(documentPreferences, preferences)));
}

[[nodiscard]] Lines documentLoadLines()
{
    Lines                             lines{"== document load"};
    const std::array<StoredTexts, 3>  stores{StoredTexts{}, kAppOthers, kAppQualitySeven};
    const std::array<StoredValues, 5> documents{StoredValues{}, kDocOthers, kDocDefaults,
                                                kDocUnrelated, kDocScout};
    for (const StoredTexts stored : stores)
    {
        for (const StoredValues document : documents)
        {
            lines.push_back(documentLoadLine(document, stored));
        }
        for (const int quality : kDocQualities)
        {
            const std::array<StoredValue, 1> document{{{kDocQuality, quality}}};
            lines.push_back(documentLoadLine(document, stored));
        }
    }
    return lines;
}

[[nodiscard]] std::string saveLine(const Values& values, StoredTexts stored)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    const std::string before     = appText(preferences, false);
    int               events     = 0;
    const auto        connection = preferences.changed().connect([&events] { ++events; });
    View3DPreferences::save(preferences, values);
    return std::format("save {} over {} -> {} events={} load={}", valuesText(values), before,
                       appText(preferences, true), events,
                       valuesText(View3DPreferences::load(preferences)));
}

[[nodiscard]] Lines saveLines()
{
    Lines lines{"== save"};
    lines.push_back(saveLine(kDefaults, {}));
    lines.push_back(saveLine(kOthers, {}));
    lines.push_back(saveLine(kDefaults, kAppOthers));
    lines.push_back(saveLine(kOthers, kAppOthers));
    lines.push_back(saveLine(kOthers, kAppOthersReduced));
    lines.push_back(saveLine(withQuality(kDefaults, RenderQuality::MEDIUM), kAppQualitySeven));
    for (const float drag : kSavedDrags)
    {
        lines.push_back(saveLine(withDrag(kDefaults, drag), {}));
    }
    return lines;
}

[[nodiscard]] std::string saveToDocumentLine(const Values& values, StoredTexts stored,
                                             StoredValues document)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    DocumentPreferences documentPreferences;
    storeValues(documentPreferences, document);
    const std::string before     = docText(documentPreferences);
    int               events     = 0;
    const auto        connection = documentPreferences.changed().connect([&events] { ++events; });
    View3DPreferences::saveToDocument(documentPreferences, preferences, values);
    return std::format("saveToDocument {} {} over {} -> {} events={}", valuesText(values),
                       appText(preferences, false), before, docText(documentPreferences), events);
}

[[nodiscard]] Values loadedFrom(StoredValues document, StoredTexts stored)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    DocumentPreferences documentPreferences;
    storeValues(documentPreferences, document);
    return View3DPreferences::load(documentPreferences, preferences);
}

[[nodiscard]] Values loadedFrom(StoredTexts stored)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    return View3DPreferences::load(preferences);
}

[[nodiscard]] Lines saveToDocumentLines()
{
    Lines lines{"== save to document"};
    lines.push_back(saveToDocumentLine(loadedFrom(kDocScout, {}), {}, kDocScout));
    lines.push_back(saveToDocumentLine(kOthers, {}, {}));
    lines.push_back(saveToDocumentLine(kDefaults, {}, kDocOthers));
    lines.push_back(saveToDocumentLine(loadedFrom(kDocOthers, {}), {}, kDocOthers));
    lines.push_back(saveToDocumentLine(kDefaults, {}, kDocDefaults));
    lines.push_back(saveToDocumentLine(kOthers, {}, kDocUnrelated));
    lines.push_back(saveToDocumentLine(kDefaults, {}, kDocUnrelated));
    lines.push_back(saveToDocumentLine(loadedFrom(kAppOthers), kAppOthers, {}));
    lines.push_back(saveToDocumentLine(kDefaults, kAppOthers, {}));
    lines.push_back(saveToDocumentLine(kOthers, kAppOthers, kDocOthers));
    lines.push_back(saveToDocumentLine(kDefaults, kAppQualitySeven, {}));
    lines.push_back(
        saveToDocumentLine(withQuality(kDefaults, RenderQuality::LOW), kAppQualitySeven, {}));
    lines.push_back(
        saveToDocumentLine(withQuality(kDefaults, RenderQuality::MEDIUM), {}, kDocOthers));
    lines.push_back(saveToDocumentLine(withShadows(kDefaults, true), {}, kDocShadowsText));
    lines.push_back(saveToDocumentLine(withShadows(kDefaults, false), {}, kDocShadowsText));
    lines.push_back(saveToDocumentLine(withShadows(kDefaults, true), kAppOthers, kDocShadowsText));
    lines.push_back(saveToDocumentLine(withDrag(kOthers, 9.0F), {}, {}));
    return lines;
}

void addApplyLines(Lines& lines, StoredTexts stored)
{
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    const std::string app = appText(preferences, false);
    {
        RenderingConfiguration config;
        View3DPreferences::applyDefaults(config, preferences);
        lines.push_back(std::format("applyDefaults {} -> {}", app, configText(config)));
    }
    for (const StoredValues document : std::array<StoredValues, 2>{StoredValues{}, kDocOthers})
    {
        RenderingConfiguration config;
        DocumentPreferences    documentPreferences;
        storeValues(documentPreferences, document);
        View3DPreferences::applyDefaults(config, documentPreferences, preferences);
        lines.push_back(std::format("applyDefaults {} {} -> {}", docText(documentPreferences), app,
                                    configText(config)));
    }
    RenderingConfiguration changed;
    changeEverything(changed);
    const std::string before = configText(changed);
    View3DPreferences::applyDefaults(changed, preferences);
    lines.push_back(
        std::format("applyDefaults {} over {} -> {}", app, before, configText(changed)));
    RenderingConfiguration visual;
    changeEverything(visual);
    View3DPreferences::applyVisualDefaults(visual, preferences);
    lines.push_back(
        std::format("applyVisualDefaults {} over {} -> {}", app, before, configText(visual)));
    RenderingConfiguration qualityDefaults;
    changeEverything(qualityDefaults);
    View3DPreferences::applyQualityDefaults(qualityDefaults, preferences);
    lines.push_back(std::format("applyQualityDefaults {} over {} -> {}", app, before,
                                configText(qualityDefaults)));
}

[[nodiscard]] Lines applyLines()
{
    Lines lines{"== apply"};
    addApplyLines(lines, {});
    addApplyLines(lines, kAppOthers);
    addApplyLines(lines, kAppOthersReduced);
    for (const Values& values : std::array<Values, 4>{kDefaults, kOthers, withDrag(kOthers, 0.01F),
                                                      withDrag(kDefaults, kNaN)})
    {
        RenderingConfiguration changed;
        changeEverything(changed);
        const std::string before = configText(changed);
        View3DPreferences::apply(changed, values);
        lines.push_back(
            std::format("apply {} over {} -> {}", valuesText(values), before, configText(changed)));
    }
    return lines;
}

/// The probe's listener cases over @p stored: the two interaction setters twice each, then the
/// other setters once.
void addListenerLines(Lines& lines, StoredTexts stored)
{
    for (const bool enabled : kTrueFalse)
    {
        InMemoryPreferences preferences;
        storeTexts(preferences, stored);
        const std::string before     = appText(preferences, false);
        int               events     = 0;
        const auto        connection = preferences.changed().connect([&events] { ++events; });
        View3DPreferences::setReduceEffectsDuringInteraction(preferences, enabled);
        View3DPreferences::setReduceEffectsDuringInteraction(preferences, enabled);
        lines.push_back(std::format(
            "setReduceEffectsDuringInteraction {} twice over {} -> {} events={} reduce={}",
            text(enabled), before, appText(preferences, true), events,
            text(View3DPreferences::shouldReduceEffectsDuringInteraction(preferences))));
    }
    for (const bool enabled : kTrueFalse)
    {
        InMemoryPreferences preferences;
        storeTexts(preferences, stored);
        const std::string before     = appText(preferences, false);
        int               events     = 0;
        const auto        connection = preferences.changed().connect([&events] { ++events; });
        View3DPreferences::setMsaaEnabled(preferences, enabled);
        View3DPreferences::setMsaaEnabled(preferences, enabled);
        lines.push_back(std::format("setMSAAEnabled {} twice over {} -> {} events={} msaa={}",
                                    text(enabled), before, appText(preferences, true), events,
                                    text(View3DPreferences::isMsaaEnabled(preferences))));
    }
    InMemoryPreferences preferences;
    storeTexts(preferences, stored);
    const std::string before     = appText(preferences, false);
    int               events     = 0;
    const auto        connection = preferences.changed().connect([&events] { ++events; });
    View3DPreferences::setDefaultRenderQuality(preferences, RenderQuality::MEDIUM);
    View3DPreferences::setAntiAliasingEnabled(preferences, false);
    View3DPreferences::setShadowsEnabled(preferences, true);
    View3DPreferences::setAmbientOcclusionEnabled(preferences, true);
    View3DPreferences::setRoughnessBumpEnabled(preferences, false);
    View3DPreferences::setOriginAxesVisible(preferences, true);
    View3DPreferences::setLightVisualizersVisible(preferences, true);
    View3DPreferences::setCameraPointOfInterestVisible(preferences, true);
    View3DPreferences::setRotateRocketOnDrag(preferences, false);
    View3DPreferences::setDragRotationSensitivity(preferences, 0.3F);
    View3DPreferences::setCaretScaleWithView(preferences, true);
    lines.push_back(std::format("the other setters over {} -> {} events={}", before,
                                appText(preferences, true), events));
}

[[nodiscard]] Lines listenerLines()
{
    Lines lines{"== listeners"};
    addListenerLines(lines, {});
    addListenerLines(lines, kAppOthersReduced);
    return lines;
}

// ---- the comparison

/// The lines of the probe's section @p title (its "== " header included), each without the
/// decimals the probe adds after " # " for the reader.
[[nodiscard]] std::vector<std::string_view> probeSection(std::string_view title)
{
    std::vector<std::string_view> lines;
    bool                          inside = false;
    for (const std::string_view line : Test::kFigure3DPreferencesProbeTranscript)
    {
        if (line.starts_with("== "))
        {
            inside = line.substr(3) == title;
        }
        if (inside)
        {
            lines.push_back(line.substr(0, line.find(" # ")));
        }
    }
    return lines;
}

/// The titles of the probe's sections, in its order.
[[nodiscard]] std::vector<std::string> probeSectionTitles()
{
    std::vector<std::string> titles;
    for (const std::string_view line : Test::kFigure3DPreferencesProbeTranscript)
    {
        if (line.starts_with("== "))
        {
            titles.emplace_back(line.substr(3));
        }
    }
    return titles;
}

/// The distance in ulps between two floats, through the ordered integer mapping of IEEE floats
/// (+0 and -0 are one apart).
[[nodiscard]] std::int64_t floatUlpDistance(float a, float b)
{
    const auto ordered = [](float value) {
        const auto bits = static_cast<std::int64_t>(std::bit_cast<std::uint32_t>(value));
        return (bits & 0x80000000) != 0 ? 0x80000000 - (bits & 0x7fffffff) - 1 : bits + 0x80000000;
    };
    return std::abs(ordered(a) - ordered(b));
}

[[nodiscard]] float floatOfHex(std::string_view hex)
{
    return std::bit_cast<float>(
        static_cast<std::uint32_t>(std::stoul(std::string(hex), nullptr, 16)));
}

/// Whether two words of a line agree: the same text, or the same "name~<hex>" within 1 ulp.
[[nodiscard]] bool sameWord(std::string_view expected, std::string_view actual)
{
    if (expected == actual)
    {
        return true;
    }
    const std::size_t tilde = expected.find('~');
    if (tilde == std::string_view::npos ||
        actual.substr(0, tilde + 1) != expected.substr(0, tilde + 1))
    {
        return false;
    }
    const float expectedValue = floatOfHex(expected.substr(tilde + 1));
    const float actualValue   = floatOfHex(actual.substr(tilde + 1));
    return (std::isnan(expectedValue) && std::isnan(actualValue)) ||
           floatUlpDistance(expectedValue, actualValue) <= 1;
}

[[nodiscard]] std::vector<std::string_view> wordsOf(std::string_view line)
{
    std::vector<std::string_view> words;
    std::size_t                   start = 0;
    while (start <= line.size())
    {
        const std::size_t end = std::min(line.find(' ', start), line.size());
        words.push_back(line.substr(start, end - start));
        start = end + 1;
    }
    return words;
}

[[nodiscard]] bool sameLine(std::string_view expected, std::string_view actual)
{
    const std::vector<std::string_view> expectedWords = wordsOf(expected);
    const std::vector<std::string_view> actualWords   = wordsOf(actual);
    if (expectedWords.size() != actualWords.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < expectedWords.size(); ++i)
    {
        if (!sameWord(expectedWords[i], actualWords[i]))
        {
            return false;
        }
    }
    return true;
}

void expectSameAsProbe(std::string_view title, const Lines& actual)
{
    const std::vector<std::string_view> expected = probeSection(title);
    ASSERT_FALSE(expected.empty()) << "no section \"" << title << "\" in the probe's transcript";
    ASSERT_EQ(expected.size(), actual.size()) << "section " << title;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        EXPECT_TRUE(sameLine(expected[i], actual[i]))
            << "line " << i << " of section " << title << "\n  probe:    " << expected[i]
            << "\n  QtRocket: " << actual[i];
    }
}

}  // namespace

TEST(Figure3DPreferencesProbe, QualitySettingsAsOpenRocket)
{
    expectSameAsProbe("quality settings", qualitySettingsLines());
}

TEST(Figure3DPreferencesProbe, VisualEffectsAsOpenRocket)
{
    expectSameAsProbe("visual effects", visualEffectsLines());
}

TEST(Figure3DPreferencesProbe, DisplaySettingsAsOpenRocket)
{
    expectSameAsProbe("display settings", displaySettingsLines());
}

TEST(Figure3DPreferencesProbe, ViewportsAsOpenRocket)
{
    expectSameAsProbe("viewports", viewportLines());
}

TEST(Figure3DPreferencesProbe, ApplicationLoadAsOpenRocket)
{
    expectSameAsProbe("application load", applicationLoadLines());
}

TEST(Figure3DPreferencesProbe, DocumentLoadAsOpenRocket)
{
    expectSameAsProbe("document load", documentLoadLines());
}

TEST(Figure3DPreferencesProbe, SaveAsOpenRocket)
{
    expectSameAsProbe("save", saveLines());
}

TEST(Figure3DPreferencesProbe, SaveToDocumentAsOpenRocket)
{
    expectSameAsProbe("save to document", saveToDocumentLines());
}

TEST(Figure3DPreferencesProbe, ApplyAsOpenRocket)
{
    expectSameAsProbe("apply", applyLines());
}

TEST(Figure3DPreferencesProbe, ListenersAsOpenRocket)
{
    expectSameAsProbe("listeners", listenerLines());
}

TEST(Figure3DPreferencesProbe, TranscriptHasExactlyTheseSections)
{
    const std::vector<std::string> expected{
        "quality settings", "visual effects", "display settings", "viewports", "application load",
        "document load",    "save",           "save to document", "apply",     "listeners"};
    EXPECT_EQ(expected, probeSectionTitles());
}

}  // namespace QtRocket
