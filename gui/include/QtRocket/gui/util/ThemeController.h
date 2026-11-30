#pragma once

#include <array>

namespace QtRocket::Gui
{

/// What sets the application's UI theme (OpenRocket's UITheme.applyTheme(), the UI preference
/// page's "UI Theme:"), the one seam through which the GUI changes the process-wide look: the
/// widget style, the palette and the colour scheme asked of the platform. The application's is
/// app/ApplicationTheme (an explicit Light or Dark asks the platform first,
/// QStyleHints::setColorScheme() through util/ColorSchemeRequest, and switches to Fusion with a
/// util/ThemePalettes palette when the platform's colour scheme, or its palette, does not follow;
/// Auto gives back the start's style and palette, which follow a later change of the platform's
/// scheme). The tests' (tests/gui/RecordingThemeController.h, in TestGuiServices) records the
/// themes it is given and changes nothing; only ApplicationThemeTests apply the real theme.
///
/// Who applies a theme: the start (ApplicationSession, the stored one), the UI page's theme box
/// (at once, as OpenRocket's), and the preferences dialog's Cancel and "Reset all preferences"
/// (applyTheme(UiPreferences::theme()) of the restored or reset preferences when another theme is
/// in force, the fixes of OpenRocket bugs 95 and 96). currentTheme() is the choice in force.
///
/// The choice is stored by the caller (settings/UiPreferences, under the core's
/// PreferenceKeys::kUiTheme "UITheme"), as AUTO, LIGHT or DARK (any other value reads as AUTO;
/// the user's decision U-M5-2).
class ThemeController
{
public:
    /// The themes (U-M5-2): "Auto (detect)" (the default), "Light", "Dark". OpenRocket's "Dark,
    /// high-contrast" is not offered. The UI page lists them sorted by their texts, as
    /// UIPreferencesPanel sorts its Named themes with the collator: "Auto (detect)", "Dark",
    /// "Light".
    enum class Theme
    {
        AUTO,
        LIGHT,
        DARK,
    };

    static constexpr std::array kAllThemes{Theme::AUTO, Theme::LIGHT, Theme::DARK};

    ThemeController()                                  = default;
    virtual ~ThemeController()                         = default;
    ThemeController(const ThemeController&)            = delete;
    ThemeController& operator=(const ThemeController&) = delete;
    ThemeController(ThemeController&&)                 = delete;
    ThemeController& operator=(ThemeController&&)      = delete;

    /// Applies @p theme to the whole application at once (every window: their palettes change,
    /// and what follows the palette, ThemeColors, follows it). Applying the current theme again
    /// changes nothing.
    virtual void applyTheme(Theme theme) = 0;

    /// The theme applied last; AUTO before the first (the start's look).
    [[nodiscard]] virtual Theme currentTheme() const = 0;
};

}  // namespace QtRocket::Gui
