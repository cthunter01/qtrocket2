#pragma once

#include <array>
#include <optional>
#include <string_view>

#include <QColor>

#include "QtRocket/figure3d/Vector4f.h"

class QPalette;

namespace QtRocket
{
class DocumentPreferences;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The display colours of the design view (OpenRocket's RocketPanel.updateBackgroundColors() and
/// updateTextColors(), DisplaySettingsDialog.getEffectiveColor()): the 2D figure's background and
/// the text of its information overlay (RocketInfo), and the same two of the 3D view (its
/// background, which it clears with in linear light, and the text of the overlay over it). Each
/// comes from the document's preference (DocumentPreferences::kPref2DBackgroundColor,
/// kPref2DTextColor, kPref3DBackgroundColor, kPref3DTextColor: "R,G,B"), else from the
/// application's default (the preferences' DesignView.default2DBackgroundColor,
/// DesignView.default2DTextColor, DesignView.default3DBackgroundColor and
/// DesignView.default3DTextColor, which "Save as Default" of the display settings writes), else
/// from the theme (the application palette's ThemeColors BACKGROUND and TEXT, in 2D as in 3D, read
/// when the view paints: customColor() gives nullopt then). A stored text that does not parse
/// counts as none (Java's getColor(key, null)). The 2D and the 3D colours are independent of each
/// other.
///
/// RocketPanel applies the 2D colours at its construction, at every change of the document's
/// preferences and at a change of the palette (updateBackgroundColors(), updateTextColors()); the
/// display settings dialog starts from them. The 3D colours go the same way (the 3D parts of
/// Java's updateBackgroundColors() and updateTextColors()): the 3D view is given customColor() of
/// BACKGROUND_3D (its setCustomBackgroundColor(): none for the theme's) and the overlay
/// customColor() of TEXT_3D (RocketInfo::setCustomTextColor3D(), shown while
/// RocketInfo::is3DView()); the view clears with the colour linearBackground3D() gives for the
/// palette it paints in. (Until Milestone 6's run 4 gives RocketPanel these 3D parts, View
/// settings hands the window's 3D view its two 3D colours itself, at each change and after the
/// dialog: DisplaySettingsDialog.)
class DesignViewColors final
{
public:
    /// A colour of the design view.
    enum class Item
    {
        BACKGROUND_2D,  ///< The 2D figure's background (Java: ..2DBackgroundColor).
        TEXT_2D,        ///< The 2D overlay's texts but its warnings (Java: ..2DTextColor).
        BACKGROUND_3D,  ///< The 3D view's background (Java: ..3DBackgroundColor).
        TEXT_3D,        ///< The 3D overlay's texts but its warnings (Java: ..3DTextColor).
    };

    /// Every item, in Java's order (the display settings' rows: the 2D ones, then the 3D ones).
    static constexpr std::array kAllItems{Item::BACKGROUND_2D, Item::TEXT_2D, Item::BACKGROUND_3D,
                                          Item::TEXT_3D};

    DesignViewColors() = delete;

    /// The document preference of @p item: "RocketPanel.2DBackgroundColor",
    /// "RocketPanel.2DTextColor", "RocketPanel.3DBackgroundColor" or "RocketPanel.3DTextColor"
    /// (DocumentPreferences.PREF_2D_BACKGROUND_COLOR, PREF_2D_TEXT_COLOR,
    /// PREF_3D_BACKGROUND_COLOR, PREF_3D_TEXT_COLOR).
    [[nodiscard]] static std::string_view documentKey(Item item) noexcept;
    /// The application preference of @p item's default: "DesignView.default2DBackgroundColor",
    /// "DesignView.default2DTextColor", "DesignView.default3DBackgroundColor" or
    /// "DesignView.default3DTextColor" (SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR, ...).
    [[nodiscard]] static std::string_view applicationDefaultKey(Item item) noexcept;

    /// The document's colour of @p item (opaque), nullopt when it has none.
    [[nodiscard]] static std::optional<QColor> documentColor(const DocumentPreferences& document,
                                                             Item                       item);
    /// The application's default colour of @p item (opaque, SwingPreferences.getDefault2D...(),
    /// getDefault3D...()), nullopt when there is none.
    [[nodiscard]] static std::optional<QColor> applicationDefault(const Preferences& preferences,
                                                                  Item               item);
    /// The colour the design view shows instead of the theme's: documentColor(), else
    /// applicationDefault(); nullopt for the theme's (RocketPanel.updateBackgroundColors(),
    /// updateTextColors()). For BACKGROUND_3D, what the 3D view's setCustomBackgroundColor() is
    /// given (RocketFigure3d.setCustomBackgroundColor(): null for the theme's).
    [[nodiscard]] static std::optional<QColor> customColor(const DocumentPreferences& document,
                                                           const Preferences&         preferences,
                                                           Item                       item);
    /// The theme's colour of @p item in @p palette: ThemeColors BACKGROUND for the backgrounds,
    /// TEXT for the texts (UITheme.Keys.BACKGROUND, TEXT: the display settings' factory default;
    /// the 3D view's own background, UITheme.getBackgroundColor(), is the same
    /// "OR.colors.background").
    [[nodiscard]] static QColor themeColor(Item item, const QPalette& palette);
    /// The colour shown (getEffectiveColor()): customColor(), else themeColor().
    [[nodiscard]] static QColor shownColor(const DocumentPreferences& document,
                                           const Preferences& preferences, Item item,
                                           const QPalette& palette);

    /// @p color as the 3D view draws it, in linear light (RocketFigure3d.applyBackgroundColor()
    /// and GLScenePanel.applyThemeBackground()): each sRGB channel / 255.0f in float, red, green
    /// and blue through ColorSpace::srgbToLinear() (OpenRocket's ColorUtils), the alpha / 255.0f
    /// as it is.
    [[nodiscard]] static Vector4f linearColor(const QColor& color);
    /// The 3D view's clear colour for @p palette, in linear light (Scene's SolidColorBackground,
    /// FramePlan::Frame::background): linearColor() of shownColor() of BACKGROUND_3D, the
    /// document's colour, else the application's default, else the palette's BACKGROUND.
    ///
    /// OpenRocket bug 121, the data half (the view's rule is the 3D view's own): a theme change
    /// made OpenRocket's 3D view clear with the new theme's background (GLScenePanel
    /// .applyThemeBackground()) though the design or the application default had a 3D background
    /// of its own, until a return from 2D or View settings applied it again. Here the custom
    /// colour wins whatever the palette: only without one does the palette's BACKGROUND count,
    /// that of the palette the view paints in after the change.
    [[nodiscard]] static Vector4f linearBackground3D(const DocumentPreferences& document,
                                                     const Preferences&         preferences,
                                                     const QPalette&            palette);
};

}  // namespace QtRocket::Gui
