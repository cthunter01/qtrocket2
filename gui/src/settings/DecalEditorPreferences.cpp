#include "QtRocket/gui/settings/DecalEditorPreferences.h"

#include <optional>
#include <string>

#include <QString>

#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/preferences/Preferences.h"

namespace QtRocket::Gui
{

namespace Keys = GuiPreferenceKeys;

bool DecalEditorPreferences::isSet(const Preferences& preferences)
{
    return preferences.get(Keys::kDecalEditorPreference).has_value();
}

bool DecalEditorPreferences::isSystem(const Preferences& preferences)
{
    const std::optional<std::string> stored = preferences.get(Keys::kDecalEditorPreference);
    return stored.has_value() && *stored == Keys::kDecalEditorUseSystemDefault;
}

std::optional<QString> DecalEditorPreferences::commandLine(const Preferences& preferences)
{
    const std::optional<std::string> stored = preferences.get(Keys::kDecalEditorPreference);
    if (!stored.has_value())
    {
        return std::nullopt;
    }
    return QtStrings::fromUtf8(*stored);
}

void DecalEditorPreferences::clear(Preferences& preferences)
{
    preferences.putString(Keys::kDecalEditorPreference, std::nullopt);
}

void DecalEditorPreferences::set(Preferences& preferences, bool useSystem,
                                 const std::optional<QString>& commandLine)
{
    if (useSystem)
    {
        preferences.putString(Keys::kDecalEditorPreference, Keys::kDecalEditorUseSystemDefault);
    }
    else if (commandLine.has_value())
    {
        preferences.putString(Keys::kDecalEditorPreference, QtStrings::toUtf8(*commandLine));
    }
    else
    {
        clear(preferences);
    }
}

std::optional<DecalEditorPreferences::Editor> DecalEditorPreferences::editor(
    const Preferences& preferences)
{
    if (!isSet(preferences))
    {
        return std::nullopt;
    }
    if (isSystem(preferences))
    {
        return Editor{.useSystemEditor = true, .commandLine = QString()};
    }
    return Editor{.useSystemEditor = false,
                  .commandLine     = commandLine(preferences).value_or(QString())};
}

void DecalEditorPreferences::setEditor(Preferences& preferences, const Editor& editor)
{
    set(preferences, editor.useSystemEditor, editor.commandLine);
}

}  // namespace QtRocket::Gui
