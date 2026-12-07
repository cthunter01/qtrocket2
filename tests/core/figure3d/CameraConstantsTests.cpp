#include "QtRocket/figure3d/CameraConstants.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/VisualEffectsSettings.h"

namespace QtRocket
{
namespace
{

TEST(CameraConstants, AreJavasFloats)
{
    // (float) Math.toRadians(...) of CameraConstants.java: the floats Java prints.
    EXPECT_EQ(CameraConstants::kDefaultAngleX, 0.43633232F);
    EXPECT_EQ(CameraConstants::kDefaultAngleY, 0.5235988F);
    EXPECT_EQ(CameraConstants::kMinPitchAngle, -1.5533431F);
    EXPECT_EQ(CameraConstants::kMaxPitchAngle, 1.5533431F);
    EXPECT_EQ(CameraConstants::kDefaultFieldOfView, 0.7853982F);
    EXPECT_EQ(CameraConstants::kBaseRocketRotationSensitivity, 0.01F);
    EXPECT_EQ(CameraConstants::kBaseViewRotationSensitivity, 0.01F);
    EXPECT_EQ(CameraConstants::kZoomPaddingFactor, 1.2F);
    EXPECT_EQ(CameraConstants::kDefaultMinZoom, 0.5F);
    EXPECT_EQ(CameraConstants::kDefaultMaxZoom, 30.0F);
    EXPECT_EQ(CameraConstants::kDefaultDistance, 8.0F);
    EXPECT_EQ(CameraConstants::kMinDistance, 0.1F);
    EXPECT_EQ(CameraConstants::kDefaultZNear, 0.1F);
    EXPECT_EQ(CameraConstants::kDefaultZFar, 100.0F);
    EXPECT_EQ(CameraConstants::kMinDynamicZNear, 0.002F);
    EXPECT_EQ(CameraConstants::kDynamicZNearDistanceFactor, 0.02F);
    EXPECT_EQ(CameraConstants::kDynamicZFarDistanceFactor, 25.0F);
}

TEST(CameraConstants, TheDefaultSensitivityIsTheVisualEffectsDefault)
{
    // VisualEffectsSettings.DEFAULT_DRAG_ROTATION_SENSITIVITY is
    // CameraConstants.DEFAULT_ROTATION_SENSITIVITY_FACTOR in Java: one constant.
    EXPECT_EQ(CameraConstants::kDefaultRotationSensitivityFactor,
              VisualEffectsSettings::kDefaultDragRotationSensitivity);
    EXPECT_EQ(CameraConstants::kDefaultRotationSensitivityFactor, 1.0F);
}

}  // namespace
}  // namespace QtRocket
