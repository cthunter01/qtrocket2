#pragma once

#include <QObject>
#include <QWidget>

class QGroupBox;
class QLineEdit;
class QPushButton;
class QRadioButton;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class UserPrompts;

/// The Graphics page of the preferences dialog (OpenRocket's GraphicsPreferencesPanel, swing
/// gui/dialogs/preferences/GraphicsPreferencesPanel.java:14-150): the decal editor preference
/// (settings/DecalEditorPreferences), which the Appearance tab's Edit reads (util/DecalEditor).
/// Its group "Graphics Editor" (pref.dlg.lbl.DecalEditor, the title in bold, "editorPrefPanel"),
/// as wide as the page, holds:
/// - the radio buttons "Show Prompt" (EditDecalDialog.lbl.prompt, "showPrompt": no editor is
///   stored), "Use Default Editor" (.lbl.system, "systemRadio": "<SYSTEM>" is stored) and "Command
///   Line" (.lbl.cmdline, "commandRadio": a command line is stored), the one of the stored
///   preference chosen;
/// - the command's text field ("commandText", as wide as the group), holding the stored command
///   line when "Command Line" is chosen and nothing otherwise, and the button "Select Graphics
///   Editor Program" (.btn.chooser, "chooser"), both enabled while "Command Line" is chosen.
/// Choosing "Show Prompt" removes the preference, "Use Default Editor" stores "<SYSTEM>";
/// choosing "Command Line" stores nothing by itself, but every change of the field's text stores
/// it as the command line (the empty text too). "Select Graphics Editor Program" asks for the
/// program (UserPrompts::askOpenFiles(): no filter, starting where
/// EditorCommandLine::chooserDirectory() says; GraphicsEditorChooser) and puts its absolute path
/// into the field, quoted when it has a blank, a tab or a backslash (EditorCommandLine::quoted(),
/// OpenRocket bug 103), which stores it.
/// Every choice is stored at once, as the other pages' are; the preferences dialog's Cancel puts
/// back the choice stored when the dialog opened (or at its last Apply), as for every other
/// preference (PreferencesDialog: Java's import of its snapshot does the same when the snapshot
/// holds the key; QtRocket also removes a choice stored when the snapshot held none).
///
/// Deviations from OpenRocket:
/// - "Use Default Editor" is offered on every platform (the user's decision U-M5-1); Java offers
///   it only where java.awt.Desktop supports EDIT, which is not on Linux.
/// - The group "3D Graphics" (GraphicsPreferencesPanel.java:152-271: Enable 3D Graphics, Level of
///   detail, the anti-aliasing, shadows, ambient occlusion, surface roughness and the drag
///   sensitivity) comes with Milestone 6's 3D view.
/// - Java's group is hidden in a confined snap; QtRocket is no snap.
/// The preferences dialog shows the page as its last tab, "Graphics" (util/PreferencesTab::
/// GRAPHICS, PreferencesDialog::graphicsPage()).
class GraphicsPreferencesPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The page over @p preferences, whose chooser asks @p prompts (both must outlive it).
    GraphicsPreferencesPanel(Preferences& preferences, UserPrompts& prompts, QWidget* parent);
    ~GraphicsPreferencesPanel() override;
    GraphicsPreferencesPanel(const GraphicsPreferencesPanel&)            = delete;
    GraphicsPreferencesPanel& operator=(const GraphicsPreferencesPanel&) = delete;
    GraphicsPreferencesPanel(GraphicsPreferencesPanel&&)                 = delete;
    GraphicsPreferencesPanel& operator=(GraphicsPreferencesPanel&&)      = delete;

    [[nodiscard]] QGroupBox&    editorGroup() const noexcept { return *m_editorGroup; }
    [[nodiscard]] QRadioButton& showPromptRadio() const noexcept { return *m_showPrompt; }
    [[nodiscard]] QRadioButton& systemRadio() const noexcept { return *m_systemRadio; }
    [[nodiscard]] QRadioButton& commandRadio() const noexcept { return *m_commandRadio; }
    [[nodiscard]] QLineEdit&    commandText() const noexcept { return *m_commandText; }
    [[nodiscard]] QPushButton&  chooserButton() const noexcept { return *m_chooser; }

    /// "Select Graphics Editor Program" (see the class comment).
    void chooseEditor();

private:
    /// The field and the chooser enabled while "Command Line" is chosen.
    void refreshCommandEnabled();

    Preferences*  m_preferences;
    UserPrompts*  m_prompts;
    QGroupBox*    m_editorGroup;
    QRadioButton* m_showPrompt{nullptr};
    QRadioButton* m_systemRadio{nullptr};
    QRadioButton* m_commandRadio{nullptr};
    QLineEdit*    m_commandText{nullptr};
    QPushButton*  m_chooser{nullptr};
};

}  // namespace QtRocket::Gui
