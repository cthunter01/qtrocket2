#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <QColor>
#include <QString>
#include <QStringList>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/util/Uuid.h"

class QObject;
class QWidget;

namespace QtRocket
{
class ComponentPreset;
class DecalImage;
class FlightConfigurationId;
class Motor;
class MotorMount;
class OpenRocketDocument;
class Preferences;
class Simulation;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;
class SimulationExecutor;

/// Every modal question the GUI asks and every message box it shows, as one interface, so that
/// no code below the main windows opens a modal dialog itself: an offscreen test would hang in
/// it. The application's implementation shows OpenRocket's dialogs, with their texts (main/,
/// WidgetUserPrompts); the tests answer from a script (tests/gui/ScriptedUserPrompts.h). The
/// caller passes the dialog's parent window (or nullptr) and does what OpenRocket does with the
/// answer: storing a "do not ask again" preference, the chosen directory as the default
/// directory, ...
///
/// The texts of the fixed questions (insert position, discard, save changes, overwrite, storage
/// options, design information, the flight configuration dialogs, the motor chooser, the parts
/// library, the database load problems) belong to the implementation; the caller gives the
/// texts of the others.
///
/// The questions of Milestone 3 (the "Motors & Configuration" tab, the motor chooser, the parts
/// library, the preferences' user files and the database load problems) are all declared here,
/// with what OpenRocket's call sites pass their dialogs and read back from them: OpenRocket's
/// dialogs edit the rocket themselves (IgnitionSelectionDialog edits the mount's configuration
/// live, DeploymentSelectionDialog and SeparationSelectionDialog store their result in OK's
/// action, RenameConfigDialog renames), where here each question gives the user's answer as a
/// value and the caller applies it as the dialog's OK action did, after its undo position. Only
/// the motor chooser is shown a component (the mount, which it reads while it is open); no
/// answer refers to one, so no component pointer outlives a question.
///
/// The questions of Milestone 4 (the Simulations tab, the simulation settings dialog, its wind
/// editor and aerodynamic lookup, the plots and the exports) are all declared here too, with what
/// OpenRocket's call sites give their dialogs and read back:
/// - askDeleteSimulations(): SimulationPanel.verifyDeleteSimulation()'s "Delete simulations",
///   asked while Preferences::getConfirmSimDeletion() is on;
/// - askDiscardChanges() with SIMULATION_CHANGES or SIMULATION_ADDITION: SimulationConfigDialog.
///   cancelSimEdit()'s "Cancel operation", asked while isShowDiscardSimulationConfirmation() is
///   on;
/// - runSimulations(): SimulationRunDialog, which runs the simulations and returns when they are
///   done or cancelled;
/// - askWindCsvImportSettings(): CSVImportSettingsDialog ("Wind Data Import Settings");
/// - askColor(): ColorChooserButton's JColorChooser dialog;
/// - askYesNo(): the wind editor's "Overwrite wind levels?" (WindProfileEditorDlg.dlg.
///   overwriteLevels.title, .msg; WARNING), before Reset levels and before an import over levels;
/// - askOpenFiles(): the wind editor's "Import wind levels" (WindProfileEditorDlg.dlg.importLevels.
///   title; FileHelper.CSV_FILTER chosen beside "All Files", in the default directory, which the
///   caller then stores; no extension forced on the chosen file: OpenRocket's forceExtension() on
///   an open dialog is bug 37) and the aerodynamic lookup's "Load from file..."
///   (AerodynamicLookupDialog.title.choose "Select CSV file", AerodynamicLookupDialog.csvFilter
///   for *.csv *.txt *.dat, in the default directory with the name of the table's file filled
///   in: OpenFileRequest::fileName, as Java's setSelectedFile() and then setCurrentDirectory());
/// - askSaveFile() and askOverwrite(): the export tab's CSV file (SimulationExportPanel.doExport():
///   a SaveFileChooser, so refuseIllegalNames; FileHelper.CSV_FILTER beside "All Files", the
///   default directory, no proposed name; the caller forces ".csv" and then asks askOverwrite()),
///   the simulation table's CSV file (SimulationPanel.exportSimulationsToCSV():
///   simpanel.pop.exportToCSV.save.dialog.title "Save as CSV file", FileHelper.CSV_FILTER only, the
///   default directory, which is not stored after, "<rocket name>.csv" proposed,
///   refuseIllegalNames, and the CSV options asked after the file: SaveFileRequest::csvOptions),
///   and the plot dialog's Export Image (plot/PlotExport, as in Milestone 3); from Milestone 7
///   also the rocket optimizer's Save path, whose CSV options have a comment option of their own
///   (CsvOptionPanel(GeneralOptimizationDialog.class, "Include header line", ...):
///   SaveFileRequest::csvBaseClassName and csvCommentOptions).
/// Every file question of Milestone 4 goes through these (the critic's G8): only
/// WidgetFileDialogTest shows Qt's own file dialog. The settings dialog, the plot dialog, the wind
/// editor and the lookup dialog are dialogs of their own, not questions (util/SimulationDialogs;
/// ModalDialog children of the settings dialog).
///
/// The messages of Milestone 4 go through showMessage() with these texts (DetailDialog without
/// details, as M3's messages):
/// - the table export without rows (SimulationPanel.exportSimulationsToCSV()): INFORMATION, the
///   line simpanel.dlg.no.simulation.table.rows ("Simulation table has no entries... Please run a
///   simulation first.", with Java's ellipsis character), and JOptionPane's own title of a
///   message dialog, "Message" (Swing's OptionPane.messageDialogTitle);
/// - a Copy whose selection cannot be read (SimulationPanel.copySimulationValues()): ERROR, title
///   and line both simpanel.msg.invalidCopySelection ("Invalid copy selection");
/// - Plot with no variable on the y axis (SimulationPlotPanel.doPlot()): ERROR, title
///   SimulationPlotPanel.error.noPlotSelected.title ("Nothing to plot"), line
///   SimulationPlotPanel.error.noPlotSelected ("Please add one or more variables to plot on the
///   Y-axis.");
/// - a 16th y-axis variable (PlotPanel's "New Y axis plot type"): ERROR, title
///   simplotpanel.OptionPane.lbl2 ("Cannot add plot"), line simplotpanel.OptionPane.lbl1 ("A
///   maximum of 15 plots is allowed.");
/// - a run that failed (SimulationRunDialog's DetailDialog): ERROR, the simulation's name as the
///   title, the lines SimuRunDlg.msg.errorOccurred ("An error occurred during the simulation:"),
///   or for a calculation of a branch SimuRunDlg.msg.branchErrorOccurred ("An error occurred
///   during simulation branch") + " \"<branch name>\"", and then the error's message; one at a
///   time, the runs' poll paused meanwhile. A run that threw goes to Guard instead (OpenRocket's
///   "An exception occurred during the simulation");
/// - an import of wind levels that failed (MultiLevelWindEditDialog.importLevels()): ERROR, title
///   WindProfileEditorDlg.msg.importLevelsError.title ("Import Wind Levels Failed"), the lines
///   WindProfileEditorDlg.msg.importLevelsError ("An issue occurred while importing wind
///   levels:") and the error's message;
/// - the CSV import settings that cannot be used (CSVImportSettingsDialog's OK, from inside that
///   dialog, through the same prompts): ERROR, title CSVImportSettingsDialog.validationError
///   ("Incorrect Data Input"), the line CSVImportSettingsDialog.emptyColumnNameError,
///   .duplicateColumnNameError or .duplicateColumnError;
/// - a lookup table that cannot be loaded (AerodynamicLookupDialog.showLookupError()): ERROR, title
///   AerodynamicLookupDialog.error.title ("Failed to load CSV"), AerodynamicLookupDialog.error.msg
///   ("Failed to load %s:%n%s": the file, a line break, the reason); and a table's file that is
///   gone (refresh): WARNING, the same title, AerodynamicLookupDialog.error.fileNotFound ("The CSV
///   file does not exist:%n%s");
/// - an export that cannot be written (the export tab's and the table's, bug 53): ERROR, title
///   error.writing.title ("Error writing file"), the lines error.writing.desc ("An error occurred
///   while writing to the file:") and the error's message, as Milestone 3's exports;
/// - the launch conditions' easter egg (SimulationConditionsPanel.addEasterEgg(), O-M4-19):
///   INFORMATION, title "42", the line "The answer to the ultimate question of life, the universe,
///   and everything." (Java's literals).
///
/// The questions of Milestone 5 (the Design tab's Appearance tab and decals, Scale, the custom
/// materials, the design view's capture and Save decal images) are all declared here too, with
/// what OpenRocket's call sites give their dialogs and read back; as before, each answer is a
/// value that the caller applies as the dialog's OK action did, and no request or answer holds a
/// component:
/// - askScale(): ScaleDialog ("Scale design"), opened by Edit > Scale, the tree's and the
///   figure's popup, the configuration dialog's kebab menu (RocketActions.ScaleAction,
///   RocketComponentConfig) and the fin point editor's Scale Fin (FreeformFinSetConfig). The
///   dialog answers the scale's parameters (ScaleChoice) and util/DesignScaling applies them to
///   the selection it kept as component ids across the modal dialog (plan 12.3): DesignScaling
///   works the request out of the design and the selection before it asks (the scopes offered,
///   the initial "Scale from", whether masses can be scaled: ScaleDialog.init()) and, after the
///   answer, scales as the Scale button's action and doScale() do (its undo, events and fixes).
///   So the dialog holds no component while its event loop runs (a component removed meanwhile
///   is not looked up), its behaviour is tested without a dialog through ScriptedUserPrompts, and
///   Scale Fin and Edit > Scale apply in one place. Java scales before the dialog hides; here it
///   hides first, which nothing shows.
/// - askCustomMaterial(): CustomMaterialDialog ("Custom material") of the material combo box's
///   "Add custom material" (MaterialModel.addCustomMaterial()) and of the Materials page's New and
///   Edit (MaterialEditPanel); its answer carries the dialog's fields, and the caller makes the
///   material of them (Databases.findMaterial(), CustomMaterialDialog.getMaterial()) at Java's
///   moment (O-M5-9: the page's Edit removes the original material first).
/// - askEditDecal(): EditDecalDialog ("Edit decal") of the Appearance tab's Edit
///   (EditDecalHelper.editDecal(), util/DecalEditor), asked unless the editor preference is set
///   and the decal is used once.
/// - askTextureCreation(): TextureCreationDialog ("Create texture") of the Appearance tab's
///   Create texture (AppearancePanel.handleCreateTexture()).
/// - askExportDecals(): ExportDecalSelectionDialog ("Select decals") of File > Save decal
///   images... (ExportDecalAction.export()), whose decals then go to askSaveFile() (one decal:
///   SaveFileChooser.configureForTargets()'s SINGLE_FILE, the decal's file name proposed in the
///   default directory, then askOverwrite()) or to askOpenFiles() with
///   OpenFileSelection::DIRECTORY (several: its DIRECTORY mode, starting in the default
///   directory, then askOverwriteAll() for each file that exists until Overwrite all).
/// - askOverwriteAll(): OverwritePrompter.defaultPrompt() ("File exists" with Overwrite,
///   Overwrite all and Cancel) of the multi-decal export.
/// - askCaptureDestination(): RocketPanel.showCaptureDesignViewDialog() ("Capture Design View":
///   Save to file or Copy to clipboard), then for a file askSaveFile() (title
///   RocketPanel.dlg.captureDesignView.title, a PNG filter, "<rocket>_<view>.png" in the default
///   directory) and askOverwrite().
/// - askOkCancel(): an OK/Cancel question with the caller's texts (JOptionPane.showConfirmDialog
///   OK_CANCEL_OPTION). The only one Milestone 5 asks is the Appearance tab's Delete texture
///   (AppearancePanel.handleDeleteTexture()): WARNING, title DecalModel.msg.deleteTitle "Delete
///   texture", text DecalModel.msg.deleteConfirm "Delete texture '<name>'?\nThis removes it from
///   all components." (MessageFormat: the decal's name for {0}, the line break as Java's "\n"),
///   the text OpenRocket means and never shows (OpenRocket bug 101: its Translator.get(base, text)
///   gives the name alone; configdialog/DecalFileActions).
///   TextureCreationDialog's OK_CANCEL panel is askTextureCreation(); the other confirmations of
///   Milestone 5 are yes/no questions (askYesNo()): the Materials page's Revert all
///   (MaterialEditPanel: WARNING, title matedtpan.title.Revertall "Revert all?", text
///   matedtpan.title.Deletealluser-defined "Delete all user-defined materials?") and View
///   settings' Save as Default (DisplaySettingsDialog: QUESTION, title
///   RocketPanel.dlg.saveAsDefault.confirm.title "Save as Default", text .confirm.message "Save
///   the current display settings as default for all new designs?").
/// The decal file that is missing during an edit or an export is askDecalFile() (Milestone 2's
/// DecalNotFoundDialog). Every file question of Milestone 5 goes through askOpenFiles() and
/// askSaveFile().
///
/// The messages of Milestone 5 go through showMessage() with these texts:
/// - Delete texture without a decal (DecalModel.msg.noSelection "Select a texture before
///   deleting.", INFORMATION) and a deletion that failed (DecalModel.msg.deleteFailed "Unable to
///   delete the selected texture.", ERROR), both titled DecalModel.msg.deleteTitle;
/// - Create texture's errors (AppearancePanel.showCreateTextureError(): ERROR, title
///   AppearanceCfg.createTexture.dialog.title "Create texture", the line
///   AppearanceCfg.createTexture.msg.invalidFilename, .generateFailed or .writeFailed);
/// - an edit of a decal that failed (AppearancePanel.editButtonAction(): ERROR, an empty title,
///   the EditDecalHelper message: EditDecalHelper.createFileException,
///   .launchSystemEditorException or .launchCustomEditorException, a line break and
///   EditDecalHelper.editPreferencesHelp);
/// - the Materials page's removal of a material in use (MaterialEditPanel.removeMaterial():
///   WARNING, matedtpan.dlg.RemoveUsedMaterial.Document.title/.msg or .Application.title/.msg,
///   rich text with the designs and components);
/// - View settings' Save as Default (DisplaySettingsDialog: INFORMATION,
///   RocketPanel.dlg.saveAsDefault.alreadyDefault.title with .message or, from the third click,
///   .funny; RocketPanel.dlg.saveAsDefault.success.title with .message);
/// - the capture that failed (RocketPanel.captureViewScreenshot(), saveDesignViewToFile(): ERROR,
///   Java's literals: title "Error", the line "Failed to capture design view image." or "Failed to
///   save image: " + the error's message);
/// - Save decal images (ExportDecalAction, ExportDecalSelectionDialog): INFORMATION with
///   JOptionPane's title "Message" and the line ExportDecalDialog.selection.required "Select at
///   least one decal to export." (a design without decals, and the selection dialog's OK with none
///   ticked, from inside that dialog through the same prompts) or
///   ExportDecalDialog.directory.required; a decal that could not be written (ERROR, an empty
///   title, ExportDecalDialog.exception "Unable to write decal to file '<file>'").
///
/// The questions of Milestone 8's exports are declared here too:
/// - askRockSimExport(): BasicFrame.saveAsRockSim()'s warning of File > Export as > RockSim (an
///   untitled JOptionPane: OK and Cancel): the format does not support all features of QtRocket,
///   with "Do not show this dialog again". Whether it is asked at all
///   (Preferences::getShowRocksimFormatWarning()) and what its box stores
///   (setShowRocksimFormatWarning()) are the caller's (main/RockSimExport), which stores the box
///   with OK only (OpenRocket bug 223);
/// - askSvgExportOptions(): SvgOptionsDialog ("SVG Export Options") of File > Export as > SVG and
///   of "Export as SVG (.svg)" in the tree's popup and the configuration dialog's menu
///   (BasicFrame.exportSvgProfilesAction()): the options of the sheet and the components to draw.
///   As before, the answer is a value that the caller applies: it stores the eight SVG
///   preferences and exports (Java's dialog stores two of them itself at OK), and the components
///   are given and given back by id, so that no component outlives the question;
/// - askMonteCarloRuns(): PrintDialog.showMissingResultsPrompt() of File > Print design info with
///   the Monte Carlo report ticked: which of the simulations chosen for it have no valid cached
///   results, how many dispersed runs their analyses take, and whether to run them now, to print
///   the report without them, or neither. The runs are the caller's (main/PrintDesignInfo, through
///   dialogs/print/MonteCarloReportRunDialog).
/// The SVG export's message goes through showMessage(): OK with no component selected
/// (SvgOptionsDialog's OK, from inside that dialog, through the same prompts): WARNING, title
/// SVGOptionPanel.noSelection.title ("No Components Selected"), the line
/// SVGOptionPanel.noSelection.message ("Please select at least one component to export.").
class UserPrompts
{
public:
    // ------------------------------------------------------------------ the answers and requests

    /// Which add button asks where to insert the new component (ComponentAddButtons.askPosition):
    /// a body component's ("compaddbuttons.lbl.insertcomp", title "compaddbuttons.Selectcomppos")
    /// or a stage's ("compaddbuttons.lbl.insertstage", "compaddbuttons.Selectstagepos").
    enum class InsertPositionQuestion
    {
        BODY_COMPONENT,
        STAGE,
    };

    /// Insert here, Add to the end, or Cancel (closing the dialog cancels too).
    enum class InsertPosition
    {
        INSERT_HERE,
        ADD_TO_END,
        CANCEL,
    };

    struct InsertPositionAnswer
    {
        InsertPosition position = InsertPosition::CANCEL;
        /// "Do not ask me again" was ticked; OpenRocket stores the position as the preference
        /// unless the answer is CANCEL.
        bool doNotAskAgain = false;
    };

    /// Whose changes Cancel would discard: the configuration dialog's, editing a component
    /// ("RocketCompCfg.CancelOperation.msg.discardChanges") or a component just added
    /// ("RocketCompCfg.CancelOperation.msg.undoAdd"), both titled
    /// "RocketCompCfg.CancelOperation.title"; the preferences dialog's
    /// ("PreferencesDialog.CancelOperation.*"); or the simulation settings dialog's
    /// (SimulationConfigDialog.createCancelOperationContent()), editing a simulation
    /// ("SimulationConfigDialog.CancelOperation.msg.discardChanges") or a simulation just added
    /// ("SimulationConfigDialog.CancelOperation.msg.undoAdd"), both titled
    /// "SimulationConfigDialog.CancelOperation.title".
    enum class DiscardQuestion
    {
        COMPONENT_CHANGES,
        COMPONENT_ADDITION,
        PREFERENCE_CHANGES,
        SIMULATION_CHANGES,
        SIMULATION_ADDITION,
    };

    struct DiscardAnswer
    {
        /// Yes: discard the changes.
        bool discard = false;
        /// "Do not ask me again" was ticked. OpenRocket turns the confirmation off as soon as the
        /// box is ticked, whatever the answer.
        bool doNotAskAgain = false;
    };

    /// The answer to "Exporting to RockSim file format does not support all features of QtRocket."
    /// (BasicFrame.saveAsRockSim(), SaveRktWarningDialog.*).
    struct RockSimExportAnswer
    {
        /// OK: export the design all the same. Cancel, Escape and the close button: false (they
        /// end the export: OpenRocket bug 222).
        bool exportDesign{false};
        /// "Do not show this dialog again" was ticked when the dialog closed, whatever closed it;
        /// the caller stores it with exportDesign only (OpenRocket bug 223).
        bool doNotAskAgain{false};

        [[nodiscard]] bool operator==(const RockSimExportAnswer&) const = default;
    };

    /// What askMonteCarloRuns() tells of the Monte Carlo analyses a printed report lacks
    /// (PrintDialog.showMissingResultsPrompt()).
    struct MonteCarloRunsRequest
    {
        /// The names of the simulations without valid cached results, in their order.
        QStringList simulations;
        /// The dispersed runs of their analyses together (the sum of their settings' run counts:
        /// without the nominal run each flies too).
        int dispersedRuns{0};

        [[nodiscard]] bool operator==(const MonteCarloRunsRequest&) const = default;
    };

    /// The answer to "No valid cached Monte Carlo results were found for: ... Would you like to run
    /// them now?" (printdlg.monteCarlo.missing).
    enum class MonteCarloRunsChoice
    {
        /// "Run analyses" (the initial option).
        RUN,
        /// "Skip missing": the report without them.
        SKIP,
        /// "Cancel", Escape or the close button: nothing is printed.
        CANCEL,
    };

    /// The answer to "Design '<name>' has not been saved. Do you want to save it?"
    /// (BasicFrame.dlg.*); closing the dialog is CANCEL.
    enum class SaveChangesAnswer
    {
        SAVE,
        DISCARD,
        CANCEL,
    };

    /// What the user chose in the internal error dialog.
    enum class InternalErrorAnswer
    {
        /// Go on working; closing the dialog answers this too.
        CONTINUE,
        /// End the application at once, without saving any design.
        QUIT,
    };

    /// The icon and kind of a message or question (JOptionPane's message types; PLAIN_MESSAGE
    /// has no counterpart).
    enum class Severity
    {
        INFORMATION,
        WARNING,
        ERROR,
        /// QUESTION_MESSAGE (Milestone 5: View settings' "Save as Default").
        QUESTION,
    };

    /// A yes/no question with the caller's texts (JOptionPane.showConfirmDialog YES_NO), such
    /// as "pref.dlg.clearCachedPreferences.*".
    struct Question
    {
        Severity severity = Severity::WARNING;
        QString  title;
        /// Plain or rich text (QMessageBox decides).
        QString text;
    };

    /// A message box with the caller's texts (JOptionPane.showMessageDialog): each line is a
    /// paragraph, as OpenRocket passes an Object[] of strings.
    struct Message
    {
        Severity    severity = Severity::INFORMATION;
        QString     title;
        QStringList lines;
    };

    /// OpenRocket's WarningDialog: the message lines above a list of warnings
    /// ("BasicFrame.WarningDialog.*" after a load or a save), each as Warning::toString().
    struct WarningsMessage
    {
        QString     title;
        QStringList lines;
        QStringList warnings;
    };

    /// OpenRocket's ErrorWarningDialog: the message lines above the list of errors and the list
    /// of warnings ("BasicFrame.ErrorWarningDialog.*" after a save whose saver reported errors),
    /// each as its toString().
    struct ErrorsAndWarningsMessage
    {
        QString     title;
        QStringList lines;
        QStringList errors;
        QStringList warnings;
    };

    /// What a file chooser lets the user pick (JFileChooser.setFileSelectionMode()).
    enum class OpenFileSelection
    {
        /// Existing files (FILES_ONLY, JFileChooser's default).
        FILES,
        /// An existing file or a directory (FILES_AND_DIRECTORIES: the preferences' user
        /// thrust curves and component presets, GeneralPreferencesPanel's Add). Qt's file
        /// dialogs pick either files or a directory, so the application asks first which of
        /// the two, with a menu "File..." / "Directory..." (the user's decision U-M3-6c), and
        /// then shows the platform's dialog for it.
        FILES_AND_DIRECTORIES,
        /// An existing directory (DIRECTORIES_ONLY: SaveFileChooser.configureForTargets()'s
        /// DIRECTORY mode, the directory of a multi-decal export): the platform's folder
        /// dialog; the answer's one file is the directory chosen. The request's name filters are
        /// not shown.
        DIRECTORY,
    };

    /// The files to open (a JFileChooser in OPEN mode).
    struct OpenFileRequest
    {
        QString title;
        /// Qt's name filters, "OpenRocket designs (*.ork *.ork.gz)", in their order in the
        /// dialog.
        QStringList           nameFilters;
        std::filesystem::path directory;
        bool                  multipleFiles = false;
        /// A text shown beside the files (the image import's "CustomFinImport.description");
        /// empty for none.
        QString description;
        /// The filter chosen when the dialog opens, one of nameFilters (JFileChooser's
        /// setFileFilter()); empty for the first.
        QString selectedNameFilter;
        /// Files, or files and directories.
        OpenFileSelection selection = OpenFileSelection::FILES;
        /// The text of the button that accepts the choice (JFileChooser.showDialog(parent,
        /// approveButtonText): "pref.dlg.Add" for the preferences' user files); empty for the
        /// platform's own ("Open").
        QString approveButtonText;
        /// The name of the file selected in directory when the dialog opens (JFileChooser.
        /// setSelectedFile(): the aerodynamic lookup's current table file); empty for none.
        // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
        QString fileName = {};
    };

    struct OpenFileAnswer
    {
        /// At least one file (with FILES_AND_DIRECTORIES: the one file or directory chosen).
        std::vector<std::filesystem::path> files;
        /// The directory the dialog was in, which OpenRocket stores as the default directory.
        std::filesystem::path directory;
    };

    /// A comment option of the CSV options a save asks (SaveFileRequest::csvCommentOptions): the
    /// text and the tool tip of its check box (Java's CsvOptionPanel includeComments, every
    /// second string the tool tip).
    struct CsvCommentOption
    {
        QString text;
        QString toolTip;

        [[nodiscard]] bool operator==(const CsvCommentOption& other) const = default;
    };

    /// The file to save to (a JFileChooser in SAVE mode). The dialog never asks itself whether
    /// to overwrite a file: the caller forces the extension first and then asks askOverwrite().
    struct SaveFileRequest
    {
        QString               title;
        QStringList           nameFilters;
        std::filesystem::path directory;
        /// The proposed name, "<design>.ork".
        QString fileName;
        /// For a design: the storage option the dialog offers with the files
        /// (StorageOptionChooser, "Simulated data to store"; WidgetUserPrompts asks it once the
        /// file is chosen), true for all simulated data; nullopt for no such option.
        std::optional<bool> saveSimulationData;
        /// OpenRocket's SaveFileChooser (Save As and most of its save dialogs, not a plain
        /// JFileChooser such as the fin points' CSV export): a name with one of the characters
        /// of SaveFileNames::illegalCharacter() is refused with the warning "Illegal filename"
        /// and asked for again (WidgetUserPrompts).
        bool refuseIllegalNames = false;
        /// For a CSV export: the CSV options the dialog asks once the file is chosen (a
        /// CsvOptionPanel, the JFileChooser accessory of the simulation table's export,
        /// SimulationPanel.setUpSimExportCSVFileChooser(), and of the optimizer's Save path,
        /// GeneralOptimizationDialog.savePath(); WidgetUserPrompts asks them in a dialog after the
        /// file, U-M4-6), starting with these values (the caller's, from the preferences);
        /// nullopt for no such options. With comment options (csvCommentOptions), commentOptions
        /// holds one tick for each and the answer the ticks chosen; without (the table export's
        /// panel), commentOptions come back as they are given.
        // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
        std::optional<CsvOptionValues> csvOptions = {};
        /// With csvOptions: the class name of the panel (Java's getSimpleName() of the class
        /// given to CsvOptionPanel, whose preferences hold its comment options:
        /// CsvOptionPreferences' kSimulationTableCsvExport, kGeneralOptimizationDialog); empty
        /// for the simulation table's export's ("SimulationTableCSVExport").
        // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
        std::string csvBaseClassName = {};
        /// With csvOptions: the comment options the panel shows, each a check box in its
        /// "Comments" group above the comment character, in order (Save path's "Include header
        /// line"); none for the simulation table's export.
        // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
        std::vector<CsvCommentOption> csvCommentOptions = {};
    };

    struct SaveFileAnswer
    {
        std::filesystem::path file;
        std::filesystem::path directory;
        /// The storage option chosen, when the request had one; the caller stores it in the
        /// document's storage options and marks them explicitly set.
        std::optional<bool> saveSimulationData;
        /// The name filter chosen in the dialog, one of the request's nameFilters (JFileChooser's
        /// getFileFilter()); empty when the dialog does not tell (the caller then takes the
        /// first). A plot's export gives a name without the suffix of a kind it writes the
        /// chosen filter's suffix (PlotExport).
        // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
        QString selectedNameFilter = {};
        /// The CSV options chosen, when the request had them (always then: the table export takes
        /// an answer without them for a bug); the caller stores them in the preferences
        /// (CsvOptionPanel.storePreferences()) and exports with them.
        // NOLINTNEXTLINE(readability-redundant-member-init): designated initializers omit it
        std::optional<CsvOptionValues> csvOptions = {};
    };

    // ---------------------------------------------- the flight configuration dialogs (M3)

    /// Which flight configurations the choice of a value dialog (ignition, deployment,
    /// separation) is for: its two radio buttons under "Which flight configurations are
    /// affected:" (IgnitionSelectionDialog.opt.*, DeploymentSelectionDialog.opt.*,
    /// SeparationSelectionDialog.opt.*). Java's dialogs tell it by isOverrideDefault().
    enum class ConfigurationScope
    {
        /// "Change all configurations using the default ... event": the default value.
        ALL_CONFIGURATIONS,
        /// "Override for the {0} flight configuration only": an override of the
        /// configuration.
        THIS_CONFIGURATION,
    };

    /// The ignition of a motor mount (IgnitionSelectionDialog, "Select Ignition
    /// Configuration"). Applied as the dialog's OK action: for ALL_CONFIGURATIONS the mount's
    /// default configuration and every configuration of the mount get the event and delay (as
    /// OpenRocket does, the overridden ones too); for THIS_CONFIGURATION the configuration's own
    /// (made from the default when the cell has none, where OpenRocket's dialog edits the
    /// default: a fixed bug).
    struct IgnitionChoice
    {
        ConfigurationScope scope = ConfigurationScope::ALL_CONFIGURATIONS;
        /// "Ignition at:".
        IgnitionEvent event = IgnitionEvent::AUTOMATIC;
        /// "plus ... seconds": the ignition delay in s (at least 0).
        double delay = 0.0;
    };

    /// MotorConfigurationPanel.selectIgnition(): the dialog over the first selected cell.
    struct IgnitionRequest
    {
        /// The configuration's name in "Override for the {0} flight configuration only"
        /// (RocketDescriptor.format(rocket, fcid): FlightConfiguration::getName(), "[B4-4]").
        QString configurationName;
        /// What the dialog starts with: the radio button (OpenRocket starts on "all" when the
        /// cell has no motor, a bug the caller fixes: on "all" when the mount's configuration
        /// has no ignition override), and the cell's ignition event and delay (the mount's
        /// default configuration's for a cell without a configuration of its own).
        IgnitionChoice initial;
    };

    /// The deployment of a recovery device (DeploymentSelectionDialog, "Select Deployment
    /// Configuration"): the event ("Deploys at:"), the altitude ("Altitude:", for ALTITUDE)
    /// and the delay ("plus ... seconds"), as DeploymentConfiguration holds them. Applied as the
    /// dialog's OK action: the device's default deployment for ALL_CONFIGURATIONS (the
    /// overrides stay), the configuration's override for THIS_CONFIGURATION.
    struct DeploymentChoice
    {
        ConfigurationScope      scope = ConfigurationScope::ALL_CONFIGURATIONS;
        DeploymentConfiguration deployment;
    };

    /// RecoveryConfigurationPanel.selectDeployment(): the dialog over the first selected cell.
    struct DeploymentRequest
    {
        /// As IgnitionRequest's.
        QString configurationName;
        /// The radio button (OpenRocket always starts on "this configuration", a bug the
        /// caller fixes: on "all" when the device has no override for the configuration) and
        /// the configuration's deployment.
        DeploymentChoice initial;
        /// The device is in the bottom stage (stage number + 1 == the rocket's stage count):
        /// "Lower stage separation" is not offered.
        bool bottomStage = false;
    };

    /// The separation of a stage (SeparationSelectionDialog, "Select Separation
    /// Configuration"): the event ("Upper stage separates at:"), the altitude (for the two
    /// altitude events) and the delay, as StageSeparationConfiguration holds them. The dialog
    /// answers a delay of 0 for NEVER (its OK action). Applied as that action: for
    /// ALL_CONFIGURATIONS every override of the stage is removed and the default set, as
    /// OpenRocket does; for THIS_CONFIGURATION the configuration's override.
    struct SeparationChoice
    {
        ConfigurationScope           scope = ConfigurationScope::ALL_CONFIGURATIONS;
        StageSeparationConfiguration separation;
    };

    /// SeparationConfigurationPanel.selectSeparation(): the dialog over the first selected
    /// cell.
    struct SeparationRequest
    {
        /// As IgnitionRequest's.
        QString configurationName;
        /// The radio button (as DeploymentRequest's) and the configuration's separation.
        SeparationChoice initial;
    };

    /// How the Rename Configuration dialog was left.
    enum class RenameAction
    {
        /// OK: the configuration gets the text field's text as its name (an empty one is the
        /// default name, FlightConfiguration.setName()).
        RENAME,
        /// "Reset to default": the configuration gets the default name (setName(null)).
        RESET,
        /// Cancel, Escape or the window's close button: nothing changes.
        CANCEL,
    };

    /// FlightConfigurationPanel.renameConfigurationAction(): RenameConfigDialog over the first
    /// selected configuration.
    struct RenameConfigurationRequest
    {
        /// The text field's start: the configuration's raw name (getNameRaw(), "[{motors}]").
        QString name;
        /// "Save as default", which leaves the dialog open: called with the dialog (the parent
        /// of what the caller shows) and the text field's text each time the button is clicked.
        /// OpenRocket then shows "This change will only affect new flight configurations."
        /// (RenameConfigDialog.dlg.saveDefault.*, through showMessage()) and stores the text as
        /// the default configuration name; the caller first gives every configuration of the
        /// open designs that has no name of its own the old default as its name, as Java's
        /// configurations already have it. Never empty in the application.
        std::function<void(QWidget* dialog, const QString& name)> saveAsDefault;
    };

    struct RenameConfigurationAnswer
    {
        RenameAction action = RenameAction::CANCEL;
        /// The text field's text, for RENAME.
        QString name;
    };

    // ---------------------------------------------------------- the motor chooser (M3)

    /// The motor chosen in MotorChooserDialog ("Select a rocket motor") with OK: what
    /// MotorConfigurationPanel.selectMotor() writes into every selected cell that differs.
    struct MotorChoice
    {
        /// Never null (getSelectedMotor() is null without OK, and then nothing changes).
        std::shared_ptr<const Motor> motor;
        /// The ejection charge delay in s (Motor::kPluggedDelay for "Plugged").
        double delay = 0.0;
        /// The nozzle exit diameter in m, 0 when unknown (at most the motor's diameter).
        double nozzleExitDiameter = 0.0;
    };

    // ------------------------------------------------------------ the parts library (M3)

    /// RocketComponentConfig.selectPreset(): ComponentPresetChooserDialog ("Choose component
    /// preset") for a component, described by what the dialog reads of it.
    struct PresetRequest
    {
        /// The component's kind: its preset type is presetTypeOf(componentKind) (BODY_TUBE also
        /// for an inner tube and a tube fin set), and its English name (displayName(): "Body
        /// Tube", never a translated text) names the preferences of the "Always open this
        /// dialog when creating a new %1" box ("<name>AlwaysOpenPreset") and of the table's
        /// columns ("CmpPrst.<name>..."), as OpenRocket's getComponentName() does.
        ComponentKind componentKind = ComponentKind::BODY_TUBE;
        /// "Match fore diameter" (a symmetric component with a previous symmetric component and
        /// a type with a fore diameter column): that component's aft diameter in m; nullopt
        /// without the box.
        std::optional<double> foreDiameter;
        /// "Match aft diameter" (with a next symmetric component): its fore diameter in m;
        /// nullopt without the box. For a flipped nose cone OpenRocket names this box "Match
        /// fore diameter" (flippedNoseCone) and compares with the previous component's fore
        /// radius; the caller gives the neighbour's matching diameter (a fixed OpenRocket bug).
        std::optional<double> aftDiameter;
        /// The component is a flipped nose cone: the aft-diameter box has the fore-diameter
        /// box's text and tooltip (ComponentPresetChooserDialog.checkbox.filterForeDiameter*),
        /// as in OpenRocket.
        bool flippedNoseCone = false;
    };

    /// How the parts library was left.
    enum class PresetOutcome
    {
        /// A preset to apply: Close with a row selected, or a double click on a row (not on its
        /// favourite box). The caller applies it as PresetModel.setSelectedItem() does (an undo
        /// position "Use Preset <component name>", then loadPreset()).
        CHOSEN,
        /// Close with no row selected: the table's columns are stored, nothing is applied.
        NONE,
        /// Escape or the window's close button: nothing is stored or applied.
        CLOSED,
    };

    struct PresetAnswer
    {
        PresetOutcome outcome = PresetOutcome::CLOSED;
        /// The preset, for CHOSEN; null otherwise.
        std::shared_ptr<const ComponentPreset> preset;
    };

    // ------------------------------------------------ the database load problems (M3)

    /// The database a file was to be loaded into.
    enum class DatabaseKind
    {
        /// The user's thrust-curve files (MotorDatabaseLoader, "MotorDbLoaderDlg.*").
        THRUST_CURVES,
        /// The user's component preset files (ComponentPresetDatabaseLoader,
        /// "ComponentDbLoaderDlg.*").
        COMPONENT_PRESETS,
    };

    /// A file that could not be loaded at start: it is left out of its database.
    struct DatabaseProblem
    {
        DatabaseKind          database = DatabaseKind::THRUST_CURVES;
        std::filesystem::path file;
        /// What went wrong (the loader's Error message).
        QString message;
    };

    // ------------------------------------------------------------------ the simulations (M4)

    /// The answer to "Delete simulations" (SimulationPanel.verifyDeleteSimulation()).
    struct DeleteSimulationsAnswer
    {
        /// OK: delete them (Cancel, Escape and the close button do not).
        bool confirmed = false;
        /// "Do not ask me again" was ticked. OpenRocket then turns the confirmation off
        /// (setConfirmSimDeletion(false)) whatever the answer.
        bool doNotAskAgain = false;

        [[nodiscard]] bool operator==(const DeleteSimulationsAnswer& other) const = default;
    };

    /// The simulations the run dialog runs (SimulationRunDialog(window, document,
    /// simulations...)): the document's own; the dialog's batch (util/SimulationBatch) draws
    /// their seeds (randomizeSeedIfNotFixed()), cancels the window's background estimate of them
    /// (cancelBackgroundRuns), prepares a run of each (a duplicate), submits them to the
    /// executor, shows their progress, hands each result back to its simulation as the run ends
    /// (while the simulation is still in the document), shows each failure, and tells the
    /// document once when the batch is done.
    struct RunSimulationsRequest
    {
        /// The design window the runs belong to: the executor's jobs carry it, and the window
        /// abandons them as it is destroyed (SimulationExecutor::abandonAll()); the batch
        /// abandons its own as it goes, so its callbacks may capture what the window owns. Only
        /// compared.
        const QObject* window = nullptr;
        /// The document of the simulations; never null in the application.
        OpenRocketDocument* document = nullptr;
        /// The simulations to run, in their order, at least one (Java throws for none): the
        /// document's, shared so that a simulation removed during the run is still there to be
        /// asked (and then not given the run).
        std::vector<std::shared_ptr<Simulation>> simulations;
        /// What runs them (GuiServices::simulationExecutor()); never null in the application.
        SimulationExecutor* executor = nullptr;
        /// What cancels the window's background estimate (the design view's flight estimate,
        /// figure/BackgroundSimulation) of the simulations the batch runs, called by the batch on
        /// the GUI thread once, after their seeds are drawn and before their runs are prepared,
        /// with the request's simulations (the critic's G4, O-M4-16: a background run and a run
        /// of the batch of the same simulation would both be adopted, the later one winning). May
        /// be empty: nothing is cancelled then. The window that asks for the run fills it: the
        /// Simulations tab (SimulationPanel::BackgroundRuns::cancel, for its Run, the status
        /// click, the auto-run and Plot / Export) and the settings dialog's OK (its
        /// EditRequest::cancelBackgroundRuns, the tab's), both MainWindow::cancelBackgroundRuns():
        /// rocketPanel.backgroundSimulation().cancelFor(simulations).
        std::function<void(std::span<const std::shared_ptr<Simulation>> simulations)>
            cancelBackgroundRuns;
    };

    /// How the run dialog ended.
    struct RunSimulationsAnswer
    {
        /// The batch was cancelled (Cancel, Escape or the dialog's close button: Java's
        /// cancelSimulations()), or the dialog went with its parent: the runs that had not ended
        /// keep their old results and status (OpenRocket bug 40: Java records the partial flight
        /// as up to date), the queued ones never start.
        bool cancelled = true;
        /// SimulationRunDialog.isAllSimulationsSuccessful(): every run ended without an error or
        /// an exception, and the batch was not cancelled (SimulationBatch::isAllSuccessful()).
        bool allSuccessful = false;

        [[nodiscard]] bool operator==(const RunSimulationsAnswer& other) const = default;
    };

    /// One column of a wind CSV file, as CSVImportSettingsDialog shows it in a row (Altitude,
    /// Speed, Direction, "Standard Deviation (optional)") and Preferences stores it
    /// (getMultiLevelWindCsvImport...Column(), ...ColumnIndex(), ...Unit()).
    struct WindCsvColumn
    {
        /// "Column Name", trimmed (the file has a header row); empty for no standard deviation.
        QString name;
        /// "Column Index", from 0 (the file has no header row).
        int index = 0;
        /// "Unit": the unit the file's values are in, a unit of the column's process-wide group
        /// (DISTANCE for the altitude, WINDSPEED for the speed and the standard deviation, ANGLE
        /// for the direction); never null in an answer.
        const Unit* unit = nullptr;

        [[nodiscard]] bool operator==(const WindCsvColumn& other) const = default;
    };

    /// The settings of CSVImportSettingsDialog ("Wind Data Import Settings"): how the wind
    /// editor's "Import levels" reads a CSV file. The question starts with the stored ones
    /// (Preferences' MultiLevelWindCsvImport... and, for the separator, ExportFieldSeparator:
    /// FieldSeparatorComboBox.loadFromExportPreferences()); the caller stores the chosen ones
    /// (MultiLevelWindEditDialog.importLevels(), then asks for the file) and imports with them
    /// (MultiLevelPinkNoiseWindModel::importLevelsFromCsv(): a column is read by its name with a
    /// header row, by its index without).
    struct WindCsvImportSettings
    {
        /// "CSV file has a header row".
        bool          hasHeader = true;
        WindCsvColumn altitude;
        WindCsvColumn speed;
        WindCsvColumn direction;
        WindCsvColumn standardDeviation;
        /// "Field Separator": the separator string the fields are split at ("," ";" " " "\t"
        /// or what the user typed), never the combo box's text "SPACE" or "TAB" (which Java's
        /// dialog gives and stores as the export separator: OpenRocket bug 34).
        QString separator;

        [[nodiscard]] bool operator==(const WindCsvImportSettings& other) const = default;
    };

    // ------------------------------------------------------------------ the Design tab (M5)

    /// What the scale dialog scales: the items of its "Scale:" combo box (ScaleDialog's
    /// SCALE_ROCKET, SCALE_SUBSELECTION, SCALE_SELECTION), in Java's order.
    enum class ScaleScope
    {
        /// "Entire rocket" (ScaleDialog.lbl.scaleRocket): the rocket and all its components.
        ROCKET,
        /// "Selection and all subcomponents" (ScaleDialog.lbl.scaleSubselection).
        SUBSELECTION,
        /// "Only selected component(s)" (ScaleDialog.lbl.scaleSelection).
        SELECTION,
    };

    /// What the scale dialog ("Scale design") shows when it opens, as util/DesignScaling works it
    /// out of the design and the selection (ScaleDialog.init()).
    struct ScaleRequest
    {
        /// The items of "Scale:", in ScaleScope's order, at least one: ROCKET unless only the
        /// selection may be scaled (Scale Fin's onlySelection), SUBSELECTION when a selected
        /// component has children, SELECTION when the selection is not empty.
        std::vector<ScaleScope> scopes;
        /// The item chosen when it opens, one of scopes (Java: the second item when there are
        /// several, the selection is not empty and holds neither the rocket nor an axial stage
        /// that is no parallel stage; else the first). "Scale component offsets" starts ticked
        /// unless it is SELECTION, and follows the item chosen.
        ScaleScope initialScope = ScaleScope::ROCKET;
        /// "Scale from" and "to" when it opens, in m (above 0).
        double initialSize = 0.0;
        /// Whether "Update explicit mass values" is enabled (a component of the rocket is a mass
        /// component or has its mass overridden); it starts ticked either way.
        bool scaleMassEnabled = false;

        [[nodiscard]] bool operator==(const ScaleRequest& other) const = default;
    };

    /// The scale chosen with the dialog's Scale button.
    struct ScaleChoice
    {
        /// ScaleDialog.SCALE_MIN, SCALE_MAX: the range of "Scaling to apply:".
        static constexpr double kMinimumMultiplier = 0.01;
        static constexpr double kMaximumMultiplier = 100.0;

        /// The item of "Scale:", one of the request's scopes.
        ScaleScope scope = ScaleScope::SELECTION;
        /// "Scaling to apply:" as a factor (1 for 100 %), kMinimumMultiplier to
        /// kMaximumMultiplier; "Scale from ... to ..." sets it too.
        double multiplier = 1.0;
        /// "Update explicit mass values" is ticked (Java reads it also while it is disabled).
        bool scaleMass = true;
        /// "Scale component offsets" is ticked.
        bool scaleOffsets = true;

        [[nodiscard]] bool operator==(const ScaleChoice& other) const = default;
    };

    /// CustomMaterialDialog ("Custom material") as its caller makes it (its constructors'
    /// arguments).
    struct CustomMaterialRequest
    {
        /// The bold line at the top, followed by ':' (Java's title: MaterialModel.title.Defcustmat
        /// "Define custom material", matedtpan.title.Addcustmaterial "Add a custom material",
        /// matedtpan.title.Editmaterial "Edit material"); empty for none.
        QString title;
        /// The note under it (Java's note, a StyledLabel one point smaller:
        /// matedtpan.title2.Editmaterial "The built-in materials cannot be modified."); empty for
        /// none.
        QString note;
        /// The material the dialog starts from (Java's material): its type is shown, not chosen,
        /// and its name, density (in its type's unit group), shear modulus and group are the
        /// fields' start. nullopt (the Materials page's New): a "Material type:" combo box of
        /// Bulk, Surface and Line (Java removes Custom), Bulk chosen, the density and shear
        /// modulus 0 and the group Custom.
        std::optional<Material> material;
        /// Java's onlyCopyTypeFromMaterial (the combo box's "Add custom material"): only the
        /// material's type is taken; the name is empty, the density and shear modulus 0 and the
        /// group Custom.
        bool copyTypeOnly = false;
        /// "Add material to application database", ticked or not when it opens (Java's
        /// saveOption and addToApplicationDatabase); nullopt for no such box (no caller of Java
        /// leaves it out).
        std::optional<bool> addToDatabase;

        [[nodiscard]] bool operator==(const CustomMaterialRequest& other) const = default;
    };

    /// The fields of CustomMaterialDialog when OK closed it: the caller makes the material of
    /// them (Databases.findMaterial(type, name, density, shear modulus, group), as
    /// CustomMaterialDialog.getMaterial() does) and adds it to the application's or the design's
    /// materials as addToDatabase says (O-M5-9).
    struct CustomMaterialAnswer
    {
        /// The material's type (the request material's, else the type chosen: never CUSTOM).
        Material::Type type = Material::Type::BULK;
        /// "Material name:", trimmed (getMaterial()); never empty, as OK is disabled while it is
        /// (OpenRocket bug 78).
        QString name;
        /// "Material density:" in SI units of the type's unit group (kg/m^3, kg/m^2, kg/m); 0 or
        /// more.
        double density = 0.0;
        /// "In-Plane Shear Modulus (G):" in Pa; 0 or more (OpenRocket bug 79: Java's least value
        /// is 1 Pa).
        double inPlaneShearModulus = 0.0;
        /// "Material group:".
        MaterialGroup group = MaterialGroup::CUSTOM;
        /// "Add material to application database" is ticked (false without the box).
        bool addToDatabase = false;

        [[nodiscard]] bool operator==(const CustomMaterialAnswer& other) const = default;
    };

    /// EditDecalDialog ("Edit decal") as EditDecalHelper.editDecal() makes it.
    struct EditDecalRequest
    {
        /// The dialog asks for the editor (Java's promptForEditor: the decal editor preference,
        /// GuiPreferenceKeys::kDecalEditorPreference, is unset): "Select Editor" with "Use
        /// Default Editor" (chosen) and "Command Line" with its field and "Select Graphics Editor
        /// Program", and "Always use these settings".
        bool askForEditor = true;
        /// How many components use the decal (OpenRocketDocument::countDecalUsage()): with more
        /// than one the dialog offers "just this one" (chosen) and "all" (Java's literals).
        std::size_t usageCount = 1;
        /// Where "Select Graphics Editor Program" starts (GraphicsEditorChooser.
        /// determineInitialDirectory(): the default directory, else the platform's applications
        /// directory, else the user's home); empty for the dialog's own choice.
        std::filesystem::path editorDirectory;

        [[nodiscard]] bool operator==(const EditDecalRequest& other) const = default;
    };

    /// EditDecalDialog closed with OK.
    struct EditDecalAnswer
    {
        /// "just this one" (also when the dialog does not offer the choice): the caller gives the
        /// component a copy of the decal of its own (makeUniqueDecal) and edits that; false for
        /// "all".
        bool editOne = true;
        /// For a dialog that asks for the editor: "Use Default Editor" (the image opens with the
        /// desktop's program for it); false for "Command Line". Ignored otherwise (the caller
        /// takes the preference's editor).
        bool useSystemEditor = true;
        /// For "Command Line": the command, in which "%%" stands for the image's file.
        QString commandLine;
        /// "Always use these settings": the caller stores the editor as the preference
        /// (SwingPreferences.setDecalEditorPreference()).
        bool rememberEditor = false;

        [[nodiscard]] bool operator==(const EditDecalAnswer& other) const = default;
    };

    /// The fields of TextureCreationDialog ("Create texture").
    struct TextureCreationSettings
    {
        /// "Resolution (DPI):", 10 to 2000 in steps of 10.
        double dpi = 0.0;
        /// "File name:" as it was typed: the caller makes its slug
        /// (TextureCreationDialog.slugifyFileName()) and refuses an empty one
        /// (AppearanceCfg.createTexture.msg.invalidFilename).
        QString fileName;
        /// "Reset texture transforms".
        bool resetTransforms = false;
        /// For a fin set only (TextureCreationRequest::finSet): "Draw component outline",
        /// "Outline width (px):" (0 to 50) and "Outline color"; for another component the
        /// dialog answers false, 0 and the colour it was given.
        bool   drawOutline  = false;
        int    outlineWidth = 0;
        QColor outlineColor;

        [[nodiscard]] bool operator==(const TextureCreationSettings& other) const = default;
    };

    /// TextureCreationDialog as AppearancePanel.promptForTextureParameters() makes it.
    struct TextureCreationRequest
    {
        /// What the fields start with: the stored texture preferences
        /// (Preferences::getTextureGenerationDpi(), ...) and the slug of the component's name
        /// (TextureCreationDialog.defaultFileName()). The caller stores the answer's values as
        /// the dialog's OK did (the outline ones only for a fin set).
        TextureCreationSettings initial;
        /// The component is a fin set: the dialog has the outline fields.
        bool finSet = false;

        [[nodiscard]] bool operator==(const TextureCreationRequest& other) const = default;
    };

    /// ExportDecalSelectionDialog ("Select decals") of Save decal images.
    struct ExportDecalsRequest
    {
        /// The design's decals, in their order (OpenRocketDocument::getDecalList()), at least
        /// one: each is listed by the last part of its name, ticked, with its preview beside the
        /// list (read from the image, DecalImage::getBytes()).
        std::vector<std::shared_ptr<DecalImage>> decals;
    };

    /// SvgOptionsDialog ("SVG Export Options") as BasicFrame.exportSvgProfilesAction() makes it. It
    /// has no default constructor (SvgExportOptions has none): every field is given.
    struct SvgExportOptionsRequest
    {
        /// The design whose tree the dialog shows (Java: the document given to the dialog); never
        /// null, and it outlives the question.
        OpenRocketDocument* document;
        /// The preferences the tree's tool tips are made with; never null, and they outlive the
        /// question. The dialog stores nothing in them.
        const Preferences* preferences;
        /// The components offered, in tree order (SvgRocketPartsExporter::
        /// collectExportableComponents(); Java's dialog collects them itself): the tree's other
        /// rows are shown disabled.
        std::vector<Uuid> offered;
        /// The components selected when the dialog opens, in order; those not offered are left
        /// out (SvgOptionsDialog.java:57-65).
        std::vector<Uuid> initialSelection;
        /// What the fields show first: the eight SVG preferences (Java: the panel's constructor
        /// and SvgOptionsDialog.setFromPreferences()).
        SvgExportOptions options;

        [[nodiscard]] bool operator==(const SvgExportOptionsRequest& other) const = default;
    };

    /// SvgOptionsDialog closed with OK.
    struct SvgExportChoice
    {
        /// The fields' values (SvgOptionsDialog.getExportOptions()).
        SvgExportOptions options;
        /// The components selected in the tree, in the order they were selected (Java:
        /// getSelectedComponents() over getSelectionPaths()); never empty, as OK refuses none.
        std::vector<Uuid> componentIds;

        [[nodiscard]] bool operator==(const SvgExportChoice& other) const = default;
    };

    /// OverwritePrompter's question about one file of a multi-decal export ("File exists":
    /// "File '<name>' exists.  Do you want to overwrite it?").
    enum class OverwriteChoice
    {
        /// "Overwrite" (the initial option): this file.
        OVERWRITE,
        /// "Overwrite all": this file and every later one of the export without asking.
        OVERWRITE_ALL,
        /// "Cancel", Escape or the close button: the export stops.
        CANCEL,
    };

    /// Where the capture of the design view goes (RocketPanel.showCaptureDesignViewDialog()).
    enum class CaptureDestination
    {
        /// "Save to file" (RocketPanel.btn.saveToFile).
        SAVE_TO_FILE,
        /// "Copy to clipboard" (RocketPanel.btn.copyToClipboard).
        COPY_TO_CLIPBOARD,
    };

    // ------------------------------------------------------------------ the questions

    UserPrompts()                              = default;
    virtual ~UserPrompts()                     = default;
    UserPrompts(const UserPrompts&)            = delete;
    UserPrompts& operator=(const UserPrompts&) = delete;
    UserPrompts(UserPrompts&&)                 = delete;
    UserPrompts& operator=(UserPrompts&&)      = delete;

    /// Where the new component goes (ComponentAddButtons.askPosition), with "Do not ask me
    /// again" and "You can change the default operation in the preferences.".
    [[nodiscard]] virtual InsertPositionAnswer askInsertPosition(
        QWidget* parent, InsertPositionQuestion question) = 0;

    /// Whether Cancel discards the changes (RocketComponentConfig, PreferencesDialog), with
    /// "Do not ask me again".
    [[nodiscard]] virtual DiscardAnswer askDiscardChanges(QWidget*        parent,
                                                          DiscardQuestion question) = 0;

    /// Whether to save the design named @p designName before its window closes
    /// (BasicFrame.closeAction).
    [[nodiscard]] virtual SaveChangesAnswer askSaveChanges(QWidget*       parent,
                                                           const QString& designName) = 0;

    /// Whether to overwrite the existing file named @p fileName (FileHelper.confirmWrite,
    /// "error.fileExists.*"). True for yes.
    [[nodiscard]] virtual bool askOverwrite(QWidget* parent, const QString& fileName) = 0;

    /// The storage options before a save whose options are not set explicitly
    /// (StorageOptionChooser.verifyStorageOptions): true for all simulated data, false for the
    /// summary only, nullopt when cancelled. @p saveSimulationData is the current option.
    [[nodiscard]] virtual std::optional<bool> askStorageOptions(QWidget* parent,
                                                                bool     saveSimulationData) = 0;

    /// A yes/no question; true for yes.
    [[nodiscard]] virtual bool askYesNo(QWidget* parent, const Question& question) = 0;

    /// A decal's source file that is missing (DecalNotFoundDialog): asks whether to look for
    /// it, with @p message (the Error's text, rich text), and if so the file, starting in
    /// @p directory. nullopt when the user does not look for it or cancels the file dialog.
    [[nodiscard]] virtual std::optional<OpenFileAnswer> askDecalFile(
        QWidget* parent, const QString& message, const std::filesystem::path& directory) = 0;

    /// The files to open; nullopt when cancelled.
    [[nodiscard]] virtual std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* parent, const OpenFileRequest& request) = 0;

    /// The file to save to; nullopt when cancelled.
    [[nodiscard]] virtual std::optional<SaveFileAnswer> askSaveFile(
        QWidget* parent, const SaveFileRequest& request) = 0;

    /// The "Save Design Info" dialog before a Save As (BasicFrame.showSaveRocketInfoDialog):
    /// the rocket's name, designer, design type, kit name, revision and comment of @p document,
    /// edited in place, with "Don't show this dialog again"; @p services are the application's
    /// (the preferences the dialog stores, the materials and the questions it asks). The Save As
    /// goes on however the dialog closes (OpenRocket's, the user's decision R3-3).
    virtual void editDesignInformation(QWidget* parent, const GuiServices& services,
                                       OpenRocketDocument& document) = 0;

    /// The ignition of a motor mount in a flight configuration (IgnitionSelectionDialog): the
    /// scope, event and delay chosen with OK (also Escape, as OpenRocket's Escape clicks OK), or
    /// nullopt for Cancel and the window's close button (which change nothing, where
    /// OpenRocket's Cancel marks the ignition overridden: a fixed bug).
    [[nodiscard]] virtual std::optional<IgnitionChoice> askIgnition(
        QWidget* parent, const IgnitionRequest& request) = 0;

    /// The deployment of a recovery device in a flight configuration
    /// (DeploymentSelectionDialog): the choice with OK (also Escape), or nullopt for Cancel and
    /// the close button.
    [[nodiscard]] virtual std::optional<DeploymentChoice> askDeployment(
        QWidget* parent, const DeploymentRequest& request) = 0;

    /// The separation of a stage in a flight configuration (SeparationSelectionDialog): the
    /// choice with OK (also Escape), or nullopt for Cancel and the close button (which change
    /// nothing, where OpenRocket's keep the edits of an existing override: a fixed bug).
    [[nodiscard]] virtual std::optional<SeparationChoice> askSeparation(
        QWidget* parent, const SeparationRequest& request) = 0;

    /// The new name of a flight configuration (RenameConfigDialog, "Rename Configuration"),
    /// with "Save as default" through the request's callback; Escape and the close button
    /// cancel.
    [[nodiscard]] virtual RenameConfigurationAnswer askRenameConfiguration(
        QWidget* parent, const RenameConfigurationRequest& request) = 0;

    /// A motor for @p mount in the flight configuration @p configurationId (MotorChooserDialog
    /// after setMotorMountAndConfig(fcid, mount); open()): the motor, delay and nozzle exit
    /// diameter chosen with OK, or nullopt for OK without a motor selected, Cancel, Escape and
    /// the close button (which cancels, also after an earlier OK: a fixed OpenRocket bug). The
    /// chooser lists the motors of @p services (motors()), reads the mount while it is open (its
    /// configuration's motor, delay and nozzle, its size, the motors it uses) and stores its own
    /// preferences (the filters, the preferred thrust curve of a set); it changes no component.
    /// OpenRocket keeps one chooser per window, whose search and filters survive between
    /// questions; so does the application (one per top-level window of @p parent).
    [[nodiscard]] virtual std::optional<MotorChoice> chooseMotor(
        QWidget* parent, const GuiServices& services, const MotorMount& mount,
        const FlightConfigurationId& configurationId) = 0;

    /// A preset for the component @p request describes (the parts library,
    /// ComponentPresetChooserDialog): it lists the presets of @p services (presets()) of the
    /// component's type and stores its own preferences (the favourites ticked in it, the match
    /// boxes, "Always open this dialog...", the table's columns on Close). The caller re-reads
    /// the favourites afterwards (its preset combo box) and applies a CHOSEN preset.
    [[nodiscard]] virtual PresetAnswer choosePreset(QWidget* parent, const GuiServices& services,
                                                    const PresetRequest& request) = 0;

    /// Whether to delete the @p count selected simulations (SimulationPanel.
    /// verifyDeleteSimulation(): "Delete simulations", "Delete the selected simulations?", "Do
    /// not ask me again" and, smaller, "You can change the default operation in the
    /// preferences.", with OK and Cancel). The caller asks only while the confirmation is on
    /// (Preferences::getConfirmSimDeletion()) and turns it off when the box was ticked.
    [[nodiscard]] virtual DeleteSimulationsAnswer askDeleteSimulations(QWidget*    parent,
                                                                       std::size_t count) = 0;

    /// Runs the simulations of @p request (SimulationRunDialog, "Running simulations...", modal
    /// to the application, with its progress and Cancel) and returns when they are all done or
    /// the batch was cancelled.
    [[nodiscard]] virtual RunSimulationsAnswer runSimulations(
        QWidget* parent, const RunSimulationsRequest& request) = 0;

    /// The settings of a wind CSV import (CSVImportSettingsDialog), starting with @p initial:
    /// those chosen with OK, or nullopt for Cancel, Escape and the close button.
    [[nodiscard]] virtual std::optional<WindCsvImportSettings> askWindCsvImportSettings(
        QWidget* parent, const WindCsvImportSettings& initial) = 0;

    /// A colour (ColorChooserButton's colour dialog, JColorChooser.createDialog(), titled
    /// @p title: OpenRocket's literal "Select color"), starting with @p initial: the colour chosen
    /// with OK, or nullopt for Cancel and the close button (Java's chooser then puts the initial
    /// colour back).
    [[nodiscard]] virtual std::optional<QColor> askColor(QWidget* parent, const QColor& initial,
                                                         const QString& title) = 0;

    /// The scale of the design or of the selection (ScaleDialog, "Scale design", modal to the
    /// application), starting as @p request says: the choice made with Scale, or nullopt for
    /// Cancel, Escape and the close button (see the class comment for who applies it).
    [[nodiscard]] virtual std::optional<ScaleChoice> askScale(QWidget*            parent,
                                                              const ScaleRequest& request) = 0;

    /// A custom material (CustomMaterialDialog, "Custom material", modal to the application) as
    /// @p request describes it: its fields with OK, or nullopt for Cancel, Escape and the close
    /// button.
    [[nodiscard]] virtual std::optional<CustomMaterialAnswer> askCustomMaterial(
        QWidget* parent, const CustomMaterialRequest& request) = 0;

    /// How to edit a decal (EditDecalDialog, "Edit decal", modal to the application): the choice
    /// made with OK, or nullopt for Cancel, Escape and the close button (OpenRocket bug 62: Java's
    /// Escape and close act as OK).
    [[nodiscard]] virtual std::optional<EditDecalAnswer> askEditDecal(
        QWidget* parent, const EditDecalRequest& request) = 0;

    /// The texture to create (TextureCreationDialog, "Create texture"): its fields with OK, or
    /// nullopt for Cancel, Escape and the close button.
    [[nodiscard]] virtual std::optional<TextureCreationSettings> askTextureCreation(
        QWidget* parent, const TextureCreationRequest& request) = 0;

    /// The decals to save (ExportDecalSelectionDialog, "Select decals", modal to the
    /// application): with OK, the decals of the request ticked, at least one (OK with none ticked
    /// shows ExportDecalDialog.selection.required and keeps the dialog open), in the order Java's
    /// LinkedHashSet holds them (the request's order when it opens and after "Select all"; a decal
    /// ticked again goes last); nullopt for Cancel, Escape and the close button.
    [[nodiscard]] virtual std::optional<std::vector<std::shared_ptr<DecalImage>>> askExportDecals(
        QWidget* parent, const ExportDecalsRequest& request) = 0;

    /// The options of an SVG export and the components to draw (SvgOptionsDialog, "SVG Export
    /// Options", modal to the application), starting as @p request says: with OK, the fields'
    /// values and the components selected, at least one (OK with none selected shows
    /// SVGOptionPanel.noSelection.message and keeps the dialog open), in the order they were
    /// selected; nullopt for Cancel, Escape and the close button.
    [[nodiscard]] virtual std::optional<SvgExportChoice> askSvgExportOptions(
        QWidget* parent, const SvgExportOptionsRequest& request) = 0;

    /// Whether to export the design to RockSim's format, which does not support all features of
    /// QtRocket (BasicFrame.saveAsRockSim(): a warning without a title, OK, the initial option,
    /// and Cancel), with "Do not show this dialog again".
    [[nodiscard]] virtual RockSimExportAnswer askRockSimExport(QWidget* parent) = 0;

    /// Whether to run the Monte Carlo analyses that @p request names, which the printed Monte Carlo
    /// report lacks (PrintDialog.showMissingResultsPrompt(): "Monte Carlo results required", a
    /// question with "Run analyses", the initial option, "Skip missing" and "Cancel"); closing the
    /// dialog is CANCEL.
    [[nodiscard]] virtual MonteCarloRunsChoice askMonteCarloRuns(
        QWidget* parent, const MonteCarloRunsRequest& request) = 0;

    /// Whether to overwrite the existing file named @p fileName of a multi-decal export, or every
    /// later one too (OverwritePrompter.defaultPrompt(): "File exists", WARNING, Overwrite,
    /// Overwrite all, Cancel); closing the dialog is CANCEL.
    [[nodiscard]] virtual OverwriteChoice askOverwriteAll(QWidget*       parent,
                                                          const QString& fileName) = 0;

    /// Where to put the capture of the design view (RocketPanel.showCaptureDesignViewDialog(),
    /// "Capture Design View", modal to the application): nullopt for Escape and the close button.
    [[nodiscard]] virtual std::optional<CaptureDestination> askCaptureDestination(
        QWidget* parent) = 0;

    /// An OK/Cancel question with the caller's texts (JOptionPane.showConfirmDialog
    /// OK_CANCEL_OPTION); true for OK (Cancel, Escape and the close button: false).
    [[nodiscard]] virtual bool askOkCancel(QWidget* parent, const Question& question) = 0;

    // ------------------------------------------------------------------ the messages

    virtual void showMessage(QWidget* parent, const Message& message) = 0;

    virtual void showWarnings(QWidget* parent, const WarningsMessage& message) = 0;

    /// OpenRocket's ErrorWarningDialog. An implementation without a dialog of its own for it
    /// shows the errors and then the warnings as warnings (showWarnings()): the default.
    virtual void showErrorsAndWarnings(QWidget* parent, const ErrorsAndWarningsMessage& message)
    {
        showWarnings(parent, {.title    = message.title,
                              .lines    = message.lines,
                              .warnings = message.errors + message.warnings});
    }

    /// The files the start could not load into the motor and preset databases (@p problems, at
    /// least one), shown once after the first window, with the texts of OpenRocket's warnings
    /// (MotorDbLoaderDlg.* and ComponentDbLoaderDlg.*: "Thrust curve '<file>' will be ignored
    /// during import.", ...). OpenRocket shows a modeless warning per file from its loader
    /// thread; the application one message for all (O-M3-21).
    virtual void showDatabaseProblems(QWidget*                         parent,
                                      std::span<const DatabaseProblem> problems) = 0;

    /// The internal error dialog (OpenRocket's SwingExceptionHandler.showDialog(), in QtRocket's
    /// words: dialogs/InternalErrorDialog) for a failure the error hook (Guard) was given, with
    /// Continue, Quit and the text of a bug report. The application's error hook shows it
    /// (app/ApplicationSession) and acts on the answer.
    [[nodiscard]] virtual InternalErrorAnswer showInternalError(QWidget*              parent,
                                                                const Guard::Failure& failure) = 0;

    /// Where systemInformation() gets the facts from.
    using SystemInformationSource = std::function<SystemInformation()>;

    /// Makes systemInformation() ask @p source from now on (an empty one: none). The application's
    /// services give one (app/ApplicationContext), which goes with the prompts they own. What it
    /// refers to must outlive its use here.
    void setSystemInformationSource(SystemInformationSource source);

    /// The facts for the bug report of an internal error, gathered now: a source's, the services'
    /// facts among them, or without one what the program knows alone (SystemInformation::gather():
    /// an error of the start, before there are services, app/StartupGuard).
    [[nodiscard]] SystemInformation systemInformation() const;

private:
    SystemInformationSource m_systemInformation;
};

}  // namespace QtRocket::Gui
