#include "QtRocket/gui/figure/DesignViewColors.h"

#include <optional>
#include <string>
#include <string_view>

#include <QColor>
#include <QPalette>

#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

std::string_view DesignViewColors::documentKey(Item item) noexcept
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
            return DocumentPreferences::kPref2DBackgroundColor;
        case Item::TEXT_2D:
            return DocumentPreferences::kPref2DTextColor;
        case Item::BACKGROUND_3D:
            return DocumentPreferences::kPref3DBackgroundColor;
        case Item::TEXT_3D:
            return DocumentPreferences::kPref3DTextColor;
    }
    return DocumentPreferences::kPref2DBackgroundColor;
}

std::string_view DesignViewColors::applicationDefaultKey(Item item) noexcept
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
            return GuiPreferenceKeys::kDefault2dBackgroundColor;
        case Item::TEXT_2D:
            return GuiPreferenceKeys::kDefault2dTextColor;
        case Item::BACKGROUND_3D:
            return GuiPreferenceKeys::kDefault3dBackgroundColor;
        case Item::TEXT_3D:
            return GuiPreferenceKeys::kDefault3dTextColor;
    }
    return GuiPreferenceKeys::kDefault2dBackgroundColor;
}

std::optional<QColor> DesignViewColors::documentColor(const DocumentPreferences& document,
                                                      Item                       item)
{
    // docPrefs.getColor(key, null): absent, of another type or unparsed gives none.
    return ColorConversion::toQColor(document.getColor(documentKey(item)));
}

std::optional<QColor> DesignViewColors::applicationDefault(const Preferences& preferences,
                                                           Item               item)
{
    // SwingPreferences.getColor(key, null): getORColor(key, null), none when absent or unparsed
    // (an empty text, as an absent key, does not parse).
    const std::string text = preferences.getString(applicationDefaultKey(item), "");
    return ColorConversion::toQColor(Preferences::parseColor(text));
}

std::optional<QColor> DesignViewColors::customColor(const DocumentPreferences& document,
                                                    const Preferences& preferences, Item item)
{
    // document preference -> SwingPreferences default -> theme default (null)
    if (std::optional<QColor> color = documentColor(document, item); color.has_value())
    {
        return color;
    }
    return applicationDefault(preferences, item);
}

QColor DesignViewColors::themeColor(Item item, const QPalette& palette)
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
        case Item::BACKGROUND_3D:
            return ThemeColors::color(ThemeColors::Key::BACKGROUND, palette);
        case Item::TEXT_2D:
        case Item::TEXT_3D:
            return ThemeColors::color(ThemeColors::Key::TEXT, palette);
    }
    QTROCKET_UNREACHABLE();
}

QColor DesignViewColors::shownColor(const DocumentPreferences& document,
                                    const Preferences& preferences, Item item,
                                    const QPalette& palette)
{
    return customColor(document, preferences, item).value_or(themeColor(item, palette));
}

Vector4f DesignViewColors::linearColor(const QColor& color)
{
    // float srgbR = color.getRed() / 255.0f; ... float alpha = color.getAlpha() / 255.0f;
    // ColorUtils.srgbToLinear(new Vector4f(srgbR, srgbG, srgbB, alpha)).
    const float srgbR = static_cast<float>(color.red()) / 255.0F;
    const float srgbG = static_cast<float>(color.green()) / 255.0F;
    const float srgbB = static_cast<float>(color.blue()) / 255.0F;
    const float alpha = static_cast<float>(color.alpha()) / 255.0F;
    return ColorSpace::srgbToLinear(Vector4f(srgbR, srgbG, srgbB, alpha));
}

Vector4f DesignViewColors::linearBackground3D(const DocumentPreferences& document,
                                              const Preferences&         preferences,
                                              const QPalette&            palette)
{
    // OpenRocket bug 121 (its data half): the design's 3D background, else the application's
    // default, whatever the theme; the theme's background (that of @p palette, the palette after
    // a theme change) only without either. Java's applyThemeBackground() cleared with the theme's
    // background after a theme change even while RocketFigure3d had a custom colour.
    return linearColor(shownColor(document, preferences, Item::BACKGROUND_3D, palette));
}

}  // namespace QtRocket::Gui
