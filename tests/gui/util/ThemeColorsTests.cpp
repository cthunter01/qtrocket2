#include "QtRocket/gui/util/ThemeColors.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include <QByteArrayView>
#include <QColor>
#include <QPalette>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using ThemeColorsTest = Test::GuiTest;
using Key             = ThemeColors::Key;
using Theme           = ThemeColors::Theme;
using Palette         = Test::ScopedApplicationPalette;

/// The largest difference between the channels of @p a and @p b.
int channelDistance(const QColor& a, const QColor& b)
{
    return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()),
                     std::abs(a.blue() - b.blue()), std::abs(a.alpha() - b.alpha())});
}

/// A key's value in OpenRocket's two theme files (themes/FlatLightLaf.properties and
/// FlatDarculaLaf.properties), as FlatLaf writes it (#RRGGBB or #RRGGBBAA), every reference
/// ($OR.colors.blue, ...) resolved.
struct ThemeValue
{
    Key              key;
    std::string_view light;
    std::string_view dark;
};

constexpr ThemeValue value(Key key, std::string_view light, std::string_view dark)
{
    return {.key = key, .light = light, .dark = dark};
}

// In the order of ThemeColors::kAllKeys.
constexpr std::array kThemeValues{
    value(Key::BLUE, "#2D7FF9", "#6EA8FE"),
    value(Key::PURPLE, "#9F5CF5", "#C592FF"),
    value(Key::YELLOW, "#a68002", "#ffd64a"),
    value(Key::ORANGE, "#d99800", "#FFB066"),
    value(Key::RED, "#ff0000", "#f68f8f"),
    value(Key::DARK_RED, "#c80000", "#e56767"),
    value(Key::GREEN, "#20C968", "#66DE93"),
    value(Key::BACKGROUND, "#ffffff", "#494c4f"),
    value(Key::BORDER, "#000000", "#616365"),
    value(Key::TEXT, "#000000", "#adadad"),
    value(Key::TEXT_DIM, "#808080", "#b6b6b6"),
    value(Key::TEXT_DISABLED, "#808080", "#a1a1a1"),
    value(Key::INFO, "#2D7FF9", "#6EA8FE"),        // $OR.colors.blue
    value(Key::WARNING, "#d99800", "#FFB066"),     // $OR.colors.orange
    value(Key::ERROR, "#ff0000", "#f68f8f"),       // $OR.colors.red
    value(Key::DARK_ERROR, "#c80000", "#e56767"),  // $OR.colors.darkRed
    value(Key::ROW_LIGHTER, "#ffffff", "#414547"),
    value(Key::ROW_DARKER, "#f5f5f5", "#3c3f41"),
    value(Key::TABLE_FLASH, "#ffffcc", "#ffff6645"),
    value(Key::TABLE_SELECTION, "#d9e9ff", "#495785"),
    value(Key::FLIGHTDATA_TEXT_ACTIVE, "#00007f", "#91b7e7"),
    value(Key::FLIGHTDATA_TEXT_INACTIVE, "#00007f7f", "#80a6e67f"),
    value(Key::MULTI_COMP_EDIT, "#aa0064", "#de92b0"),
    value(Key::MOTOR_BORDER, "#000000c8", "#00000064"),
    value(Key::MOTOR_FILL, "#00000064", "#00000032"),
    value(Key::CG, "#0000ff", "#5585fd"),
    value(Key::CP, "#ff0000", "#ff486a"),
    value(Key::URL, "#0000ff", "#96a7ff"),
    // lighten() and darken() of FlatLaf's Tree.textForeground (#000000, #bbbbbb) by 25 %.
    value(Key::VISIBILITY_HIDDEN_FOREGROUND, "#404040", "#7b7b7b"),
    value(Key::FIN_GRID_MAJOR, "#0000ff50", "#8787c7c5"),
    value(Key::FIN_GRID_MINOR, "#0000ff1e", "#7979bd45"),
    value(Key::FIN_POINT, "#c80000ff", "#d96c6cff"),
    value(Key::FIN_SELECTED_POINT, "#c80000ff", "#e84e4eff"),
    value(Key::FIN_BODY_LINE, "#000000", "#ffffff"),
    value(Key::FIN_SNAP_HIGHLIGHT, "#ff0000", "#ff3a3aff"),
    // dark: lighten($OR.colors.background, 6%), as FlatLaf computes it
    // (FlatDarculaLaf.properties:62).
    value(Key::MONTE_CARLO_PLOT_BACKGROUND, "#ffffff", "#585b5f"),
    value(Key::MONTE_CARLO_GRID, "#000000", "#858789"),  // light: $OR.colors.border
    value(Key::MONTE_CARLO_LANDING, "#0072B29B", "#56B4E9B9"),
    value(Key::MONTE_CARLO_HISTOGRAM, "#0072B2", "#56B4E9"),
    value(Key::MONTE_CARLO_INTERVAL, "#007D5A37", "#64D7A541"),
    value(Key::MONTE_CARLO_BOX_FILL, "#0072B255", "#56B4E96E"),
    value(Key::MONTE_CARLO_NOMINAL, "#E69F00", "#F0E442"),
    value(Key::MONTE_CARLO_MEAN, "#D55E00", "#FF705B"),
    value(Key::MONTE_CARLO_MEDIAN, "#3C3C3C", "#E1E1E1"),
    value(Key::MONTE_CARLO_LAUNCH_PAD, "#AA2891", "#F082D2"),
    value(Key::MONTE_CARLO_ELLIPSE, "#007D5A", "#64D7A5"),
    value(Key::RULER, "#735a09", "#ffd64a"),          // dark: $OR.colors.yellow
    value(Key::ICONS_DEFAULT, "#000000", "#ffffff"),  // light: $OR.colors.text
    value(Key::ICONS_TINT_COLOR, "#2D7FF9", "#6EA8FE"),
    value(Key::ICONS_PLAY, "#20C968", "#66DE93"),  // $OR.colors.green
    value(Key::ICONS_HELP, "#2D7FF9", "#6EA8FE"),
    value(Key::ICONS_WARNING_LOW, "#2D7FF9", "#6EA8FE"),            // $OR.colors.info
    value(Key::ICONS_WARNING_NORMAL, "#d99800", "#FFB066"),         // $OR.colors.warning
    value(Key::ICONS_WARNING_HIGH, "#ff0000", "#f68f8f"),           // $OR.colors.error
    value(Key::ICONS_OVERRIDE, "#2D7FF9", "#6EA8FE"),               // $OR.colors.info
    value(Key::ICONS_OVERRIDE_SUBCOMPONENT, "#808080", "#b6b6b6"),  // $OR.colors.text.dim
    value(Key::ICONS_LOCKED, "#f1c066", "#f1c066"),
    value(Key::ICONS_DELETE, "#c80000", "#f68f8f"),  // $OR.colors.darkRed, $OR.colors.red
    value(Key::ICONS_PLOT, "#006CB6", "#6EA8FE"),    // dark: $OR.colors.blue
    value(Key::ICONS_DISPERSION_ELLIPSE, "#007D5A", "#64D7A5"),  // $OR.colors.monteCarlo.ellipse
    value(Key::ICONS_DISPERSION_MEAN, "#D55E00", "#FF705B"),     // $OR.colors.monteCarlo.mean
    value(Key::ICONS_PLUS, "#20C968", "#66DE93"),
    value(Key::ICONS_DUPLICATE, "#2D7FF9", "#6EA8FE"),  // $OR.icons.tintColor
    value(Key::ICONS_PENCIL, "#a68002", "#ffd64a"),
    value(Key::ICONS_ZOOM_IN, "#20C968", "#66DE93"),
    value(Key::ICONS_ZOOM_OUT, "#c80000", "#e56767"),
    value(Key::ICONS_ZOOM_FIT, "#2D7FF9", "#6EA8FE"),
    value(Key::ICONS_IMPORT, "#c80000", "#e56767"),
    value(Key::ICONS_EXPORT, "#20C968", "#66DE93"),  // $OR.colors.green
    value(Key::ICONS_MOVE_UP, "#2D7FF9", "#6EA8FE"),
    value(Key::ICONS_MOVE_DOWN, "#9F5CF5", "#C592FF"),
    value(Key::ICONS_UNDO, "#c80000", "#e56767"),
    value(Key::ICONS_REDO, "#2D7FF9", "#6EA8FE"),
    value(Key::ICONS_IMAGE_MOUNTAIN, "#000000", "#ffffff"),  // $OR.icons.default
    value(Key::ICONS_IMAGE_SUN, "#000000", "#ffffff"),       // $OR.icons.default
    value(Key::ICONS_CAMERA, "#2D7FF9", "#6EA8FE"),          // $OR.icons.tintColor
    value(Key::ICONS_MAGNET_RED, "#fc5e42", "#E86B55"),
    value(Key::ICONS_MAGNET_WHITE, "#ffffff", "#E1E3E2"),
};

/// The colour FlatLaf reads from @p text: #RRGGBB, or #RRGGBBAA with the alpha last (Qt's
/// "#AARRGGBB" has it first).
[[nodiscard]] QColor flatLafColor(std::string_view text)
{
    const std::string_view hex    = text.substr(1);
    const unsigned int     digits = QByteArrayView(hex).toUInt(nullptr, 16);
    if (hex.size() == 6)
    {
        return QColor::fromRgb(digits);
    }
    return {static_cast<int>(digits >> 24U), static_cast<int>((digits >> 16U) & 0xffU),
            static_cast<int>((digits >> 8U) & 0xffU), static_cast<int>(digits & 0xffU)};
}

/// The keys whose value in @p theme is not the theme file's, each as "<key> <value>".
[[nodiscard]] std::vector<std::string> keysWithAnotherValue(Theme theme)
{
    std::vector<std::string> different;
    for (const ThemeValue& expected : kThemeValues)
    {
        const QColor color = ThemeColors::themeColor(expected.key, theme);
        if (color != flatLafColor(theme == Theme::LIGHT ? expected.light : expected.dark))
        {
            different.push_back(std::string(ThemeColors::keyName(expected.key)) + " " +
                                color.name(QColor::HexArgb).toStdString());
        }
    }
    return different;
}

TEST_F(ThemeColorsTest, EveryKeyHasTheValuesOfOpenRocketsThemeFiles)
{
    ASSERT_EQ(kThemeValues.size(), ThemeColors::kAllKeys.size());
    for (std::size_t index = 0; index < kThemeValues.size(); ++index)
    {
        EXPECT_EQ(kThemeValues.at(index).key, ThemeColors::kAllKeys.at(index)) << index;
    }
    EXPECT_EQ(keysWithAnotherValue(Theme::LIGHT), std::vector<std::string>{});
    EXPECT_EQ(keysWithAnotherValue(Theme::DARK), std::vector<std::string>{});
}

TEST_F(ThemeColorsTest, ALightPaletteIsTheLightThemeAndADarkOneTheDarkTheme)
{
    EXPECT_EQ(ThemeColors::theme(Palette::light()), Theme::LIGHT);
    EXPECT_EQ(ThemeColors::theme(Palette::dark()), Theme::DARK);
    {
        const Palette dark(Palette::dark());
        EXPECT_EQ(ThemeColors::currentTheme(), Theme::DARK);
    }
    {
        const Palette light(Palette::light());
        EXPECT_EQ(ThemeColors::currentTheme(), Theme::LIGHT);
    }
}

TEST_F(ThemeColorsTest, TakesTheValuesOfOpenRocketsThemeFiles)
{
    // themes/FlatLightLaf.properties and FlatDarculaLaf.properties.
    EXPECT_EQ(ThemeColors::themeColor(Key::CG, Theme::LIGHT), QColor(0x00, 0x00, 0xff));
    EXPECT_EQ(ThemeColors::themeColor(Key::CG, Theme::DARK), QColor(0x55, 0x85, 0xfd));
    EXPECT_EQ(ThemeColors::themeColor(Key::CP, Theme::LIGHT), QColor(0xff, 0x00, 0x00));
    EXPECT_EQ(ThemeColors::themeColor(Key::CP, Theme::DARK), QColor(0xff, 0x48, 0x6a));
    EXPECT_EQ(ThemeColors::themeColor(Key::BACKGROUND, Theme::DARK), QColor(0x49, 0x4c, 0x4f));
    // #RRGGBBAA in FlatLaf: the motor's border #000000c8 and fill #00000064.
    EXPECT_EQ(ThemeColors::themeColor(Key::MOTOR_BORDER, Theme::LIGHT), QColor(0, 0, 0, 0xc8));
    EXPECT_EQ(ThemeColors::themeColor(Key::MOTOR_FILL, Theme::LIGHT), QColor(0, 0, 0, 0x64));
    EXPECT_EQ(ThemeColors::themeColor(Key::FIN_GRID_MAJOR, Theme::LIGHT),
              QColor(0x00, 0x00, 0xff, 0x50));
    // References resolved: OR.icons.zoomOut = $OR.colors.darkRed, OR.icons.delete differs.
    EXPECT_EQ(ThemeColors::themeColor(Key::ICONS_ZOOM_OUT, Theme::LIGHT), QColor(0xc8, 0x00, 0x00));
    EXPECT_EQ(ThemeColors::themeColor(Key::ICONS_DELETE, Theme::DARK), QColor(0xf6, 0x8f, 0x8f));
    EXPECT_EQ(ThemeColors::themeColor(Key::RULER, Theme::DARK),
              ThemeColors::themeColor(Key::YELLOW, Theme::DARK));
}

TEST_F(ThemeColorsTest, EveryKeyHasOpenRocketsName)
{
    EXPECT_EQ(ThemeColors::keyName(Key::CG), "OR.colors.cg");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_TINT_COLOR), "OR.icons.tintColor");
    EXPECT_EQ(ThemeColors::keyName(Key::VISIBILITY_HIDDEN_FOREGROUND),
              "OR.colors.visibility.hidden.foreground");
    for (const Key key : ThemeColors::kAllKeys)
    {
        EXPECT_TRUE(ThemeColors::keyName(key).starts_with("OR.")) << ThemeColors::keyName(key);
    }
}

TEST_F(ThemeColorsTest, TheSimulationsColoursHaveOpenRocketsNamesAndValues)
{
    // UITheme.Keys and the icon keys of the theme files.
    EXPECT_EQ(ThemeColors::keyName(Key::ROW_LIGHTER), "OR.colors.row.lighter");
    EXPECT_EQ(ThemeColors::keyName(Key::TABLE_FLASH), "OR.colors.table.flash");
    EXPECT_EQ(ThemeColors::keyName(Key::FLIGHTDATA_TEXT_ACTIVE), "OR.colors.flightData.textActive");
    EXPECT_EQ(ThemeColors::keyName(Key::FLIGHTDATA_TEXT_INACTIVE),
              "OR.colors.flightData.textInactive");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_PLAY), "OR.icons.play");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_PLOT), "OR.icons.plot");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_EXPORT), "OR.icons.export");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_WARNING_HIGH), "OR.icons.warning.high");
    // #RRGGBBAA: the inactive flight data is half transparent (UITheme's fallback is
    // new Color(0, 0, 127, 127)), and so is the dark theme's flash (new Color(255, 255, 102, 69)).
    EXPECT_EQ(ThemeColors::themeColor(Key::FLIGHTDATA_TEXT_INACTIVE, Theme::LIGHT),
              QColor(0, 0, 127, 127));
    EXPECT_EQ(ThemeColors::themeColor(Key::TABLE_FLASH, Theme::DARK), QColor(255, 255, 102, 69));
    EXPECT_EQ(ThemeColors::themeColor(Key::TABLE_FLASH, Theme::LIGHT), QColor(255, 255, 204));
    // Through a palette, the theme's value.
    EXPECT_EQ(ThemeColors::color(Key::ICONS_PLOT, Palette::light()), QColor(0x00, 0x6c, 0xb6));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_PLOT, Palette::dark()), QColor(0x6e, 0xa8, 0xfe));
}

TEST_F(ThemeColorsTest, ThePalettesColourIsTheIconsDefault)
{
    const QPalette light = Palette::light();
    const QPalette dark  = Palette::dark();
    EXPECT_EQ(ThemeColors::color(Key::ICONS_DEFAULT, light),
              light.color(QPalette::Active, QPalette::WindowText));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_DEFAULT, dark),
              dark.color(QPalette::Active, QPalette::WindowText));
    // The others are the theme's.
    EXPECT_EQ(ThemeColors::color(Key::CG, dark), ThemeColors::themeColor(Key::CG, Theme::DARK));
    EXPECT_EQ(ThemeColors::color(Key::CG, light), ThemeColors::themeColor(Key::CG, Theme::LIGHT));
}

/// Expects the image icons' colours to be the icons' default and the camera's the tint in
/// @p palette.
void expectImageAndCameraColours(const QPalette& palette)
{
    const QColor text = ThemeColors::color(Key::ICONS_DEFAULT, palette);
    EXPECT_EQ(ThemeColors::color(Key::ICONS_IMAGE_MOUNTAIN, palette), text);
    EXPECT_EQ(ThemeColors::color(Key::ICONS_IMAGE_SUN, palette), text);
    EXPECT_EQ(ThemeColors::color(Key::ICONS_CAMERA, palette),
              ThemeColors::color(Key::ICONS_TINT_COLOR, palette));
}

TEST_F(ThemeColorsTest, TheImageIconsColoursAreTheIconsDefaultAndTheCamerasTheTint)
{
    // Both theme files: OR.icons.imageMountain = OR.icons.imageSun = $OR.icons.default and
    // OR.icons.camera = $OR.icons.tintColor.
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_IMAGE_MOUNTAIN), "OR.icons.imageMountain");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_IMAGE_SUN), "OR.icons.imageSun");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_CAMERA), "OR.icons.camera");
    expectImageAndCameraColours(Palette::light());
    expectImageAndCameraColours(Palette::dark());
    // Also a palette whose text is not black: the icons' default follows it.
    QPalette grey = Palette::light();
    grey.setColor(QPalette::WindowText, QColor(0x23, 0x26, 0x29));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_IMAGE_SUN, grey), QColor(0x23, 0x26, 0x29));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_CAMERA, Palette::dark()), QColor(0x6e, 0xa8, 0xfe));
}

TEST_F(ThemeColorsTest, HiddenTextIsThePalettesTextLightenedOrDarkened)
{
    // FlatLaf's lighten(black, 25%) is #404040.
    QPalette light = Palette::light();
    light.setColor(QPalette::Text, QColor(0, 0, 0));
    EXPECT_LE(channelDistance(ThemeColors::color(Key::VISIBILITY_HIDDEN_FOREGROUND, light),
                              QColor(0x40, 0x40, 0x40)),
              1);
    // darken(#bbbbbb, 25%) is #7b7b7b.
    QPalette dark = Palette::dark();
    dark.setColor(QPalette::Text, QColor(0xbb, 0xbb, 0xbb));
    EXPECT_LE(channelDistance(ThemeColors::color(Key::VISIBILITY_HIDDEN_FOREGROUND, dark),
                              QColor(0x7b, 0x7b, 0x7b)),
              1);
}

/// FlatLaf's lighten(@p color, @p percent) as the HSL lightness shift of ThemeColors (FlatLaf's
/// ColorFunctions.lighten() adds the percentage to the HSL lightness).
[[nodiscard]] QColor lightenedByHslLightness(const QColor& color, float percent)
{
    const QColor hsl = color.toHsl();
    return QColor::fromHslF(hsl.hslHueF(), hsl.hslSaturationF(),
                            std::clamp(hsl.lightnessF() + (percent / 100.0F), 0.0F, 1.0F),
                            hsl.alphaF());
}

TEST_F(ThemeColorsTest, TheMonteCarloColoursHaveOpenRocketsNamesAndValues)
{
    // OR.colors.monteCarlo.* of the theme files; the printed report's, .report.*, are the core's
    // MonteCarloReportColors, not keys here.
    EXPECT_EQ(ThemeColors::keyName(Key::MONTE_CARLO_PLOT_BACKGROUND),
              "OR.colors.monteCarlo.plotBackground");
    EXPECT_EQ(ThemeColors::keyName(Key::MONTE_CARLO_GRID), "OR.colors.monteCarlo.grid");
    EXPECT_EQ(ThemeColors::keyName(Key::MONTE_CARLO_LANDING), "OR.colors.monteCarlo.landing");
    EXPECT_EQ(ThemeColors::keyName(Key::MONTE_CARLO_BOX_FILL), "OR.colors.monteCarlo.boxFill");
    EXPECT_EQ(ThemeColors::keyName(Key::MONTE_CARLO_LAUNCH_PAD), "OR.colors.monteCarlo.launchPad");
    EXPECT_EQ(ThemeColors::keyName(Key::MONTE_CARLO_ELLIPSE), "OR.colors.monteCarlo.ellipse");
    // #RRGGBBAA: the landing points, the interval and the box keep their alpha.
    EXPECT_EQ(ThemeColors::themeColor(Key::MONTE_CARLO_LANDING, Theme::LIGHT),
              QColor(0x00, 0x72, 0xb2, 0x9b));
    EXPECT_EQ(ThemeColors::themeColor(Key::MONTE_CARLO_INTERVAL, Theme::DARK),
              QColor(0x64, 0xd7, 0xa5, 0x41));
    EXPECT_EQ(ThemeColors::themeColor(Key::MONTE_CARLO_BOX_FILL, Theme::LIGHT),
              QColor(0x00, 0x72, 0xb2, 0x55));
    // The light grid is $OR.colors.border.
    EXPECT_EQ(ThemeColors::themeColor(Key::MONTE_CARLO_GRID, Theme::LIGHT),
              ThemeColors::themeColor(Key::BORDER, Theme::LIGHT));
    // The dark plot background is lighten($OR.colors.background, 6%): FlatLaf's #585b5f (its
    // ColorFunctions.lighten(), probed), which the HSL lightness shift gives too.
    EXPECT_EQ(ThemeColors::themeColor(Key::MONTE_CARLO_PLOT_BACKGROUND, Theme::DARK).rgba(),
              lightenedByHslLightness(ThemeColors::themeColor(Key::BACKGROUND, Theme::DARK), 6.0F)
                  .rgba());
    // Through a palette, the theme's value.
    EXPECT_EQ(ThemeColors::color(Key::MONTE_CARLO_MEAN, Palette::light()),
              QColor(0xd5, 0x5e, 0x00));
    EXPECT_EQ(ThemeColors::color(Key::MONTE_CARLO_MEAN, Palette::dark()), QColor(0xff, 0x70, 0x5b));
}

TEST_F(ThemeColorsTest, TheDispersionIconsColoursAreTheMonteCarloEllipseAndMean)
{
    // Both theme files: OR.icons.dispersion.ellipse = $OR.colors.monteCarlo.ellipse and
    // OR.icons.dispersion.mean = $OR.colors.monteCarlo.mean.
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_DISPERSION_ELLIPSE), "OR.icons.dispersion.ellipse");
    EXPECT_EQ(ThemeColors::keyName(Key::ICONS_DISPERSION_MEAN), "OR.icons.dispersion.mean");
    EXPECT_EQ(ThemeColors::color(Key::ICONS_DISPERSION_ELLIPSE, Palette::light()),
              ThemeColors::color(Key::MONTE_CARLO_ELLIPSE, Palette::light()));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_DISPERSION_ELLIPSE, Palette::dark()),
              ThemeColors::color(Key::MONTE_CARLO_ELLIPSE, Palette::dark()));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_DISPERSION_MEAN, Palette::light()),
              ThemeColors::color(Key::MONTE_CARLO_MEAN, Palette::light()));
    EXPECT_EQ(ThemeColors::color(Key::ICONS_DISPERSION_MEAN, Palette::dark()),
              ThemeColors::color(Key::MONTE_CARLO_MEAN, Palette::dark()));
}

TEST_F(ThemeColorsTest, TheLightComponentColoursAreTheCoresDefaults)
{
    const InMemoryPreferences preferences;
    const ComponentDefaults   core  = preferences.defaultComponentColors();
    const ComponentDefaults   light = ThemeColors::defaultComponentColors(Theme::LIGHT);
    EXPECT_TRUE(std::ranges::equal(core, light));
    const ComponentDefaults dark = ThemeColors::defaultComponentColors(Theme::DARK);
    ASSERT_EQ(dark.size(), light.size());
    EXPECT_EQ(dark.front().first, "BodyComponent");
    EXPECT_EQ(dark.front().second, "150,162,255");
}

}  // namespace

}  // namespace QtRocket::Gui
