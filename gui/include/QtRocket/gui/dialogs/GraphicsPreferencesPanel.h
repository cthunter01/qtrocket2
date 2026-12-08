#pragma once

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/figure3d/RenderQuality.h"

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class NumberSpinBox;
class StyledLabel;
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
/// Below it, as wide as the page, the group "3D Graphics" (pref.dlg.opengl.lbl.title, the title in
/// bold, "glPrefPanel"; Milestone 6, GraphicsPreferencesPanel.java:161-312), the application's
/// settings of the 3D views (View3DPreferences' keys and defaults), in two columns ("[][grow]"),
/// from the top:
/// - the note "The effects will take place the next time you open a window." (pref.dlg.lbl.effect1,
///   two points smaller and italic, "effectNote");
/// - "Enable 3D Graphics" (pref.dlg.opengl.but.enableGL, "enableGL": PreferenceKeys::
///   kOpenglEnabled, true when unset, View3DBackend::enabledInPreferences()), which enables every
///   other control of the group but the two labels and the note (Java's BooleanModel's enable
///   components); a window reads it when it is made (RocketPanel::views3DOffered());
/// - "Level of detail:" (pref.dlg.opengl.lbl.renderQuality) and its combo box
///   ("renderQualityCombo": "Low quality", "Normal quality", "High quality", the LevelOfDetail
///   texts of RenderQuality's values in order, renderQualityText(); View3DPreferences::
///   getDefaultRenderQuality(), stored by setDefaultRenderQuality() at each choice, also of the
///   item shown: Java's combo box fires its action every time);
/// - the check boxes "Enable multisample anti-aliasing (MSAA)" ("enableMSAA", setMsaaEnabled()),
///   tr("Enable Anti-aliasing") + " (FXAA)" ("enableFXAA", setAntiAliasingEnabled()), "Enable
///   shadows" ("enableShadows", setShadowsEnabled()), "Enable ambient occlusion"
///   ("enableAmbientOcclusion", setAmbientOcclusionEnabled()), "Disable shadows and post-processing
///   during 3D interaction" ("reduceEffectsDuringInteraction",
///   setReduceEffectsDuringInteraction()) and "Enable surface roughness" ("enableRoughness",
///   setRoughnessBumpEnabled()), each the View3DPreferences getter's value, stored at each click;
/// - "3D drag sensitivity:" (pref.dlg.opengl.lbl.dragSensitivity) and its spinner
///   ("dragSensitivitySpinner", widgets/NumberSpinBox: Java's SpinnerNumberModel(sensitivity,
///   0.05, 5.0, 0.1) of the stored View3DPreferences::getDragRotationSensitivity() widened to a
///   double; shown "1" by default), whose every new value is stored as a float
///   (View3DPreferences::setDragRotationSensitivity(): (double) max(0.05f, value), 1.1 stored as
///   1.100000023841858) and told by dragSensitivityChanged(), which the preferences dialog passes
///   on to every open 3D view at once (Java's applyDragSensitivityToOpenViews(): each window's
///   View3D::setDragRotationSensitivity()).
/// MSAA and "Disable shadows and post-processing during 3D interaction" reach the open 3D views
/// live through the preferences' changed() (View3D's listener); the level of detail, FXAA, the
/// shadows, ambient occlusion and the roughness reach a view when it is made, and Enable 3D
/// Graphics a window when it is made ("The effects will take place the next time you open a
/// window.").
///
/// The drag sensitivity's spinner is the page's one field that holds a typed text until it is
/// committed (Enter, the arrows, the focus leaving it), which no BindingScope of the dialog
/// commits or releases: the preferences dialog commits it before Apply and OK (commitEdits(): a
/// button that takes no focus leaves it pending on macOS) and releases the page when its session
/// ends (release(): a late commit, the focus leaving the spinner as the dialog hides after a
/// Cancel, stores and tells nothing, as BindingScope::release() makes the other pages' fields
/// drop theirs).
///
/// Deviations from OpenRocket:
/// - "Use Default Editor" is offered on every platform (the user's decision U-M5-1); Java offers
///   it only where java.awt.Desktop supports EDIT, which is not on Linux.
/// - OpenRocket bug 124: a stored drag sensitivity above the spinner's maximum (5; a preferences
///   file edited by hand, OpenRocket's Import preferences) is shown at the maximum and stays stored
///   until the user changes it. Java's SpinnerNumberModel throws (IllegalArgumentException
///   "(minimum <= value <= maximum) is false"), so the page cannot be made and the preferences
///   dialog does not open. (One below the minimum cannot be: the getter raises it to 0.05.)
/// - The drag sensitivity's spinner is NumberSpinBox's (its deviations: Enter, PageUp and
///   PageDown, the wheel, an arrow disabled where a step would pass a bound, 0.05 or 5).
/// - Java's group is hidden in a confined snap; QtRocket is no snap.
/// The preferences dialog shows the page as its last tab, "Graphics" (util/PreferencesTab::
/// GRAPHICS, PreferencesDialog::graphicsPage()).
class GraphicsPreferencesPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The drag sensitivity's spinner model (Java: SpinnerNumberModel(value, 0.05d, 5.0d, 0.1d)).
    static constexpr double kMinimumDragSensitivity = 0.05;
    static constexpr double kMaximumDragSensitivity = 5.0;
    static constexpr double kDragSensitivityStep    = 0.1;
    /// MigLayout's unrelated gap ("gapright unrel" after the 3D group's labels).
    static constexpr int kUnrelatedGap = 12;
    /// The note's size change (StyledLabel(text, -2, Style.ITALIC)).
    static constexpr double kNoteSizeChange = -2.0;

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

    /// The text of @p quality in the level of detail's combo box (Java's getRenderQualityLabel():
    /// LevelOfDetail.LOW_QUALITY "Low quality", NORMAL_QUALITY "Normal quality", HIGH_QUALITY
    /// "High quality").
    [[nodiscard]] static QString renderQualityText(RenderQuality quality);

    /// The 3D group and its widgets (see the class comment).
    [[nodiscard]] QGroupBox&   openGlGroup() const noexcept { return *m_glGroup; }
    [[nodiscard]] StyledLabel& effectNote() const noexcept { return *m_effectNote; }
    [[nodiscard]] QCheckBox&   enableGlBox() const noexcept { return *m_enableGl; }
    [[nodiscard]] QLabel&      renderQualityLabel() const noexcept { return *m_qualityLabel; }
    [[nodiscard]] QComboBox&   renderQualityCombo() const noexcept { return *m_quality; }
    [[nodiscard]] QCheckBox&   enableMsaaBox() const noexcept { return *m_enableMsaa; }
    [[nodiscard]] QCheckBox&   enableFxaaBox() const noexcept { return *m_enableFxaa; }
    [[nodiscard]] QCheckBox&   enableShadowsBox() const noexcept { return *m_enableShadows; }
    [[nodiscard]] QCheckBox&   enableAmbientOcclusionBox() const noexcept
    {
        return *m_enableAmbientOcclusion;
    }
    [[nodiscard]] QCheckBox&     reduceEffectsBox() const noexcept { return *m_reduceEffects; }
    [[nodiscard]] QCheckBox&     enableRoughnessBox() const noexcept { return *m_enableRoughness; }
    [[nodiscard]] QLabel&        dragSensitivityLabel() const noexcept { return *m_dragLabel; }
    [[nodiscard]] NumberSpinBox& dragSensitivitySpinner() const noexcept { return *m_drag; }

    /// "Select Graphics Editor Program" (see the class comment).
    void chooseEditor();

    /// Commits the drag sensitivity's pending edit (NumberSpinBox::commitEdit()), which stores
    /// it and tells dragSensitivityChanged() as every new value does: whether a text was taken.
    /// Nothing once released.
    bool commitEdits();
    /// Ends the page's writes (see the class comment): from now on a new value of the drag
    /// sensitivity's spinner (a late commit) is neither stored nor told. The preferences dialog
    /// calls it when its session ends, before it stores or restores its snapshot.
    void release() noexcept;
    /// Whether release() ended the page's writes.
    [[nodiscard]] bool isReleased() const noexcept { return m_released; }

Q_SIGNALS:
    /// The user chose the drag sensitivity @p sensitivity (Number.floatValue() of the spinner's
    /// value), which the page has stored: the preferences dialog gives it to every open 3D view
    /// (Java's applyDragSensitivityToOpenViews()).
    void dragSensitivityChanged(float sensitivity);

private:
    /// The field and the chooser enabled while "Command Line" is chosen.
    void refreshCommandEnabled();
    /// Makes the group "3D Graphics" (m_glGroup and its widgets, not yet connected).
    void makeGlGroup();
    /// The 3D group's controls stored at each change (after the initial state: making the page
    /// stores nothing).
    void connectGlGroup();
    /// The drag sensitivity's value the spinner starts with: the stored one, at most the maximum
    /// (OpenRocket bug 124).
    [[nodiscard]] double shownDragSensitivity() const;
    /// Every control of the 3D group but the labels and the note enabled while "Enable 3D
    /// Graphics" is ticked.
    void refreshGlEnabled();

    Preferences*   m_preferences;
    UserPrompts*   m_prompts;
    QGroupBox*     m_editorGroup;
    QRadioButton*  m_showPrompt{nullptr};
    QRadioButton*  m_systemRadio{nullptr};
    QRadioButton*  m_commandRadio{nullptr};
    QLineEdit*     m_commandText{nullptr};
    QPushButton*   m_chooser{nullptr};
    QGroupBox*     m_glGroup{nullptr};
    StyledLabel*   m_effectNote{nullptr};
    QCheckBox*     m_enableGl{nullptr};
    QLabel*        m_qualityLabel{nullptr};
    QComboBox*     m_quality{nullptr};
    QCheckBox*     m_enableMsaa{nullptr};
    QCheckBox*     m_enableFxaa{nullptr};
    QCheckBox*     m_enableShadows{nullptr};
    QCheckBox*     m_enableAmbientOcclusion{nullptr};
    QCheckBox*     m_reduceEffects{nullptr};
    QCheckBox*     m_enableRoughness{nullptr};
    QLabel*        m_dragLabel{nullptr};
    NumberSpinBox* m_drag{nullptr};
    /// Whether release() ended the page's writes.
    bool m_released{false};
};

}  // namespace QtRocket::Gui
