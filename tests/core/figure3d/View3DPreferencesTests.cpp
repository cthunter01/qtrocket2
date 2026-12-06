#include "QtRocket/figure3d/View3DPreferences.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"

// Port of OpenRocket's Figure3DPreferencesTest (swing/src/test/java/info/openrocket/swing/gui/
// figure3d/scene/properties/Figure3DPreferencesTest.java), its four tests of the settings model;
// the other two, changingInteractionEffectReductionNotifiesPreferenceListenersOnce and
// changingMultisamplingNotifiesPreferenceListenersOnce, test the preferences' own setters and are
// covered by Preferences.InteractionFlagsEmitChangedWhenTheyChange
// (tests/core/preferences/PreferencesTests.cpp) and by the "listeners" section of
// figure3d_preferences_probe_tests.cpp. Java's fixture clears the two keys before and after each
// test; each test here makes a store of its own.
//
// The rest pins by hand what the probe's table does not show: the document values of another
// type (Java throws ClassCastException), the round trip of the document keys, and Values'
// equality.

namespace QtRocket
{
namespace
{

namespace Keys = PreferenceKeys;
using View3DPreferences::Values;

// Port of
// Figure3DPreferencesTest.multisamplingIsEnabledByDefaultAndCanBeDisabledIndependentlyOfQuality
TEST(View3DPreferences, MultisamplingIsEnabledByDefaultAndCanBeDisabledIndependentlyOfQuality)
{
    GraphicsQualitySettings quality;
    quality.setQuality(RenderQuality::HIGH);

    EXPECT_TRUE(quality.isMsaaEnabled());
    EXPECT_EQ(4, quality.getSceneSampleCount());

    quality.setMsaaEnabled(false);
    EXPECT_EQ(0, quality.getSceneSampleCount());
    EXPECT_TRUE(quality.isFxaaEnabled()) << "disabling MSAA must not also disable FXAA";

    quality.resetToDefaults();
    EXPECT_TRUE(quality.isMsaaEnabled());
}

// Port of Figure3DPreferencesTest.multisamplingPreferenceIsAppliedToNewConfigurations
TEST(View3DPreferences, MultisamplingPreferenceIsAppliedToNewConfigurations)
{
    InMemoryPreferences preferences;
    View3DPreferences::setMsaaEnabled(preferences, false);
    RenderingConfiguration config;
    View3DPreferences::applyDefaults(config, preferences);

    EXPECT_FALSE(config.getQuality().isMsaaEnabled());
    EXPECT_EQ(0, config.getQuality().getSceneSampleCount());
}

// Port of Figure3DPreferencesTest.interactionEffectReductionIsDisabledByDefaultAndAfterReset
TEST(View3DPreferences, InteractionEffectReductionIsDisabledByDefaultAndAfterReset)
{
    GraphicsQualitySettings quality;

    EXPECT_FALSE(quality.shouldReduceEffectsDuringInteraction());
    quality.setReduceEffectsDuringInteraction(true);
    quality.resetToDefaults();
    EXPECT_FALSE(quality.shouldReduceEffectsDuringInteraction());
}

// Port of Figure3DPreferencesTest.interactionEffectReductionPreferenceIsAppliedToNewConfigurations
TEST(View3DPreferences, InteractionEffectReductionPreferenceIsAppliedToNewConfigurations)
{
    InMemoryPreferences preferences;
    EXPECT_FALSE(View3DPreferences::shouldReduceEffectsDuringInteraction(preferences));

    View3DPreferences::setReduceEffectsDuringInteraction(preferences, true);
    RenderingConfiguration config;
    View3DPreferences::applyDefaults(config, preferences);

    EXPECT_TRUE(config.getQuality().shouldReduceEffectsDuringInteraction());
}

TEST(View3DPreferences, ADocumentValueOfAnotherTypeGivesTheApplicationValue)
{
    // Java casts the stored object and throws ClassCastException (the settings scout's
    // SettingsProbe: "class java.lang.String cannot be cast to class java.lang.Boolean");
    // DocumentPreferences' getters give the default for another type, so the application's value
    // stands in. A hand-edited .ork is the only way to get there.
    InMemoryPreferences preferences;
    preferences.putBoolean(Keys::kOpenglEnableShadows, true);
    preferences.putInt(Keys::kOpenglRenderQuality, 1);
    DocumentPreferences document;
    document.putString(DocumentPreferences::kPref3DShadowsEnabled, "false");
    document.putDouble(DocumentPreferences::kPref3DRenderQuality, 0.0);
    document.putInt(DocumentPreferences::kPref3DOriginAxesVisible, 1);

    EXPECT_TRUE(View3DPreferences::getShadowsEnabled(document, preferences));
    EXPECT_EQ(RenderQuality::MEDIUM, View3DPreferences::getRenderQuality(document, preferences));
    EXPECT_FALSE(View3DPreferences::getOriginAxesVisible(document, preferences));
}

TEST(View3DPreferences, SaveToDocumentWritesTheNineDocumentKeysAndLoadReadsThemBack)
{
    const InMemoryPreferences preferences;
    const Values              values{.renderQuality                = RenderQuality::MEDIUM,
                                     .antiAliasingEnabled          = false,
                                     .msaaEnabled                  = false,
                                     .shadowsEnabled               = true,
                                     .ambientOcclusionEnabled      = true,
                                     .roughnessBumpEnabled         = false,
                                     .originAxesVisible            = true,
                                     .lightVisualizersVisible      = true,
                                     .cameraPointOfInterestVisible = true,
                                     .rotateRocketOnDrag           = false,
                                     .dragRotationSensitivity      = 3.0F,
                                     .caretScaleWithView           = true};
    DocumentPreferences       document;
    View3DPreferences::saveToDocument(document, preferences, values);

    // The nine document keys and nothing else: FXAA, MSAA and the drag sensitivity are the
    // application's alone.
    EXPECT_EQ(9U, document.size());
    EXPECT_EQ(1, document.getInt(DocumentPreferences::kPref3DRenderQuality, -1));
    const DocumentPreferences::DocumentPreference* quality =
        document.find(DocumentPreferences::kPref3DRenderQuality);
    ASSERT_NE(nullptr, quality);
    EXPECT_EQ(DocumentPreferences::Type::INTEGER, quality->type());
    EXPECT_TRUE(document.getBoolean(DocumentPreferences::kPref3DShadowsEnabled, false));
    EXPECT_TRUE(document.getBoolean(DocumentPreferences::kPref3DAmbientOcclusionEnabled, false));
    EXPECT_FALSE(document.getBoolean(DocumentPreferences::kPref3DRoughnessBumpEnabled, true));
    EXPECT_TRUE(document.getBoolean(DocumentPreferences::kPref3DOriginAxesVisible, false));
    EXPECT_TRUE(document.getBoolean(DocumentPreferences::kPref3DLightVisualizersVisible, false));
    EXPECT_TRUE(
        document.getBoolean(DocumentPreferences::kPref3DCameraPointOfInterestVisible, false));
    EXPECT_FALSE(document.getBoolean(DocumentPreferences::kPref3DRotateRocketOnDrag, true));
    EXPECT_TRUE(document.getBoolean(DocumentPreferences::kPref3DCaretScaleWithView, false));

    Values expected                  = values;
    expected.antiAliasingEnabled     = true;  // the application's
    expected.msaaEnabled             = true;
    expected.dragRotationSensitivity = 1.0F;
    EXPECT_EQ(expected, View3DPreferences::load(document, preferences));
}

TEST(View3DPreferences, SaveAndLoadRoundTripTheTwelveApplicationValues)
{
    InMemoryPreferences preferences;
    const Values        values{.renderQuality                = RenderQuality::LOW,
                               .antiAliasingEnabled          = false,
                               .msaaEnabled                  = false,
                               .shadowsEnabled               = true,
                               .ambientOcclusionEnabled      = true,
                               .roughnessBumpEnabled         = false,
                               .originAxesVisible            = true,
                               .lightVisualizersVisible      = true,
                               .cameraPointOfInterestVisible = true,
                               .rotateRocketOnDrag           = false,
                               .dragRotationSensitivity      = 1.1F,
                               .caretScaleWithView           = true};
    View3DPreferences::save(preferences, values);
    EXPECT_EQ(values, View3DPreferences::load(preferences));
    // Stored as the widened float (SettingsProbe: 1.100000023841858).
    EXPECT_EQ(static_cast<double>(1.1F),
              preferences.getDouble(Keys::kOpenglDragRotationSensitivity, 0.0));
}

TEST(View3DPreferences, ValuesCompareTheirFloatAsJavasRecordDoes)
{
    // A record compares a float component with Float.compare(): NaN equals NaN, 0.0 differs from
    // -0.0.
    const Values defaults;
    EXPECT_EQ(defaults, View3DPreferences::load(InMemoryPreferences{}));
    Values nan                  = defaults;
    nan.dragRotationSensitivity = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(nan, nan);
    Values zero                          = defaults;
    zero.dragRotationSensitivity         = 0.0F;
    Values negativeZero                  = defaults;
    negativeZero.dragRotationSensitivity = -0.0F;
    EXPECT_NE(zero, negativeZero);
    Values other             = defaults;
    other.rotateRocketOnDrag = false;
    EXPECT_NE(defaults, other);
}

TEST(View3DPreferences, ApplyDefaultsOfADocumentTakesTheReductionFromTheApplication)
{
    InMemoryPreferences preferences;
    View3DPreferences::setReduceEffectsDuringInteraction(preferences, true);
    View3DPreferences::setShadowsEnabled(preferences, true);
    DocumentPreferences document;
    document.putBoolean(DocumentPreferences::kPref3DShadowsEnabled, false);
    document.putInt(DocumentPreferences::kPref3DRenderQuality, 0);

    RenderingConfiguration config;
    View3DPreferences::applyDefaults(config, document, preferences);
    EXPECT_TRUE(config.getQuality().shouldReduceEffectsDuringInteraction());
    EXPECT_FALSE(config.getQuality().isShadowsEnabled());
    EXPECT_EQ(RenderQuality::LOW, config.getQuality().getQuality());
}

TEST(View3DPreferences, DragSensitivityHasNoUpperBound)
{
    // OpenRocket bug 124 (a stored value above the Graphics page's spinner maximum of 5) is fixed
    // in the Graphics page, not here: the model gives back what is stored.
    InMemoryPreferences preferences;
    preferences.putDouble(Keys::kOpenglDragRotationSensitivity, 9.0);
    EXPECT_EQ(9.0F, View3DPreferences::getDragRotationSensitivity(preferences));
    preferences.put(Keys::kOpenglDragRotationSensitivity, "NaN");
    EXPECT_EQ(1.0F, View3DPreferences::getDragRotationSensitivity(preferences));
    preferences.putDouble(Keys::kOpenglDragRotationSensitivity, 0.01);
    EXPECT_EQ(0.05F, View3DPreferences::getDragRotationSensitivity(preferences));
}

}  // namespace
}  // namespace QtRocket
