#include "QtRocket/gui/figure3d/CaretsPass.h"

#include <QColor>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "ScopedApplicationPalette.h"

// The carets' colours (CaretsPass.updateColorsFromTheme()): the theme's CG and CP colours, sRGB to
// linear. The pass's draws, with a context: CaretsPassOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using CaretsPassTest = Test::GuiTest;

/// Whether @p actual is @p expected, channel by channel.
[[nodiscard]] ::testing::AssertionResult sameColor(const Vector3f& actual, const Vector3f& expected)
{
    if (actual.x == expected.x && actual.y == expected.y && actual.z == expected.z)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << "(" << actual.x << ", " << actual.y << ", " << actual.z << ") is not (" << expected.x
           << ", " << expected.y << ", " << expected.z << ")";
}

TEST_F(CaretsPassTest, TakesEachChannelOverTwoHundredFiftyFiveToLinearLight)
{
    // Java: srgbToLinear(new Vector3f(red / 255.0f, green / 255.0f, blue / 255.0f)).
    EXPECT_TRUE(
        sameColor(CaretsPass::linearColorOf(QColor(0, 0, 255)), Vector3f(0.0F, 0.0F, 1.0F)));
    EXPECT_TRUE(sameColor(
        CaretsPass::linearColorOf(QColor(51, 8, 200)),
        ColorSpace::srgbToLinear(Vector3f(51.0F / 255.0F, 8.0F / 255.0F, 200.0F / 255.0F))));
    // The alpha plays no part.
    EXPECT_TRUE(
        sameColor(CaretsPass::linearColorOf(QColor(255, 0, 0, 10)), Vector3f(1.0F, 0.0F, 0.0F)));
}

TEST_F(CaretsPassTest, DrawsInTheThemesCgAndCpColours)
{
    {
        const Gui::Test::ScopedApplicationPalette light(
            Gui::Test::ScopedApplicationPalette::light());
        const CaretsPass::Colors colors = CaretsPass::themeColors();
        EXPECT_TRUE(sameColor(colors.cg, CaretsPass::linearColorOf(ThemeColors::themeColor(
                                             ThemeColors::Key::CG, ThemeColors::Theme::LIGHT))));
        EXPECT_TRUE(sameColor(colors.cp, CaretsPass::linearColorOf(ThemeColors::themeColor(
                                             ThemeColors::Key::CP, ThemeColors::Theme::LIGHT))));
    }
    // A theme change reaches the next frame's colours.
    const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
    const CaretsPass::Colors                  colors = CaretsPass::themeColors();
    EXPECT_TRUE(sameColor(colors.cg, CaretsPass::linearColorOf(ThemeColors::themeColor(
                                         ThemeColors::Key::CG, ThemeColors::Theme::DARK))));
    EXPECT_TRUE(sameColor(colors.cp, CaretsPass::linearColorOf(ThemeColors::themeColor(
                                         ThemeColors::Key::CP, ThemeColors::Theme::DARK))));
}

TEST_F(CaretsPassTest, DefaultsToJavasBlueAndRed)
{
    const CaretsPass::Colors colors;
    EXPECT_TRUE(sameColor(colors.cg, Vector3f(0.0F, 0.0F, 1.0F)));
    EXPECT_TRUE(sameColor(colors.cp, Vector3f(1.0F, 0.0F, 0.0F)));
}

}  // namespace

}  // namespace QtRocket::Gui
