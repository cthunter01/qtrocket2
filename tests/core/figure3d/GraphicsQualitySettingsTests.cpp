#include "QtRocket/figure3d/GraphicsQualitySettings.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/util/BugError.h"

// The derived values for every tier and the roughness curves are compared with OpenRocket's in
// figure3d_preferences_probe_tests.cpp; these pin the defaults and the rules by name.

namespace QtRocket
{
namespace
{

TEST(GraphicsQualitySettings, DefaultsAreOpenRockets)
{
    const GraphicsQualitySettings settings;
    EXPECT_EQ(RenderQuality::HIGH, settings.getQuality());
    EXPECT_EQ(0.1F, settings.getXrayOpacity());
    EXPECT_TRUE(settings.isBackfaceCullingEnabled());
    EXPECT_TRUE(settings.isRoughnessBumpEnabled());
    EXPECT_TRUE(settings.isFxaaEnabled());
    EXPECT_TRUE(settings.isMsaaEnabled());
    EXPECT_FALSE(settings.isShadowsEnabled());
    EXPECT_FALSE(settings.isAmbientOcclusionEnabled());
    EXPECT_FALSE(settings.shouldReduceEffectsDuringInteraction());
}

TEST(GraphicsQualitySettings, SampleCountFollowsTheQualityWhileMsaaIsOn)
{
    GraphicsQualitySettings settings;
    settings.setQuality(RenderQuality::LOW);
    EXPECT_EQ(0, settings.getSceneSampleCount());
    settings.setQuality(RenderQuality::MEDIUM);
    EXPECT_EQ(2, settings.getSceneSampleCount());
    settings.setQuality(RenderQuality::HIGH);
    EXPECT_EQ(4, settings.getSceneSampleCount());
    settings.setMsaaEnabled(false);
    EXPECT_EQ(0, settings.getSceneSampleCount());
}

TEST(GraphicsQualitySettings, LowQualityNeverDrawsTheRoughnessBump)
{
    GraphicsQualitySettings settings;
    EXPECT_TRUE(settings.isRoughnessBumpRendered());
    settings.setQuality(RenderQuality::LOW);
    EXPECT_TRUE(settings.isRoughnessBumpEnabled());
    EXPECT_FALSE(settings.isRoughnessBumpRendered());
    settings.setQuality(RenderQuality::MEDIUM);
    settings.setRoughnessBumpEnabled(false);
    EXPECT_FALSE(settings.isRoughnessBumpRendered());
}

TEST(GraphicsQualitySettings, RoughnessCurvesAtTheEndsOfTheRange)
{
    GraphicsQualitySettings settings;
    // HIGH: linear, 1.2 and 300 at the roughest.
    EXPECT_EQ(0.0F, settings.getRoughnessStrength(0.0F));
    EXPECT_EQ(1.2F, settings.getRoughnessStrength(1.0F));
    EXPECT_EQ(300.0F, settings.getRoughnessFrequency(1.0F));
    EXPECT_EQ(1.2F, settings.getRoughnessStrength(7.0F));  // clamped to 1
    // Below HIGH: from 14 cells per unit at the smoothest to 8 at the roughest.
    settings.setQuality(RenderQuality::MEDIUM);
    EXPECT_EQ(0.0F, settings.getRoughnessStrength(-1.0F));  // clamped to 0
    EXPECT_EQ(1.2F, settings.getRoughnessStrength(1.0F));
    EXPECT_EQ(14.0F, settings.getRoughnessFrequency(0.0F));
    EXPECT_EQ(8.0F, settings.getRoughnessFrequency(1.0F));
    EXPECT_EQ(11.0F, settings.getRoughnessFrequency(0.5F));
}

TEST(GraphicsQualitySettings, ResetRestoresEveryDefault)
{
    GraphicsQualitySettings settings;
    settings.setQuality(RenderQuality::LOW);
    settings.setXrayOpacity(0.5F);
    settings.setBackfaceCullingEnabled(false);
    settings.setRoughnessBumpEnabled(false);
    settings.setFxaaEnabled(false);
    settings.setMsaaEnabled(false);
    settings.setShadowsEnabled(true);
    settings.setAmbientOcclusionEnabled(true);
    settings.setReduceEffectsDuringInteraction(true);
    settings.resetToDefaults();
    EXPECT_EQ(RenderQuality::HIGH, settings.getQuality());
    EXPECT_EQ(0.1F, settings.getXrayOpacity());
    EXPECT_TRUE(settings.isBackfaceCullingEnabled());
    EXPECT_TRUE(settings.isRoughnessBumpEnabled());
    EXPECT_TRUE(settings.isFxaaEnabled());
    EXPECT_TRUE(settings.isMsaaEnabled());
    EXPECT_FALSE(settings.isShadowsEnabled());
    EXPECT_FALSE(settings.isAmbientOcclusionEnabled());
    EXPECT_FALSE(settings.shouldReduceEffectsDuringInteraction());
}

TEST(GraphicsQualitySettings, AQualityOutsideTheThreeTiersIsAProgrammingError)
{
    GraphicsQualitySettings settings;
    settings.setQuality(static_cast<RenderQuality>(7));
    EXPECT_THROW(static_cast<void>(settings.getSceneSampleCount()), BugError);
    EXPECT_THROW(static_cast<void>(settings.getShadowResolutionScale()), BugError);
    EXPECT_THROW(static_cast<void>(settings.getAmbientOcclusionSampleCount()), BugError);
    EXPECT_THROW(static_cast<void>(settings.getAmbientOcclusionRadius()), BugError);
    EXPECT_THROW(static_cast<void>(settings.getAmbientOcclusionStrength()), BugError);
}

}  // namespace
}  // namespace QtRocket
