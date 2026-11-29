#pragma once

#include <array>

#include <QColor>

#include "QtRocket/gui/util/ThemeColors.h"

class QPalette;

namespace QtRocket::Gui
{

/// The colours of the design view's calipers (Milestone 5), by OpenRocket's light or dark theme:
/// UITheme's getCaliperColor(), getCaliperSnapHighlightColor(), getCaliperValueBackgroundColor(),
/// getCaliperValueForegroundColor() (UITheme.java:519-537 for LIGHT, 915-933 for DARK) and
/// getCaliperDiamondLabelColor() (UITheme.java:206-212), and the colours of a caliper's handle,
/// which CaliperLine and HorizontalCaliperLine derive from the caliper colour
/// (CaliperLine.updateColors()).
///
/// OpenRocket writes these colours in UITheme's code, not in its theme files, so they have no
/// OR.* key and are not ThemeColors'. The theme is ThemeColors::Theme, which follows the palette
/// (ThemeColors::theme()); QtRocket has OpenRocket's LIGHT and DARK themes only (no "Dark,
/// high-contrast": U-M5-2), so the values of DARK_CONTRAST (UITheme.java:1311-1329) are not
/// here.
class CaliperColors
{
public:
    /// The caliper colours of a theme.
    enum class Key
    {
        /// The lines, the out-of-view indicators and the ribbon's borders and diamonds
        /// (getCaliperColor()): LIGHT (210, 31, 0), DARK (255, 150, 30).
        CALIPER,
        /// The snap mode's highlights and message (getCaliperSnapHighlightColor()): LIGHT
        /// (255, 41, 98), DARK (255, 85, 232).
        SNAP_HIGHLIGHT,
        /// The ribbon's distance field's background (getCaliperValueBackgroundColor()): LIGHT
        /// (255, 243, 225), DARK (80, 45, 10, 60), translucent (composited over the window colour:
        /// ColorConversion::compositeColor()).
        VALUE_BACKGROUND,
        /// The distance field's text (getCaliperValueForegroundColor()): LIGHT (160, 20, 0), DARK
        /// (255, 175, 80).
        VALUE_FOREGROUND,
    };

    /// Every key, in the order of UITheme's getters.
    static constexpr std::array kAllKeys{Key::CALIPER, Key::SNAP_HIGHLIGHT, Key::VALUE_BACKGROUND,
                                         Key::VALUE_FOREGROUND};

    /// What a handle's fill adds to each channel of the caliper colour, at most 255.
    static constexpr int kHandleIncrement = 50;
    /// What a hovered handle's fill adds to each channel of the fill
    /// (ColorConversion::brightenColor()).
    static constexpr int kHandleHoverIncrement = 50;
    /// The luminance from which a handle's text is black (below it, white).
    static constexpr double kLuminanceThreshold = 128.0;
    /// The alpha of a handle's border.
    static constexpr int kHandleBorderAlpha = 180;

    /// The colours of a caliper's handle drawn in a caliper colour (CaliperLine.updateColors()).
    struct HandleColors
    {
        /// The diamond's fill (handleColor): the caliper colour with kHandleIncrement added to
        /// each channel, at most 255, and the caliper colour's alpha.
        QColor fill;
        /// The fill of a hovered diamond (handleHoverColor): brightenColor(fill,
        /// kHandleHoverIncrement), opaque.
        QColor hoverFill;
        /// The text in the diamond and in the drag label (handleTextColor): black when the fill's
        /// luminance() is at least kLuminanceThreshold, white otherwise.
        QColor text;
        /// The diamond's border (handleBorderColor): (0, 0, 0, 180) with black text, (255, 255,
        /// 255, 180) with white text.
        QColor border;
    };

    CaliperColors() = delete;

    /// The colour of @p key in @p theme.
    [[nodiscard]] static QColor color(Key key, ThemeColors::Theme theme);

    /// color() in the theme of @p palette (ThemeColors::theme()).
    [[nodiscard]] static QColor color(Key key, const QPalette& palette);

    /// color() in the theme of the application's palette, read now (call it when painting, not
    /// once).
    [[nodiscard]] static QColor color(Key key);

    /// The relative luminance 0.2126 R + 0.7152 G + 0.0722 B of @p color's channels (0-255), as
    /// CaliperLine.updateColors() computes it to choose the handle's text colour.
    [[nodiscard]] static double luminance(const QColor& color);

    /// The colours of a handle drawn in @p caliper (see HandleColors).
    [[nodiscard]] static HandleColors handleColors(const QColor& caliper);

    /// The colour of the "1" and "2" of the ribbon's diamond buttons in @p theme
    /// (getCaliperDiamondLabelColor()): black or white by the luminance of the caliper colour with
    /// kHandleIncrement added to each channel, as a handle's text.
    [[nodiscard]] static QColor diamondLabelColor(ThemeColors::Theme theme);
};

}  // namespace QtRocket::Gui
