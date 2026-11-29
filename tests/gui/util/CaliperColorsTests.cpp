// Tests of util/CaliperColors.h: OpenRocket's caliper colours of its LIGHT and DARK themes
// (UITheme.java:519-537, 915-933), by theme, by palette and for the application's palette, and
// the handle's colours derived from them (CaliperLine.updateColors()). No JUnit test covers them.

#include "QtRocket/gui/util/CaliperColors.h"

#include <QColor>
#include <QPalette>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using CaliperColorsTest = Test::GuiTest;
using Key               = CaliperColors::Key;
using Theme             = ThemeColors::Theme;
using Test::ScopedApplicationPalette;

TEST_F(CaliperColorsTest, HasTheLightThemesColours)
{
    EXPECT_EQ(CaliperColors::color(Key::CALIPER, Theme::LIGHT), QColor(210, 31, 0));
    EXPECT_EQ(CaliperColors::color(Key::SNAP_HIGHLIGHT, Theme::LIGHT), QColor(255, 41, 98));
    EXPECT_EQ(CaliperColors::color(Key::VALUE_BACKGROUND, Theme::LIGHT), QColor(255, 243, 225));
    EXPECT_EQ(CaliperColors::color(Key::VALUE_FOREGROUND, Theme::LIGHT), QColor(160, 20, 0));
}

TEST_F(CaliperColorsTest, HasTheDarkThemesColours)
{
    EXPECT_EQ(CaliperColors::color(Key::CALIPER, Theme::DARK), QColor(255, 150, 30));
    EXPECT_EQ(CaliperColors::color(Key::SNAP_HIGHLIGHT, Theme::DARK), QColor(255, 85, 232));
    // The value background is translucent in the dark theme.
    EXPECT_EQ(CaliperColors::color(Key::VALUE_BACKGROUND, Theme::DARK), QColor(80, 45, 10, 60));
    EXPECT_EQ(CaliperColors::color(Key::VALUE_FOREGROUND, Theme::DARK), QColor(255, 175, 80));
}

TEST_F(CaliperColorsTest, FollowsThePalettesTheme)
{
    const QPalette light = ScopedApplicationPalette::light();
    const QPalette dark  = ScopedApplicationPalette::dark();
    for (const Key key : CaliperColors::kAllKeys)
    {
        EXPECT_EQ(CaliperColors::color(key, light), CaliperColors::color(key, Theme::LIGHT));
        EXPECT_EQ(CaliperColors::color(key, dark), CaliperColors::color(key, Theme::DARK));
    }
}

TEST_F(CaliperColorsTest, ReadsTheApplicationsPaletteWhenAsked)
{
    {
        const ScopedApplicationPalette palette(ScopedApplicationPalette::dark());
        EXPECT_EQ(CaliperColors::color(Key::CALIPER), QColor(255, 150, 30));
    }
    const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
    EXPECT_EQ(CaliperColors::color(Key::CALIPER), QColor(210, 31, 0));
}

TEST_F(CaliperColorsTest, DerivesTheLightHandleWithWhiteText)
{
    // Light: the fill (255, 81, 50) has the luminance 54.2 + 57.9 + 3.6 = 115.7 < 128.
    const CaliperColors::HandleColors colours =
        CaliperColors::handleColors(CaliperColors::color(Key::CALIPER, Theme::LIGHT));
    EXPECT_EQ(colours.fill, QColor(255, 81, 50));
    EXPECT_EQ(colours.hoverFill, QColor(255, 131, 100));
    EXPECT_EQ(colours.text, QColor(Qt::white));
    EXPECT_EQ(colours.border, QColor(255, 255, 255, 180));
    EXPECT_NEAR(CaliperColors::luminance(colours.fill), 115.7542, 1e-9);
    EXPECT_EQ(CaliperColors::diamondLabelColor(Theme::LIGHT), QColor(Qt::white));
}

TEST_F(CaliperColorsTest, DerivesTheDarkHandleWithBlackText)
{
    // Dark: the fill (255, 200, 80) has the luminance 54.2 + 143.0 + 5.8 = 203.0 >= 128.
    const CaliperColors::HandleColors colours =
        CaliperColors::handleColors(CaliperColors::color(Key::CALIPER, Theme::DARK));
    EXPECT_EQ(colours.fill, QColor(255, 200, 80));
    EXPECT_EQ(colours.hoverFill, QColor(255, 250, 130));
    EXPECT_EQ(colours.text, QColor(Qt::black));
    EXPECT_EQ(colours.border, QColor(0, 0, 0, 180));
    EXPECT_EQ(CaliperColors::diamondLabelColor(Theme::DARK), QColor(Qt::black));
}

TEST_F(CaliperColorsTest, AHandleKeepsTheCalipersAlphaAndItsHoverIsOpaque)
{
    // new Color(min(255, r + 50), ..., lineColor.getAlpha()); brightenColor() drops the alpha.
    const CaliperColors::HandleColors colours =
        CaliperColors::handleColors(QColor(10, 220, 250, 100));
    EXPECT_EQ(colours.fill, QColor(60, 255, 255, 100));
    EXPECT_EQ(colours.hoverFill, QColor(110, 255, 255));
    // The luminance 12.8 + 182.4 + 18.4 counts the channels only.
    EXPECT_EQ(colours.text, QColor(Qt::black));
}

TEST_F(CaliperColorsTest, TextTurnsBlackAtTheLuminance128)
{
    // +50 is added first: the fill (128, 128, 128) has the luminance 128.0 exactly (the weights
    // add up to 1), (127, 128, 127) 127.7152.
    EXPECT_EQ(CaliperColors::luminance(QColor(128, 128, 128)), 128.0);
    EXPECT_EQ(CaliperColors::handleColors(QColor(78, 78, 78)).text, QColor(Qt::black));
    EXPECT_EQ(CaliperColors::handleColors(QColor(78, 78, 78)).border, QColor(0, 0, 0, 180));
    EXPECT_EQ(CaliperColors::handleColors(QColor(77, 78, 77)).text, QColor(Qt::white));
    EXPECT_EQ(CaliperColors::handleColors(QColor(77, 78, 77)).border, QColor(255, 255, 255, 180));
}

}  // namespace

}  // namespace QtRocket::Gui
