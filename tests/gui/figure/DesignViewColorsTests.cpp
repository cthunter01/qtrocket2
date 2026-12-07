// Tests of figure/DesignViewColors.h: the design view's 2D and 3D colours, the document's, else
// the application's defaults, else the theme's (RocketPanel.updateBackgroundColors() and
// updateTextColors(), DisplaySettingsDialog.getEffectiveColor()), and the 3D view's background in
// linear light (RocketFigure3d.applyBackgroundColor()). No Java test covers them.

#include "QtRocket/gui/figure/DesignViewColors.h"

#include <array>
#include <optional>

#include <QColor>
#include <QPalette>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Color.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using DesignViewColorsTest = Gui::Test::GuiTest;
using Item                 = DesignViewColors::Item;

TEST_F(DesignViewColorsTest, NamesOpenRocketsPreferences)
{
    EXPECT_EQ(DesignViewColors::documentKey(Item::BACKGROUND_2D), "RocketPanel.2DBackgroundColor");
    EXPECT_EQ(DesignViewColors::documentKey(Item::TEXT_2D), "RocketPanel.2DTextColor");
    EXPECT_EQ(DesignViewColors::applicationDefaultKey(Item::BACKGROUND_2D),
              "DesignView.default2DBackgroundColor");
    EXPECT_EQ(DesignViewColors::applicationDefaultKey(Item::TEXT_2D),
              "DesignView.default2DTextColor");
    EXPECT_EQ(DesignViewColors::kAllItems.size(), 4U);
}

// The document's colour, else the application's default, else none (the theme's); a text that
// does not parse is none.
TEST_F(DesignViewColorsTest, TheDocumentsColourComesFirstThenTheDefault)
{
    DocumentPreferences document;
    InMemoryPreferences preferences;
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_2D),
              std::nullopt);

    preferences.putString(GuiPreferenceKeys::kDefault2dBackgroundColor, "10,20,30");
    EXPECT_EQ(DesignViewColors::applicationDefault(preferences, Item::BACKGROUND_2D),
              QColor(10, 20, 30));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_2D),
              QColor(10, 20, 30));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_2D), std::nullopt);

    document.putColor(DocumentPreferences::kPref2DBackgroundColor, Color(1, 2, 3));
    EXPECT_EQ(DesignViewColors::documentColor(document, Item::BACKGROUND_2D), QColor(1, 2, 3));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_2D),
              QColor(1, 2, 3));

    // Not a colour: none, as Java's getColor(key, null).
    preferences.putString(GuiPreferenceKeys::kDefault2dTextColor, "1,2");
    EXPECT_EQ(DesignViewColors::applicationDefault(preferences, Item::TEXT_2D), std::nullopt);
    document.putString(DocumentPreferences::kPref2DTextColor, "red");
    EXPECT_EQ(DesignViewColors::documentColor(document, Item::TEXT_2D), std::nullopt);
    preferences.putString(GuiPreferenceKeys::kDefault2dTextColor, "300,-5,7");
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_2D),
              QColor(255, 0, 7));
}

// The theme's colours are ThemeColors' BACKGROUND and TEXT of the palette given; the colour shown
// is the custom one, else the theme's.
TEST_F(DesignViewColorsTest, TheThemesColoursAreOpenRocketsBackgroundAndText)
{
    const QPalette dark = Gui::Test::ScopedApplicationPalette::dark();
    EXPECT_EQ(DesignViewColors::themeColor(Item::BACKGROUND_2D, dark),
              ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::DARK));
    EXPECT_EQ(DesignViewColors::themeColor(Item::TEXT_2D, dark),
              ThemeColors::color(ThemeColors::Key::TEXT, dark));
    const QPalette light = Gui::Test::ScopedApplicationPalette::light();
    EXPECT_EQ(DesignViewColors::themeColor(Item::BACKGROUND_2D, light),
              ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::LIGHT));

    DocumentPreferences       document;
    const InMemoryPreferences preferences;
    EXPECT_EQ(DesignViewColors::shownColor(document, preferences, Item::BACKGROUND_2D, dark),
              DesignViewColors::themeColor(Item::BACKGROUND_2D, dark));
    document.putColor(DocumentPreferences::kPref2DBackgroundColor, Color(4, 5, 6));
    EXPECT_EQ(DesignViewColors::shownColor(document, preferences, Item::BACKGROUND_2D, dark),
              QColor(4, 5, 6));
}

// The 3D items follow the 2D ones (DisplaySettingsDialog's rows), with OpenRocket's keys
// (DocumentPreferences.PREF_3D_BACKGROUND_COLOR, PREF_3D_TEXT_COLOR;
// SwingPreferences.DEFAULT_3D_BACKGROUND_COLOR, DEFAULT_3D_TEXT_COLOR).
TEST_F(DesignViewColorsTest, TheThreeDItemsFollowTheTwoDOnesWithOpenRocketsPreferences)
{
    EXPECT_EQ(DesignViewColors::kAllItems,
              (std::array{Item::BACKGROUND_2D, Item::TEXT_2D, Item::BACKGROUND_3D, Item::TEXT_3D}));
    EXPECT_EQ(DesignViewColors::documentKey(Item::BACKGROUND_3D), "RocketPanel.3DBackgroundColor");
    EXPECT_EQ(DesignViewColors::documentKey(Item::TEXT_3D), "RocketPanel.3DTextColor");
    EXPECT_EQ(DesignViewColors::applicationDefaultKey(Item::BACKGROUND_3D),
              "DesignView.default3DBackgroundColor");
    EXPECT_EQ(DesignViewColors::applicationDefaultKey(Item::TEXT_3D),
              "DesignView.default3DTextColor");
}

// Each 3D colour as the 2D ones (RocketPanel.updateBackgroundColors() and updateTextColors(), their
// 3D parts): the document's, else the application's default, else none; a text that does not parse
// is none; the 2D colours give no 3D one, nor the 3D ones a 2D one.
TEST_F(DesignViewColorsTest, TheThreeDColoursFollowTheSameRulesOnTheirOwn)
{
    DocumentPreferences document;
    InMemoryPreferences preferences;
    document.putColor(DocumentPreferences::kPref2DBackgroundColor, Color(1, 2, 3));
    preferences.putString(GuiPreferenceKeys::kDefault2dTextColor, "4,5,6");
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_3D),
              std::nullopt);
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_3D), std::nullopt);

    preferences.putString(GuiPreferenceKeys::kDefault3dBackgroundColor, "10,20,30");
    EXPECT_EQ(DesignViewColors::applicationDefault(preferences, Item::BACKGROUND_3D),
              QColor(10, 20, 30));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_3D),
              QColor(10, 20, 30));
    document.putColor(DocumentPreferences::kPref3DBackgroundColor, Color(7, 8, 9));
    EXPECT_EQ(DesignViewColors::documentColor(document, Item::BACKGROUND_3D), QColor(7, 8, 9));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_3D),
              QColor(7, 8, 9));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::BACKGROUND_2D),
              QColor(1, 2, 3));

    preferences.putString(GuiPreferenceKeys::kDefault3dTextColor, "40,50,60");
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_3D),
              QColor(40, 50, 60));
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_2D), QColor(4, 5, 6));
    // Not a colour: none, as Java's getColor(key, null).
    document.putString(DocumentPreferences::kPref3DTextColor, "red");
    EXPECT_EQ(DesignViewColors::documentColor(document, Item::TEXT_3D), std::nullopt);
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_3D),
              QColor(40, 50, 60));
    preferences.putString(GuiPreferenceKeys::kDefault3dTextColor, "1,2");
    EXPECT_EQ(DesignViewColors::applicationDefault(preferences, Item::TEXT_3D), std::nullopt);
    EXPECT_EQ(DesignViewColors::customColor(document, preferences, Item::TEXT_3D), std::nullopt);
}

// The 3D view's theme colours are the 2D view's (UITheme.Keys.BACKGROUND and TEXT, the display
// settings' factory defaults; RocketFigure3d's UITheme.getBackgroundColor() is the same
// OR.colors.background), in the light theme and in the dark one; the colour shown is the custom
// one, else the theme's.
TEST_F(DesignViewColorsTest, TheThreeDThemeColoursAreTheBackgroundAndTheText)
{
    const QPalette dark  = Gui::Test::ScopedApplicationPalette::dark();
    const QPalette light = Gui::Test::ScopedApplicationPalette::light();
    EXPECT_EQ(DesignViewColors::themeColor(Item::BACKGROUND_3D, dark),
              ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::DARK));
    EXPECT_EQ(DesignViewColors::themeColor(Item::BACKGROUND_3D, light),
              ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::LIGHT));
    EXPECT_EQ(DesignViewColors::themeColor(Item::TEXT_3D, dark),
              ThemeColors::themeColor(ThemeColors::Key::TEXT, ThemeColors::Theme::DARK));
    EXPECT_EQ(DesignViewColors::themeColor(Item::TEXT_3D, light),
              ThemeColors::themeColor(ThemeColors::Key::TEXT, ThemeColors::Theme::LIGHT));

    DocumentPreferences document;
    InMemoryPreferences preferences;
    EXPECT_EQ(DesignViewColors::shownColor(document, preferences, Item::TEXT_3D, light),
              DesignViewColors::themeColor(Item::TEXT_3D, light));
    preferences.putString(GuiPreferenceKeys::kDefault3dTextColor, "40,50,60");
    EXPECT_EQ(DesignViewColors::shownColor(document, preferences, Item::TEXT_3D, light),
              QColor(40, 50, 60));
    document.putColor(DocumentPreferences::kPref3DTextColor, Color(4, 5, 6));
    EXPECT_EQ(DesignViewColors::shownColor(document, preferences, Item::TEXT_3D, dark),
              QColor(4, 5, 6));
}

/// Whether @p actual is @p expected, channel by channel (values of + - * / alone, and of pow of 1).
void expectSameLinearColour(const Vector4f& actual, const Vector4f& expected)
{
    EXPECT_EQ(actual.x, expected.x);
    EXPECT_EQ(actual.y, expected.y);
    EXPECT_EQ(actual.z, expected.z);
    EXPECT_EQ(actual.w, expected.w);
}

/// The dark theme's background, (73, 76, 79), in linear light: Java's values, through pow.
void expectDarkThemesLinearBackground(const Vector4f& actual)
{
    constexpr double kPowTolerance = 1e-6;
    EXPECT_NEAR(actual.x, 0.06662595272064209, kPowTolerance);
    EXPECT_NEAR(actual.y, 0.07227186113595963, kPowTolerance);
    EXPECT_NEAR(actual.z, 0.07818742841482162, kPowTolerance);
    EXPECT_EQ(actual.w, 1.0F);
}

// linearColor() (RocketFigure3d.applyBackgroundColor()): each channel / 255f, then sRGB to linear
// (ColorUtils.srgbToLinear(): the linear segment exactly, the curve through pow), the alpha / 255f
// as it is.
TEST_F(DesignViewColorsTest, TheThreeDViewDrawsAColourInLinearLight)
{
    expectSameLinearColour(DesignViewColors::linearColor(QColor(0, 0, 0)),
                           Vector4f(0.0F, 0.0F, 0.0F, 1.0F));
    const Vector4f mixed = DesignViewColors::linearColor(QColor(10, 255, 128, 51));
    // 10 / 255f is below 0.04045f: the linear segment.
    EXPECT_EQ(mixed.x, (10.0F / 255.0F) / 12.92F);
    // (1 + 0.055f) / 1.055f is 1 in float, and 1 to any power is 1.
    EXPECT_EQ(mixed.y, 1.0F);
    EXPECT_NEAR(mixed.z, 0.2158605307340622, 1e-6);
    EXPECT_EQ(mixed.w, 51.0F / 255.0F);
}

// The 3D view's clear colour (OpenRocket bug 121, its data half): the design's 3D background, else
// the application's default, whatever the theme; the palette's background only without either, so
// that a theme change changes it then alone. The 2D background has no part in it.
TEST_F(DesignViewColorsTest, TheThreeDBackgroundKeepsItsOwnColourWhateverTheTheme)
{
    const QPalette      dark  = Gui::Test::ScopedApplicationPalette::dark();
    const QPalette      light = Gui::Test::ScopedApplicationPalette::light();
    DocumentPreferences document;
    InMemoryPreferences preferences;
    document.putColor(DocumentPreferences::kPref2DBackgroundColor, Color(1, 2, 3));
    preferences.putString(GuiPreferenceKeys::kDefault2dBackgroundColor, "4,5,6");
    // The theme's: white in the light theme, (73, 76, 79) in the dark one.
    expectSameLinearColour(DesignViewColors::linearBackground3D(document, preferences, light),
                           Vector4f(1.0F, 1.0F, 1.0F, 1.0F));
    expectDarkThemesLinearBackground(
        DesignViewColors::linearBackground3D(document, preferences, dark));

    // The application's default, in either theme.
    preferences.putString(GuiPreferenceKeys::kDefault3dBackgroundColor, "0,0,0");
    expectSameLinearColour(DesignViewColors::linearBackground3D(document, preferences, light),
                           Vector4f(0.0F, 0.0F, 0.0F, 1.0F));
    expectSameLinearColour(DesignViewColors::linearBackground3D(document, preferences, dark),
                           Vector4f(0.0F, 0.0F, 0.0F, 1.0F));

    // The design's over the default, in either theme.
    document.putColor(DocumentPreferences::kPref3DBackgroundColor, Color(255, 255, 255));
    expectSameLinearColour(DesignViewColors::linearBackground3D(document, preferences, dark),
                           Vector4f(1.0F, 1.0F, 1.0F, 1.0F));
    expectSameLinearColour(DesignViewColors::linearBackground3D(document, preferences, light),
                           Vector4f(1.0F, 1.0F, 1.0F, 1.0F));
}

}  // namespace

}  // namespace QtRocket::Gui
