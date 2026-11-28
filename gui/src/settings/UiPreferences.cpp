#include "QtRocket/gui/settings/UiPreferences.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include <QByteArray>

#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

std::string_view UiPreferences::themeName(Theme theme) noexcept
{
    switch (theme)
    {
        case Theme::AUTO:
            return "AUTO";
        case Theme::LIGHT:
            return "LIGHT";
        case Theme::DARK:
            return "DARK";
    }
    return "AUTO";
}

std::optional<UiPreferences::Theme> UiPreferences::themeNamed(std::string_view name) noexcept
{
    for (const Theme theme : ThemeController::kAllThemes)
    {
        if (themeName(theme) == name)
        {
            return theme;
        }
    }
    return std::nullopt;
}

UiPreferences::Theme UiPreferences::theme(const Preferences& preferences)
{
    const std::optional<std::string> stored = preferences.get(PreferenceKeys::kUiTheme);
    if (!stored.has_value())
    {
        return Theme::AUTO;
    }
    return themeNamed(*stored).value_or(Theme::AUTO);
}

void UiPreferences::setTheme(Preferences& preferences, Theme theme)
{
    preferences.putString(PreferenceKeys::kUiTheme, themeName(theme));
}

double UiPreferences::uiScale(const Preferences& preferences)
{
    const double stored =
        preferences.getDouble(GuiPreferenceKeys::kUiScaling, GuiPreferenceKeys::kUiScalingDefault);
    if (!std::isfinite(stored))
    {
        return GuiPreferenceKeys::kUiScalingDefault;
    }
    return std::clamp(stored, GuiPreferenceKeys::kUiScalingMinimum,
                      GuiPreferenceKeys::kUiScalingMaximum);
}

void UiPreferences::setUiScale(Preferences& preferences, double scale)
{
    QTROCKET_ASSERT(std::isfinite(scale));
    preferences.putDouble(GuiPreferenceKeys::kUiScaling,
                          std::clamp(scale, GuiPreferenceKeys::kUiScalingMinimum,
                                     GuiPreferenceKeys::kUiScalingMaximum));
}

std::optional<int> UiPreferences::storedFontSize(const Preferences& preferences)
{
    const std::optional<std::string> stored = preferences.get(GuiPreferenceKeys::kUiFontSize);
    if (!stored.has_value())
    {
        return std::nullopt;
    }
    const std::optional<int> size = Strings::parseInt(*stored);
    if (!size.has_value())
    {
        return std::nullopt;
    }
    return std::clamp(*size, GuiPreferenceKeys::kUiFontSizeMinimum,
                      GuiPreferenceKeys::kUiFontSizeMaximum);
}

int UiPreferences::fontSize(const Preferences& preferences, int defaultSize)
{
    return storedFontSize(preferences).value_or(defaultSize);
}

void UiPreferences::setFontSize(Preferences& preferences, int size)
{
    preferences.putInt(GuiPreferenceKeys::kUiFontSize,
                       std::clamp(size, GuiPreferenceKeys::kUiFontSizeMinimum,
                                  GuiPreferenceKeys::kUiFontSizeMaximum));
}

int UiPreferences::appliedFontSize(int size) noexcept
{
    return std::max(GuiPreferenceKeys::kUiFontSizeScaledMinimum, size);
}

std::optional<QByteArray> UiPreferences::scaleFactorVariable(double            uiScale,
                                                             const QByteArray& current)
{
    if (uiScale == 1.0)
    {
        return std::nullopt;
    }
    // The factor the environment asks for already, which Qt multiplies with the screen's.
    double base = 1.0;
    if (!current.isEmpty())
    {
        bool         parsed = false;
        const double value  = current.toDouble(&parsed);
        if (parsed && std::isfinite(value) && value > 0.0)
        {
            base = value;
        }
    }
    return QByteArray::fromStdString(std::format("{}", base * uiScale));
}

}  // namespace QtRocket::Gui
