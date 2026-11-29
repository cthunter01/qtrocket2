// The decal editor preference (settings/DecalEditorPreferences, SwingPreferences' decal editor
// setting): what its setters store and its getters read, against the probe
// tools/openrocket-probes/decal-editor ("== preference").

#include "QtRocket/gui/settings/DecalEditorPreferences.h"

#include <optional>
#include <string>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/DecalEditor.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"

namespace QtRocket::Gui
{

namespace
{

using DecalEditorPreferencesTest = Gui::Test::GuiTest;
using Editor                     = DecalEditor::Editor;

/// The probe's line: "set=<bool> system=<bool> commandLine=<text or null> stored=<text or null>".
[[nodiscard]] std::string state(const Preferences& preferences)
{
    const std::optional<QString>     commandLine = DecalEditorPreferences::commandLine(preferences);
    const std::optional<std::string> stored =
        preferences.get(GuiPreferenceKeys::kDecalEditorPreference);
    return std::string("set=") + (DecalEditorPreferences::isSet(preferences) ? "true" : "false") +
           " system=" + (DecalEditorPreferences::isSystem(preferences) ? "true" : "false") +
           " commandLine=" + (commandLine.has_value() ? QtStrings::toUtf8(*commandLine) : "null") +
           " stored=" + stored.value_or("null");
}

TEST_F(DecalEditorPreferencesTest, StoresAndReadsAsSwingPreferences)
{
    // The probe's "== preference", line by line.
    InMemoryPreferences preferences;
    EXPECT_EQ(state(preferences), "set=false system=false commandLine=null stored=null");
    DecalEditorPreferences::set(preferences, true, std::nullopt);
    EXPECT_EQ(state(preferences), "set=true system=true commandLine=<SYSTEM> stored=<SYSTEM>");
    DecalEditorPreferences::set(preferences, true, QStringLiteral("gimp %%"));
    EXPECT_EQ(state(preferences), "set=true system=true commandLine=<SYSTEM> stored=<SYSTEM>");
    DecalEditorPreferences::set(preferences, false, QStringLiteral("gimp %%"));
    EXPECT_EQ(state(preferences), "set=true system=false commandLine=gimp %% stored=gimp %%");
    DecalEditorPreferences::set(preferences, false, QString());
    EXPECT_EQ(state(preferences), "set=true system=false commandLine= stored=");
    DecalEditorPreferences::set(preferences, false, QStringLiteral("<SYSTEM>"));
    EXPECT_EQ(state(preferences), "set=true system=true commandLine=<SYSTEM> stored=<SYSTEM>");
    DecalEditorPreferences::set(preferences, false, std::nullopt);
    EXPECT_EQ(state(preferences), "set=false system=false commandLine=null stored=null");
    DecalEditorPreferences::set(preferences, false, QStringLiteral("x"));
    DecalEditorPreferences::clear(preferences);
    EXPECT_EQ(state(preferences), "set=false system=false commandLine=null stored=null");
}

TEST_F(DecalEditorPreferencesTest, TheEditorIsThePreferenceOfTheDecalEditor)
{
    InMemoryPreferences preferences;
    // "Show Prompt".
    EXPECT_EQ(DecalEditorPreferences::editor(preferences), std::nullopt);
    DecalEditorPreferences::setEditor(preferences, {.useSystemEditor = true, .commandLine = {}});
    EXPECT_EQ(DecalEditorPreferences::editor(preferences),
              (Editor{.useSystemEditor = true, .commandLine = QString()}));
    EXPECT_EQ(preferences.get(GuiPreferenceKeys::kDecalEditorPreference), "<SYSTEM>");
    DecalEditorPreferences::setEditor(
        preferences, {.useSystemEditor = false, .commandLine = QStringLiteral("gimp %%")});
    EXPECT_EQ(DecalEditorPreferences::editor(preferences),
              (Editor{.useSystemEditor = false, .commandLine = QStringLiteral("gimp %%")}));
    // An empty command line is a command line too (Java's "" is no null).
    DecalEditorPreferences::setEditor(preferences, {.useSystemEditor = false, .commandLine = {}});
    EXPECT_EQ(DecalEditorPreferences::editor(preferences),
              (Editor{.useSystemEditor = false, .commandLine = QString()}));
    EXPECT_EQ(preferences.get(GuiPreferenceKeys::kDecalEditorPreference), "");
}

}  // namespace

}  // namespace QtRocket::Gui
