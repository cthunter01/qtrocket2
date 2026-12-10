#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "QtRocket/gui/configdialog/AppearancePanel.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "exit/SimulationsScenario.h"
#include "goldens/GoldenGuiReference.h"

class QAbstractButton;
class QColor;
class QString;
class QWidget;

namespace QtRocket::Gui
{
class CustomMaterialDialog;
class DisplaySettingsDialog;
class GuiServices;
class MainWindow;
class MaterialEditPanel;
class RocketComponentConfig;
class ScaleDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

class DesignTabPrompts;

/// The scenario of the Design tab of Milestone 5's exit (plan section 12.6 E3, the exit suite
/// DesignTabExitGolden) done in QtRocket's GUI as a user does it: the steps of
/// tests/data/goldens/gui/design-tab-edits/scenario.json (schema version 4, kGuiDesignTabScenario,
/// parseGuiScenario() of tests/core/goldens/GoldenGuiReference.h), in the running application,
/// through what a user reaches: the configuration dialog's Appearance tab and its material combo's
/// popup button, the fin editor's Point Actions, the Edit and File menus, the Preferences dialog's
/// Materials tab, the design view's View settings, and the widgets of the dialogs they open. No
/// step calls a setter of the core or an operation behind the widgets itself.
///
/// How each step of the Design tab is done (OpenRocket's tool, tools/openrocket-gui-reference, does
/// the same with OpenRocket's own dialogs; its README describes the steps, "Version 4"):
/// - appearance: in the open configuration dialog, a click on its Appearance tab, then the widget
///   whose object name is the edit's field (QtRocket's AppearancePanel names its widgets after
///   OpenRocket's fields and locals), for a widget of a side (kGuiAppearanceFields' sided ones) the
///   one of that side's section, brought into view (the section's Outside or Inside tab clicked),
///   shown and enabled; then by its value: a check box clicked when it is not in the edit's state,
///   a combo box's item chosen (a LineStyle or EdgeMode constant, "outside" or "inside" of the
///   edges' box, a decal image's name or "<none>" of the texture box: Test::chooseItem()), a colour
///   button clicked with the script's colour answer, Select file clicked with the script's file
///   (the repository's file, guiRepositoryFile()), a number field's unit chosen and the text typed
///   with Enter (ScenarioInput::typeValue(): a value the field shows already is refused), a button
///   clicked;
/// - addCustomMaterial: in the open configuration dialog, the material combo box whose object name
///   is the step's field (its tab clicked first), its popup's "Add custom material" button clicked
///   (as the tool clicks OpenRocket's without opening the popup), the custom material dialog
///   answered;
/// - scaleFin: in the open dialog of a freeform fin set, Point Actions > Scale Fin, the scale
///   dialog answered;
/// - selectSameColor: Edit > Select > Components of same color; scale: Edit > Scale..., the scale
///   dialog answered; both on the window's Design tab;
/// - materials: Edit > Preferences (a dialog that does not block), a click on its Materials tab,
///   the page's actions (a click on a material's row in its first column; New, Edit, Delete and
///   Revert all with their questions answered), then OK;
/// - viewSettings: the design view's "View settings" button, the display settings dialog answered
///   (a colour button clicked with the script's colour, a reset button clicked, Save as Default
///   with its question and message answered), then OK or Cancel;
/// - exportDecals: File > Save decal images..., the selection dialog answered (the rows whose
///   decals the answer names ticked, the others unticked, by clicks on their check boxes), the
///   save chooser's answer given the script below the export directory (exportDirectory(): a file
///   name, or "." or a directory in it), each overwrite question answered;
/// - the steps of versions 1 to 3 as SimulationsScenario does them.
/// The dialogs are answered as SimulationsScenario answers its own: once open, inside their modal
/// loops, the scale dialog (the scope's item chosen, the multiplier's unit chosen and its text
/// typed, "Scale from" and "to" typed, the two boxes clicked, then Scale or Cancel), the custom
/// material dialog (the name typed over the name field's, the type and the group chosen, the
/// density and the shear modulus typed, the box clicked, then OK or Cancel), the decal selection,
/// the questions and messages (their buttons by text), the display settings dialog; the colour
/// choosers and the file choosers are the script's (DesignTabPrompts). A dialog that does not
/// open, an answer no dialog took, and an answer whose button leaves its dialog open fail the
/// step; a step the GUI does not allow (a disabled widget, a field the dialog has not, a value a
/// field shows already) ends the run with a failure that names the step.
///
/// After every step the observer gets what the GUI shows then, in the form of OpenRocket's record
/// of version 4 (GuiStepRecord): SimulationsScenario's members (a step of the Design tab records
/// no clipboard text), the questions of the step of the Design tab (each as its dialog opened and,
/// for the dialogs with fields, as the answer left it before its button: designQuestions of
/// guiDesignStepQuestions()), and what the Design tab's steps change besides the components
/// (designTabState()).
///
/// The application is SimulationsScenario's, with the questions of DesignTabPrompts. The export
/// directory is an empty directory "exports" of the scenario's directory.
///
/// The base of DesignView3DScenario, the driver of the scenario of version 5 (the design view's 3D
/// view, Milestone 6), which does the steps of its own (perform()), adds the edits of View
/// settings' 3D controls (displayEdit()) and their state (displaySettingsState()) and adds to the
/// records what version 5 records (record()).
class DesignTabScenario : public SimulationsScenario
{
public:
    /// The application (see the class comment), started, with its preferences and the saves in
    /// @p directory, which must exist and outlive the object.
    explicit DesignTabScenario(const std::filesystem::path& directory);
    ~DesignTabScenario() override;
    DesignTabScenario(const DesignTabScenario&)            = delete;
    DesignTabScenario& operator=(const DesignTabScenario&) = delete;
    DesignTabScenario(DesignTabScenario&&)                 = delete;
    DesignTabScenario& operator=(DesignTabScenario&&)      = delete;

    /// SimulationsScenario's record of @p step with the members of version 4 (see the class
    /// comment).
    [[nodiscard]] QtRocket::Test::GuiStepRecord record(
        const QtRocket::Test::GuiScenarioStep& step) const override;

    /// Where Save decal images' save chooser saves: the directory "exports" of the scenario's
    /// directory, which the scenario makes empty.
    [[nodiscard]] const std::filesystem::path& exportDirectory() const noexcept
    {
        return m_exportDirectory;
    }

    /// What the Design tab's steps change besides the components, as the records of version 4
    /// hold it (GuiDesignTabState): the document's materials and the application's user-defined
    /// ones (MaterialStorage's bulk, surface and line databases, in that order) as
    /// Material::toStorableString() writes them, the preference nodes componentColors and
    /// componentStyle of @p services' preferences (each key and its stored text), the document's 2D
    /// display preferences and the application's 2D defaults as stored (nullopt when absent), the
    /// state of File > Save decal images... of @p window and the files below @p exports (their
    /// paths with '/', sizes and SHA-256s, sorted by path).
    [[nodiscard]] static QtRocket::Test::GuiDesignTabState designTabState(
        const MainWindow& window, const GuiServices& services,
        const std::filesystem::path& exports);

protected:
    /// The steps of the Design tab (see the class comment), after SimulationsScenario::
    /// beginStep(); the others SimulationsScenario's.
    [[nodiscard]] std::string perform(const QtRocket::Test::GuiScenarioStep& step) override;

    /// One edit of the display settings dialog @p dialog (viewSettings): the colour buttons and
    /// the reset buttons of its 2D rows, Save as Default; what went wrong (an edit of another
    /// field among them), or "". A subclass adds the edits of its 3D controls (version 5).
    [[nodiscard]] virtual std::string displayEdit(DisplaySettingsDialog&                dialog,
                                                  const QtRocket::Test::GuiDisplayEdit& edit);
    /// What the display settings dialog @p dialog shows, as the records of version 4 hold it: the
    /// colours of its 2D rows' buttons and whether their reset buttons are enabled (no 3D
    /// controls). A subclass adds its 3D controls (version 5).
    [[nodiscard]] virtual QtRocket::Test::GuiDisplaySettingsState displaySettingsState(
        const DisplaySettingsDialog& dialog) const;
    /// A click on the colour button @p button, named @p name, the script answering its colour
    /// chooser with @p answer (the chooser's question recorded by the prompts' colour observer);
    /// what went wrong, or "".
    [[nodiscard]] std::string chooseColor(QAbstractButton&                      button,
                                          const QtRocket::Test::GuiColorAnswer& answer,
                                          std::string_view                      name);

private:
    [[nodiscard]] std::string appearance(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string addCustomMaterial(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string scaleFin(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string selectSameColor();
    [[nodiscard]] std::string scale(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string materials(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string viewSettings(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string exportDecals(const QtRocket::Test::GuiScenarioStep& step);

    /// The open configuration dialog's panel; null with what went wrong in @p problem otherwise.
    [[nodiscard]] static const RocketComponentConfig* openConfiguration(std::string& problem);
    /// One edit of the Appearance tab @p panel: its widget found, brought into view, shown and
    /// enabled, then set (appearanceValue()); what went wrong, or "".
    [[nodiscard]] std::string appearanceEdit(AppearancePanel&                         panel,
                                             const QtRocket::Test::GuiAppearanceEdit& edit);
    /// @p widget, the widget of @p edit (of @p section for a widget of a side), set to the edit's
    /// value of the kind @p value (see the class comment); what went wrong, or "".
    [[nodiscard]] std::string appearanceValue(QWidget&                                 widget,
                                              QtRocket::Test::GuiAppearanceValue       value,
                                              const AppearancePanel::Section*          section,
                                              const QtRocket::Test::GuiAppearanceEdit& edit);
    /// A click on Select file @p button, the script answering its file chooser with @p answer;
    /// what went wrong, or "".
    [[nodiscard]] std::string chooseFile(QAbstractButton&                     button,
                                         const QtRocket::Test::GuiFileAnswer& answer);
    /// Does @p action (a trigger or a click), the step's queued answers taken by the dialogs it
    /// opens, then settles; what went wrong (an answer no dialog took, a question without one, a
    /// failure inside a dialog), or "".
    template <class Action>
    [[nodiscard]] std::string withAnswers(Action action);
    /// Notes @p problem, the first one counts.
    void fail(const std::string& problem);

    // The dialogs (see the class comment): each records its question as it opened, does its
    // answer's edits in order, records what they left and closes the dialog with the answer's
    // button; what goes wrong is noted (fail()) and closes the dialog, so that the operation goes
    // on. @p shown is the modal dialog that opened (NextModalDialog).

    /// The scale dialog (ScaleDialog).
    void answerScale(QWidget& shown, const QtRocket::Test::GuiScaleAnswer& answer);
    /// The edits of @p answer in the scale dialog @p dialog; what went wrong, or "".
    [[nodiscard]] static std::string scaleEdits(ScaleDialog&                          dialog,
                                                const QtRocket::Test::GuiScaleAnswer& answer);
    /// The custom material dialog (CustomMaterialDialog).
    void answerCustomMaterial(QWidget&                                       shown,
                              const QtRocket::Test::GuiCustomMaterialAnswer& answer);
    /// The edits of @p answer in the custom material dialog @p dialog; what went wrong, or "".
    [[nodiscard]] static std::string customMaterialEdits(
        CustomMaterialDialog& dialog, const QtRocket::Test::GuiCustomMaterialAnswer& answer);
    /// One action of the Materials page @p page; what went wrong, or "".
    [[nodiscard]] std::string materialsAction(MaterialEditPanel&                        page,
                                              const QtRocket::Test::GuiMaterialsAction& action);
    /// The display settings dialog (DisplaySettingsDialog).
    void answerDisplaySettings(QWidget&                                        shown,
                               const QtRocket::Test::GuiDisplaySettingsAnswer& answer);
    /// The decal selection of Save decal images (ExportDecalSelectionDialog).
    void answerDecalSelection(QWidget& shown, const QtRocket::Test::GuiExportDecalsAnswer& answer);
    /// A question or a message (an OptionDialog: Revert all, Save as Default, the overwrite
    /// question; a DetailDialog: Save as Default's message): recorded as a confirmation, its
    /// button clicked by its text (ok, cancel, yes, no, overwrite, overwriteAll).
    void answerConfirm(QWidget& shown, const QtRocket::Test::GuiConfirmAnswer& answer);
    /// Queues the answer of a question or message for the next dialog (answerConfirm()).
    void queueConfirm(std::string name, const QtRocket::Test::GuiConfirmAnswer& answer);

    /// A colour chooser was asked (DesignTabPrompts): its question recorded.
    void colorAsked(const QColor& initial, const QString& title,
                    const std::optional<QColor>& answer);
    /// A file chooser that opens was asked: its question recorded (a texture's, or Save decal
    /// images' directory) and the queued answer given to the script.
    void openFileAsked(const UserPrompts::OpenFileRequest& request);
    /// Save decal images' save chooser was asked: its question recorded and the queued answer
    /// given to the script.
    void saveFileAsked(const UserPrompts::SaveFileRequest& request);

    DesignTabPrompts*     m_designPrompts{nullptr};
    std::filesystem::path m_exportDirectory;
    /// The answer of the next texture file chooser of the step.
    std::optional<QtRocket::Test::GuiFileAnswer> m_textureFile;
    /// The answer of the next save chooser of Save decal images in the step.
    std::optional<QtRocket::Test::GuiSaveChooserAnswer> m_saveChooser;
    /// What went wrong inside a dialog of the step (the first problem).
    std::string m_problem;
    /// The file choosers and colour choosers asked without an answer in the step.
    std::size_t m_unanswered{0};
};

}  // namespace QtRocket::Gui::Test
