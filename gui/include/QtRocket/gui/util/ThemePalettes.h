#pragma once

#include <QPalette>

#include "QtRocket/gui/util/ThemeColors.h"

namespace QtRocket::Gui
{

/// QtRocket's own light and dark palettes: what the application's theme (app/ApplicationTheme,
/// behind util/ThemeController) shows, with the Fusion style, when the user chose "Light" or
/// "Dark" on the UI page and the platform did not follow the colour scheme QtRocket asked it for
/// (QStyleHints::setColorScheme(); the user's decision U-M5-3). OpenRocket draws its themes with
/// FlatLaf (FlatLightLaf, FlatDarculaLaf); QtRocket keeps the platform's style where it can and
/// has these two for the fallback.
///
/// Every colour role of every colour group is set (QPalette::isBrushSet()), so that nothing of
/// the platform's palette shows through: the fallback is used where the platform's palette is the
/// other scheme's, and Qt fills the roles an application palette leaves unset from the platform's
/// palette. Active and Inactive are the same in both palettes, as in Fusion's own.
///
/// - light(): Fusion's own light palette, as QFusionStyle::standardPalette() gives it on a
///   platform that is not dark (Qt 6.8 to 6.11: window #efefef, text #000000, base #ffffff,
///   selection #308cc6), with its Link and LinkVisited set to the values Qt gives them unset
///   (#0000ff, #ff00ff). QtRocket holds the values itself: Qt 6's Fusion standard palette is the
///   dark one on a dark platform (qt_fusionPalette() reads the platform's colour scheme), which
///   is where a light fallback is needed.
/// - dark(): FlatLaf Dark's (FlatDarkLaf 3.7.2, what its UIManager answers headless; the user's
///   decision U-M5-3): window #3c3f41 (Panel.background), text #dddddd (Label.foreground),
///   selection #4b6eaf with #eeeeee text (List.selectionBackground and selectionForeground), and
///   from the same theme Base #46494b (TextField.background), Button #4e5052
///   (Button.background), the disabled text and placeholder #a6a6a6
///   (Label.disabledForeground, TextField.placeholderForeground), the disabled Base and Button
///   #3c3f41 (TextField.disabledBackground, Button.disabledBackground), the disabled selection
///   #0f2a3d (List.selectionInactiveBackground), the tool tip #1e2021 with #dddddd
///   (ToolTip.background, ToolTip.foreground), the links #579bf6 (Component.linkColor) and the
///   accent #4b6eaf (Component.accentColor). Derived, as FlatLaf has no counterpart: AlternateBase
///   #414446, halfway between Base and Window as in Fusion's light palette (#f7f7f7 between
///   #ffffff and #efefef); BrightText #ffffff, as in Fusion's; the bevel roles Light, Midlight,
///   Dark, Mid and Shadow as Qt derives them from the button and window colours (the palette
///   QPalette(button, window) has: FlatLaf's controlHighlight and controlShadow are reversed for
///   a dark theme, darker highlights and lighter shadows, which Qt's styles would draw as sunken
///   bevels); Accent of the disabled group the disabled selection, as Fusion's disabled accent is
///   its disabled highlight.
class ThemePalettes
{
public:
    ThemePalettes() = delete;

    /// Fusion's light palette (see the class comment).
    [[nodiscard]] static QPalette light();
    /// FlatLaf Dark's palette (see the class comment).
    [[nodiscard]] static QPalette dark();
    /// light() for ThemeColors::Theme::LIGHT, dark() for DARK.
    [[nodiscard]] static QPalette forTheme(ThemeColors::Theme theme);
};

}  // namespace QtRocket::Gui
