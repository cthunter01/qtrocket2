#include "QtRocket/figure3d/VisualEffectsSettings.h"

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

// Every clamp is also compared with OpenRocket's in figure3d_preferences_probe_tests.cpp.

namespace QtRocket
{
namespace
{

TEST(VisualEffectsSettings, DefaultsAreOpenRockets)
{
    const VisualEffectsSettings settings;
    EXPECT_FALSE(settings.isOriginAxesVisible());
    EXPECT_FALSE(settings.areLightVisualizersVisible());
    EXPECT_FALSE(settings.isCameraPointOfInterestVisible());
    EXPECT_TRUE(settings.areCaretsVisible());
    EXPECT_TRUE(settings.isRotateRocketOnDrag());
    EXPECT_EQ(1.0F, settings.getDragRotationSensitivity());
    EXPECT_FALSE(settings.isCaretScaleWithView());
    EXPECT_EQ(0.1F, settings.getAmbientLightFactor());
}

TEST(VisualEffectsSettings, DragSensitivityIsAtLeastAFiftiethWithNoUpperBound)
{
    VisualEffectsSettings settings;
    settings.setDragRotationSensitivity(0.01F);
    EXPECT_EQ(0.05F, settings.getDragRotationSensitivity());
    settings.setDragRotationSensitivity(-0.0F);
    EXPECT_EQ(0.05F, settings.getDragRotationSensitivity());
    settings.setDragRotationSensitivity(9.0F);
    EXPECT_EQ(9.0F, settings.getDragRotationSensitivity());
    // Java's Math.max keeps a NaN.
    settings.setDragRotationSensitivity(std::numeric_limits<float>::quiet_NaN());
    EXPECT_TRUE(std::isnan(settings.getDragRotationSensitivity()));
}

TEST(VisualEffectsSettings, AmbientLightIsNeverNegative)
{
    VisualEffectsSettings settings;
    settings.setAmbientLightFactor(-1.0F);
    EXPECT_EQ(0.0F, settings.getAmbientLightFactor());
    settings.setAmbientLightFactor(-0.0F);
    EXPECT_FALSE(std::signbit(settings.getAmbientLightFactor()));
    settings.setAmbientLightFactor(2.0F);
    EXPECT_EQ(2.0F, settings.getAmbientLightFactor());
}

TEST(VisualEffectsSettings, ResetRestoresEveryDefault)
{
    VisualEffectsSettings settings;
    settings.setOriginAxesVisible(true);
    settings.setLightVisualizersVisible(true);
    settings.setCameraPointOfInterestVisible(true);
    settings.setCaretsVisible(false);
    settings.setRotateRocketOnDrag(false);
    settings.setDragRotationSensitivity(3.0F);
    settings.setCaretScaleWithView(true);
    settings.setAmbientLightFactor(0.3F);
    settings.resetToDefaults();
    EXPECT_FALSE(settings.isOriginAxesVisible());
    EXPECT_FALSE(settings.areLightVisualizersVisible());
    EXPECT_FALSE(settings.isCameraPointOfInterestVisible());
    EXPECT_TRUE(settings.areCaretsVisible());
    EXPECT_TRUE(settings.isRotateRocketOnDrag());
    EXPECT_EQ(1.0F, settings.getDragRotationSensitivity());
    EXPECT_FALSE(settings.isCaretScaleWithView());
    EXPECT_EQ(0.1F, settings.getAmbientLightFactor());
}

}  // namespace
}  // namespace QtRocket
