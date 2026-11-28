#pragma once

#include <optional>
#include <string_view>

#include <QByteArray>

#include "QtRocket/gui/util/ThemeController.h"

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The stored values of OpenRocket's UI preference page (UIPreferencesPanel; SwingPreferences'
/// getUITheme(), getUIScale() and getUIFontSizeRaw() with their setters, SwingPreferences.java:
/// 414-490), under OpenRocket's keys at the store's root:
/// - "UITheme" (the core's PreferenceKeys::kUiTheme, ApplicationPreferences.UI_THEME): the theme
///   (ThemeController::Theme) as its enum name, "AUTO", "LIGHT" or "DARK" (themeName()); absent
///   or any other text (OpenRocket's "DARK_CONTRAST" too) reads as AUTO;
/// - "UIScaling" (GuiPreferenceKeys::kUiScaling, SwingPreferences.UI_SCALE): the factor the whole
///   interface is scaled by, a double, 1.0 by default, 0.5 to 2.0;
/// - "UIFontSize" (GuiPreferenceKeys::kUiFontSize, SwingPreferences.UI_FONT_SIZE): the interface's
///   font size in points before the scale, an int, 5 to 25; absent means the platform's font.
/// The theme applies at once (ThemeController::applyTheme(): the page's theme box), the scale and
/// the font size at the next start (gui/main.cpp sets QT_SCALE_FACTOR from scaleFactorVariable()
/// while it makes the QApplication, app/ScaleFactorEnvironment, and puts the environment's own
/// value back then; ApplicationTheme::applyStoredPreferences() sets the font size of
/// appliedFontSize(), with the theme, before the first window). OpenRocket's "Font Style" and
/// "Character Spacing" (UIFontStyle, UIFontTracking) are not ported (the user's decision U-M5-4).
///
/// Deviations from OpenRocket:
/// - The default theme is AUTO, "Auto (detect)", the platform's look (the user's decision
///   U-M5-2); OpenRocket's is LIGHT, and its unknown values read as LIGHT too.
/// - A stored scale outside 0.5 to 2.0 reads clamped to that range, and one that is no number
///   ("NaN", an infinity, or text that does not parse) as 1.0; OpenRocket takes any stored double
///   (the page's spinner keeps it in the range) and scales FlatLaf by it.
/// - A stored font size outside 5 to 25 reads clamped to that range; OpenRocket uses any stored
///   int. One that does not parse reads as absent, as OpenRocket's getInt() gives its default.
/// - The font size is not multiplied by the scale (OpenRocket's getUIFontSize() is the stored
///   size times the scale, truncated, at least 8): QT_SCALE_FACTOR scales the text with
///   everything else. The minimum of 8 stays (appliedFontSize()), so that 5 to 7 give 8 points,
///   as in OpenRocket at the scale 1.
/// - The default font size is the platform's (the application font's at start); OpenRocket's is
///   its look and feel's (getDefaultFontSize(), FlatLaf's "defaultFont"), which it uses also
///   when the key is absent.
class UiPreferences final
{
public:
    using Theme = ThemeController::Theme;

    UiPreferences() = delete;

    /// The stored text of @p theme: its OpenRocket enum name, "AUTO", "LIGHT" or "DARK".
    [[nodiscard]] static std::string_view themeName(Theme theme) noexcept;
    /// The theme whose themeName() is @p name (exactly, as Java's Themes.valueOf()); nullopt
    /// for any other text.
    [[nodiscard]] static std::optional<Theme> themeNamed(std::string_view name) noexcept;

    /// GUIUtil.getUITheme(): the theme stored in @p preferences, AUTO when absent or unknown.
    [[nodiscard]] static Theme theme(const Preferences& preferences);
    /// SwingPreferences.setUITheme(): stores @p theme (its themeName()).
    static void setTheme(Preferences& preferences, Theme theme);

    /// SwingPreferences.getUIScale(): the stored scale, 1.0 when absent; clamped to 0.5 to 2.0,
    /// and 1.0 for a value that is no number (see the class comment).
    [[nodiscard]] static double uiScale(const Preferences& preferences);
    /// SwingPreferences.setUIScale(): stores @p scale clamped to 0.5 to 2.0.
    /// @throws BugError when @p scale is no finite number
    static void setUiScale(Preferences& preferences, double scale);

    /// SwingPreferences.getUIFontSizeRaw(): the stored font size clamped to 5 to 25; nullopt when
    /// absent or not an int (then the platform's font is used).
    [[nodiscard]] static std::optional<int> storedFontSize(const Preferences& preferences);
    /// storedFontSize(), or @p defaultSize when there is none: the UI page's "Font Size", whose
    /// default is the application font's point size (QGuiApplication::font(): the start applies
    /// no font while the key is absent, so it is the platform's then).
    [[nodiscard]] static int fontSize(const Preferences& preferences, int defaultSize);
    /// SwingPreferences.setUIFontSizeRaw(): stores @p size clamped to 5 to 25.
    static void setFontSize(Preferences& preferences, int size);
    /// The point size of the font the start applies for the stored size @p size: at least
    /// GuiPreferenceKeys::kUiFontSizeScaledMinimum, 8 (SwingPreferences.getUIFontSize()'s
    /// Math.max(8, ...), without the UI scale).
    [[nodiscard]] static int appliedFontSize(int size) noexcept;

    /// The value QT_SCALE_FACTOR is to have for the UI scale @p uiScale (uiScale()), given the
    /// variable's value @p current before the start (empty when it is unset): @p uiScale times
    /// the factor the environment already asks for, as the shortest decimal text that reads back
    /// as that double ("1.5"); nullopt when @p uiScale is 1 (the variable stays as it is). A
    /// @p current that is no positive finite number (QByteArray::toDouble()) counts as 1, so
    /// that the result replaces it (Qt ignores such a value).
    [[nodiscard]] static std::optional<QByteArray> scaleFactorVariable(double            uiScale,
                                                                       const QByteArray& current);
};

}  // namespace QtRocket::Gui
