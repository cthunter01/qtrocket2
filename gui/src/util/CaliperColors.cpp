#include "QtRocket/gui/util/CaliperColors.h"

#include <algorithm>

#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <Qt>

#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The largest value of a colour channel.
constexpr int kMaxChannel = 255;

/// The weights of the relative luminance (CaliperLine.updateColors()).
constexpr double kRedWeight   = 0.2126;
constexpr double kGreenWeight = 0.7152;
constexpr double kBlueWeight  = 0.0722;

/// The caliper colours of OpenRocket's LIGHT theme (UITheme.java:519-537).
[[nodiscard]] QColor lightColor(CaliperColors::Key key)
{
    switch (key)
    {
        case CaliperColors::Key::CALIPER:
            return {210, 31, 0};
        case CaliperColors::Key::SNAP_HIGHLIGHT:
            return {255, 41, 98};
        case CaliperColors::Key::VALUE_BACKGROUND:
            return {255, 243, 225};
        case CaliperColors::Key::VALUE_FOREGROUND:
            return {160, 20, 0};
    }
    QTROCKET_UNREACHABLE();
}

/// The caliper colours of OpenRocket's DARK theme (UITheme.java:915-933).
[[nodiscard]] QColor darkColor(CaliperColors::Key key)
{
    switch (key)
    {
        case CaliperColors::Key::CALIPER:
            return {255, 150, 30};
        case CaliperColors::Key::SNAP_HIGHLIGHT:
            return {255, 85, 232};
        case CaliperColors::Key::VALUE_BACKGROUND:
            return {80, 45, 10, 60};
        case CaliperColors::Key::VALUE_FOREGROUND:
            return {255, 175, 80};
    }
    QTROCKET_UNREACHABLE();
}

/// @p color with @p amount added to each channel, at most 255, and its own alpha (the handle's
/// fill: new Color(Math.min(255, r + 50), ..., lineColor.getAlpha())).
[[nodiscard]] QColor addToChannels(const QColor& color, int amount)
{
    const QColor rgb = color.toRgb();
    return QColor::fromRgb(std::min(kMaxChannel, rgb.red() + amount),
                           std::min(kMaxChannel, rgb.green() + amount),
                           std::min(kMaxChannel, rgb.blue() + amount), rgb.alpha());
}

/// Black or white for a fill of @p luminance (handleTextColor).
[[nodiscard]] QColor textColorFor(double luminance)
{
    return luminance >= CaliperColors::kLuminanceThreshold ? QColor(Qt::black) : QColor(Qt::white);
}

}  // namespace

QColor CaliperColors::color(Key key, ThemeColors::Theme theme)
{
    switch (theme)
    {
        case ThemeColors::Theme::LIGHT:
            return lightColor(key);
        case ThemeColors::Theme::DARK:
            return darkColor(key);
    }
    QTROCKET_UNREACHABLE();
}

QColor CaliperColors::color(Key key, const QPalette& palette)
{
    return color(key, ThemeColors::theme(palette));
}

QColor CaliperColors::color(Key key)
{
    return color(key, QGuiApplication::palette());
}

double CaliperColors::luminance(const QColor& color)
{
    const QColor rgb = color.toRgb();
    return (kRedWeight * rgb.red()) + (kGreenWeight * rgb.green()) + (kBlueWeight * rgb.blue());
}

CaliperColors::HandleColors CaliperColors::handleColors(const QColor& caliper)
{
    // Handle fill: slightly brighter than the line color
    const QColor fill = addToChannels(caliper, kHandleIncrement);
    // Handle text: black or white chosen by relative luminance of the fill
    const double lum = luminance(fill);
    // Diamond border: contrasting against the fill (dark on bright fill, light on dark fill)
    const QColor border = lum >= kLuminanceThreshold ? QColor(0, 0, 0, kHandleBorderAlpha)
                                                     : QColor(255, 255, 255, kHandleBorderAlpha);
    return {.fill      = fill,
            .hoverFill = ColorConversion::brightenColor(fill, kHandleHoverIncrement),
            .text      = textColorFor(lum),
            .border    = border};
}

QColor CaliperColors::diamondLabelColor(ThemeColors::Theme theme)
{
    // UITheme.getCaliperDiamondLabelColor(): the fill is made opaque (new Color(r, g, b)), which
    // does not change its luminance.
    return textColorFor(luminance(addToChannels(color(Key::CALIPER, theme), kHandleIncrement)));
}

}  // namespace QtRocket::Gui
