// QtRocket's light and dark palettes of the theme's fallback (the user's decision U-M5-3): Fusion's
// own light palette, held by QtRocket, and FlatLaf Dark's colours (FlatDarkLaf 3.7.2's UIManager
// colours, printed headless by a probe of K4's run: Panel.background #3c3f41, Label.foreground
// #dddddd, TextField.background #46494b, Button.background #4e5052, List.selectionBackground
// #4b6eaf, List.selectionForeground #eeeeee, Label.disabledForeground #a6a6a6,
// ToolTip.background #1e2021, Component.linkColor #579bf6, ...).

#include "QtRocket/gui/util/ThemePalettes.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

#include <QColor>
#include <QMetaEnum>
#include <QPalette>
#include <QString>
#include <QStyle>
#include <QStyleFactory>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/plot/PlotTheme.h"
#include "QtRocket/gui/util/ThemeColors.h"

namespace QtRocket::Gui
{

namespace
{

using ThemePalettesTest = Gui::Test::GuiTest;

constexpr std::array kAllGroups{QPalette::Active, QPalette::Inactive, QPalette::Disabled};

/// The name of @p role ("WindowText").
[[nodiscard]] std::string roleName(QPalette::ColorRole role)
{
    const char* const name = QMetaEnum::fromType<QPalette::ColorRole>().valueToKey(role);
    return name != nullptr ? name : std::to_string(static_cast<int>(role));
}

/// Every colour role but NoRole.
[[nodiscard]] std::vector<QPalette::ColorRole> allRoles()
{
    std::vector<QPalette::ColorRole> roles;
    for (int role = 0; role < QPalette::NColorRoles; ++role)
    {
        if (role != QPalette::NoRole)
        {
            roles.push_back(static_cast<QPalette::ColorRole>(role));
        }
    }
    return roles;
}

/// The colour of @p role in @p group of @p palette as #AARRGGBB.
[[nodiscard]] std::string colorOf(const QPalette& palette, QPalette::ColorGroup group,
                                  QPalette::ColorRole role)
{
    return palette.color(group, role).name(QColor::HexArgb).toStdString();
}

/// Expects @p actual to have @p expected's colours of @p roles in every group.
void expectSameColors(const QPalette& actual, const QPalette& expected,
                      const std::vector<QPalette::ColorRole>& roles)
{
    for (const QPalette::ColorGroup group : kAllGroups)
    {
        for (const QPalette::ColorRole role : roles)
        {
            EXPECT_EQ(colorOf(actual, group, role), colorOf(expected, group, role))
                << "group " << static_cast<int>(group) << ", " << roleName(role);
        }
    }
}

/// Expects every role of every group of @p palette to be set, so that none comes from the
/// platform's palette.
void expectEveryRoleSet(const QPalette& palette)
{
    for (const QPalette::ColorGroup group : kAllGroups)
    {
        for (const QPalette::ColorRole role : allRoles())
        {
            EXPECT_TRUE(palette.isBrushSet(group, role))
                << "group " << static_cast<int>(group) << ", " << roleName(role);
        }
    }
}

/// Expects the Inactive group of @p palette to be its Active one.
void expectInactiveAsActive(const QPalette& palette)
{
    for (const QPalette::ColorRole role : allRoles())
    {
        EXPECT_EQ(colorOf(palette, QPalette::Inactive, role),
                  colorOf(palette, QPalette::Active, role))
            << roleName(role);
    }
}

TEST_F(ThemePalettesTest, TheLightPaletteIsFusionsOwn)
{
    // QFusionStyle::standardPalette() on a platform that is not dark (the offscreen platform has
    // no colour scheme): every colour of every group, the unset Link and LinkVisited included,
    // whose values Qt gives them.
    const std::unique_ptr<QStyle> fusion(QStyleFactory::create(QStringLiteral("Fusion")));
    ASSERT_NE(fusion, nullptr);
    const QPalette light = ThemePalettes::light();
    expectSameColors(light, fusion->standardPalette(), allRoles());
    EXPECT_EQ(colorOf(light, QPalette::Active, QPalette::Window), "#ffefefef");
    EXPECT_EQ(colorOf(light, QPalette::Active, QPalette::WindowText), "#ff000000");
    EXPECT_EQ(colorOf(light, QPalette::Active, QPalette::Highlight), "#ff308cc6");
}

TEST_F(ThemePalettesTest, TheDarkPaletteIsFlatLafDarks)
{
    const QPalette dark = ThemePalettes::dark();
    // The user's decision U-M5-3: #3c3f41, #dddddd, #4b6eaf.
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Window), "#ff3c3f41");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::WindowText), "#ffdddddd");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Highlight), "#ff4b6eaf");
    // The rest of FlatLaf Dark's colours (ThemePalettes.h names each key).
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::HighlightedText), "#ffeeeeee");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Text), "#ffdddddd");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Base), "#ff46494b");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::AlternateBase), "#ff414446");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Button), "#ff4e5052");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::ButtonText), "#ffdddddd");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::BrightText), "#ffffffff");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::ToolTipBase), "#ff1e2021");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::ToolTipText), "#ffdddddd");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::PlaceholderText), "#ffa6a6a6");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Link), "#ff579bf6");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::LinkVisited), "#ff579bf6");
    EXPECT_EQ(colorOf(dark, QPalette::Active, QPalette::Accent), "#ff4b6eaf");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::WindowText), "#ffa6a6a6");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::Text), "#ffa6a6a6");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::ButtonText), "#ffa6a6a6");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::Base), "#ff3c3f41");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::Button), "#ff3c3f41");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::Window), "#ff3c3f41");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::Highlight), "#ff0f2a3d");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::HighlightedText), "#ffa6a6a6");
    EXPECT_EQ(colorOf(dark, QPalette::Disabled, QPalette::Accent), "#ff0f2a3d");
}

TEST_F(ThemePalettesTest, TheDarkBevelsAreQtsOfTheButtonAndWindowColours)
{
    const QPalette derived(QColor(0x4e, 0x50, 0x52), QColor(0x3c, 0x3f, 0x41));
    expectSameColors(
        ThemePalettes::dark(), derived,
        {QPalette::Light, QPalette::Midlight, QPalette::Dark, QPalette::Mid, QPalette::Shadow});
}

TEST_F(ThemePalettesTest, EveryRoleIsSet)
{
    expectEveryRoleSet(ThemePalettes::light());
    expectEveryRoleSet(ThemePalettes::dark());
    expectInactiveAsActive(ThemePalettes::light());
    expectInactiveAsActive(ThemePalettes::dark());
}

TEST_F(ThemePalettesTest, ThemeColorsAndThePlotsTakeThemForTheirThemes)
{
    // What follows the palette: ThemeColors' theme (window text against window) and the plots'
    // rule, the same.
    EXPECT_EQ(ThemeColors::theme(ThemePalettes::light()), ThemeColors::Theme::LIGHT);
    EXPECT_EQ(ThemeColors::theme(ThemePalettes::dark()), ThemeColors::Theme::DARK);
    EXPECT_FALSE(PlotTheme::isDark(ThemePalettes::light()));
    EXPECT_TRUE(PlotTheme::isDark(ThemePalettes::dark()));
    EXPECT_EQ(ThemePalettes::forTheme(ThemeColors::Theme::LIGHT), ThemePalettes::light());
    EXPECT_EQ(ThemePalettes::forTheme(ThemeColors::Theme::DARK), ThemePalettes::dark());
}

}  // namespace

}  // namespace QtRocket::Gui
