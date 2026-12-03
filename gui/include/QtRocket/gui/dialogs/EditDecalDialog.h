#pragma once

#include <optional>

#include <QDialog>
#include <QObject>

#include "QtRocket/gui/util/UserPrompts.h"

class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QVBoxLayout;
class QWidget;

namespace QtRocket::Gui
{

/// OpenRocket's EditDecalDialog (swing gui/dialogs/EditDecalDialog.java): "Edit decal"
/// (EditDecalDialog.title), which the decal editor asks (UserPrompts::askEditDecal(),
/// util/DecalEditor) before it edits a decal's image. Application-modal; from the top, as the
/// request says:
/// - when it asks for the editor (EditDecalRequest::askForEditor): "Select Editor"
///   (EditDecalDialog.lbl.select, "selectLbl"); the radio buttons "Use Default Editor"
///   (EditDecalDialog.lbl.system, "systemRadio", chosen) and "Command Line" (.lbl.cmdline,
///   "commandRadio"); the command's text area ("commandText", as wide as the dialog) and the
///   button "Select Graphics Editor Program" (.btn.chooser, "chooser", as wide), both enabled
///   while "Command Line" is chosen;
/// - when more than one component uses the image (EditDecalRequest::usageCount): in one row the
///   radio buttons "just this one" ("justThisOne", chosen) at the left and "all" ("all") at the
///   right, Java's English literals;
/// - when it asks for the editor: "Always use these settings" (.lbl.always, "savePref");
/// - OK ("okButton", the default button) and Cancel ("cancelButton").
/// "Select Graphics Editor Program" asks for the program (UserPrompts::askOpenFiles() of the
/// prompts given: no filter, starting in the request's editorDirectory; GraphicsEditorChooser)
/// and puts its absolute path in the text area, quoted when it has a blank, a tab or a backslash
/// (EditorCommandLine::quoted(), OpenRocket bug 103); its directory is not stored (as Java's
/// chooser stores none).
///
/// OK answers what is chosen (UserPrompts::EditDecalAnswer: "just this one", or true without the
/// choice; for a dialog that asks for the editor, "Use Default Editor", the text area's text for
/// "Command Line", and "Always use these settings"; otherwise the default editor, no command and
/// nothing to store, which the caller ignores for the stored editor).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 62, fixed: Cancel, Escape and the window's close button cancel. Java's
///   Escape and close button act as OK: setDisposableDialogOptions() replaces the Escape action
///   that clicked Cancel with one that only hides the dialog, whose isCancel() is false until
///   Cancel is clicked (EditDecalDialog.java:38, 157-158), so the editor started.
/// - "Use Default Editor" is offered on every platform (the user's decision U-M5-1); Java offers
///   it only where java.awt.Desktop supports EDIT (not on Linux), and shows only the text area and
///   the chooser otherwise.
/// - The dialog's size and place are not remembered (Java: GUIUtil.rememberWindowSize() and
///   rememberWindowPosition()); it opens over its parent.
/// - The chooser is asked over the dialog (Java: over the dialog's owner).
///
/// The dialog is not told a component: a parent destroyed while it is open takes it along, and
/// the question then answers nullopt (ask()).
class EditDecalDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The dialog of @p request, whose chooser asks @p prompts (which must outlive it); not shown
    /// yet.
    EditDecalDialog(const UserPrompts::EditDecalRequest& request, UserPrompts& prompts,
                    QWidget* parent = nullptr);
    ~EditDecalDialog() override;
    EditDecalDialog(const EditDecalDialog&)            = delete;
    EditDecalDialog& operator=(const EditDecalDialog&) = delete;
    EditDecalDialog(EditDecalDialog&&)                 = delete;
    EditDecalDialog& operator=(EditDecalDialog&&)      = delete;

    /// Asks @p request, modal, parented to @p parent (or none), the chooser through @p prompts:
    /// the answer of OK, or nullopt for Cancel, Escape, the close button and a parent destroyed
    /// while it is open (the dialog is made for the call: ModalDialog).
    [[nodiscard]] static std::optional<UserPrompts::EditDecalAnswer> ask(
        QWidget* parent, const UserPrompts::EditDecalRequest& request, UserPrompts& prompts);

    /// The answer OK gives now (see the class comment).
    [[nodiscard]] UserPrompts::EditDecalAnswer answer() const;

    /// The widgets; null for those the request does not show.
    [[nodiscard]] QLabel*         selectLabel() const noexcept { return m_selectLabel; }
    [[nodiscard]] QRadioButton*   systemRadio() const noexcept { return m_systemRadio; }
    [[nodiscard]] QRadioButton*   commandRadio() const noexcept { return m_commandRadio; }
    [[nodiscard]] QPlainTextEdit* commandText() const noexcept { return m_commandText; }
    [[nodiscard]] QPushButton*    chooserButton() const noexcept { return m_chooser; }
    [[nodiscard]] QRadioButton*   justThisOneRadio() const noexcept { return m_justThisOne; }
    [[nodiscard]] QRadioButton*   allRadio() const noexcept { return m_all; }
    [[nodiscard]] QCheckBox*      savePreferenceBox() const noexcept { return m_savePref; }
    [[nodiscard]] QPushButton&    okButton() const noexcept { return *m_ok; }
    [[nodiscard]] QPushButton&    cancelButton() const noexcept { return *m_cancel; }

    /// "Select Graphics Editor Program" (GraphicsEditorChooser.chooseEditor()).
    void chooseEditor();

private:
    void addEditorChoice(QWidget& panel, QVBoxLayout& layout);
    void addUsageChoice(QWidget& panel, QVBoxLayout& layout);
    /// The text area and the chooser enabled while "Command Line" is chosen.
    void refreshCommandEnabled();

    UserPrompts*                  m_prompts;
    UserPrompts::EditDecalRequest m_request;
    QLabel*                       m_selectLabel{nullptr};
    QRadioButton*                 m_systemRadio{nullptr};
    QRadioButton*                 m_commandRadio{nullptr};
    QPlainTextEdit*               m_commandText{nullptr};
    QPushButton*                  m_chooser{nullptr};
    QRadioButton*                 m_justThisOne{nullptr};
    QRadioButton*                 m_all{nullptr};
    QCheckBox*                    m_savePref{nullptr};
    QPushButton*                  m_ok{nullptr};
    QPushButton*                  m_cancel{nullptr};
};

}  // namespace QtRocket::Gui
