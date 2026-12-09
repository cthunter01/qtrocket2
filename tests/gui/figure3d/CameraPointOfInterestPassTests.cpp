#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/CaretsPass.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "ScopedApplicationPalette.h"

// The rotation pivot marker's place and colour (CameraPointOfInterestPass.getMarkerPosition() and
// updateColorFromTheme()), without a context. The pass's draws: CameraPointOfInterestPassOpenGl.

namespace QtRocket::Gui
{

namespace
{

using CameraPointOfInterestPassTest = Test::GuiTest;

TEST_F(CameraPointOfInterestPassTest, TheMarkerStandsAtThePivotOfTheDragMode)
{
    // getMarkerPosition(): the rocket's pivot while a drag turns the rocket, else the camera's
    // look-at point, which the camera orbits.
    const RocketRotation rotation;
    Camera               camera = Camera::builder().withFixedCenterOfInterest(false).build();
    camera.setCenterOfInterest(Vector3f(4.0F, 0.5F, -1.0F));
    camera.update();
    VisualEffectsSettings effects;
    ASSERT_TRUE(effects.isRotateRocketOnDrag());
    EXPECT_EQ(CameraPointOfInterestPass::markerPosition(effects, rotation, camera),
              rotation.getRocketRotationPivot());
    effects.setRotateRocketOnDrag(false);
    EXPECT_EQ(CameraPointOfInterestPass::markerPosition(effects, rotation, camera),
              camera.getEffectiveLookAt());
    EXPECT_NE(camera.getEffectiveLookAt(), rotation.getRocketRotationPivot());
}

TEST_F(CameraPointOfInterestPassTest, DrawsInTheThemesInfoColour)
{
    // updateColorFromTheme(): UITheme's INFO, each channel / 255f, to linear light; the next frame
    // after a theme change has the new one.
    {
        const Gui::Test::ScopedApplicationPalette light(
            Gui::Test::ScopedApplicationPalette::light());
        EXPECT_EQ(CameraPointOfInterestPass::themeColor(),
                  CaretsPass::linearColorOf(
                      ThemeColors::themeColor(ThemeColors::Key::INFO, ThemeColors::Theme::LIGHT)));
    }
    const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
    EXPECT_EQ(CameraPointOfInterestPass::themeColor(),
              CaretsPass::linearColorOf(
                  ThemeColors::themeColor(ThemeColors::Key::INFO, ThemeColors::Theme::DARK)));
    // Java's colour before a theme gives one.
    EXPECT_EQ(CameraPointOfInterestPass::kDefaultColor, Vector3f(0.2F, 0.8F, 1.0F));
}

}  // namespace

}  // namespace QtRocket::Gui
