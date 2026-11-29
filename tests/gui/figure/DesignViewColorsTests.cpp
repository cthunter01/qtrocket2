// Tests of figure/DesignViewColors.h: the design view's 2D colours, the document's, else the
// application's defaults, else the theme's (RocketPanel.updateBackgroundColors() and
// updateTextColors(), DisplaySettingsDialog.getEffectiveColor()). No Java test covers them.

#include "QtRocket/gui/figure/DesignViewColors.h"

#include <optional>

#include <QColor>
#include <QPalette>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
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
    EXPECT_EQ(DesignViewColors::kAllItems.size(), 2U);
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

}  // namespace

}  // namespace QtRocket::Gui
