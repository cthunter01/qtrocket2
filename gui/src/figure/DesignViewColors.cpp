#include "QtRocket/gui/figure/DesignViewColors.h"

#include <optional>
#include <string>
#include <string_view>

#include <QColor>
#include <QPalette>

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
            return ThemeColors::color(ThemeColors::Key::BACKGROUND, palette);
        case Item::TEXT_2D:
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

}  // namespace QtRocket::Gui
