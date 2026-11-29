#pragma once

#include <array>
#include <optional>
#include <string_view>

#include <QColor>

class QPalette;

namespace QtRocket
{
class DocumentPreferences;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The display colours of the 2D design view (OpenRocket's RocketPanel.updateBackgroundColors()
/// and updateTextColors(), their 2D parts, and DisplaySettingsDialog.getEffectiveColor()): the
/// figure's background and the text of its information overlay (RocketInfo). Each comes from the
/// document's preference (DocumentPreferences::kPref2DBackgroundColor, kPref2DTextColor: "R,G,B"),
/// else from the application's default (the preferences' DesignView.default2DBackgroundColor and
/// DesignView.default2DTextColor, which "Save as Default" of the display settings writes), else
/// from the theme (the application palette's ThemeColors BACKGROUND and TEXT, read when the figure
/// paints: customColor() gives nullopt then). A stored text that does not parse counts as none
/// (Java's getColor(key, null)). The 3D colours are Milestone 6's.
///
/// RocketPanel applies these at its construction, at every change of the document's preferences
/// and at a change of the palette (updateBackgroundColors(), updateTextColors()); the display
/// settings dialog starts from them.
class DesignViewColors final
{
public:
    /// A colour of the 2D design view.
    enum class Item
    {
        BACKGROUND_2D,  ///< The figure's background (Java: ..2DBackgroundColor).
        TEXT_2D,        ///< The overlay's texts but its warnings (Java: ..2DTextColor).
    };

    /// Every item, in Java's order.
    static constexpr std::array kAllItems{Item::BACKGROUND_2D, Item::TEXT_2D};

    DesignViewColors() = delete;

    /// The document preference of @p item: "RocketPanel.2DBackgroundColor" or
    /// "RocketPanel.2DTextColor" (DocumentPreferences.PREF_2D_BACKGROUND_COLOR,
    /// PREF_2D_TEXT_COLOR).
    [[nodiscard]] static std::string_view documentKey(Item item) noexcept;
    /// The application preference of @p item's default: "DesignView.default2DBackgroundColor" or
    /// "DesignView.default2DTextColor" (SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR, ...).
    [[nodiscard]] static std::string_view applicationDefaultKey(Item item) noexcept;

    /// The document's colour of @p item (opaque), nullopt when it has none.
    [[nodiscard]] static std::optional<QColor> documentColor(const DocumentPreferences& document,
                                                             Item                       item);
    /// The application's default colour of @p item (opaque, SwingPreferences.getDefault2D...()),
    /// nullopt when there is none.
    [[nodiscard]] static std::optional<QColor> applicationDefault(const Preferences& preferences,
                                                                  Item               item);
    /// The colour the design view shows instead of the theme's: documentColor(), else
    /// applicationDefault(); nullopt for the theme's (RocketPanel.updateBackgroundColors(),
    /// updateTextColors()).
    [[nodiscard]] static std::optional<QColor> customColor(const DocumentPreferences& document,
                                                           const Preferences&         preferences,
                                                           Item                       item);
    /// The theme's colour of @p item in @p palette: ThemeColors BACKGROUND or TEXT
    /// (UITheme.Keys.BACKGROUND, TEXT: the display settings' factory default).
    [[nodiscard]] static QColor themeColor(Item item, const QPalette& palette);
    /// The colour shown (getEffectiveColor()): customColor(), else themeColor().
    [[nodiscard]] static QColor shownColor(const DocumentPreferences& document,
                                           const Preferences& preferences, Item item,
                                           const QPalette& palette);
};

}  // namespace QtRocket::Gui
