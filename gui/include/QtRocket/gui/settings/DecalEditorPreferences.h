#pragma once

#include <optional>

#include <QString>

#include "QtRocket/gui/util/DecalEditor.h"

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The decal editor preference (SwingPreferences' decal editor setting, SwingPreferences.java:
/// 1036-1065): the graphics editor the decal editor (util/DecalEditor) starts without asking,
/// under OpenRocket's key at the store's root, GuiPreferenceKeys::kDecalEditorPreference
/// ("decalEditorPreference"), a text:
/// - absent: "Show Prompt", the decal editor asks ("Edit decal");
/// - GuiPreferenceKeys::kDecalEditorUseSystemDefault ("<SYSTEM>"): "Use Default Editor";
/// - any other text, the empty one too: that command line ("%%" stands for the image's file).
/// The Graphics page's "Graphics Editor" group (dialogs/GraphicsPreferencesPanel) and "Edit
/// decal"'s "Always use these settings" write it; the Appearance tab's Edit reads it.
class DecalEditorPreferences final
{
public:
    using Editor = DecalEditor::Editor;

    DecalEditorPreferences() = delete;

    /// isDecalEditorPreferenceSet(): whether an editor is stored (not "Show Prompt").
    [[nodiscard]] static bool isSet(const Preferences& preferences);
    /// isDecalEditorPreferenceSystem(): whether the stored text is "<SYSTEM>".
    [[nodiscard]] static bool isSystem(const Preferences& preferences);
    /// getDecalEditorCommandLine(): the stored text ("<SYSTEM>" too), or nullopt when none is
    /// stored.
    [[nodiscard]] static std::optional<QString> commandLine(const Preferences& preferences);

    /// clearDecalEditorPreference(): "Show Prompt" (the key removed).
    static void clear(Preferences& preferences);
    /// setDecalEditorPreference(useSystem, commandLine): "<SYSTEM>" for @p useSystem, else
    /// @p commandLine (the empty text too), else clear() for nullopt.
    static void set(Preferences& preferences, bool useSystem,
                    const std::optional<QString>& commandLine);

    /// The stored editor, or nullopt for "Show Prompt" (the decal editor's request).
    [[nodiscard]] static std::optional<Editor> editor(const Preferences& preferences);
    /// Stores @p editor: set(useSystemEditor, commandLine).
    static void setEditor(Preferences& preferences, const Editor& editor);
};

}  // namespace QtRocket::Gui
