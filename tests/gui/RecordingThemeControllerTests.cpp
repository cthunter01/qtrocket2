#include "RecordingThemeController.h"

#include <vector>

#include <QGuiApplication>
#include <QPalette>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/ThemeController.h"

// The tests' theme controller: it records the themes and changes nothing of the application.

namespace QtRocket::Gui::Test
{

namespace
{

using RecordingThemeControllerTest = GuiTest;
using Theme                        = ThemeController::Theme;

TEST_F(RecordingThemeControllerTest, RecordsTheThemesAndChangesNothing)
{
    RecordingThemeController controller;
    EXPECT_EQ(controller.currentTheme(), Theme::AUTO);
    const QPalette palette = QGuiApplication::palette();
    controller.applyTheme(Theme::DARK);
    controller.applyTheme(Theme::LIGHT);
    EXPECT_EQ(controller.currentTheme(), Theme::LIGHT);
    EXPECT_EQ(controller.appliedThemes(), (std::vector<Theme>{Theme::DARK, Theme::LIGHT}));
    // The fixture checks the style, the font and the colour scheme.
    EXPECT_EQ(QGuiApplication::palette(), palette);
}

TEST_F(RecordingThemeControllerTest, TheThemesAreTheUsersChoices)
{
    // U-M5-2: Auto (the default), Light and Dark, no high-contrast theme.
    EXPECT_EQ(ThemeController::kAllThemes.size(), 3U);
    EXPECT_EQ(ThemeController::kAllThemes.front(), Theme::AUTO);
}

}  // namespace

}  // namespace QtRocket::Gui::Test
