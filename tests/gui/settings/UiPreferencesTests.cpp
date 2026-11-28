// The stored values of OpenRocket's UI preference page with OpenRocket's keys and texts, as the
// shell scout's probe of UIPreferencesPanel printed them (Milestone 5's scouting, shell,
// java/ui-page.log: "STEP theme=Dark ... stored UITheme=DARK", "STEP scale=1.5 ... stored
// UIScale=1.5 UIFontSize=21", "STEP size+1 ... stored UIFontSizeRaw=15"), with QtRocket's
// deviations (UiPreferences.h): AUTO by default, the ranges, the font size without the scale.

#include "QtRocket/gui/settings/UiPreferences.h"

#include <limits>
#include <optional>
#include <string>
#include <string_view>

#include <QByteArray>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using UiPreferencesTest = Gui::Test::GuiTest;
using Theme             = ThemeController::Theme;

/// The value stored under @p key of @p preferences, or "<absent>".
[[nodiscard]] std::string storedValue(const Preferences& preferences, std::string_view key)
{
    return preferences.get(key).value_or("<absent>");
}

/// The theme read from a store holding @p text under "UITheme".
[[nodiscard]] Theme themeRead(std::string_view text)
{
    InMemoryPreferences preferences;
    preferences.put("UITheme", text);
    return UiPreferences::theme(preferences);
}

/// The scale read from a store holding @p text under "UIScaling".
[[nodiscard]] double scaleRead(std::string_view text)
{
    InMemoryPreferences preferences;
    preferences.put("UIScaling", text);
    return UiPreferences::uiScale(preferences);
}

/// The font size read from a store holding @p text under "UIFontSize".
[[nodiscard]] std::optional<int> fontSizeRead(std::string_view text)
{
    InMemoryPreferences preferences;
    preferences.put("UIFontSize", text);
    return UiPreferences::storedFontSize(preferences);
}

/// The QT_SCALE_FACTOR of the scale @p scale over @p current, "<unchanged>" for none.
[[nodiscard]] std::string scaleFactorOf(double scale, const char* current)
{
    const std::optional<QByteArray> factor =
        UiPreferences::scaleFactorVariable(scale, QByteArray(current));
    return factor.has_value() ? factor->toStdString() : "<unchanged>";
}

/// Expects @p theme to be stored by its name and read back.
void expectThemeRoundTrip(Theme theme)
{
    InMemoryPreferences preferences;
    UiPreferences::setTheme(preferences, theme);
    EXPECT_EQ(storedValue(preferences, "UITheme"), UiPreferences::themeName(theme));
    EXPECT_EQ(UiPreferences::theme(preferences), theme);
    EXPECT_EQ(UiPreferences::themeNamed(UiPreferences::themeName(theme)), theme);
}

// ------------------------------------------------------------------------------------ the theme

TEST_F(UiPreferencesTest, TheThemesAreStoredByOpenRocketsEnumNames)
{
    // SwingPreferences.setUITheme(): putString(UI_THEME, theme.name()) ("stored UITheme=DARK").
    EXPECT_EQ(UiPreferences::themeName(Theme::AUTO), "AUTO");
    EXPECT_EQ(UiPreferences::themeName(Theme::LIGHT), "LIGHT");
    EXPECT_EQ(UiPreferences::themeName(Theme::DARK), "DARK");
    expectThemeRoundTrip(Theme::AUTO);
    expectThemeRoundTrip(Theme::LIGHT);
    expectThemeRoundTrip(Theme::DARK);
}

TEST_F(UiPreferencesTest, NoStoredThemeIsAuto)
{
    // The user's decision U-M5-2: Auto (detect) is QtRocket's default (OpenRocket's is LIGHT,
    // "PREF UITheme=null getUITheme=LIGHT").
    const InMemoryPreferences preferences;
    EXPECT_EQ(UiPreferences::theme(preferences), Theme::AUTO);
}

TEST_F(UiPreferencesTest, AnyOtherStoredThemeIsAuto)
{
    // OpenRocket's own fourth theme, which QtRocket does not offer, and texts that are no enum
    // name (Themes.valueOf() is exact: OpenRocket reads them as its default).
    EXPECT_EQ(themeRead("DARK_CONTRAST"), Theme::AUTO);
    EXPECT_EQ(themeRead("dark"), Theme::AUTO);
    EXPECT_EQ(themeRead(" DARK"), Theme::AUTO);
    EXPECT_EQ(themeRead(""), Theme::AUTO);
    EXPECT_EQ(themeRead("LIGHT"), Theme::LIGHT);
    EXPECT_EQ(UiPreferences::themeNamed("DARK_CONTRAST"), std::nullopt);
}

// ------------------------------------------------------------------------------------ the scale

TEST_F(UiPreferencesTest, TheScaleIsStoredAsADouble)
{
    // "STEP scale=1.5 ... stored UIScale=1.5"; 1.0 by default.
    InMemoryPreferences preferences;
    EXPECT_EQ(UiPreferences::uiScale(preferences), 1.0);
    UiPreferences::setUiScale(preferences, 1.5);
    EXPECT_EQ(storedValue(preferences, "UIScaling"), "1.5");
    EXPECT_EQ(UiPreferences::uiScale(preferences), 1.5);
    UiPreferences::setUiScale(preferences, 0.75);
    EXPECT_EQ(UiPreferences::uiScale(preferences), 0.75);
}

TEST_F(UiPreferencesTest, TheScaleIsKeptInItsRange)
{
    // The page's spinner: 0.5 to 2.0. A stored value outside reads clamped, one that is no
    // number as the default (deviations, UiPreferences.h).
    EXPECT_EQ(scaleRead("0.5"), 0.5);
    EXPECT_EQ(scaleRead("2.0"), 2.0);
    EXPECT_EQ(scaleRead("0.1"), 0.5);
    EXPECT_EQ(scaleRead("-3"), 0.5);
    EXPECT_EQ(scaleRead("7.25"), 2.0);
    EXPECT_EQ(scaleRead("NaN"), 1.0);
    EXPECT_EQ(scaleRead("Infinity"), 1.0);
    EXPECT_EQ(scaleRead("-Infinity"), 1.0);
    EXPECT_EQ(scaleRead("big"), 1.0);

    InMemoryPreferences preferences;
    UiPreferences::setUiScale(preferences, 4.0);
    EXPECT_EQ(storedValue(preferences, "UIScaling"), "2");
    UiPreferences::setUiScale(preferences, 0.25);
    EXPECT_EQ(storedValue(preferences, "UIScaling"), "0.5");
    EXPECT_THROW(UiPreferences::setUiScale(preferences, std::numeric_limits<double>::quiet_NaN()),
                 BugError);
}

// -------------------------------------------------------------------------------- the font size

TEST_F(UiPreferencesTest, TheFontSizeIsStoredAsAnInt)
{
    // "STEP size+1 ... stored UIFontSizeRaw=15", under SwingPreferences.UI_FONT_SIZE.
    InMemoryPreferences preferences;
    EXPECT_EQ(UiPreferences::storedFontSize(preferences), std::nullopt);
    EXPECT_EQ(UiPreferences::fontSize(preferences, 11), 11);
    UiPreferences::setFontSize(preferences, 15);
    EXPECT_EQ(storedValue(preferences, "UIFontSize"), "15");
    EXPECT_EQ(UiPreferences::storedFontSize(preferences), 15);
    EXPECT_EQ(UiPreferences::fontSize(preferences, 11), 15);
}

TEST_F(UiPreferencesTest, TheFontSizeIsKeptInItsRange)
{
    // The page's spinner: 5 to 25 (UIPreferencesPanel's IntegerModel). A stored value outside
    // reads clamped; one that is no int as absent (Java's getInt() gives the default).
    EXPECT_EQ(fontSizeRead("5"), 5);
    EXPECT_EQ(fontSizeRead("25"), 25);
    EXPECT_EQ(fontSizeRead("2"), 5);
    EXPECT_EQ(fontSizeRead("100"), 25);
    EXPECT_EQ(fontSizeRead("12.5"), std::nullopt);
    EXPECT_EQ(fontSizeRead("large"), std::nullopt);
    EXPECT_EQ(fontSizeRead(""), std::nullopt);

    InMemoryPreferences preferences;
    UiPreferences::setFontSize(preferences, 40);
    EXPECT_EQ(storedValue(preferences, "UIFontSize"), "25");
    UiPreferences::setFontSize(preferences, 1);
    EXPECT_EQ(storedValue(preferences, "UIFontSize"), "5");
}

TEST_F(UiPreferencesTest, TheAppliedFontSizeIsAtLeastEight)
{
    // SwingPreferences.getUIFontSize(): Math.max(8, (int) (size * scale)), here without the scale,
    // which QT_SCALE_FACTOR applies to the text ("STEP scale=1.5 ... UIFontSize=21": OpenRocket's
    // 14 * 1.5; QtRocket applies 14 points, scaled 1.5 times by Qt).
    EXPECT_EQ(UiPreferences::appliedFontSize(5), 8);
    EXPECT_EQ(UiPreferences::appliedFontSize(7), 8);
    EXPECT_EQ(UiPreferences::appliedFontSize(8), 8);
    EXPECT_EQ(UiPreferences::appliedFontSize(14), 14);
    EXPECT_EQ(UiPreferences::appliedFontSize(25), 25);
}

// ------------------------------------------------------------------------- the start's variable

TEST_F(UiPreferencesTest, TheScaleFactorVariableMultipliesTheEnvironmentsFactor)
{
    // gui/main.cpp: QT_SCALE_FACTOR before the QApplication, the UI scale times the factor the
    // environment sets already; nothing changes at the scale 1.
    EXPECT_EQ(scaleFactorOf(1.0, ""), "<unchanged>");
    EXPECT_EQ(scaleFactorOf(1.0, "1.25"), "<unchanged>");
    EXPECT_EQ(scaleFactorOf(1.5, ""), "1.5");
    EXPECT_EQ(scaleFactorOf(0.5, ""), "0.5");
    EXPECT_EQ(scaleFactorOf(2.0, ""), "2");
    EXPECT_EQ(scaleFactorOf(1.5, "2"), "3");
    EXPECT_EQ(scaleFactorOf(0.5, "1.5"), "0.75");
    EXPECT_EQ(scaleFactorOf(1.25, " 2 "), "2.5");
    // The shortest text that reads back as the product.
    EXPECT_EQ(QByteArray::fromStdString(scaleFactorOf(1.1, "1.1")).toDouble(), 1.1 * 1.1);
}

TEST_F(UiPreferencesTest, AnEnvironmentFactorThatIsNoFactorCountsAsOne)
{
    // Qt ignores such a value; the UI scale replaces it.
    EXPECT_EQ(scaleFactorOf(1.5, "two"), "1.5");
    EXPECT_EQ(scaleFactorOf(1.5, "0"), "1.5");
    EXPECT_EQ(scaleFactorOf(1.5, "-2"), "1.5");
    EXPECT_EQ(scaleFactorOf(1.5, "inf"), "1.5");
    EXPECT_EQ(scaleFactorOf(1.5, "nan"), "1.5");
}

TEST_F(UiPreferencesTest, TheValuesRoundTripThroughThePreferencesFile)
{
    // The INI file of the application's store, as gui/main.cpp reads the scale before the
    // QApplication and the start reads the theme and the font size.
    const QtRocket::Test::TempDir directory;
    const QString                 file = QtStrings::fromPath(directory.resolve("QtRocket.ini"));
    {
        SettingsPreferences preferences(file);
        UiPreferences::setTheme(preferences, Theme::DARK);
        UiPreferences::setUiScale(preferences, 1.25);
        UiPreferences::setFontSize(preferences, 14);
        ASSERT_TRUE(preferences.sync().has_value());
    }
    const SettingsPreferences preferences(file);
    EXPECT_EQ(UiPreferences::theme(preferences), Theme::DARK);
    EXPECT_EQ(UiPreferences::uiScale(preferences), 1.25);
    EXPECT_EQ(UiPreferences::storedFontSize(preferences), 14);
}

}  // namespace

}  // namespace QtRocket::Gui
