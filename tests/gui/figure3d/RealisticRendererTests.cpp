#include "QtRocket/gui/figure3d/RealisticRenderer.h"

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/OutlinePass.h"

// The renderer's constants: the outline's colour and width, the carets' size. Its frames, with a
// context: RealisticRendererOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using RealisticRendererTest = Test::GuiTest;

TEST_F(RealisticRendererTest, OutlinesTheSelectionInJavasFixedColour)
{
    // RealisticRenderer.java:66-67: ColorUtils.srgbToLinear(new Vector4f(1.0f, 0.2f, 0.1f, 1.0f)),
    // not the window's highlight colour (plan section 13.3 is corrected by the Java).
    const Vector4f color = RealisticRenderer::selectionColor();
    EXPECT_EQ(color, ColorSpace::srgbToLinear(Vector4f(1.0F, 0.2F, 0.1F, 1.0F)));
    EXPECT_EQ(color.x, 1.0F);
    EXPECT_EQ(color.w, 1.0F);
    // ((0.2 + 0.055) / 1.055)^2.4 and ((0.1 + 0.055) / 1.055)^2.4, through the math library's pow.
    EXPECT_NEAR(color.y, 0.0331048F, 1e-6F);
    EXPECT_NEAR(color.z, 0.0100228F, 1e-6F);
}

TEST_F(RealisticRendererTest, OutlinesFiveFramebufferPixelsAndSizesTheCaretsInLogicalPixels)
{
    // OutlinePass.SELECTION_OUTLINE_WIDTH (not scaled by the display scale) and CaretsPass
    // .FIXED_SCREEN_SCALE (times the display scale).
    EXPECT_EQ(OutlinePass::kSelectionOutlineWidth, 5.0F);
    EXPECT_EQ(CaretsPassState::kFixedScreenScale, 21.0F);
}

}  // namespace

}  // namespace QtRocket::Gui
