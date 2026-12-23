#pragma once

// Reading the references of the GUI's scenarios, tests/data/goldens/gui/<scenario>/
// (tools/openrocket-gui-reference, whose README.md describes the files), of six schemas:
// - version 1, the from-scratch scenario of Milestone 2 (gui/from-scratch/): a rocket designed
//   from scratch, OpenRocket's GUI code run headless;
// - version 2, the scenarios of the Motors & Configuration tab of Milestone 3
//   (gui/flight-configurations/, gui/multi-stage/, kGuiTabScenarios): a design file opened, the
//   tab's operations and their questions, OpenRocket's real panels and dialogs run on a virtual
//   display with the bundled motors and component presets;
// - version 3, the scenario of the Flight simulations tab of Milestone 4 (gui/simulations/,
//   kGuiSimulationsScenario): the steps of version 2 and the tab's operations (New, Edit,
//   Duplicate, Delete, Copy, Cut, Paste, the column chooser), the settings dialog with the wind
//   editor, the CSV import of wind levels, the aerodynamic lookup dialog and their questions, as
//   OpenRocket's real SimulationPanel and its dialogs run them; no simulation is run;
// - version 4, the scenario of the Design tab of Milestone 5 (gui/design-tab-edits/,
//   kGuiDesignTabScenario): the steps of version 3 with OpenRocket's real configuration dialog and
//   its Appearance tab (the 2D figure style, the 3D appearance of the outside and the inside, the
//   textures chosen through Select file), a material combo's "Add custom material", Scale Fin, and
//   Edit > Select > Components of same color, Edit > Scale, the Materials preference page, View
//   settings and File > Save decal images..., with their dialogs and questions; every record also
//   holds the materials, the stored default styles, the 2D display settings and the exported decal
//   images;
// - version 5, the scenario of the design view's 3D view of Milestone 6 (gui/design-view-3d/,
//   kGuiDesignView3DScenario): the steps of version 4 with OpenRocket's own live 3D view in the
//   design view: the view combo's 3D views, clicks on the 3D view (with Shift or Ctrl, a double
//   click), the zoom selector, Zoom to fit and the key F, the pan toggle and Escape, View settings'
//   3D rows, "3D Rendering" box and Advanced tab, the Graphics preference page's 3D group and the
//   view combo of a new window; every record also holds the design view (its view, ribbon and 3D
//   view's size, the camera after a discrete action) and the design's and the application's 3D
//   settings, and the load of the save its 3D document preferences (with the tool's fix of bug
//   126);
// - version 6, the scenario of the analysis tools of Milestone 7 (gui/analysis-tools/,
//   kGuiAnalysisToolsScenario): the steps of version 4 (on version 4's design view, without the
//   live 3D view) and the analysis tools: Tools > Custom expressions with the Expression Builder
//   and its Operator and Variable Selectors, the simulation extensions in the settings dialog's
//   answers (the "Add extension" menu, the configurators, a row's Configure and Delete), the
//   Monte Carlo setup dialog closed without a run, Tools > Component analysis' conditions, and
//   Tools > Rocket optimization with a stability optimization run and Apply optimization; every
//   record also holds the custom expressions, every simulation's extensions and Monte Carlo
//   settings, the design view's conditions of the CP and the open Tools dialog, and the load of
//   the save its 3D document preferences (the tool's fix of bug 126 in File > Open too).
// Each directory holds:
// - scenario.json, the scenario: what a user does in the GUI, step by step, at the level of its
//   actions (File > New or File > Open, a click on rows of the component tree, an add button, a
//   field of a configuration dialog by its Java property name, Undo, Copy, Save as, the tab's
//   buttons with the answers to their questions ...). The same file drives OpenRocket's GUI code
//   in the tool and QtRocket's GUI in the exit tests;
// - rocket.ork, the design OpenRocket saved at the end of the scenario;
// - state.json, what OpenRocket's GUI had after each step (the undo and redo actions, the
//   selection, the open dialog, the component tree in the lines of describeRocket(); in version 2
//   also the window's tab, the questions asked and what the tab showed; in version 3 also what
//   the simulations tab showed and every simulation's options; in version 4 also the Design tab's
//   questions and state) and the saved file as OpenRocket loads it (the lines of
//   designFileState(), the masses and the length of massAndLength());
// - in versions 4 to 6, decals/<name>: the decal images the save holds, copies of the files the
//   scenario's textures choose (version 4) or of those the design it opens holds (versions 5 and
//   6), which the loaders of the plain rocket.ork read next to it.
// Test-only and Qt-free: from_scratch_reference_golden_tests.cpp,
// flight_configurations_reference_golden_tests.cpp, simulations_reference_golden_tests.cpp,
// design_tab_reference_golden_tests.cpp, design_view_3d_reference_golden_tests.cpp and
// analysis_tools_reference_golden_tests.cpp check the files against each other and against
// QtRocket's loader; the GUI's exit tests drive the scenarios and compare with the records.

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// tests/data/goldens/gui/from-scratch in the source tree.
[[nodiscard]] std::filesystem::path guiFromScratchDir();

/// tests/data/goldens/gui/@p scenario in the source tree.
[[nodiscard]] std::filesystem::path guiScenarioDir(std::string_view scenario);

/// The scenarios of version 2, the Motors & Configuration tab's (FlightConfigurationsExitGolden).
inline constexpr std::array<std::string_view, 2> kGuiTabScenarios{"flight-configurations",
                                                                  "multi-stage"};

/// The scenario of version 3, the Flight simulations tab's (SimulationsExitGolden).
inline constexpr std::string_view kGuiSimulationsScenario = "simulations";

/// The scenario of version 4, the Design tab's (DesignTabExitGolden): "design-tab-edits", as
/// tests/data/goldens/gui/design-tab/ is the design-tab gui-pins family's inventory.
inline constexpr std::string_view kGuiDesignTabScenario = "design-tab-edits";

/// The scenario of version 5, the design view's 3D view (DesignView3DExitGolden, plan section 13.6
/// E7).
inline constexpr std::string_view kGuiDesignView3DScenario = "design-view-3d";

/// The scenario of version 6, the analysis tools (AnalysisToolsExitGolden, plan section 14.6
/// "Interop", the user's U-M7-7).
inline constexpr std::string_view kGuiAnalysisToolsScenario = "analysis-tools";

/// The file @p path names in the source tree, a path relative to the repository's root with '/'
/// between its names (the "file" of an open step:
/// "tests/data/goldens/gui/from-scratch/rocket.ork"), composed name by name with operator/ (Windows
/// keeps a '/' inside a name as it is). ErrorCode::PARSE for an empty or absolute path, an empty,
/// "." or ".." name, or a backslash.
[[nodiscard]] Result<std::filesystem::path> guiRepositoryFile(std::string_view path);

/// One element of a component path: the name of a child, and which of the children of that
/// name it is (from 1).
struct GuiPathElement
{
    std::string name;
    int         occurrence{1};

    friend bool operator==(const GuiPathElement&, const GuiPathElement&) = default;
};

/// A component path: the names a user reads in the component tree from the stage down to the
/// component; the empty path is the rocket.
using GuiComponentPath = std::vector<GuiPathElement>;

/// @p path as text for messages: the names joined by '/', a later child of its name with
/// "#<occurrence>" ("Sustainer/Body Tube/Parachute#2"), the rocket "(rocket)".
[[nodiscard]] std::string guiComponentPathText(const GuiComponentPath& path);

/// The component @p path names below @p rocket (ErrorCode::NOT_FOUND when there is none).
[[nodiscard]] Result<const RocketComponent*> resolveGuiComponentPath(const Rocket&           rocket,
                                                                     const GuiComponentPath& path);

/// The path of @p component, which must be in a rocket's tree.
[[nodiscard]] GuiComponentPath guiComponentPathOf(const RocketComponent& component);

/// What a step of the scenario does (its "step" member). The steps of version 1 come first; a
/// scenario of version 2 has every kind but NEW, ADD, COPY, PASTE, those of the simulations tab
/// (SELECT_SIMULATIONS to COLUMN_VISIBILITY) and those of the Design tab (APPEARANCE to
/// EXPORT_DECALS), one of version 3 every kind of version 2 and those of the simulations tab, one
/// of version 4 every kind of version 3 but EDIT_POINT, INSERT_POINT and BUTTON (they drive the
/// headless dialogs of versions 1 to 3: version 4's configuration dialog is OpenRocket's real one,
/// and its TYPE, CHOOSE and CHECK set the fields of Save as's design information dialog only),
/// and those of the Design tab, one of version 5 every kind of version 4 and those of the design
/// view's 3D view (SELECT_VIEW to NEW_WINDOW), one of version 6 every kind of version 4 and those
/// of the analysis tools (CUSTOM_EXPRESSIONS to APPLY_OPTIMIZATION).
enum class GuiStepKind
{
    NEW,                ///< "new": File > New, a new design window; its sustainer is selected (v1)
    SELECT,             ///< "select": a click on the rows of paths (more than one with Ctrl)
    ADD,                ///< "add": the add button of component (a Java class name; v1)
    EDIT,               ///< "edit": Edit > Edit (or a double click): the selection's dialog
    TYPE,               ///< "type": text typed into field, after choosing unit in its selector
    CHOOSE,             ///< "choose": item chosen in the combo box field
    CHECK,              ///< "check": the check box field set to checked
    EDIT_POINT,         ///< "editPoint": text typed into a cell of the fin point table
    INSERT_POINT,       ///< "insertPoint": row selected, "Insert point" of the table's context menu
    BUTTON,             ///< "button": a dialog button ("convertToFreeform")
    OK,                 ///< "ok": the dialog's OK button
    UNDO,               ///< "undo": Edit > Undo
    REDO,               ///< "redo": Edit > Redo
    COPY,               ///< "copy": Edit > Copy (v1)
    PASTE,              ///< "paste": Edit > Paste (v1)
    SAVE_AS,            ///< "saveAs": File > Save as, which opens the design information dialog
    CHOOSE_FILE,        ///< "chooseFile": the file chooser of Save as, the name file typed
    OPEN,               ///< "open": File > Open of file (v2, the first step and only there)
    TAB,                ///< "tab": the window's tab: design, flightConfiguration, simulations (v3)
    CONFIG_TAB,         ///< "configTab": the sub-tab, "motors", "recovery" or "stages" (v2)
    SELECT_CELLS,       ///< "selectCells": clicks on cells of the current sub-tab's table (v2)
    MOUNT_CHECK,        ///< "mountCheck": the motor mount table's check box of mount (v2)
    NEW_CONFIGURATION,  ///< "newConfiguration": New, its follow-up question answered (v2)
    RENAME_CONFIGURATION,     ///< "renameConfiguration": Rename, the rename dialog answered (v2)
    DELETE_CONFIGURATION,     ///< "deleteConfiguration": Remove configuration (v2)
    DUPLICATE_CONFIGURATION,  ///< "duplicateConfiguration": Duplicate configuration (v2)
    SELECT_MOTOR,             ///< "selectMotor": Select motor, the motor chooser answered (v2)
    DELETE_MOTOR,             ///< "deleteMotor": Delete motor (v2)
    SELECT_IGNITION,          ///< "selectIgnition": the ignition dialog answered (v2)
    RESET_IGNITION,           ///< "resetIgnition": Reset ignition (v2)
    SELECT_DEPLOYMENT,        ///< "selectDeployment": the deployment dialog answered (v2)
    RESET_DEPLOYMENT,         ///< "resetDeployment": Reset deployment (v2)
    SELECT_SEPARATION,        ///< "selectSeparation": the separation dialog answered (v2)
    RESET_SEPARATION,         ///< "resetSeparation": Reset separation (v2)
    SELECT_SIMULATIONS,       ///< "selectSimulations": clicks on rows of the table (v3)
    NEW_SIMULATION,           ///< "newSimulation": New simulation, its dialog answered (v3)
    EDIT_SIMULATION,          ///< "editSimulation": Edit of the selected rows, answered (v3)
    DUPLICATE_SIMULATIONS,    ///< "duplicateSimulations": Duplicate (v3)
    DELETE_SIMULATIONS,       ///< "deleteSimulations": Delete, its confirmation answered (v3)
    COPY_SIMULATIONS,         ///< "copySimulations": Copy (v3)
    CUT_SIMULATIONS,          ///< "cutSimulations": Cut, its confirmation answered (v3)
    PASTE_SIMULATIONS,        ///< "pasteSimulations": Paste (v3)
    COLUMN_VISIBILITY,        ///< "columnVisibility": a column shown or hidden (v3)
    APPEARANCE,               ///< "appearance": an edit of the dialog's Appearance tab (v4)
    ADD_CUSTOM_MATERIAL,      ///< "addCustomMaterial": a material combo's custom material (v4)
    SCALE_FIN,                ///< "scaleFin": the fin editor's Scale Fin, answered (v4)
    SELECT_SAME_COLOR,        ///< "selectSameColor": Edit > Select > Components of same color (v4)
    SCALE,                    ///< "scale": Edit > Scale..., the scale dialog answered (v4)
    MATERIALS,                ///< "materials": Edit > Preferences, the Materials page (v4)
    VIEW_SETTINGS,            ///< "viewSettings": the design view's View settings, answered (v4)
    EXPORT_DECALS,            ///< "exportDecals": File > Save decal images..., answered (v4)
    SELECT_VIEW,              ///< "selectView": the view combo's entry item chosen (v5)
    CLICK_3D,                 ///< "click3D": a click on the 3D view (GuiClick3D; v5)
    ZOOM_LEVEL,               ///< "zoomLevel": the zoom selector's level item chosen (v5)
    ZOOM_TO_FIT,              ///< "zoomToFit": the zoom selector's Zoom to fit button (v5)
    PAN_VIEW,                 ///< "panView": the pan toggle clicked into checked (v5)
    KEY,                      ///< "key": "F" on the 3D view, "Escape" in the design view (v5)
    GRAPHICS,                 ///< "graphics": Edit > Preferences, the Graphics page (v5)
    NEW_WINDOW,               ///< "newWindow": File > New, the new window's view combo read (v5)
    CUSTOM_EXPRESSIONS,   ///< "customExpressions": Tools > Custom expressions, its dialog open (v6)
    NEW_EXPRESSION,       ///< "newExpression": New expression, the Expression Builder answered (v6)
    EDIT_EXPRESSION,      ///< "editExpression": a row's Edit, the Expression Builder answered (v6)
    DELETE_EXPRESSION,    ///< "deleteExpression": a row's Delete (v6)
    MOVE_EXPRESSION,      ///< "moveExpression": a row's Up or Down (v6)
    CLOSE,                ///< "close": the Close button of the open dialog of the Tools menu (v6)
    LANDING_DISPERSION,   ///< "landingDispersion": the tab's Monte Carlo button, answered (v6)
    COMPONENT_ANALYSIS,   ///< "componentAnalysis": Tools > Component analysis, answered (v6)
    ROCKET_OPTIMIZATION,  ///< "rocketOptimization": Tools > Rocket optimization, open (v6)
    OPTIMIZATION_SETUP,   ///< "optimizationSetup": the optimization dialog's settings (v6)
    START_OPTIMIZATION,   ///< "startOptimization": its Start optimization, the run to its end (v6)
    APPLY_OPTIMIZATION,   ///< "applyOptimization": its Apply optimization (v6)
};

/// The "step" name of @p kind ("new", "editPoint", "selectCells", ...).
[[nodiscard]] std::string_view guiStepName(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of the Motors & Configuration tab (CONFIG_TAB to RESET_SEPARATION).
[[nodiscard]] bool isGuiTabStep(GuiStepKind kind) noexcept;

/// Whether @p kind is an operation of the tab: a step of the tab but CONFIG_TAB and
/// SELECT_CELLS (a click on a sub-tab or on cells changes nothing in the design).
[[nodiscard]] bool isGuiTabOperation(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of the Flight simulations tab (SELECT_SIMULATIONS to
/// COLUMN_VISIBILITY, version 3).
[[nodiscard]] bool isGuiSimulationStep(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of the Design tab that version 4 adds (APPEARANCE to EXPORT_DECALS).
[[nodiscard]] bool isGuiDesignStep(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of version 4 done in the open configuration dialog (APPEARANCE,
/// ADD_CUSTOM_MATERIAL, SCALE_FIN: the tool's Scenario.CONFIG_DIALOG_KINDS).
[[nodiscard]] bool isGuiConfigDialogStep(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of the design view's 3D view that version 5 adds (SELECT_VIEW to
/// NEW_WINDOW: the tool's Scenario.VIEW_KINDS).
[[nodiscard]] bool isGuiViewStep(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of the analysis tools that version 6 adds (CUSTOM_EXPRESSIONS to
/// APPLY_OPTIMIZATION: the tool's Scenario.ANALYSIS_KINDS).
[[nodiscard]] bool isGuiAnalysisStep(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of version 6 done in the open custom expressions dialog
/// (NEW_EXPRESSION, EDIT_EXPRESSION, DELETE_EXPRESSION, MOVE_EXPRESSION; CLOSE closes it).
[[nodiscard]] bool isGuiCustomExpressionsDialogStep(GuiStepKind kind) noexcept;

/// Whether @p kind is a step of version 6 done in the open Rocket optimization dialog
/// (OPTIMIZATION_SETUP, START_OPTIMIZATION, APPLY_OPTIMIZATION; CLOSE closes it).
[[nodiscard]] bool isGuiOptimizationDialogStep(GuiStepKind kind) noexcept;

/// The entries of the design view's view combo by their texts, in its order without the separator
/// (RocketPanel.VIEW_TYPE.toString(), messages.properties RocketPanel.FigTypeAct.*): the three 2D
/// views, then the three 3D views (the combo has these with "Enable 3D Graphics" on, the first
/// three without). A window opens on "Side view" (VIEW_TYPE.getDefaultViewType()).
inline constexpr std::array<std::string_view, 6> kGuiViewTypes{
    "Top view", "Side view", "Back view", "3D Figure", "3D Unfinished", "3D Finished"};

/// The view combo's separator in a record's list of its items (RocketPanel.VIEW_TYPE.SEPARATOR's
/// text), between the 2D and the 3D views.
inline constexpr std::string_view kGuiViewSeparator = "__SEPARATOR__";

/// The entry a window's design view shows when it opens (VIEW_TYPE.getDefaultViewType()).
inline constexpr std::string_view kGuiInitialView = "Side view";

/// Whether @p view, an entry of kGuiViewTypes, is a 3D view ("3D Figure", "3D Unfinished", "3D
/// Finished").
[[nodiscard]] bool isGuiView3D(std::string_view view) noexcept;

/// The zoom selector's levels by their texts, in its order (ScaleSelector.SCALE_LABELS: Java's
/// "0.#%" and the fit suffix, messages.properties' " (fit)" without its space, which Java's
/// properties parser drops).
inline constexpr std::array<std::string_view, 7> kGuiZoomLevels{"15%",       "25%",  "50%", "75%",
                                                                "100%(fit)", "150%", "200%"};

/// The levels of detail by their names (GraphicsQualitySettings.RenderQuality, QtRocket's
/// RenderQuality), in their order: a record of a document's level of detail holds the ordinal.
inline constexpr std::array<std::string_view, 3> kGuiRenderQualities{"LOW", "MEDIUM", "HIGH"};

/// The check boxes of the Graphics page's 3D group by the page's local variables
/// (GraphicsPreferencesPanel.java:161-311, QtRocket's object names), in the page's order: "Enable
/// 3D Graphics", MSAA, FXAA, shadows, ambient occlusion, "Disable shadows and post-processing
/// during 3D interaction", surface roughness.
inline constexpr std::array<std::string_view, 7> kGuiGraphicsBoxes{"enableGL",
                                                                   "enableMSAA",
                                                                   "enableFXAA",
                                                                   "enableShadows",
                                                                   "enableAmbientOcclusion",
                                                                   "reduceEffectsDuringInteraction",
                                                                   "enableRoughness"};

/// The bounds of the Graphics page's 3D drag sensitivity spinner (GraphicsPreferencesPanel: 0.05
/// to 5; a stored value above 5 stops OpenRocket's Preferences from opening, bug 124).
inline constexpr double kGuiDragSensitivityMinimum = 0.05;
inline constexpr double kGuiDragSensitivityMaximum = 5.0;

/// The check boxes of View settings' "3D Rendering" box and Advanced tab by the dialog's field
/// names (DisplaySettingsDialog, QtRocket's object names), in the order of the document
/// preferences they store (kGuiDesignView3DDocumentKeys from the shadows on).
inline constexpr std::array<std::string_view, 8> kGuiDisplay3DCheckBoxes{
    "renderShadowsCheckBox",      "ambientOcclusionCheckBox", "roughnessCheckBox",
    "originAxesCheckBox",         "lightVisualizersCheckBox", "cameraPointOfInterestCheckBox",
    "rotateRocketOnDragCheckBox", "scaleCaretsCheckBox"};

/// The design's 3D document preferences, the eleven View settings stores
/// (DocumentPreferences.PREF_3D_*, the tool's DesignView3D.DOCUMENT_KEYS), in their order: the 3D
/// background and text colours, the level of detail, then the flags of kGuiDisplay3DCheckBoxes.
inline constexpr std::array<std::string_view, 11> kGuiDesignView3DDocumentKeys{
    DocumentPreferences::kPref3DBackgroundColor,
    DocumentPreferences::kPref3DTextColor,
    DocumentPreferences::kPref3DRenderQuality,
    DocumentPreferences::kPref3DShadowsEnabled,
    DocumentPreferences::kPref3DAmbientOcclusionEnabled,
    DocumentPreferences::kPref3DRoughnessBumpEnabled,
    DocumentPreferences::kPref3DOriginAxesVisible,
    DocumentPreferences::kPref3DLightVisualizersVisible,
    DocumentPreferences::kPref3DCameraPointOfInterestVisible,
    DocumentPreferences::kPref3DRotateRocketOnDrag,
    DocumentPreferences::kPref3DCaretScaleWithView};

/// The default 3D colours View settings' Save as Default stores in the application's preferences
/// (SwingPreferences.DEFAULT_3D_BACKGROUND_COLOR and DEFAULT_3D_TEXT_COLOR; QtRocket's
/// GuiPreferenceKeys kDefault3dBackgroundColor and kDefault3dTextColor), "r,g,b".
inline constexpr std::string_view kGuiDefault3DBackgroundColorKey =
    "DesignView.default3DBackgroundColor";
inline constexpr std::string_view kGuiDefault3DTextColorKey = "DesignView.default3DTextColor";

/// The application's 3D preferences a record of version 5 holds (the tool's
/// DesignView3D.APPLICATION_KEYS), in its order: "Enable 3D Graphics", the default level of
/// detail, the Graphics page's and View settings' flags, the drag sensitivity, and the default 3D
/// colours.
inline constexpr std::array<std::string_view, 16> kGuiDesignView3DApplicationKeys{
    PreferenceKeys::kOpenglEnabled,
    PreferenceKeys::kOpenglRenderQuality,
    PreferenceKeys::kOpenglEnableAa,
    PreferenceKeys::kOpenglEnableMsaa,
    PreferenceKeys::kOpenglEnableShadows,
    PreferenceKeys::kOpenglEnableAmbientOcclusion,
    PreferenceKeys::kOpenglReduceEffectsDuringInteraction,
    PreferenceKeys::kOpenglEnableRoughnessBump,
    PreferenceKeys::kOpenglShowOriginAxes,
    PreferenceKeys::kOpenglShowLightVisualizers,
    PreferenceKeys::kOpenglShowCameraPointOfInterest,
    PreferenceKeys::kOpenglDragRotationSensitivity,
    PreferenceKeys::kOpenglRotateRocketOnDrag,
    PreferenceKeys::kOpenglScaleCaretsWithView,
    kGuiDefault3DBackgroundColorKey,
    kGuiDefault3DTextColorKey};

/// A number typed into a field of a question: the text and the unit chosen in the field's unit
/// selector (for a field without one, the unit it shows: "s" for the delays).
struct GuiTypedValue
{
    std::string text;
    std::string unit;

    friend bool operator==(const GuiTypedValue&, const GuiTypedValue&) = default;
};

/// A motor of the motor chooser: as the table's Manufacturer column shows its manufacturer
/// ("Estes"), the motor set's designation ("D12"), and in a record the digest of the thrust curve
/// (empty in an answer, which clicks the set's row).
struct GuiMotor
{
    std::string manufacturer;
    std::string designation;
    std::string digest;

    friend bool operator==(const GuiMotor&, const GuiMotor&) = default;
};

/// The question an operation of a tab asks: the first six the Motors & Configuration tab's
/// (version 2), SIMULATION to LOOKUP the Flight simulations tab's (version 3; CONFIRM and
/// OPEN_FILE also the Design tab's, version 4), COLOR to SAVE_FILE the Design tab's (version 4),
/// GRAPHICS the Graphics preference page's (version 5), EXPRESSION_BUILDER to COMPONENT_ANALYSIS
/// the analysis tools' (version 6; CONFIGURATOR inside the settings dialog's answer).
enum class GuiQuestionKind
{
    MOTOR,                ///< "motor": the motor chooser
    IGNITION,             ///< "ignition": IgnitionSelectionDialog
    DEPLOYMENT,           ///< "deployment": DeploymentSelectionDialog
    SEPARATION,           ///< "separation": SeparationSelectionDialog
    RENAME,               ///< "rename": RenameConfigDialog
    MESSAGE,              ///< "message": the message of the rename dialog's "Save as default"
    SIMULATION,           ///< "simulation": the settings dialog, SimulationConfigDialog (v3)
    RUN,                  ///< "run": the run dialog, SimulationRunDialog (v3)
    CONFIRM,              ///< "confirm": a JOptionPane question (Delete, discard, overwrite; v3)
    WIND_LEVELS,          ///< "windLevels": the wind editor, MultiLevelWindEditDialog (v3)
    CSV_IMPORT_SETTINGS,  ///< "csvImportSettings": CSVImportSettingsDialog (v3)
    OPEN_FILE,            ///< "openFile": a file chooser (the wind import's, the lookup's; v3)
    LOOKUP,               ///< "lookup": the aerodynamic lookup dialog (v3)
    COLOR,                ///< "color": a colour button's colour chooser (v4)
    SCALE,                ///< "scale": the scale dialog, ScaleDialog (v4)
    CUSTOM_MATERIAL,      ///< "customMaterial": CustomMaterialDialog (v4)
    MATERIALS,            ///< "materials": the Materials page of the Preferences (v4)
    DISPLAY_SETTINGS,     ///< "displaySettings": DisplaySettingsDialog (v4)
    EXPORT_DECALS,        ///< "exportDecals": ExportDecalSelectionDialog (v4)
    SAVE_FILE,            ///< "saveFile": the decal export's save chooser (v4)
    GRAPHICS,             ///< "graphics": the Graphics page of the Preferences (v5)
    EXPRESSION_BUILDER,   ///< "expressionBuilder": ExpressionBuilderDialog (v6)
    OPERATOR_SELECTOR,    ///< "operatorSelector": the builder's OperatorSelector (v6)
    VARIABLE_SELECTOR,    ///< "variableSelector": the builder's VariableSelector (v6)
    CONFIGURATOR,         ///< "configurator": an extension's configurator (v6)
    LANDING_DISPERSION,   ///< "landingDispersion": the Monte Carlo setup dialog (v6)
    COMPONENT_ANALYSIS,   ///< "componentAnalysis": the component analysis dialog's General tab (v6)
};

/// The "question" name of @p kind ("motor", "ignition", ...).
[[nodiscard]] std::string_view guiQuestionName(GuiQuestionKind kind) noexcept;

/// The answer to the question of a step of the tab (its "answer" member), with the members of its
/// question (the others keep their defaults), applied by the GUI in this order. Every answer has
/// a button.
struct GuiAnswer
{
    /// "ok" or "cancel"; the rename dialog also "reset".
    std::string button;
    /// The value dialogs (ignition, deployment, separation), OK: the radio button, "all" ("Change
    /// all configurations using the default ... event") or "this" ("Override for the ... flight
    /// configuration only"), the event (the Java enum constant's name), the altitude (deployment
    /// and separation, exactly for the events whose altitude field is enabled: ALTITUDE,
    /// ALTITUDE_ASCENDING, ALTITUDE_DESCENDING) and the delay. A Cancel has none of them.
    std::optional<std::string>   scope;
    std::optional<std::string>   event;
    std::optional<GuiTypedValue> altitude;
    std::optional<GuiTypedValue> delay;
    /// The rename dialog: the text typed into the name field, and whether "Save as default" is
    /// clicked after it (its message answered OK).
    std::optional<std::string> name;
    bool                       saveAsDefault{false};
    /// The motor chooser: the search field's text, a click on the row of a motor set (which the
    /// search and the filters must show), the thrust curve chosen in the curve box (its digest),
    /// the delay box's item or a number of seconds typed into it ("5", "Plugged": the chooser's
    /// "delay" member, a text) and the nozzle exit diameter.
    std::optional<std::string>   search;
    std::optional<GuiMotor>      motor;
    std::optional<std::string>   curve;
    std::optional<std::string>   chooserDelay;
    std::optional<GuiTypedValue> nozzleExitDiameter;
};

// ------------------------------------------------------- the answers of version 3's dialogs
//
// The answers of the dialogs of the Flight simulations tab (README.md of the tool, "Version 3"):
// each with exactly the members its dialog takes, applied by the GUI in the order of its members
// here (an answer's edits in their order).

/// The answer to a JOptionPane question (the delete confirmation, the settings dialog's discard
/// question, the wind editor's overwrite question): its button ("ok" or "cancel", "yes" or
/// "no") and whether its "Do not ask me again" box is ticked before it.
struct GuiConfirmAnswer
{
    std::string button;
    bool        doNotAskAgain{false};

    friend bool operator==(const GuiConfirmAnswer&, const GuiConfirmAnswer&) = default;
};

/// The answer to a file chooser: "open" with the file (a path relative to the repository's root,
/// guiRepositoryFile()) selected and approved, or "cancel" (file empty).
struct GuiFileAnswer
{
    std::string button;
    std::string file;

    friend bool operator==(const GuiFileAnswer&, const GuiFileAnswer&) = default;
};

/// The rows of the CSV import settings, by their answers' names, in their order.
inline constexpr std::array<std::string_view, 4> kGuiCsvImportRows{"altitude", "speed", "direction",
                                                                   "standardDeviation"};

/// A row of the CSV import settings in an answer: the row (one of kGuiCsvImportRows), the text
/// typed into its column name field, its column index spinner's value and its unit selector's
/// unit, each left out when it is not set.
struct GuiCsvColumnAnswer
{
    std::string                row;
    std::optional<std::string> name;
    std::optional<int>         index;
    std::optional<std::string> unit;

    friend bool operator==(const GuiCsvColumnAnswer&, const GuiCsvColumnAnswer&) = default;
};

/// The answer to the CSV import settings ("Import levels" of the wind editor): the header box
/// (set to it), the rows (in the order of kGuiCsvImportRows, whatever their order in the file),
/// the separator itself ("," ";" " " for the item SPACE, a tab for the item TAB, or another
/// text typed into the box) and the button, "ok" or "cancel".
struct GuiCsvImportAnswer
{
    std::optional<bool>             hasHeader;
    std::vector<GuiCsvColumnAnswer> columns;
    std::optional<std::string>      separator;
    std::string                     button;

    friend bool operator==(const GuiCsvImportAnswer&, const GuiCsvImportAnswer&) = default;
};

/// The answers of "Import levels": the CSV import settings, the file chooser (after the
/// settings' OK) and the overwrite question (asked while the editor has levels).
struct GuiWindImportAnswer
{
    GuiCsvImportAnswer              settings;
    std::optional<GuiFileAnswer>    file;
    std::optional<GuiConfirmAnswer> overwrite;

    friend bool operator==(const GuiWindImportAnswer&, const GuiWindImportAnswer&) = default;
};

/// What an edit of the wind editor does.
enum class GuiWindEditKind
{
    ALTITUDE_REFERENCE,  ///< "altitudeReference": the radio button "MSL" or "AGL"
    ADD_LEVEL,           ///< "addLevel": "Add new level"
    DELETE_LEVEL,        ///< "deleteLevel": the row selected, then "Delete level" (bug 33)
    DELETE_ROW,          ///< "deleteRow": the row's delete button
    CELL,                ///< "cell": text typed into a field of a row, in its column's unit
    COLUMN_UNIT,         ///< "columnUnit": a unit chosen in a column header's unit selector
    RESET_LEVELS,        ///< "resetLevels": "Reset levels", its overwrite question answered
    IMPORT_LEVELS,       ///< "importLevels": "Import levels", its dialogs answered
};

/// The wind table's columns that hold numbers, in its order (MultiLevelWindTable.COLUMNS).
inline constexpr std::array<std::string_view, 5> kGuiWindColumns{"altitude", "speed", "direction",
                                                                 "standardDeviation", "turbulence"};

/// One edit of the wind editor, with the members of its kind (the others keep their defaults).
struct GuiWindEdit
{
    GuiWindEditKind kind{GuiWindEditKind::ADD_LEVEL};
    /// altitudeReference: "MSL" or "AGL".
    std::string altitudeReference;
    /// deleteLevel, deleteRow, cell: the row of the table (sorted by altitude, from 0).
    int row{0};
    /// cell, columnUnit: the column (one of kGuiWindColumns).
    std::string column;
    /// cell: the text typed; columnUnit: the unit chosen.
    std::string text;
    std::string unit;
    /// resetLevels: the overwrite question's answer.
    GuiConfirmAnswer resetQuestion;
    /// importLevels: its dialogs' answers.
    GuiWindImportAnswer importLevels;

    friend bool operator==(const GuiWindEdit&, const GuiWindEdit&) = default;
};

/// The answer to the wind editor ("Edit levels" of the multi-level wind): its edits in order, and
/// its button, "close".
struct GuiWindEditorAnswer
{
    std::vector<GuiWindEdit> edits;
    std::string              button;

    friend bool operator==(const GuiWindEditorAnswer&, const GuiWindEditorAnswer&) = default;
};

/// What an action of a section of the aerodynamic lookup dialog does.
enum class GuiLookupActionKind
{
    SEPARATOR,  ///< "separator": the section's separator box given the separator itself
    LOAD,       ///< "load": "Load from file...", its file chooser answered
    TEXT,       ///< "text": the loaded data's text area set to the text
    REFRESH,    ///< "refresh": the section's Refresh button
    CLEAR,      ///< "clear": the section's Clear button
};

/// One action of a section of the lookup dialog: the separator or the text (text), the file
/// chooser's answer (file).
struct GuiLookupAction
{
    GuiLookupActionKind kind{GuiLookupActionKind::CLEAR};
    std::string         text;
    GuiFileAnswer       file;

    friend bool operator==(const GuiLookupAction&, const GuiLookupAction&) = default;
};

/// The answer to the aerodynamic lookup dialog ("Configure..." of the options page): the actions
/// of the drag section, then of the stability section (each section's tab selected first, also
/// for an empty list; nullopt: the section is left alone), and the button, "ok" or "cancel".
struct GuiLookupAnswer
{
    std::optional<std::vector<GuiLookupAction>> drag;
    std::optional<std::vector<GuiLookupAction>> stability;
    std::string                                 button;

    friend bool operator==(const GuiLookupAnswer&, const GuiLookupAnswer&) = default;
};

/// What an edit of the settings dialog does.
enum class GuiSettingsEditKind
{
    FIELD,                ///< "field": a spinner, check box or combo box by its Java property
    NAME,                 ///< "name": the name field set to the text
    CONFIGURATION,        ///< "configuration": the configuration box's item of a row
    TAB,                  ///< "tab": a click on a tab of the dialog
    WIND_MODEL,           ///< "windModel": the wind model's radio button
    RANDOM_SEED,          ///< "randomSeed": "Fixed random seed" and its field
    DEFAULTS,             ///< "defaults": "Reset to default" or "Save as default" of a page
    WIND_LEVELS,          ///< "windLevels": "Edit levels", the wind editor answered
    LOOKUP,               ///< "lookup": "Configure..." of the aerodynamic data, the dialog answered
    EXTENSION_MENU,       ///< "extensionMenu": an item of "Add extension", its configurator (v6)
    CONFIGURE_EXTENSION,  ///< "configureExtension": a row's Configure, its configurator (v6)
    DELETE_EXTENSION,     ///< "deleteExtension": a row's Delete (v6)
};

/// The fields of the extensions' configurators by their models' property names (the DoubleModel's
/// or IntegerModel's valueName, QtRocket's object names): Air-start's, Roll Control's (its fin
/// set name "finSetName", the one text field, first) and Stop Simulation's, in that order.
inline constexpr std::array<std::string_view, 12> kGuiConfiguratorFields{
    "LaunchAltitude", "LaunchVelocity", "finSetName", "StartTime", "SetPoint",
    "FinRate",        "MaxFinAngle",    "KP",         "KI",        "ReportRate",
    "StopStep",       "StopTime"};

/// The fields of kGuiConfiguratorFields whose spinner is an IntegerModel's (Stop Simulation's
/// counts: an integer typed, no unit selector).
inline constexpr std::array<std::string_view, 3> kGuiConfiguratorCountFields{
    "ReportRate", "StopStep", "StopTime"};

/// One edit of a configurator: the field (one of kGuiConfiguratorFields), the text typed, and the
/// unit chosen in the field's unit selector first (nullopt: the unit it shows; never for the fin
/// set name and the counts).
struct GuiConfiguratorEdit
{
    std::string                field;
    std::string                text;
    std::optional<std::string> unit;

    friend bool operator==(const GuiConfiguratorEdit&, const GuiConfiguratorEdit&) = default;
};

/// The answer to an extension's configurator: its edits in order and its button, "close".
struct GuiConfiguratorAnswer
{
    std::vector<GuiConfiguratorEdit> edits;
    std::string                      button;

    friend bool operator==(const GuiConfiguratorAnswer&, const GuiConfiguratorAnswer&) = default;
};

/// How a field of the settings dialog is set: a spinner (a number typed, after a unit chosen in
/// its unit selector), a check box or a combo box.
enum class GuiSettingsFieldKind
{
    SPINNER,
    CHECK_BOX,
    COMBO_BOX,
};

/// A field of the settings dialog that the scenarios set (README.md of the tool): the Java
/// property its DoubleModel, BooleanModel or EnumModel binds (QtRocket's objectName of the
/// field), how it is set, and for a combo box its items (the Java enum constants' names,
/// separated by blanks).
struct GuiSettingsField
{
    std::string_view     property;
    GuiSettingsFieldKind kind{GuiSettingsFieldKind::SPINNER};
    std::string_view     items;
};

/// The fields of the settings dialog's three pages that an edit may set: the launch conditions,
/// the options and the warnings.
inline constexpr std::array kGuiSettingsFields{
    GuiSettingsField{.property = "Average", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "StandardDeviation", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "TurbulenceIntensity", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{.property = "Direction", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchTemperature", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchPressure", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchRelativeHumidity", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchLatitude", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchLongitude", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchAltitude", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchRodLength", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchRodAngle", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "LaunchRodDirection", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "ConstantGravity", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{.property = "TimeStep", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "MaxSimulationTime", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{
        .property = "RecoverySpeedWarning", .kind = GuiSettingsFieldKind::SPINNER, .items = ""},
    GuiSettingsField{.property = "RecoveryDrogueMainLowSpeedWarning",
                     .kind     = GuiSettingsFieldKind::SPINNER,
                     .items    = ""},
    GuiSettingsField{.property = "RecoveryDrogueMainHighSpeedWarning",
                     .kind     = GuiSettingsFieldKind::SPINNER,
                     .items    = ""},
    GuiSettingsField{
        .property = "ISAAtmosphere", .kind = GuiSettingsFieldKind::CHECK_BOX, .items = ""},
    GuiSettingsField{
        .property = "LaunchIntoWind", .kind = GuiSettingsFieldKind::CHECK_BOX, .items = ""},
    GuiSettingsField{.property = "SimulationStepperMethodChoice",
                     .kind     = GuiSettingsFieldKind::COMBO_BOX,
                     .items    = "RK4 RK6"},
    GuiSettingsField{.property = "GeodeticComputation",
                     .kind     = GuiSettingsFieldKind::COMBO_BOX,
                     .items    = "FLAT SPHERICAL WGS84"},
    GuiSettingsField{.property = "GravityModelType",
                     .kind     = GuiSettingsFieldKind::COMBO_BOX,
                     .items    = "WGS CONSTANT"},
};

/// The field of kGuiSettingsFields of @p property; nullptr for none.
[[nodiscard]] const GuiSettingsField* guiSettingsField(std::string_view property) noexcept;

/// The tabs of the settings dialog by their ids, in its order (SimulationConfigDialog's
/// LAUNCH_CONDITIONS_IDX to EXPORT_IDX); an edit selects one of the first three.
inline constexpr std::array<std::string_view, 5> kGuiSettingsTabs{
    "launchConditions", "simulationOptions", "warnings", "plot", "export"};

/// One edit of the settings dialog, with the members of its kind (the others keep their
/// defaults).
struct GuiSettingsEdit
{
    GuiSettingsEditKind kind{GuiSettingsEditKind::NAME};
    /// field: the Java property (kGuiSettingsFields), and exactly the members of its field's
    /// kind: a spinner's text and the unit chosen in its unit selector (nullopt for a field
    /// without one), a check box's state, a combo box's item (a Java enum constant's name).
    std::string                field;
    std::optional<std::string> text;
    std::optional<std::string> unit;
    std::optional<bool>        checked;
    std::optional<std::string> item;
    /// name: the text the name field is set to (not empty).
    std::string name;
    /// configuration: the configuration's place among the rocket's (0 the first).
    int configuration{0};
    /// tab: one of the first three of kGuiSettingsTabs; defaults: the page of the button, the
    /// same ids.
    std::string tab;
    /// windModel: "AVERAGE" or "MULTI_LEVEL".
    std::string windModel;
    /// randomSeed: whether the seed is fixed, and the seed typed into its field (exactly for a
    /// fixed seed).
    bool                       seedFixed{false};
    std::optional<std::string> seedText;
    /// defaults: "reset" or "save".
    std::string defaults;
    /// windLevels: the wind editor's answer.
    GuiWindEditorAnswer windLevels;
    /// lookup: the lookup dialog's answer.
    GuiLookupAnswer lookup;
    /// Version 6. extensionMenu: the texts of the "Add extension" menu's submenus and item from
    /// its top (["Launch conditions", "Air-start"], ["Copy extension", <a simulation's name>,
    /// <its extension's name>]).
    std::vector<std::string> extensionPath;
    /// configureExtension, deleteExtension: the extensions' row (0 the first).
    int extensionRow{0};
    /// extensionMenu, configureExtension: the answer to the configurator that opens (nullopt for
    /// an item whose extension has none).
    std::optional<GuiConfiguratorAnswer> configurator;

    friend bool operator==(const GuiSettingsEdit&, const GuiSettingsEdit&) = default;
};

/// Whether @p edit is an edit of the simulation extensions (version 6: extensionMenu,
/// configureExtension, deleteExtension).
[[nodiscard]] bool isGuiExtensionEdit(const GuiSettingsEdit& edit) noexcept;

/// The answer to the settings dialog (New and Edit simulation): its edits in order, its button
/// ("ok" or "cancel"), the run dialog's button exactly when OK runs simulations ("cancel", the
/// only answer: no simulation runs), and the discard question's answer exactly when Cancel asks
/// it ("yes", No being refused).
struct GuiSettingsAnswer
{
    std::vector<GuiSettingsEdit>    edits;
    std::string                     button;
    std::optional<std::string>      run;
    std::optional<GuiConfirmAnswer> discard;

    friend bool operator==(const GuiSettingsAnswer&, const GuiSettingsAnswer&) = default;
};

/// A click on a row of the simulations table (selectSimulations): the simulation's place in the
/// document (the table is never sorted by a scenario) and the key held, "ctrl" (toggles the row),
/// "shift" (extends the selection to it) or "" (a plain click).
struct GuiRowClick
{
    int         row{0};
    std::string with;

    friend bool operator==(const GuiRowClick&, const GuiRowClick&) = default;
};

/// The ids of the simulations table's columns, in its model's order
/// (SimulationPanel.SIMULATION_TABLE_COLUMN_IDS): what columnVisibility and the records name.
inline constexpr std::array<std::string_view, 14> kGuiSimulationColumns{
    "status",        "warnings",           "name",
    "configuration", "simulationStepper",  "launchRodVelocity",
    "apogee",        "deploymentVelocity", "optimumCoastTime",
    "maxVelocity",   "maxAcceleration",    "timeToApogee",
    "flightTime",    "groundHitVelocity"};

// ------------------------------------------------------- the answers of version 4's dialogs
//
// The answers of the Design tab's steps and dialogs (README.md of the tool, "Version 4"), as the
// tool's AppearanceSteps, DesignTab and DesignQuestions take them: each with exactly the members
// its dialog takes (every member but the button optional, applied in the order of the members
// here; a member that gives what the dialog shows already is refused by the tool).

/// The answer to a colour chooser (JColorChooser "Select color" of a colour button): the colour
/// chosen, [r, g, b] (opaque: the chooser has no alpha; nullopt: none chosen), and the button,
/// "ok" or "cancel".
struct GuiColorAnswer
{
    std::optional<std::array<int, 3>> rgb;
    std::string                       button;

    friend bool operator==(const GuiColorAnswer&, const GuiColorAnswer&) = default;
};

/// The value member an edit of the Appearance tab sets its widget with.
enum class GuiAppearanceValue
{
    CHECKED,  ///< "checked": a check box set to it
    ITEM,     ///< "item": a combo box's item
    COLOR,    ///< "color": a colour button clicked, its colour chooser answered
    FILE,     ///< "file": Select file clicked, its file chooser answered
    TEXT,     ///< "text" (and "unit"): a spinner typed after the unit chosen in its selector
    CLICK,    ///< "click": a button clicked ("click": true)
};

/// A widget of the Appearance tab that an edit sets: the name of OpenRocket's field or local
/// variable (QtRocket's widget has it as its object name), whether it is a widget of a side (the
/// 3D section of the outside or the inside appearance: the edit names its "side"), its value
/// member, and for a combo box its items (separated by blanks; "" for the texture box, whose
/// items are the document's decal images and null for "<none>").
struct GuiAppearanceField
{
    std::string_view   name;
    bool               sided{false};
    GuiAppearanceValue value{GuiAppearanceValue::CHECKED};
    std::string_view   items;
};

/// The widgets of the Appearance tab an edit sets (AppearanceSteps' TAB_FIELDS and SIDE_FIELDS):
/// the 2D figure style's, the 3D appearance's own and those of each side.
inline constexpr std::array kGuiAppearanceFields{
    GuiAppearanceField{
        .name = "colorDefault", .sided = false, .value = GuiAppearanceValue::CHECKED, .items = ""},
    GuiAppearanceField{
        .name = "saveAsDefault", .sided = false, .value = GuiAppearanceValue::CLICK, .items = ""},
    GuiAppearanceField{.name  = "figureColorButton",
                       .sided = false,
                       .value = GuiAppearanceValue::COLOR,
                       .items = ""},
    GuiAppearanceField{.name  = "LineStyle",
                       .sided = false,
                       .value = GuiAppearanceValue::ITEM,
                       .items = "SOLID DASHED DOTTED DASHDOT"},
    GuiAppearanceField{
        .name = "customInside", .sided = false, .value = GuiAppearanceValue::CHECKED, .items = ""},
    GuiAppearanceField{.name  = "edgesComboBox",
                       .sided = false,
                       .value = GuiAppearanceValue::ITEM,
                       .items = "outside inside"},
    GuiAppearanceField{.name  = "materialDefault",
                       .sided = true,
                       .value = GuiAppearanceValue::CHECKED,
                       .items = ""},
    GuiAppearanceField{
        .name = "textureDropDown", .sided = true, .value = GuiAppearanceValue::ITEM, .items = ""},
    GuiAppearanceField{
        .name = "chooseTextureBtn", .sided = true, .value = GuiAppearanceValue::FILE, .items = ""},
    GuiAppearanceField{
        .name = "colorButton", .sided = true, .value = GuiAppearanceValue::COLOR, .items = ""},
    GuiAppearanceField{
        .name = "ScaleX", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{
        .name = "ScaleY", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{
        .name = "Shine", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{
        .name = "OffsetU", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{
        .name = "OffsetV", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{
        .name = "Opacity", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{
        .name = "Rotation", .sided = true, .value = GuiAppearanceValue::TEXT, .items = ""},
    GuiAppearanceField{.name  = "OpacityAffectsTexture",
                       .sided = true,
                       .value = GuiAppearanceValue::CHECKED,
                       .items = ""},
    GuiAppearanceField{.name  = "EdgeMode",
                       .sided = true,
                       .value = GuiAppearanceValue::ITEM,
                       .items = "REPEAT MIRROR CLAMP STICKER"},
};

/// The field of kGuiAppearanceFields named @p name; nullptr for none.
[[nodiscard]] const GuiAppearanceField* guiAppearanceField(std::string_view name) noexcept;

/// One edit of the Appearance tab (an appearance step's "edit"): the widget, its side
/// ("outside" or "inside" for a widget of a side, "" otherwise) and the member of its value
/// (the others keep their defaults).
struct GuiAppearanceEdit
{
    std::string field;
    std::string side;
    /// checked: the check box's state.
    bool checked{false};
    /// item: a Java enum constant's name, "outside" or "inside" (edgesComboBox), a decal image's
    /// name (textureDropDown: "decals/small.png"; nullopt for "<none>").
    std::optional<std::string> item;
    /// color: the colour chooser's answer.
    GuiColorAnswer color;
    /// file: Select file's file chooser's answer (a path relative to the repository's root).
    GuiFileAnswer file;
    /// text: the text typed, after the unit chosen in the spinner's unit selector (nullopt for a
    /// spinner without one: ScaleX, ScaleY, OffsetU, OffsetV).
    std::string                text;
    std::optional<std::string> unit;

    friend bool operator==(const GuiAppearanceEdit&, const GuiAppearanceEdit&) = default;
};

/// The scopes of the scale dialog by their ids, in the order of its "Scale:" box
/// (ScaleDialog.init(): the rocket, the selection and its subcomponents, the selection only).
inline constexpr std::array<std::string_view, 3> kGuiScaleScopes{"rocket", "subselection",
                                                                 "selection"};

/// The answer to the scale dialog (Edit > Scale..., Scale Fin): the scope (one of
/// kGuiScaleScopes), the multiplier ("Scaling to apply", in its unit: "150" "%"), "Scale from" and
/// "to", the boxes "Update explicit mass values" and "Scale component offsets", and the button,
/// "scale" or "cancel".
struct GuiScaleAnswer
{
    std::optional<std::string>   scope;
    std::optional<GuiTypedValue> multiplier;
    std::optional<GuiTypedValue> from;
    std::optional<GuiTypedValue> to;
    std::optional<bool>          scaleMass;
    std::optional<bool>          scaleOffsets;
    std::string                  button;

    friend bool operator==(const GuiScaleAnswer&, const GuiScaleAnswer&) = default;
};

/// The answer to the custom material dialog (a material combo's "Add custom material", the
/// Materials page's New and Edit): the name field's text, the type box's item ("BULK", "SURFACE",
/// "LINE": only where the dialog has the box, New of the Materials page), the density and the
/// shear modulus typed, the group's database name ("Custom", "Plastics", "Foams", ...), the box
/// "Add material to database", and the button, "ok" or "cancel".
struct GuiCustomMaterialAnswer
{
    std::optional<std::string>   name;
    std::optional<std::string>   type;
    std::optional<GuiTypedValue> density;
    std::optional<GuiTypedValue> shearModulus;
    std::optional<std::string>   group;
    std::optional<bool>          addToDatabase;
    std::string                  button;

    friend bool operator==(const GuiCustomMaterialAnswer&,
                           const GuiCustomMaterialAnswer&) = default;
};

/// What an action of the Materials page does.
enum class GuiMaterialsActionKind
{
    SELECT_ROW,       ///< "select": a click on the row of a material (the table never sorted)
    NEW_MATERIAL,     ///< "new": New, the custom material dialog answered
    EDIT_MATERIAL,    ///< "edit": Edit of the selected row, the custom material dialog answered
    DELETE_MATERIAL,  ///< "delete": Delete of the selected row, its in-use message answered
    REVERT_ALL,       ///< "revertAll": Revert all, its question answered
};

/// One action of the Materials page, with the members of its kind (the others keep their
/// defaults).
struct GuiMaterialsAction
{
    GuiMaterialsActionKind kind{GuiMaterialsActionKind::SELECT_ROW};
    /// select: the material's name and type ("BULK", "SURFACE", "LINE").
    std::string material;
    std::string type;
    /// new, edit: the custom material dialog's answer.
    GuiCustomMaterialAnswer custom;
    /// delete: the answer to the message that the material is in use ("ok"), exactly when it
    /// shows.
    std::optional<GuiConfirmAnswer> message;
    /// revertAll: the answer to its question ("yes" or "no").
    GuiConfirmAnswer revertAll;

    friend bool operator==(const GuiMaterialsAction&, const GuiMaterialsAction&) = default;
};

/// The answer to Edit > Preferences on its Materials tab: the page's actions in order, then the
/// button, "ok" (bug 82: OpenRocket's Cancel re-imports the preferences' snapshot).
struct GuiMaterialsAnswer
{
    std::vector<GuiMaterialsAction> actions;
    std::string                     button;

    friend bool operator==(const GuiMaterialsAnswer&, const GuiMaterialsAnswer&) = default;
};

/// What an edit of the display settings dialog (View settings) does.
enum class GuiDisplayEditKind
{
    COLOR,  ///< a colour button ("color2DButton", "textColor2DButton"; v5 also "color3DButton",
            ///< "textColor3DButton"), its chooser answered
    RESET,  ///< a reset button ("reset2DBgButton", "reset2DTextButton"; v5 also
            ///< "reset3DBgButton", "reset3DTextButton")
    SAVE_AS_DEFAULT,  ///< "saveAsDefault": Save as Default, its question and message answered
    ITEM,             ///< "renderQualityCombo": the level of detail chosen (v5)
    CHECK,  ///< a check box of "3D Rendering" or the Advanced tab (kGuiDisplay3DCheckBoxes; v5)
};

/// One edit of the display settings dialog: its kind, the widget's Java field name ("field"), and
/// the members of its kind (the others keep their defaults). The 3D controls (version 5) are
/// brought into view first (their tab selected), as a user does.
struct GuiDisplayEdit
{
    GuiDisplayEditKind kind{GuiDisplayEditKind::COLOR};
    std::string        field;
    /// color: the colour chooser's answer.
    GuiColorAnswer color;
    /// saveAsDefault: the question's answer ("yes" or "no") and the confirmation's ("ok"),
    /// exactly after yes.
    GuiConfirmAnswer                confirm;
    std::optional<GuiConfirmAnswer> message;
    /// item (version 5): the level of detail, a RenderQuality constant's name
    /// (kGuiRenderQualities).
    std::string item;
    /// check (version 5): the state the check box is clicked into.
    bool checked{false};

    friend bool operator==(const GuiDisplayEdit&, const GuiDisplayEdit&) = default;
};

/// The answer to the display settings dialog: its edits in order and its button, "ok" or
/// "cancel".
struct GuiDisplaySettingsAnswer
{
    std::vector<GuiDisplayEdit> edits;
    std::string                 button;

    friend bool operator==(const GuiDisplaySettingsAnswer&,
                           const GuiDisplaySettingsAnswer&) = default;
};

/// The answer to the save chooser of Save decal images..., which opens the run's empty export
/// directory: "save" with the file name typed (one image), "open" with the directory chosen ("."
/// for the export directory itself, or the name of a directory in it; several images), or
/// "cancel".
struct GuiSaveChooserAnswer
{
    std::string button;
    std::string file;
    std::string directory;

    friend bool operator==(const GuiSaveChooserAnswer&, const GuiSaveChooserAnswer&) = default;
};

/// The answer to File > Save decal images...: the images ticked in the selection dialog (nullopt:
/// as it opens, every image ticked), its button ("ok" or "cancel"), the save chooser's answer
/// (exactly after ok) and the answers to the overwrite questions in order (FileHelper's "yes" or
/// "no" for one image, OverwritePrompter's "overwrite", "overwriteAll" or "cancel" for several).
struct GuiExportDecalsAnswer
{
    std::optional<std::vector<std::string>> decals;
    std::string                             button;
    std::optional<GuiSaveChooserAnswer>     chooser;
    std::vector<GuiConfirmAnswer>           overwrite;

    friend bool operator==(const GuiExportDecalsAnswer&, const GuiExportDecalsAnswer&) = default;
};

// ------------------------------------------------------- the steps of version 5
//
// The steps of the design view's 3D view (README.md of the tool, "Version 5"), as the tool's
// Scenario and DesignView3D take them.

/// A click on the 3D view (click3D): a click of the left button at a point whose pick is the
/// component @c path (each GUI finds the point through its own camera and picker), or with no path
/// at a point where nothing is picked; @c with the key held, "shift" or "ctrl" ("" for none); a
/// double click (@c doubleClick), made on a component without a key held, whose configuration
/// dialog the answer's button closes ("ok"). A click on nothing holds no key (Scenario.click3D):
/// OpenRocket's Shift+click on nothing leaves its click pending, and its Ctrl+click on nothing
/// clears the selection (its scene takes Ctrl as a plain click), where QtRocket's multi-select
/// click on nothing changes nothing.
struct GuiClick3D
{
    std::optional<GuiComponentPath> path;
    std::string                     with;
    bool                            doubleClick{false};
    /// The configuration dialog's button that closes it, "ok" (a double click's only).
    std::string dialogButton;

    friend bool operator==(const GuiClick3D&, const GuiClick3D&) = default;
};

/// The selection after @p click when @p before was selected, by QtRocket's rules
/// (RocketPanel::sceneClicked(): OpenRocket's RocketPanel rules given the clicked component alone,
/// bugs 119 and 120 fixed; the tool's DesignView3D.expectedSelection() checks OpenRocket's tree
/// against them): a plain click selects its component unless it is selected already (then the
/// selection stays), a click on nothing clears the selection, Shift or Ctrl toggles the component
/// (added at the end, or taken out), a double click selects the component alone.
[[nodiscard]] std::vector<GuiComponentPath> guiSelectionAfterClick(
    const std::vector<GuiComponentPath>& before, const GuiClick3D& click);

/// One edit of the Graphics page (a graphics step's answer): the control by the page's local
/// variable ("field": one of kGuiGraphicsBoxes, "renderQualityCombo" or
/// "dragSensitivitySpinner") and the member of its kind (the others keep their defaults).
struct GuiGraphicsEdit
{
    std::string field;
    /// A check box: the state it is clicked into.
    bool checked{false};
    /// renderQualityCombo: the default level of detail, a RenderQuality constant's name.
    std::string item;
    /// dragSensitivitySpinner: the text typed and committed (kGuiDragSensitivityMinimum to
    /// kGuiDragSensitivityMaximum).
    std::string text;

    friend bool operator==(const GuiGraphicsEdit&, const GuiGraphicsEdit&) = default;
};

/// The answer to Edit > Preferences on its Graphics tab: the page's edits in order, then the
/// button, "ok" (bug 123: OpenRocket's Cancel leaves the open 3D views with the discarded live
/// settings).
struct GuiGraphicsAnswer
{
    std::vector<GuiGraphicsEdit> edits;
    std::string                  button;

    friend bool operator==(const GuiGraphicsAnswer&, const GuiGraphicsAnswer&) = default;
};

// ------------------------------------------------------- the steps of version 6
//
// The steps of the analysis tools (README.md of the tool, "Version 6"), as the tool's Scenario,
// AnalysisTools, MonteCarloSetup, ComponentAnalysisConditions and RocketOptimization take them:
// each answer with exactly the members its dialog takes, applied in the order of its members here.

/// The window names of the open dialogs of the Tools menu (a record's "open").
inline constexpr std::string_view kGuiCustomExpressionsWindow = "CustomExpressionDialog";
inline constexpr std::string_view kGuiOptimizationWindow      = "GeneralOptimizationDialog";

/// What an edit of the Expression Builder's expression field does.
enum class GuiExpressionEditKind
{
    TEXT,      ///< "text": the field's whole text selected and the text typed over it
    TYPE,      ///< "type": the text typed at the field's caret
    OPERATOR,  ///< "operator": Insert Operator, the selector's row of the operator, Insert
    VARIABLE,  ///< "variable": Insert Variable, the selector's row of the symbol, Insert
};

/// One edit of the expression field: its kind and its text (the text typed; the operator as the
/// Operator Selector's first column shows it, "*", "abs()"; the variable's symbol, "h").
struct GuiExpressionEdit
{
    GuiExpressionEditKind kind{GuiExpressionEditKind::TYPE};
    std::string           text;

    friend bool operator==(const GuiExpressionEdit&, const GuiExpressionEdit&) = default;
};

/// The answer to the Expression Builder (New expression, a row's Edit): the texts typed over the
/// name, symbol and unit fields (nullopt: left as they show), the expression field's edits in
/// order, and the button, "ok" or "cancel".
struct GuiExpressionBuilderAnswer
{
    std::optional<std::string>     name;
    std::optional<std::string>     symbol;
    std::optional<std::string>     unit;
    std::vector<GuiExpressionEdit> expression;
    std::string                    button;

    friend bool operator==(const GuiExpressionBuilderAnswer&,
                           const GuiExpressionBuilderAnswer&) = default;
};

/// The parameters of the Monte Carlo setup dialog's table by the saver's names
/// (OpenRocketSaver.enumToXMLName(), QtRocket's orkName()), in its order (MonteCarloParameter):
/// what a Monte Carlo edit names a row by.
inline constexpr std::array<std::string_view, 13> kGuiMonteCarloParameters{
    "windspeed",     "winddirection", "airdensity",     "launchguideangle", "launchguidedirection",
    "totalmass",     "cgaxial",       "axialdrag",      "normalforce",      "thrust",
    "ignitiondelay", "recoverydrag",  "deploymentdelay"};

/// The distributions by the saver's names, in their order (MonteCarloDistribution).
inline constexpr std::array<std::string_view, 3> kGuiMonteCarloDistributions{"normal", "uniform",
                                                                             "lognormal"};

/// One edit of the Monte Carlo setup dialog's "Input spreads" table: the row's parameter (one of
/// kGuiMonteCarloParameters) and exactly one of the distribution chosen in its Distribution cell
/// (one of kGuiMonteCarloDistributions) and the text typed into its Spread cell (in the row's
/// unit).
struct GuiMonteCarloEdit
{
    std::string                parameter;
    std::optional<std::string> distribution;
    std::optional<std::string> spread;

    friend bool operator==(const GuiMonteCarloEdit&, const GuiMonteCarloEdit&) = default;
};

/// The answer to the Monte Carlo setup dialog (the tab's Monte Carlo button): the run count typed
/// into "Dispersed runs", the seed typed over "Master seed" (nullopt: left as it shows), the
/// table's edits in order, and the button, "close" (no analysis runs).
struct GuiLandingDispersionAnswer
{
    std::optional<std::string>     runs;
    std::optional<std::string>     seed;
    std::vector<GuiMonteCarloEdit> edits;
    std::string                    button;

    friend bool operator==(const GuiLandingDispersionAnswer&,
                           const GuiLandingDispersionAnswer&) = default;
};

/// The conditions of the component analysis dialog's General tab by their models' properties, in
/// its order: the wind direction, the angle of attack, the Mach number and the roll rate.
inline constexpr std::array<std::string_view, 4> kGuiConditionFields{"Theta", "AOA", "Mach",
                                                                     "RollRate"};

/// One edit of the General tab: the Worst toggle clicked into @c worst, or a condition (@c field,
/// one of kGuiConditionFields) typed after its unit chosen.
struct GuiConditionEdit
{
    std::optional<bool> worst;
    std::string         field;
    std::string         text;
    std::string         unit;

    friend bool operator==(const GuiConditionEdit&, const GuiConditionEdit&) = default;
};

/// The answer to Tools > Component analysis: its General tab's edits in order and its button,
/// "close" (the step opens the dialog, answers it and closes it).
struct GuiComponentAnalysisAnswer
{
    std::vector<GuiConditionEdit> edits;
    std::string                   button;

    friend bool operator==(const GuiComponentAnalysisAnswer&,
                           const GuiComponentAnalysisAnswer&) = default;
};

/// The goals of the Rocket optimization dialog by their ids (GeneralOptimizationDialog's GOAL_*).
inline constexpr std::array<std::string_view, 3> kGuiOptimizationGoals{"maximize", "minimize",
                                                                       "seek"};

/// What an edit of the Rocket optimization dialog's settings does.
enum class GuiOptimizationEditKind
{
    ADD_MODIFIER,       ///< "addModifier": the tree's node of a component's modifier, then Add
    RANGE,              ///< "range": a Minimum or Maximum cell of the table typed
    SIMULATION,         ///< "simulation": the "Optimize simulation:" box's item
    PARAMETER,          ///< "parameter": the "Optimized value:" box's item
    GOAL,               ///< "goal": the "Optimization goal:" box's item by its id
    SEEK,               ///< "seek": the sought value typed after its unit chosen
    MINIMUM_STABILITY,  ///< "minimumStability": its box clicked, or its spinner typed
    MAXIMUM_STABILITY,  ///< "maximumStability": its box clicked, or its spinner typed
};

/// One edit of the Rocket optimization dialog, with the members of its kind (the others keep
/// their defaults).
struct GuiOptimizationEdit
{
    GuiOptimizationEditKind kind{GuiOptimizationEditKind::ADD_MODIFIER};
    /// addModifier: the component (a component path) and the modifier's name as the tree shows it
    /// ("Length").
    GuiComponentPath component;
    std::string      modifier;
    /// range: the table's row (0 the first) and its column, "min" or "max".
    int         row{0};
    std::string column;
    /// range, seek, a stability spinner: the text typed; seek and a stability spinner: the unit
    /// chosen first.
    std::string text;
    std::string unit;
    /// simulation, parameter: the box's item; goal: one of kGuiOptimizationGoals.
    std::string item;
    /// A stability box: the state it is clicked into (nullopt for its spinner).
    std::optional<bool> checked;

    friend bool operator==(const GuiOptimizationEdit&, const GuiOptimizationEdit&) = default;
};

/// A click on a cell of the current sub-tab's table (selectCells).
struct GuiCell
{
    /// The configuration's place among the rocket's (0 the first).
    int row{0};
    /// The component of the column; nullopt for column 0 (the configuration names).
    std::optional<GuiComponentPath> column;
    /// The key held: "ctrl" (toggles the cell), "shift" (extends the selection to it), or ""
    /// (a plain click).
    std::string with;
};

/// One step of the scenario, with the members its kind takes (the others keep their defaults).
struct GuiScenarioStep
{
    std::size_t index{0};
    GuiStepKind kind{GuiStepKind::NEW};
    std::string note;
    /// select: the rows clicked.
    std::vector<GuiComponentPath> paths;
    /// add: the Java class of the button ("NoseCone").
    std::string component;
    /// type, choose, check: the Java property name of the dialog field ("Length"; the Automatic
    /// check box beside a spinner is "<property>Automatic"); addCustomMaterial: the property of
    /// the material combo ("Material", "LineMaterial", "FilletMaterial").
    std::string field;
    /// type, editPoint: the text typed.
    std::string text;
    /// type, editPoint: the unit chosen in the field's unit selector before typing (the unit of
    /// the table's column for editPoint), none for a field without one.
    std::optional<std::string> unit;
    /// choose: the item, the name of a Java enum constant or of a material.
    std::string item;
    /// check, mountCheck: the state the check box gets.
    bool checked{false};
    /// editPoint, insertPoint: the row of the fin point table.
    int row{0};
    /// editPoint: "X" or "Y"; columnVisibility: the column's id (kGuiSimulationColumns).
    std::string column;
    /// button: the button.
    std::string button;
    /// chooseFile: the file name typed; open: the design file, a path relative to the
    /// repository's root (guiRepositoryFile()).
    std::string file;
    /// tab: "design" or "flightConfiguration" (and "simulations" in version 3); configTab:
    /// "motors", "recovery" or "stages".
    std::string tab;
    /// selectCells: the cells clicked, in order (at least one).
    std::vector<GuiCell> cells;
    /// mountCheck: the motor mount whose check box is set.
    GuiComponentPath mount;
    /// The answer to the step's question: required for renameConfiguration, selectMotor,
    /// selectIgnition, selectDeployment and selectSeparation, left out for a newConfiguration
    /// that asks nothing (New on a design without motor mounts, say).
    std::optional<GuiAnswer> answer;
    /// selectSimulations: the rows clicked, in order (none: a click below the last row, which
    /// clears the selection).
    std::vector<GuiRowClick> rows;
    /// columnVisibility: whether the column gets shown.
    bool visible{false};
    /// newSimulation, editSimulation: the answer to the settings dialog (its "answer").
    std::optional<GuiSettingsAnswer> settings;
    /// deleteSimulations, cutSimulations: the answer to the delete confirmation (its "answer"),
    /// left out once its "Do not ask me again" was ticked.
    std::optional<GuiConfirmAnswer> confirm;
    /// Version 4. appearance: the edit of the Appearance tab (its "edit").
    std::optional<GuiAppearanceEdit> appearance;
    /// scale, scaleFin: the answer to the scale dialog.
    std::optional<GuiScaleAnswer> scale;
    /// addCustomMaterial: the answer to the custom material dialog.
    std::optional<GuiCustomMaterialAnswer> customMaterial;
    /// materials: the Materials page's actions and button.
    std::optional<GuiMaterialsAnswer> materials;
    /// viewSettings: the answer to the display settings dialog.
    std::optional<GuiDisplaySettingsAnswer> viewSettings;
    /// exportDecals: the answers of Save decal images...
    std::optional<GuiExportDecalsAnswer> exportDecals;
    /// Version 5. selectView and zoomLevel name their entry in @c item (kGuiViewTypes,
    /// kGuiZoomLevels), panView its state in @c checked. click3D: the click.
    std::optional<GuiClick3D> click3D;
    /// key: "F" or "Escape".
    std::string key;
    /// graphics: the Graphics page's edits and button.
    std::optional<GuiGraphicsAnswer> graphics;
    /// Version 6. editExpression, deleteExpression, moveExpression name their row (0 the first,
    /// the document's order) in @c row. newExpression, editExpression: the Expression Builder's
    /// answer.
    std::optional<GuiExpressionBuilderAnswer> builder;
    /// moveExpression: "up" or "down".
    std::string direction;
    /// landingDispersion: the Monte Carlo setup dialog's answer.
    std::optional<GuiLandingDispersionAnswer> landingDispersion;
    /// componentAnalysis: the component analysis dialog's answer.
    std::optional<GuiComponentAnalysisAnswer> componentAnalysis;
    /// optimizationSetup: the Rocket optimization dialog's edits, in order (at least one).
    std::vector<GuiOptimizationEdit> optimizationEdits;
};

/// The scenario of scenario.json.
struct GuiScenario
{
    /// 1, 2, 3, 4, 5 or 6.
    int                          schemaVersion{1};
    std::string                  title;
    std::vector<GuiScenarioStep> steps;
};

/// Parses scenario.json of any version: its schema, every step a step of its version with
/// exactly the members its kind takes (a "note" is allowed everywhere), each of the right type
/// (an answer with the members of its question; in version 3 the answers of the settings
/// dialog, its wind editor, CSV import and lookup dialog, and the confirmations, as the tool's
/// SimulationQuestions takes them; in version 4 the edits of the Appearance tab and the answers
/// of the Design tab's dialogs, as AppearanceSteps, DesignTab and DesignQuestions take them), the
/// first step File > New (version 1) or File > Open (versions 2 to 4, and only there)
/// (ErrorCode::PARSE otherwise). In version 4 also the rules of the tool's session that a
/// scenario shows without OpenRocket: the steps of the configuration dialog
/// (isGuiConfigDialogStep()) only while Edit's dialog is open, type, choose and check only in
/// Save as's design information dialog, Select same colour and Scale on the window's design tab,
/// and the answers that meet the OpenRocket bugs the tool refuses whatever the design (README.md
/// of the tool, "QtRocket's fixes of OpenRocket's bugs (version 4)": "Use default appearance" of
/// the inside, bug 60; a material without a name, 78; Cancel of the Materials page, 82; a value
/// typed in kg/cm3, 99; an export of two images of one base name, 66), and an edit of the
/// Appearance tab in the dialog Edit opened for a select step of several paths (QtRocket's
/// multi-component edit keeps each component's own values, U3; bug 59 among them). In version 5
/// also the steps of the design view's 3D view (as the tool's Scenario.click3D and DesignView3D
/// take them: a view, a zoom level and a key of their lists, the form of a click), View settings'
/// 3D edits (in version 5 only), the Graphics page's edits, and the rules the scenario shows
/// without OpenRocket: a click, a zoom step, a key and the pan toggle need a 3D view shown (a
/// window opens on kGuiInitialView), a view, a pan state and an Escape that would change nothing
/// are refused (choosing a 2D view turns the pan mode off), a Shift+click on a selected component
/// of a selection of several (bug 119: OpenRocket takes another one out; the selection is followed
/// through guiSelectionAfterClick() where the scenario tells it), the Graphics page's Cancel (bug
/// 123) and a drag sensitivity outside kGuiDragSensitivityMinimum to kGuiDragSensitivityMaximum
/// (bug 124). The tool checks the rest at run time (a zoom level the selector shows already, a
/// click after which OpenRocket's selection differs from QtRocket's rules, bug 120). In version 6
/// (on version 4's design view: the steps of version 5 are none of its, nor View settings' 3D
/// controls) also the steps of the analysis tools and the settings dialog's edits of the
/// simulation extensions (as the tool's Scenario, AnalysisTools, MonteCarloSetup,
/// ComponentAnalysisConditions and RocketOptimization take them), and the rules the scenario
/// shows without OpenRocket: a dialog of the Tools menu (Custom expressions, Rocket optimization)
/// takes its own steps only while it is open, and they need it open; the Monte Carlo button needs
/// the window's tab "simulations"; the Expression Builder's OK after an insertion not followed by
/// a typed character (bug 148), with a symbol of other than ASCII letters and '_' (bug 147) or
/// named like a function (bug 146), or with '&', '<' or '>' in a name, unit or typed expression
/// (bug 153); Up on the first row; a log-normal distribution on an additive parameter; Worst left
/// on, or the wind direction not typed, at the component analysis' Close; Start without a chosen
/// modifier; a range or a stability limit changed after a run in the dialog (bug 164); the
/// settings dialog's Cancel after an edit of the extensions (QtRocket's Cancel undoes it,
/// OpenRocket's keeps it) and an undo or a redo after one (bug 137). The tool checks the rest at
/// run time (the rows and the types of the design: bugs 144, 145, 162, 163, 167; a value outside
/// a field's bounds; a step that changes nothing).
[[nodiscard]] Result<GuiScenario> parseGuiScenario(std::string_view text);

/// The files the answers of @p scenario name (the wind imports' and the lookup dialog's file
/// choosers'; in version 4 the textures' Select file), in the order of the steps, paths relative
/// to the repository's root.
[[nodiscard]] std::vector<std::string> guiScenarioAnswerFiles(const GuiScenario& scenario);

/// The kinds of the questions the answer of @p step asks, in the order they open (the settings
/// dialog, the dialogs of its edits, the run dialog or the discard question; the delete
/// confirmation): what the record of the step lists, for a step of the simulations tab; none for
/// another step.
[[nodiscard]] std::vector<GuiQuestionKind> guiSimulationStepQuestions(const GuiScenarioStep& step);

/// The kinds of the questions the answer of @p step asks, in the order they open, for a step of
/// the Design tab (version 4; none for another step): an appearance edit's colour chooser or file
/// chooser; the custom material dialog; the scale dialog; the Materials page, then per action the
/// custom material dialog of New and Edit, the in-use message of Delete, Revert all's question;
/// the display settings, then per edit the colour chooser, Save as Default's question and its
/// message; the decal selection, the save chooser after its OK, the overwrite questions; and in
/// version 5 the Graphics page (its edits ask nothing; a double click's configuration dialog is
/// the record's designView.doubleClick, no question; View settings' 3D colours ask the colour
/// chooser as the 2D ones).
[[nodiscard]] std::vector<GuiQuestionKind> guiDesignStepQuestions(const GuiScenarioStep& step);

/// The kinds of the questions the answer of @p step asks, in the order they open, for a step of
/// the analysis tools (version 6; none for another step): the Expression Builder of New expression
/// and Edit, then per edit of its expression the Operator or the Variable Selector; the Monte
/// Carlo setup dialog; the component analysis dialog. The configurators of the settings dialog's
/// edits of the extensions are guiSimulationStepQuestions()'s (after the settings dialog, one per
/// edit that answers one, before the run dialog).
[[nodiscard]] std::vector<GuiQuestionKind> guiAnalysisStepQuestions(const GuiScenarioStep& step);

/// The state of the Undo or Redo action: its text ("Undo (Add Nose Cone)") and whether it is
/// enabled.
struct GuiActionState
{
    std::string text;
    bool        enabled{false};

    friend bool operator==(const GuiActionState&, const GuiActionState&) = default;
};

/// What the motor chooser showed: the search text, the number of rows of its table, the selected
/// thrust curve (nullopt for none), the delay box's text (nullopt for none), the delay and the
/// nozzle exit diameter (in s and m, Java's Double.toString: "Infinity" for Plugged).
struct GuiChooserState
{
    std::string                search;
    int                        rows{0};
    std::optional<GuiMotor>    motor;
    std::optional<std::string> delayText;
    std::string                delay;
    std::string                nozzleExitDiameter;

    friend bool operator==(const GuiChooserState&, const GuiChooserState&) = default;
};

/// A sub-tab of the tab ("motors", its title and whether it is enabled), or a tab of the settings
/// dialog (an id of kGuiSettingsTabs, its title, whether it is enabled).
struct GuiConfigTabState
{
    std::string tab;
    std::string title;
    bool        enabled{false};

    friend bool operator==(const GuiConfigTabState&, const GuiConfigTabState&) = default;
};

/// A row of the simulation options tab's extensions (version 6): its label (the extension's name)
/// and its buttons by their icons, "configure", "help", "delete".
struct GuiExtensionRowState
{
    std::string              name;
    std::vector<std::string> buttons;

    friend bool operator==(const GuiExtensionRowState&, const GuiExtensionRowState&) = default;
};

/// A submenu of "Copy extension" (version 6): its simulation's name and its items' texts (the
/// simulation's extensions' names).
struct GuiCopyMenuState
{
    std::string              simulation;
    std::vector<std::string> extensions;

    friend bool operator==(const GuiCopyMenuState&, const GuiCopyMenuState&) = default;
};

/// What the simulation options tab showed of the extensions (version 6): the rows, the line shown
/// without extensions ("No simulation extensions defined"; nullopt with some), and the "Copy
/// extension" submenu (nullopt while no simulation has an extension).
struct GuiExtensionsPanelState
{
    std::vector<GuiExtensionRowState>            rows;
    std::optional<std::string>                   empty;
    std::optional<std::vector<GuiCopyMenuState>> copyMenu;

    friend bool operator==(const GuiExtensionsPanelState&,
                           const GuiExtensionsPanelState&) = default;
};

/// What the settings dialog showed (version 3): its title (with "* " once the simulation
/// changed), the name field, the configuration box's item, the status label (OpenRocket's HTML),
/// the current tab's id, every tab, and the multi-simulation edit's label (nullopt in a single
/// edit); in version 6 also the simulation options tab's extensions (nullopt before).
struct GuiSettingsDialogState
{
    std::string                            title;
    std::string                            name;
    std::string                            configuration;
    std::string                            status;
    std::string                            tab;
    std::vector<GuiConfigTabState>         tabs;
    std::optional<std::string>             multiSimEdit;
    std::optional<GuiExtensionsPanelState> extensions;

    friend bool operator==(const GuiSettingsDialogState&, const GuiSettingsDialogState&) = default;
};

/// What the wind editor showed (version 3): its title, the altitude reference's radio button
/// ("MSL" or "AGL") and the lines of the probe tools/openrocket-probes/wind-editor (a "HEADER"
/// line per column, a "ROW" line per level, the "MODEL" line: windTableHeaderLines() and
/// windTableRowLines() of tests/gui/dialogs/simulation/WindEditorTranscript.h).
struct GuiWindEditorState
{
    std::string              title;
    std::string              altitudeReference;
    std::vector<std::string> lines;

    friend bool operator==(const GuiWindEditorState&, const GuiWindEditorState&) = default;
};

/// A row of the CSV import settings as the dialog shows it: its column name, index and unit.
struct GuiCsvColumnState
{
    std::string name;
    int         index{0};
    std::string unit;

    friend bool operator==(const GuiCsvColumnState&, const GuiCsvColumnState&) = default;
};

/// What the CSV import settings showed (version 3): the title, the header box, the rows in the
/// order of kGuiCsvImportRows, and the separator box's item ("SPACE" and "TAB" as it shows
/// them).
struct GuiCsvImportState
{
    std::string                      title;
    bool                             hasHeader{false};
    std::array<GuiCsvColumnState, 4> columns{};
    std::string                      separator;

    friend bool operator==(const GuiCsvImportState&, const GuiCsvImportState&) = default;
};

/// A section of the aerodynamic lookup dialog as it showed it: the summary label's text and tool
/// tip (OpenRocket's HTML, the column list sorted: guiSortedLookupColumns(); nullopt for no
/// tool tip), the title of the text's border, the text, whether it is editable, the separator
/// box's item, and whether Clear and Refresh are enabled.
struct GuiLookupSectionState
{
    std::string                summary;
    std::optional<std::string> summaryToolTip;
    std::string                border;
    std::string                text;
    bool                       editable{false};
    std::string                separator;
    bool                       clearEnabled{false};
    bool                       refreshEnabled{false};

    friend bool operator==(const GuiLookupSectionState&, const GuiLookupSectionState&) = default;
};

/// What the aerodynamic lookup dialog showed (version 3): its title, the selected section
/// ("drag" or "stability") and both sections.
struct GuiLookupState
{
    std::string           title;
    std::string           tab;
    GuiLookupSectionState drag;
    GuiLookupSectionState stability;

    friend bool operator==(const GuiLookupState&, const GuiLookupState&) = default;
};

/// What the scale dialog showed (version 4): the "Scale:" items by their ids (kGuiScaleScopes),
/// the selected one, the multiplier (a fraction: "1.5" for 150 %), "Scale from" and "to" (in m),
/// whether "Update explicit mass values" is enabled and ticked, and "Scale component offsets".
struct GuiScaleDialogState
{
    std::vector<std::string> scopes;
    std::string              scope;
    std::string              multiplier;
    std::string              from;
    std::string              to;
    bool                     massEnabled{false};
    bool                     scaleMass{false};
    bool                     scaleOffsets{false};

    friend bool operator==(const GuiScaleDialogState&, const GuiScaleDialogState&) = default;
};

/// What the custom material dialog showed (version 4): the name field, the type (the type box's
/// item, or the material's type where the dialog has no box) and the box's items (empty without
/// the box), the density and the shear modulus (SI) with the units their fields show, the group's
/// database name, and the box "Add material to database" (nullopt without the box).
struct GuiCustomMaterialState
{
    std::string              name;
    std::string              type;
    std::vector<std::string> types;
    std::string              density;
    std::string              densityUnit;
    std::string              shearModulus;
    std::string              shearModulusUnit;
    std::string              group;
    std::optional<bool>      addToDatabase;

    friend bool operator==(const GuiCustomMaterialState&, const GuiCustomMaterialState&) = default;
};

/// What the Materials page showed (version 4): the texts of the table's rows of the user-defined
/// materials (each row's cells), the selected row's material (nullopt for none), and the enabled
/// state of its buttons by the answers' names ("new", "edit", "delete", "revertAll").
struct GuiMaterialsPageState
{
    std::vector<std::vector<std::string>>    userRows;
    std::optional<std::string>               selected;
    std::map<std::string, bool, std::less<>> buttons;

    friend bool operator==(const GuiMaterialsPageState&, const GuiMaterialsPageState&) = default;
};

/// What the display settings dialog showed of its 3D controls (version 5): the colours of its 3D
/// rows' buttons ([r, g, b, a]) and whether their reset buttons are enabled; the "3D Rendering"
/// box (whether its controls are enabled: live once the design view's 3D view exists, the level of
/// detail's RenderQuality name, the three check boxes) and the Advanced tab (whether its check
/// boxes are enabled, and each one's state).
struct GuiDisplay3DState
{
    std::vector<int> background3D;
    std::vector<int> text3D;
    bool             resetBackground3D{false};
    bool             resetText3D{false};
    bool             renderingEnabled{false};
    std::string      quality;
    bool             shadows{false};
    bool             ambientOcclusion{false};
    bool             roughness{false};
    bool             advancedEnabled{false};
    bool             originAxes{false};
    bool             lightVisualizers{false};
    bool             cameraPointOfInterest{false};
    bool             rotateRocketOnDrag{false};
    bool             scaleCarets{false};

    friend bool operator==(const GuiDisplay3DState&, const GuiDisplay3DState&) = default;
};

/// What the display settings dialog showed (version 4): the colours of its 2D rows' buttons
/// ([r, g, b, a]) and whether their reset buttons are enabled; in version 5 also its 3D controls.
struct GuiDisplaySettingsState
{
    std::vector<int> background;
    std::vector<int> text;
    bool             resetBackground{false};
    bool             resetText{false};
    /// Version 5: the 3D rows, "3D Rendering" and the Advanced tab (nullopt in versions 4 and 6).
    std::optional<GuiDisplay3DState> view3D;

    friend bool operator==(const GuiDisplaySettingsState&,
                           const GuiDisplaySettingsState&) = default;
};

/// A check box as a page showed it: whether it is ticked and whether it is enabled.
struct GuiCheckBoxState
{
    bool checked{false};
    bool enabled{false};

    friend bool operator==(const GuiCheckBoxState&, const GuiCheckBoxState&) = default;
};

/// What the Graphics page's 3D group showed (version 5): its check boxes by the page's local
/// variables (kGuiGraphicsBoxes), the default level of detail (a RenderQuality name) and the drag
/// sensitivity (Java's Double.toString of the spinner's value), each with its enabled state.
struct GuiGraphicsPageState
{
    std::map<std::string, GuiCheckBoxState, std::less<>> boxes;
    std::string                                          quality;
    bool                                                 qualityEnabled{false};
    std::string                                          sensitivity;
    bool                                                 sensitivityEnabled{false};

    friend bool operator==(const GuiGraphicsPageState&, const GuiGraphicsPageState&) = default;
};

/// What the Expression Builder showed (version 6): the texts of its name, symbol, unit and
/// expression fields, its three LEDs ("OK" green or "Bad" red: the name's, the unit's, which
/// stands for the symbol and the unit, and the expression's) and whether OK is enabled.
struct GuiExpressionBuilderState
{
    std::string name;
    std::string symbol;
    std::string unit;
    std::string expression;
    std::string nameLed;
    std::string unitLed;
    std::string expressionLed;
    bool        ok{false};

    friend bool operator==(const GuiExpressionBuilderState&,
                           const GuiExpressionBuilderState&) = default;
};

/// What the Operator or Variable Selector showed (version 6): its table's row count, the selected
/// row's inserted text (the operator, the symbol; nullopt while none is selected) and whether
/// Insert is enabled.
struct GuiSelectorState
{
    int                        rows{0};
    std::optional<std::string> selected;
    bool                       insertEnabled{false};

    friend bool operator==(const GuiSelectorState&, const GuiSelectorState&) = default;
};

/// A field of a configurator (version 6), in the dialog's order: a number row's property (one of
/// kGuiConfiguratorFields), its model's value (SI, Java's Double.toString, or the integer) and the
/// unit its selector shows (nullopt for a count); or the fin set name ("finSetName") and its text.
struct GuiConfiguratorFieldState
{
    std::string                field;
    std::optional<std::string> value;
    std::optional<std::string> unit;
    std::optional<std::string> text;

    friend bool operator==(const GuiConfiguratorFieldState&,
                           const GuiConfiguratorFieldState&) = default;
};

/// A row of the Monte Carlo setup dialog's "Input spreads" table (version 6): its parameter and
/// distribution by the saver's names, its spread in its unit (Java's Double.toString) and the
/// unit.
struct GuiDispersionRowState
{
    std::string parameter;
    std::string distribution;
    std::string spread;
    std::string unit;

    friend bool operator==(const GuiDispersionRowState&, const GuiDispersionRowState&) = default;
};

/// What the Monte Carlo setup dialog showed (version 6): the run count, the seed field's text
/// (nullopt in the dialog as it opened over a simulation without settings: a random seed) and the
/// table's rows in the parameters' order.
struct GuiLandingDispersionState
{
    int                                runs{0};
    std::optional<std::string>         seed;
    std::vector<GuiDispersionRowState> rows;

    friend bool operator==(const GuiLandingDispersionState&,
                           const GuiLandingDispersionState&) = default;
};

/// A condition of the component analysis dialog's General tab (version 6): its property (one of
/// kGuiConditionFields), its model's value (SI, Java's Double.toString) and its unit.
struct GuiConditionFieldState
{
    std::string field;
    std::string value;
    std::string unit;

    friend bool operator==(const GuiConditionFieldState&, const GuiConditionFieldState&) = default;
};

/// What the component analysis dialog's General tab showed (version 6): the Worst toggle and the
/// conditions in its order (the wind direction left out while Worst is on: its value is the
/// worst CP's, last-bit noise).
struct GuiComponentAnalysisState
{
    bool                                worst{false};
    std::vector<GuiConditionFieldState> fields;

    friend bool operator==(const GuiComponentAnalysisState&,
                           const GuiComponentAnalysisState&) = default;
};

/// A question as it opened, with the members of its kind (the others keep their defaults). Every
/// number is a text, as Java 17's Double.toString writes it.
struct GuiQuestion
{
    GuiQuestionKind kind{GuiQuestionKind::MOTOR};
    /// The dialog's title.
    std::string title;
    /// The value dialogs: the radio button selected ("all" or "this"), the texts of the two radio
    /// buttons, the event (a Java enum constant's name) and the delay (in s).
    std::string scope;
    std::string defaultText;
    std::string overrideText;
    std::string event;
    std::string delay;
    /// Deployment and separation: the altitude (in m), whether its field is enabled, and the
    /// event combo box's items.
    std::string              altitude;
    bool                     altitudeEnabled{false};
    std::vector<std::string> events;
    /// Rename: the name field's text (the configuration's raw name).
    std::string name;
    /// Message: its text.
    std::string text;
    /// The motor chooser as it opened, and as the answer left it (before its button).
    GuiChooserState shown;
    GuiChooserState answered;
    /// Version 3. The settings dialog ("simulation") as it opened and as its answer left it
    /// (before its button).
    GuiSettingsDialogState settingsShown;
    GuiSettingsDialogState settingsAnswered;
    /// The run dialog: the names of the simulations it was to run.
    std::vector<std::string> simulations;
    /// A confirmation: the texts of its message in order, the texts of its check boxes and of its
    /// buttons.
    std::vector<std::string> message;
    std::vector<std::string> checkBoxes;
    std::vector<std::string> buttons;
    /// The wind editor as it opened and as its answer left it.
    GuiWindEditorState windShown;
    GuiWindEditorState windAnswered;
    /// The CSV import settings as they opened and as the answer left them.
    GuiCsvImportState csvShown;
    GuiCsvImportState csvAnswered;
    /// A file chooser: the file chosen (relative to the repository's root) when it was approved;
    /// the decal export's save chooser (version 4): the file name its answer typed.
    std::optional<std::string> file;
    /// The lookup dialog as it opened and as its answer left it.
    GuiLookupState lookupShown;
    GuiLookupState lookupAnswered;
    /// Version 4. A colour chooser: its colour as it opened and as the answer left it ([r, g, b,
    /// a]).
    std::vector<int> colorShown;
    std::vector<int> colorAnswered;
    /// The scale dialog as it opened and as its answer left it.
    GuiScaleDialogState scaleShown;
    GuiScaleDialogState scaleAnswered;
    /// The custom material dialog: its bold headings ("<html><b>Add a custom material:"), its
    /// fields as it opened and as the answer left them.
    std::vector<std::string> headings;
    GuiCustomMaterialState   materialShown;
    GuiCustomMaterialState   materialAnswered;
    /// The Materials page as it opened and as its actions left it.
    GuiMaterialsPageState pageShown;
    GuiMaterialsPageState pageAnswered;
    /// The display settings dialog as it opened and as its answer left it.
    GuiDisplaySettingsState displayShown;
    GuiDisplaySettingsState displayAnswered;
    /// The decal selection dialog: its rows' image names, the ticked ones as it opened and as the
    /// answer left them.
    std::vector<std::string> decals;
    std::vector<std::string> decalsSelected;
    std::vector<std::string> decalsAnswered;
    /// The save chooser: its mode ("file" or "directory"), the file name it proposed (a file's;
    /// nullopt for none) and the answer's directory (nullopt for none); the answer's file is
    /// @c file.
    std::string                saveMode;
    std::optional<std::string> proposed;
    std::optional<std::string> directory;
    /// Version 5. The Graphics page as it opened and as its edits left it.
    GuiGraphicsPageState graphicsShown;
    GuiGraphicsPageState graphicsAnswered;
    /// Version 6. The Expression Builder as it opened and as its answer left it (before its
    /// button).
    GuiExpressionBuilderState builderShown;
    GuiExpressionBuilderState builderAnswered;
    /// The Operator or Variable Selector as it opened and as the click on its row left it.
    GuiSelectorState selectorShown;
    GuiSelectorState selectorAnswered;
    /// A configurator's fields as it opened and as its answer left them.
    std::vector<GuiConfiguratorFieldState> configuratorShown;
    std::vector<GuiConfiguratorFieldState> configuratorAnswered;
    /// The Monte Carlo setup dialog as it opened and as its answer left it.
    GuiLandingDispersionState dispersionShown;
    GuiLandingDispersionState dispersionAnswered;
    /// The component analysis dialog's General tab as it opened and as its answer left it.
    GuiComponentAnalysisState conditionsShown;
    GuiComponentAnalysisState conditionsAnswered;
};

/// A motor cell as the table's renderer draws it: the motor's text ("4× H148R-0", "None"), the
/// ignition's ("Default (Automatic)", "Burnout + 2 s") and whether the ignition is shaded.
struct GuiMotorCell
{
    std::string motor;
    std::string ignition;
    bool        ignitionDefault{false};

    friend bool operator==(const GuiMotorCell&, const GuiMotorCell&) = default;
};

/// A cell of the Recovery or Stages table: its text as the table's renderer draws it ("Apogee +
/// 1 s", "Current stage motor burnout"), whether it is shaded (italic and dim), and whether the
/// configuration has an override of its own of the deployment or the separation (the state
/// behind the cell: FlightConfigurableParameterSet.containsId(fcid), QtRocket's
/// containsId()). OpenRocket's renderer never shades such a cell (bug 1:
/// FlightConfigurableParameterSet.isDefault(fcid) compares by identity), QtRocket's shades a cell
/// without an override of its own: guiExpectedRecord() makes that difference.
struct GuiValueCell
{
    std::string text;
    bool        shaded{false};
    bool        override{false};

    friend bool operator==(const GuiValueCell&, const GuiValueCell&) = default;
};

/// A row of a table of the tab: column 0's text (the configuration's name) and the cells of the
/// other columns: motorCells in the Motors table, cells in the Recovery and Stages tables.
struct GuiTableRow
{
    std::string               configuration;
    std::vector<GuiValueCell> cells;
    std::vector<GuiMotorCell> motorCells;
};

/// A row of the motor mount table: the component, its text and its check box.
struct GuiMountRow
{
    GuiComponentPath component;
    std::string      text;
    bool             motorMount{false};
};

/// One of the tab's three sub-panels: its buttons' enabled states by their Java field names
/// ("selectMotorButton"), the column headers, the rows, the selected rows and columns (in
/// order), and for the Motors sub-panel whether it shows its help text instead of the table and
/// the motor mount table.
struct GuiConfigurationTable
{
    std::map<std::string, bool, std::less<>> buttons;
    std::vector<std::string>                 header;
    std::vector<GuiTableRow>                 rows;
    std::vector<int>                         selectedRows;
    std::vector<int>                         selectedColumns;
    bool                                     showsHelp{false};
    std::vector<GuiMountRow>                 mounts;
};

/// A simulation of the document: its name and its configuration as a row (-1 for one the rocket
/// does not have).
struct GuiSimulationRow
{
    std::string name;
    int         configuration{-1};
};

/// What the Motors & Configuration tab showed after a step (version 2).
struct GuiFlightConfigurationState
{
    /// The current sub-tab, and every sub-tab.
    std::string                    configTab;
    std::vector<GuiConfigTabState> configTabs;
    /// New, Rename, Remove and Duplicate by their Java field names ("newConfButton").
    std::map<std::string, bool, std::less<>> buttons;
    /// The rocket's selected configuration as a row, -1 for the default.
    int                           selectedConfiguration{-1};
    std::vector<GuiSimulationRow> simulations;
    GuiConfigurationTable         motors;
    GuiConfigurationTable         recovery;
    GuiConfigurationTable         stages;
};

/// A column of the simulations table as the view shows it: its id (kGuiSimulationColumns) and its
/// header's text.
struct GuiSimulationTableColumn
{
    std::string id;
    std::string header;

    friend bool operator==(const GuiSimulationTableColumn&,
                           const GuiSimulationTableColumn&) = default;
};

/// A row of the simulations table in the terms of the simulation-table pins
/// (tools/openrocket-gui-pins/simulation-table): the status (a Simulation.Status constant's
/// name), the text the status label gives its sorter, the status description, the warnings box
/// as text (each count and its icon as "[HIGH]", "[NORMAL]" or "[LOW]"), the critical, normal and
/// informational warning counts (-1 without data), the box's tooltip, and the text of every model
/// column from the name on (nullopt for no value).
struct GuiSimulationTableRow
{
    std::string                             status;
    std::string                             statusSortText;
    std::string                             description;
    std::string                             warnings;
    std::array<int, 3>                      warningCounts{-1, -1, -1};
    std::string                             warningsToolTip;
    std::vector<std::optional<std::string>> cells;

    friend bool operator==(const GuiSimulationTableRow&, const GuiSimulationTableRow&) = default;
};

/// What the Flight simulations tab showed after a step (version 3): whether its card shows the
/// help text (no configuration with motors), the view's columns, the rows in the document's
/// order, the selected rows, the enabled state of the panel's twelve actions by their names
/// without "Action" ("newSimulation", ..., "landingDispersion": the Monte Carlo action), the names
/// of the simulations on the clipboard, and the document preference simulation.table.hiddenColumns
/// (nullopt when the document has none).
struct GuiSimulationsTabState
{
    bool                                     showsHelp{false};
    std::vector<GuiSimulationTableColumn>    columns;
    std::vector<GuiSimulationTableRow>       rows;
    std::vector<int>                         selectedRows;
    std::map<std::string, bool, std::less<>> actions;
    std::vector<std::string>                 clipboardSimulations;
    std::optional<std::string>               hiddenColumnsPreference;

    friend bool operator==(const GuiSimulationsTabState&, const GuiSimulationsTabState&) = default;
};

/// A simulation of the document after a step (version 3): its name, its configuration as a row
/// among the rocket's (-1 for one the rocket does not have), its status (getStatus()), the ten
/// lines of its options (describeConditions() of
/// tests/core/file/openrocket/ConditionsTestSupport.h, a lookup table's file inside the repository
/// written relative to it: guiRelativeLookupPaths()) and the names of its extensions.
struct GuiSimulationState
{
    std::string              name;
    int                      configuration{-1};
    std::string              status;
    std::vector<std::string> options;
    std::vector<std::string> extensions;

    friend bool operator==(const GuiSimulationState&, const GuiSimulationState&) = default;
};

/// A place where a record of version 3 is OpenRocket's with one of QtRocket's fixes, which the
/// tool made in OpenRocket's run (its member "toolFixes"): the OpenRocket bug (0 for a fix
/// without a number) and what the tool did.
struct GuiRecordedToolFix
{
    int         bug{0};
    std::string fix;

    friend bool operator==(const GuiRecordedToolFix&, const GuiRecordedToolFix&) = default;
};

/// A file of the decal export's directory (version 4): its path below the directory ('/'
/// between the names), its size and the SHA-256 of its bytes.
struct GuiExportedFile
{
    std::string file;
    std::size_t size{0};
    std::string sha256;

    friend bool operator==(const GuiExportedFile&, const GuiExportedFile&) = default;
};

/// What the Design tab's steps of version 4 change besides the components, after a step:
/// - the document's materials and the application's user-defined materials (the bulk, surface
///   and line databases in that order), each as Material.toStorableString() writes it;
/// - the stored default styles of "Save as default style": the preference nodes componentColors
///   ("r,g,b") and componentStyle (a LineStyle constant's name), by component class name;
/// - the 2D display settings: the document's preferences RocketPanel.2DBackgroundColor and
///   RocketPanel.2DTextColor, and the application's defaults that View settings' Save as Default
///   stores (SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR and DEFAULT_2D_TEXT_COLOR), each "r,g,b"
///   as stored, nullopt when not set;
/// - File > Save decal images...: whether QtRocket enables it (while the document lists a decal
///   image: bug 64) and the files of the run's export directory, sorted by path.
struct GuiDesignTabState
{
    std::vector<std::string>                        documentMaterials;
    std::vector<std::string>                        userMaterials;
    std::map<std::string, std::string, std::less<>> componentColors;
    std::map<std::string, std::string, std::less<>> componentStyle;
    std::optional<std::string>                      documentBackground;
    std::optional<std::string>                      documentText;
    std::optional<std::string>                      applicationBackground;
    std::optional<std::string>                      applicationText;
    bool                                            exportDecalsEnabled{false};
    std::vector<GuiExportedFile>                    exportedFiles;

    friend bool operator==(const GuiDesignTabState&, const GuiDesignTabState&) = default;
};

/// The design view's ribbon after a step (version 5): the pan toggle (enabled in a 3D view only)
/// and whether it is on, whether the 2D view's rotation control is enabled, the calipers' toggle
/// (shown, enabled in a 2D view, on), and the zoom selector's text (kGuiZoomLevels, or another
/// level a zoom gave).
struct GuiDesignViewRibbon
{
    bool        panEnabled{false};
    bool        panSelected{false};
    bool        rotationEnabled{false};
    bool        calipersVisible{false};
    bool        calipersEnabled{false};
    bool        calipersSelected{false};
    std::string zoom;

    friend bool operator==(const GuiDesignViewRibbon&, const GuiDesignViewRibbon&) = default;
};

/// The 3D view's camera after a discrete action (version 5: a 3D view chosen, a zoom level, Zoom
/// to fit, F), as the figure3d-scene family records it: the viewport (the window's width and
/// height, the framebuffer's), the angles, the distance, the field of view and the effective
/// look-at, the camera controller's zoom scale and whether it fits the rocket. The floats are the
/// record's shortest decimals of OpenRocket's floats; guiRecordDifferences() compares them with
/// kSceneValueTolerance (Figure3DScenePinChecks.h), the rest exactly.
struct GuiDesignViewCamera
{
    std::array<int, 4>    viewport{};
    double                angleX{0.0};
    double                angleY{0.0};
    double                distance{0.0};
    double                fov{0.0};
    std::array<double, 3> lookAt{};
    double                zoomScale{0.0};
    bool                  fitting{false};

    friend bool operator==(const GuiDesignViewCamera&, const GuiDesignViewCamera&) = default;
};

/// The design view and its 3D view after a step (version 5, a record's "designView"):
/// - the view combo's entry (kGuiViewTypes) and its items in order (kGuiViewSeparator for the
///   separator), the ribbon, and the 3D view's size in pixels ([width, height], the design view's
///   figure holder: QtRocket's exit gives its headless 3D surface that size);
/// - the camera after a step whose discrete action moves it (nullopt after another step);
/// - the configuration dialog a double click opened (its panel class and component), and the
///   view combo's items of the window File > New made (nullopt after another step);
/// - the design's 3D document preferences (kGuiDesignView3DDocumentKeys) and the application's 3D
///   preferences (kGuiDesignView3DApplicationKeys) by key, each value as text: a flag "true" or
///   "false", a colour "r,g,b", the application's level of detail its RenderQuality name, the
///   document's its ordinal and the drag sensitivity in guiFloatText() (a JSON number of the record
///   read as a float); a key not stored (a document's) or a default colour never stored (the
///   application's) is absent.
struct GuiDesignViewState
{
    std::string                                     view;
    std::vector<std::string>                        views;
    GuiDesignViewRibbon                             ribbon;
    std::array<int, 2>                              canvas{};
    std::optional<GuiDesignViewCamera>              camera;
    std::optional<std::string>                      doubleClickWindow;
    std::optional<GuiComponentPath>                 doubleClickComponent;
    std::optional<std::vector<std::string>>         newWindowViews;
    std::map<std::string, std::string, std::less<>> documentPreferences;
    std::map<std::string, std::string, std::less<>> applicationPreferences;

    friend bool operator==(const GuiDesignViewState&, const GuiDesignViewState&) = default;
};

/// The shortest decimal of @p value that reads back as the same float, the digits the records of
/// version 5 hold a float in (the tool's DesignView3D.f32: the digits of the figure3d-scene
/// family's CanonicalJson.f32, in Gson's notation, which the reader takes by value): "1" for 1.0F,
/// "2.5", "0.17453292", "0" for both zeros; plain, never with an exponent, for the values a record
/// holds (a magnitude from 1e-4 to 1e7).
[[nodiscard]] std::string guiFloatText(float value);

/// The design's 3D document preferences of @p preferences (kGuiDesignView3DDocumentKeys) as a
/// record of version 5 holds them (GuiDesignViewState::documentPreferences): each stored key with
/// its value as text (a flag "true" or "false", an integer in decimal, a string as it is, a double
/// in guiFloatText() of the float it rounds to).
[[nodiscard]] std::map<std::string, std::string, std::less<>> guiDesignViewDocumentPreferences(
    const DocumentPreferences& preferences);

/// A custom expression of the document (version 6), as OpenRocket's saver writes it: its name,
/// symbol, unit and expression, the texts as they are.
struct GuiCustomExpressionState
{
    std::string name;
    std::string symbol;
    std::string unit;
    std::string expression;

    friend bool operator==(const GuiCustomExpressionState&,
                           const GuiCustomExpressionState&) = default;
};

/// An entry of an extension's configuration (version 6), as OpenRocket's saver writes it without
/// explicit number types (writeEntry()): its key (empty for an element of a list), its type
/// ("boolean", "number", "string" or "list") and its text (Java's toString of the value: "250.0"
/// for a Double, "20" for an Integer; a string unescaped), or a list's elements.
struct GuiConfigEntryState
{
    std::string                      key;
    std::string                      type;
    std::string                      value;
    std::vector<GuiConfigEntryState> elements;

    friend bool operator==(const GuiConfigEntryState&, const GuiConfigEntryState&) = default;
};

/// An extension of a simulation (version 6): its id and its configuration's entries in the
/// configuration's order.
struct GuiExtensionState
{
    std::string                      id;
    std::vector<GuiConfigEntryState> config;

    friend bool operator==(const GuiExtensionState&, const GuiExtensionState&) = default;
};

/// An uncertainty of a simulation's Monte Carlo settings (version 6), as the saver writes it: the
/// parameter and the distribution by the saver's names, the spread in SI units (Java's
/// Double.toString).
struct GuiUncertaintyState
{
    std::string parameter;
    std::string distribution;
    std::string spread;

    friend bool operator==(const GuiUncertaintyState&, const GuiUncertaintyState&) = default;
};

/// A simulation's Monte Carlo settings (version 6), as the saver writes them: the run count, the
/// seed and the uncertainties of the parameters that have one, in the parameters' order.
struct GuiDispersionSettingsState
{
    int                              runs{0};
    std::int64_t                     seed{0};
    std::vector<GuiUncertaintyState> uncertainties;

    friend bool operator==(const GuiDispersionSettingsState&,
                           const GuiDispersionSettingsState&) = default;
};

/// The design view's conditions of its CP (version 6), which the component analysis sets and the
/// design view keeps (RocketPanel.getCPAOA() ..., QtRocket's DesignPhysics cpAOA() ...): each in SI
/// units as Java's Double.toString writes it, "NaN" for one no component analysis has set.
struct GuiCpConditionsState
{
    std::string aoa;
    std::string theta;
    std::string mach;
    std::string rollRate;

    friend bool operator==(const GuiCpConditionsState&, const GuiCpConditionsState&) = default;
};

/// A row of the custom expressions dialog (version 6): its name's and symbol's labels as shown
/// (with OpenRocket's space on each side), its unit selector's text, and whether its Up and Down
/// buttons are shown.
struct GuiCustomExpressionRowState
{
    std::string name;
    std::string symbol;
    std::string unit;
    bool        up{false};
    bool        down{false};

    friend bool operator==(const GuiCustomExpressionRowState&,
                           const GuiCustomExpressionRowState&) = default;
};

/// What the custom expressions dialog showed (version 6, while it is open): its title and rows.
struct GuiCustomExpressionsDialogState
{
    std::string                              title;
    std::vector<GuiCustomExpressionRowState> rows;

    friend bool operator==(const GuiCustomExpressionsDialogState&,
                           const GuiCustomExpressionsDialogState&) = default;
};

/// A row of the Rocket optimization dialog's "Parameters to optimize" table (version 6): its
/// Parameter cell ("Nose Cone: Length"), its Current, Minimum and Maximum in the row's unit
/// (Java's Double.toString) and the unit.
struct GuiOptimizationModifierState
{
    std::string parameter;
    std::string current;
    std::string min;
    std::string max;
    std::string unit;

    friend bool operator==(const GuiOptimizationModifierState&,
                           const GuiOptimizationModifierState&) = default;
};

/// A value of the Rocket optimization dialog with its unit (version 6): the sought value or a
/// stability limit (its box's state; the sought value has none), the value in SI units (metres
/// for a stability in calibers; Java's Double.toString).
struct GuiOptimizationValueState
{
    bool        checked{false};
    std::string value;
    std::string unit;

    friend bool operator==(const GuiOptimizationValueState&,
                           const GuiOptimizationValueState&) = default;
};

/// What the Rocket optimization dialog showed (version 6, while it is open): its title, the
/// chosen modifiers' rows, the boxes' items (the goal by its id), the sought value (nullopt while
/// it is not shown), the stability limits, the texts of "Best value:", "Step count:" and "Step
/// size:" (not "Evaluations:", whose count depends on OpenRocket's threads), the Start toggle's
/// text and state, and whether Plot path and Save path are enabled.
struct GuiOptimizationDialogState
{
    std::string                               title;
    std::vector<GuiOptimizationModifierState> modifiers;
    std::string                               simulation;
    std::string                               parameter;
    std::string                               goal;
    std::optional<GuiOptimizationValueState>  seek;
    GuiOptimizationValueState                 minimumStability;
    GuiOptimizationValueState                 maximumStability;
    std::string                               bestValue;
    std::string                               stepCount;
    std::string                               stepSize;
    std::string                               startText;
    bool                                      startSelected{false};
    bool                                      plotPath{false};
    bool                                      savePath{false};

    friend bool operator==(const GuiOptimizationDialogState&,
                           const GuiOptimizationDialogState&) = default;
};

/// What the analysis tools leave after a step (version 6): the document's custom expressions,
/// every simulation's extensions and Monte Carlo settings (nullopt for a simulation without),
/// the design view's conditions of the CP and its figure's rotation (radians, Java's
/// Double.toString), and the open dialog of the Tools menu (nullopt while it is closed).
struct GuiAnalysisToolsState
{
    std::vector<GuiCustomExpressionState>                  customExpressions;
    std::vector<std::vector<GuiExtensionState>>            simulationExtensions;
    std::vector<std::optional<GuiDispersionSettingsState>> landingDispersionSettings;
    GuiCpConditionsState                                   cpConditions;
    std::string                                            figureRotation;
    std::optional<GuiCustomExpressionsDialogState>         customExpressionsDialog;
    std::optional<GuiOptimizationDialogState>              optimizationDialog;

    friend bool operator==(const GuiAnalysisToolsState&, const GuiAnalysisToolsState&) = default;
};

/// The custom expressions of @p document as a record of version 6 holds them, in its order.
[[nodiscard]] std::vector<GuiCustomExpressionState> guiCustomExpressions(
    const OpenRocketDocument& document);

/// The extensions of every simulation of @p document as a record of version 6 holds them, in its
/// order: each one's id and the entries of its configuration, as QtRocket's saver writes them
/// (SimulationSaver's saveExtensions(), OpenRocket's writeEntry() without explicit number types:
/// a Boolean "true", an Integer "20", a Double in Java's Double.toString, "250.0").
[[nodiscard]] std::vector<std::vector<GuiExtensionState>> guiSimulationExtensions(
    const OpenRocketDocument& document);

/// The Monte Carlo settings of every simulation of @p document as a record of version 6 holds
/// them, in its order (nullopt for a simulation without): as QtRocket's saver writes
/// <landingdispersion> (the parameters' and distributions' orkName(), the spread in Java's
/// Double.toString).
[[nodiscard]] std::vector<std::optional<GuiDispersionSettingsState>> guiLandingDispersionSettings(
    const OpenRocketDocument& document);

/// What a step left in OpenRocket's GUI.
struct GuiStepRecord
{
    std::size_t    index{0};
    GuiStepKind    kind{GuiStepKind::NEW};
    GuiActionState undo;
    GuiActionState redo;
    /// OpenRocketDocument::isSaved().
    bool saved{false};
    /// The selected components, in the selection's order.
    std::vector<GuiComponentPath> selection;
    /// The open window: the panel class of the configuration dialog ("NoseConeConfig",
    /// "SaveDesignInfoPanel") or "file chooser"; nullopt when none is open.
    std::optional<std::string> window;
    /// The component of the open dialog.
    std::optional<GuiComponentPath> windowComponent;
    /// guiTreeSha256() of the component tree's lines.
    std::string treeSha256;
    /// The lines themselves, after the steps that end an action (new, open, ok, button, undo,
    /// redo, paste, chooseFile, and every operation of the tab; in version 4 after every step):
    /// describeRocket() of ComponentHandlerTestSupport.h with no known id.
    std::optional<std::vector<std::string>> tree;
    /// Version 2: the window's tab ("design" or "flightConfiguration", in version 3 also
    /// "simulations"), the questions the step asked in order (each as it opened, a dialog opened
    /// inside another after it), and what the Motors & Configuration tab showed.
    std::string                                tab;
    std::vector<GuiQuestion>                   questions;
    std::optional<GuiFlightConfigurationState> flightConfiguration;
    /// Version 3: what the Flight simulations tab showed, the document's simulations, the fixes
    /// of QtRocket the tool made in the step, and the system clipboard's text after Copy and Cut
    /// of simulations (SimulationPanel.copySimulationValues("\t"); nullopt after another step).
    std::optional<GuiSimulationsTabState> simulationsTab;
    std::vector<GuiSimulationState>       simulations;
    std::vector<GuiRecordedToolFix>       toolFixes;
    std::optional<std::string>            clipboardText;
    /// Version 4: the materials, default styles, display settings and decal export after the step.
    std::optional<GuiDesignTabState> designTab;
    /// Version 5: the design view and its 3D view, the design's and the application's 3D settings
    /// after the step.
    std::optional<GuiDesignViewState> designView;
    /// Version 6: what the analysis tools leave (the open dialog of the Tools menu is also the
    /// record's window: kGuiCustomExpressionsWindow, kGuiOptimizationWindow).
    std::optional<GuiAnalysisToolsState> analysisTools;
};

/// What OpenRocket's start-up loaded (version 2): motor sets, motors and component presets.
struct GuiStartup
{
    int motorSets{0};
    int motors{0};
    int presets{0};
};

/// The reference of state.json.
struct GuiReference
{
    /// 1, 2, 3, 4, 5 or 6.
    int         schemaVersion{1};
    std::string openRocketCommit;
    std::string openRocketVersion;
    std::string javaVersion;
    bool        dirty{false};
    /// Versions 2 to 4: the commit of OpenRocket's preset submodule, and what the start-up
    /// loaded.
    std::string presetDatabaseCommit;
    GuiStartup  startup;
    /// The scenario the reference was made of: its file name, the SHA-256 of its bytes, its title
    /// and its number of steps.
    std::string scenarioFile;
    std::string scenarioSha256;
    std::string scenarioTitle;
    std::size_t scenarioSteps{0};
    /// Versions 2 to 4: the design file the open step names and the SHA-256 of its bytes.
    std::string inputFile;
    std::string inputSha256;
    /// The design: the reference file ("rocket.ork", the document of the archive OpenRocket
    /// saved), the name the scenario saved it as, and the entries of that archive; versions 2 to
    /// 4 also the SHA-256 of each entry (version 4: the decal images "decals/<name>" too).
    std::string                                     referenceFile;
    std::string                                     savedAs;
    std::vector<std::string>                        archiveEntries;
    std::map<std::string, std::string, std::less<>> archiveSha256;
    std::vector<GuiStepRecord>                      steps;
    /// The saved file as OpenRocket loads it: designFileState() of DesignFileState.h with
    /// StateDetail::WITH_DOCUMENT_PREFERENCES, and massAndLength() of a second load as
    /// "<name>=<value>".
    std::vector<std::string> loadedLines;
    std::vector<std::string> loadedNumbers;
    /// Versions 5 and 6: the design's 3D document preferences as the load gives them (with the
    /// tool's fix of bug 126), as GuiDesignViewState::documentPreferences, and the tool's fixes the
    /// load shows (bug 126: OpenRocket's loader drops every document preference of the type
    /// integer or double, the tool puts back those of the file's <docprefs>).
    std::map<std::string, std::string, std::less<>> loadedDocumentPreferences;
    std::vector<GuiRecordedToolFix>                 loadedToolFixes;
};

/// Parses state.json of any version (ErrorCode::PARSE when its schema or a member is wrong).
[[nodiscard]] Result<GuiReference> parseGuiReference(std::string_view text);

/// The digest of a record's tree: the SHA-256 of @p lines, each followed by a line feed.
[[nodiscard]] std::string guiTreeSha256(std::span<const std::string> lines);

/// A line of a component tree (describeRocket() with no known id) that a save and a reload of a
/// scenario's design change: in each line that starts with @p line and holds @p saved, @p saved
/// becomes @p reloaded, in @p times lines.
struct GuiReloadChange
{
    std::string_view line;
    std::string_view saved;
    std::string_view reloaded;
    std::size_t      times{1};
};

/// What the save and the reload of the from-scratch scenario's design change, in OpenRocket as
/// in QtRocket (from_scratch_reference_golden_tests.cpp for OpenRocket's save, the GUI's exit
/// test for QtRocket's):
/// - the inner tube, a motor mount, saves its default ignition (<ignitionevent> of <motormount>),
///   and the loader sets it with MotorConfiguration.setIgnitionEvent(), which marks it an
///   override (MotorMountHandler.java:101-115, MotorConfiguration.java:198-205).
inline constexpr std::array kGuiSaveAndReloadChanges{
    GuiReloadChange{.line     = "      InnerTube 'Inner Tube' ",
                    .saved    = " ign=AUTOMATIC:0.0:false",
                    .reloaded = " ign=AUTOMATIC:0.0:true"},
};

/// What the save and the reload of the flight-configurations scenario's design change
/// (flight_configurations_reference_golden_tests.cpp): a configuration whose name is the default
/// name of the preferences at the save, "Flight {motors}" (the scenario's Save as default stored
/// it; its Reset to default and its last New gave it to two configurations), is saved without
/// its <name> (RocketSaver.java:85 writes it only when FlightConfiguration.isNameOverridden(),
/// FlightConfiguration.java:593-594: the name differs from getDefaultName()), so the reload
/// gives both the default name of the loading preferences, OpenRocket's "[{motors}]". The same in
/// QtRocket (AssemblySaver.cpp's FlightConfiguration::isNameOverridden(preferences)), whose GUI
/// saves with its own preferences, which then hold the name Save as default stored.
inline constexpr std::array kGuiFlightConfigurationsReloadChanges{
    GuiReloadChange{.line     = "config ",
                    .saved    = " name='Flight {motors}' ",
                    .reloaded = " name='[{motors}]' ",
                    .times    = 2},
};

/// What the save and the reload of the multi-stage scenario's design change: nothing (its
/// motor mounts' default ignitions are overrides already, OpenRocket's load of the example marked
/// them).
inline constexpr std::array<GuiReloadChange, 0> kGuiMultiStageReloadChanges{};

/// What the save and the reload of the simulations scenario's design change: nothing (its input
/// is the flight-configurations reference, whose reload named its configurations already, and
/// no step of the simulations tab changes the rocket).
inline constexpr std::array<GuiReloadChange, 0> kGuiSimulationsReloadChanges{};

/// What the save and the reload of the design-tab-edits scenario's design change, in OpenRocket
/// as in QtRocket (the appearances, decals, materials and display preferences its steps set are
/// saved and loaded as they are): its freeform fin set, scaled with the rocket and by Scale Fin,
/// - keeps the root chord the scale computed (0.0853658536585366 times 0.8) where the reload
///   takes the last fin point's x (FreeformFinSet.setPoints());
/// - has a tab of no height, which the saver leaves out (FinSetSaver.java:27-35, QtRocket's
///   ExternalComponentSaver.cpp), so the reload gives it the default tab length and offset, and
///   with them another front edge.
inline constexpr std::array kGuiDesignTabReloadChanges{
    GuiReloadChange{.line     = "      FreeformFinSet 'Freeform Fin Set' ",
                    .saved    = " len=0.06829268292682929 ",
                    .reloaded = " len=0.06829268292682927 "},
    GuiReloadChange{
        .line  = "      FreeformFinSet 'Freeform Fin Set' ",
        .saved = " tab=0.0:0.048780487804878064:MIDDLE:1.734723475976807E-18:0.009756097560975613 ",
        .reloaded = " tab=0.0:0.05:MIDDLE:0.0:0.009146341463414635 "},
};

/// What the save and the reload of the design-view-3d scenario's design change: nothing (its
/// input is the design-tab-edits reference, whose reload took the freeform fin set's root chord
/// and tab already, and no step of the scenario changes the rocket).
inline constexpr std::array<GuiReloadChange, 0> kGuiDesignView3DReloadChanges{};

/// What the save and the reload of the analysis-tools scenario's design change: nothing (its input
/// is the design-view-3d reference, and the lengths Apply optimization gives the nose cone and the
/// body tube are saved and loaded as they are).
inline constexpr std::array<GuiReloadChange, 0> kGuiAnalysisToolsReloadChanges{};

/// The changes of the scenario @p scenario ("from-scratch", "flight-configurations",
/// "multi-stage", "simulations", "design-tab-edits", "design-view-3d", "analysis-tools"); none for
/// another name.
[[nodiscard]] std::span<const GuiReloadChange> guiReloadChanges(std::string_view scenario) noexcept;

/// @p tree, the tree of the design as it was saved, as its reload gives it: with each of
/// @p changes made exactly its number of times. A change made another number of times is a line
/// of @p problems.
[[nodiscard]] std::vector<std::string> guiReloadedTree(std::vector<std::string>         tree,
                                                       std::span<const GuiReloadChange> changes,
                                                       std::string&                     problems);

/// guiReloadedTree() with the changes of the from-scratch scenario (kGuiSaveAndReloadChanges).
[[nodiscard]] std::vector<std::string> guiReloadedTree(std::vector<std::string> tree,
                                                       std::string&             problems);

/// A member of a recorded question in which QtRocket's GUI shows something else than OpenRocket's,
/// on purpose: QtRocket fixes the OpenRocket bug @p bug there (plan section 10.3, the user's
/// U-M3-5). The tool records OpenRocket's value (tools/openrocket-gui-reference/README.md,
/// "QtRocket's fixes of OpenRocket's bugs"); the GUI's exit test expects QtRocket's.
struct GuiExpectedDifference
{
    /// The scenario, the step's index and the question's place among the step's questions.
    std::string_view scenario;
    std::size_t      step{0};
    std::size_t      question{0};
    /// The member of GuiQuestion ("scope").
    std::string_view member;
    std::string_view openRocket;
    std::string_view qtRocket;
    int              bug{0};
};

/// The expected differences of the scenarios of version 2, by scenario and step. Bug 1:
/// OpenRocket's deployment and separation dialogs always start on "this configuration"
/// (FlightConfigurableParameterSet.isDefault(fcid) compares by identity and is false for a
/// configuration without an override), QtRocket's start on the radio button of the cell's state,
/// "all configurations" for a cell without an override of its own (FlightConfigurationEditing's
/// deploymentRequest() and separationRequest()). The answers always name their scope, so that
/// both GUIs end alike. The ignition questions of the scenarios all start on "this
/// configuration" in both (the cells have motor configurations of their own whose ignitions are
/// overridden): bug 2 shows in none of them. The other half of bug 1, the shading of the
/// Recovery and Stages tables' cells, is a rule of guiExpectedRecord() for every cell, not an
/// entry here.
inline constexpr std::array kGuiExpectedDifferences{
    // The parachute of the first configuration, without an override.
    GuiExpectedDifference{.scenario   = "flight-configurations",
                          .step       = 16,
                          .member     = "scope",
                          .openRocket = "this",
                          .qtRocket   = "all",
                          .bug        = 1},
    // New on the Recovery sub-tab: the drogue of the new configuration.
    GuiExpectedDifference{.scenario   = "flight-configurations",
                          .step       = 23,
                          .member     = "scope",
                          .openRocket = "this",
                          .qtRocket   = "all",
                          .bug        = 1},
    // The booster of the second configuration, whose override the default separation removed.
    GuiExpectedDifference{.scenario   = "multi-stage",
                          .step       = 10,
                          .member     = "scope",
                          .openRocket = "this",
                          .qtRocket   = "all",
                          .bug        = 1},
    // New on the Stages sub-tab: the booster of the new configuration.
    GuiExpectedDifference{.scenario   = "multi-stage",
                          .step       = 13,
                          .member     = "scope",
                          .openRocket = "this",
                          .qtRocket   = "all",
                          .bug        = 1},
    // The sustainer's drogue in the new configuration, which has no override of its own.
    GuiExpectedDifference{.scenario   = "multi-stage",
                          .step       = 18,
                          .member     = "scope",
                          .openRocket = "this",
                          .qtRocket   = "all",
                          .bug        = 1},
};

/// A place where a record of version 2 is not OpenRocket's own behaviour but OpenRocket's with
/// one of QtRocket's fixes, which the tool makes in OpenRocket's run
/// (tools/openrocket-gui-reference/README.md, "QtRocket's fixes of OpenRocket's bugs"), so that
/// the exit test compares QtRocket's GUI with the records as they are:
/// - bug 5: OpenRocket's New, Duplicate and the motor mount check box add no undo position; the
///   tool adds QtRocket's ("New Configuration", "Duplicate Configuration", "Modify motor mount",
///   kGuiToolUndoPositions) before them, and the record's Undo or Redo text (@p member "undo" or
///   "redo") is @p value where OpenRocket's would name the undo position before;
/// - bug 6: an undo or a redo of OpenRocket loads a copy of the rocket, which gives every motor
///   mount a new default ignition (kGuiFreshDefaultIgnition, MotorConfigurationSet.java:30-40);
///   the tool gives the mounts back the default ignitions the state had when it was stored, as
///   QtRocket keeps them, and the line of the record's tree (@p member "tree") that starts with
///   @p line holds @p value where OpenRocket's would hold kGuiFreshDefaultIgnition. The later
///   records and the save keep those defaults too (until a step sets them).
/// flight_configurations_reference_golden_tests.cpp checks that each holds in the committed
/// record and that no other record shows one of these fixes.
struct GuiToolFix
{
    std::string_view scenario;
    std::size_t      step{0};
    int              bug{0};
    /// "undo", "redo" or "tree".
    std::string_view member;
    /// "tree": the start of the line (its indentation, class and name); empty for the others.
    std::string_view line;
    std::string_view value;
};

/// The undo positions of QtRocket's fix of bug 5, which OpenRocket's operations do not add.
inline constexpr std::array<std::string_view, 3> kGuiToolUndoPositions{
    "New Configuration", "Duplicate Configuration", "Modify motor mount"};

/// A motor mount's default ignition in OpenRocket's copy of a rocket (bug 6), as a tree line has
/// it: AUTOMATIC without delay, not overridden.
inline constexpr std::string_view kGuiFreshDefaultIgnition = " ign=AUTOMATIC:0.0:false";

/// The fixes of bugs 5 and 6 in the records of the scenarios of version 2 (GuiToolFix).
inline constexpr std::array kGuiToolFixes{
    // flight-configurations: the motor mount check box of the body tube, on and off.
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 2,
               .bug      = 5,
               .member   = "undo",
               .line     = "",
               .value    = "Undo (Modify motor mount)"},
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 4,
               .bug      = 5,
               .member   = "undo",
               .line     = "",
               .value    = "Undo (Modify motor mount)"},
    // The undo and the redo of Reset deployment: the inner tube's default ignition, Launch + 1 s
    // since step 9.
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 21,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Inner Tube' ",
               .value    = " ign=LAUNCH:1.0:true"},
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 22,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Inner Tube' ",
               .value    = " ign=LAUNCH:1.0:true"},
    // Duplicate, and the undo of the Delete after it.
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 31,
               .bug      = 5,
               .member   = "undo",
               .line     = "",
               .value    = "Undo (Duplicate Configuration)"},
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 33,
               .bug      = 5,
               .member   = "undo",
               .line     = "",
               .value    = "Undo (Duplicate Configuration)"},
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 33,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Inner Tube' ",
               .value    = " ign=LAUNCH:1.0:true"},
    GuiToolFix{.scenario = "flight-configurations",
               .step     = 34,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Inner Tube' ",
               .value    = " ign=LAUNCH:1.0:true"},
    // multi-stage: the undo of the new configuration's separation, down to New's undo position,
    // and its redo; the loaded mounts' default ignitions are overrides (the loader marks them).
    GuiToolFix{.scenario = "multi-stage",
               .step     = 14,
               .bug      = 5,
               .member   = "undo",
               .line     = "",
               .value    = "Undo (New Configuration)"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 14,
               .bug      = 6,
               .member   = "tree",
               .line     = "        InnerTube 'Sustainer Motor Mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 14,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Booster motor mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 15,
               .bug      = 6,
               .member   = "tree",
               .line     = "        InnerTube 'Sustainer Motor Mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 15,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Booster motor mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    // The undo and the redo of the cluster made in the design tab.
    GuiToolFix{.scenario = "multi-stage",
               .step     = 30,
               .bug      = 6,
               .member   = "tree",
               .line     = "        InnerTube 'Sustainer Motor Mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 30,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Booster motor mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 31,
               .bug      = 6,
               .member   = "tree",
               .line     = "        InnerTube 'Sustainer Motor Mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
    GuiToolFix{.scenario = "multi-stage",
               .step     = 31,
               .bug      = 6,
               .member   = "tree",
               .line     = "      InnerTube 'Booster motor mount' ",
               .value    = " ign=AUTOMATIC:0.0:true"},
};

/// A record of version 3 whose member "toolFixes" lists the fix of the OpenRocket bug @p bug (0
/// for a fix without a number): the tool's fixes of QtRocket in OpenRocket's run
/// (tools/openrocket-gui-reference/README.md, "QtRocket's fixes of OpenRocket's bugs (version
/// 3)"), where the record is OpenRocket's with the fix:
/// - bug 6: an undo (Undo, Redo, the undo of the settings dialog's Cancel) loads a copy of the
///   rocket that gives every motor mount a new default ignition; the tool gives the mounts back
///   the default ignitions of the state the undo loaded, as QtRocket keeps them;
/// - bug 32: the wind levels sorted after an altitude edit that put them out of order;
/// - bug 33: "Delete level" deletes the selected level;
/// - bug 34: the wind CSV import's separator box given the separator itself (SPACE, TAB), which
///   the import splits at.
/// simulations_reference_golden_tests.cpp checks that the records list exactly these.
struct GuiSimulationToolFix
{
    std::string_view scenario;
    std::size_t      step{0};
    int              bug{0};
};

/// The fixes of the tool in the records of the scenario of version 3 (GuiSimulationToolFix).
inline constexpr std::array kGuiSimulationToolFixes{
    // Simulation 1's wind levels: the third level's altitude edit, then Delete level of the 0 m
    // level, which leaves the sorted levels in the records ("MODEL 50.0 100.0").
    GuiSimulationToolFix{.scenario = "simulations", .step = 3, .bug = 32},
    GuiSimulationToolFix{.scenario = "simulations", .step = 3, .bug = 33},
    // The undo of the cancelled edit of Simulation 2.
    GuiSimulationToolFix{.scenario = "simulations", .step = 6, .bug = 6},
    // Undo and Redo of the Cut.
    GuiSimulationToolFix{.scenario = "simulations", .step = 19, .bug = 6},
    GuiSimulationToolFix{.scenario = "simulations", .step = 20, .bug = 6},
    // The space-separated wind import.
    GuiSimulationToolFix{.scenario = "simulations", .step = 26, .bug = 34},
    // The undo of the cancelled New simulation.
    GuiSimulationToolFix{.scenario = "simulations", .step = 29, .bug = 6},
};

/// The records of the scenario of version 4 from @p first to @p last whose member "toolFixes"
/// lists the fix of the OpenRocket bug @p bug: the tool's fixes of QtRocket in OpenRocket's run
/// (tools/openrocket-gui-reference/README.md, "QtRocket's fixes of OpenRocket's bugs (version
/// 4)"), where the record is OpenRocket's with the fix:
/// - bug 64: File > Save decal images... is enabled while the document lists a decal image, as
///   QtRocket's is (OpenRocket keeps the state of the window's creation, disabled: the input has
///   no image), from the first texture chosen on;
/// - bug 68: after a Scale (Edit > Scale, Scale Fin) the undo item is named after the scale
///   ("Undo (Scale component)", "Undo (Scale rocket)"), as QtRocket's DesignScaling names it,
///   listed in the record of the scale that the fix makes (the later records keep the fixed undo
///   history without listing it again);
/// - bug 71: the scale dialog of none or several components starts at the largest diameter
///   (none in design-tab-edits: its symmetric components all have one diameter, 0.041 m);
/// - bug 6: Undo and Redo keep the motor mounts' default ignitions, as in version 3.
/// design_tab_reference_golden_tests.cpp checks that the records list exactly these.
struct GuiDesignToolFix
{
    std::string_view scenario;
    std::size_t      first{0};
    std::size_t      last{0};
    int              bug{0};
};

/// The fixes of the tool in the records of the scenario of version 4 (GuiDesignToolFix).
inline constexpr std::array kGuiDesignTabToolFixes{
    // From the body tube's texture (decals/small.png) to the save.
    GuiDesignToolFix{.scenario = kGuiDesignTabScenario, .first = 11, .last = 58, .bug = 64},
    // The Scale of the altimeter and the launch lug, of the rocket, and Scale Fin.
    GuiDesignToolFix{.scenario = kGuiDesignTabScenario, .first = 35, .last = 35, .bug = 68},
    GuiDesignToolFix{.scenario = kGuiDesignTabScenario, .first = 38, .last = 38, .bug = 68},
    GuiDesignToolFix{.scenario = kGuiDesignTabScenario, .first = 41, .last = 41, .bug = 68},
    // The Undo and the Redo of the launch lug's edits.
    GuiDesignToolFix{.scenario = kGuiDesignTabScenario, .first = 54, .last = 54, .bug = 6},
    GuiDesignToolFix{.scenario = kGuiDesignTabScenario, .first = 55, .last = 55, .bug = 6},
};

/// A place where the reference of the scenario of version 5 is OpenRocket's with one of QtRocket's
/// fixes, which the tool made in OpenRocket's run (tools/openrocket-gui-reference/README.md,
/// "QtRocket's fixes of OpenRocket's bugs (version 5)"): the record of the step @p step, or the
/// load of the save (@p loaded: state.json's "loaded"), lists the fix of the OpenRocket bug @p bug,
/// whose text names the 3D document preferences @p keys (separated by blanks, in the order of
/// kGuiDesignView3DDocumentKeys):
/// - bug 122: View settings' Cancel leaves the design's 3D settings as the design held them, as
///   QtRocket's Cancel does (OpenRocket's writes them back through
///   Figure3DPreferences.saveToDocument(), which removes those equal to this computer's defaults:
///   after Save as Default, all nine but the colours); the record of a Cancel where OpenRocket's
///   would have changed them;
/// - bug 126: the load of the save keeps the document preferences of the types integer and double
///   (the level of detail, RocketPanel.3DRenderQuality), as QtRocket's loader does (OpenRocket's
///   drops them: its saver writes them with types its loader does not read).
/// design_view_3d_reference_golden_tests.cpp checks that the reference lists exactly these.
struct GuiDesignView3DToolFix
{
    std::string_view scenario;
    std::size_t      step{0};
    bool             loaded{false};
    int              bug{0};
    std::string_view keys;
};

/// The fixes of the tool in the reference of the scenario of version 5 (GuiDesignView3DToolFix).
inline constexpr std::array kGuiDesignView3DToolFixes{
    // View settings' Save as Default (of the eleven values step 20 gave the design), then Cancel.
    GuiDesignView3DToolFix{.scenario = kGuiDesignView3DScenario,
                           .step     = 21,
                           .loaded   = false,
                           .bug      = 122,
                           .keys     = "RocketPanel.3DRenderQuality RocketPanel.3DShadowsEnabled "
                                       "RocketPanel.3DAmbientOcclusionEnabled "
                                       "RocketPanel.3DRoughnessBumpEnabled "
                                       "RocketPanel.3DOriginAxesVisible "
                                       "RocketPanel.3DLightVisualizersVisible "
                                       "RocketPanel.3DCameraPointOfInterestVisible "
                                       "RocketPanel.3DRotateRocketOnDrag "
                                       "RocketPanel.3DCaretScaleWithView"},
    // The reload of the save: the level of detail (an integer).
    GuiDesignView3DToolFix{.scenario = kGuiDesignView3DScenario,
                           .step     = 0,
                           .loaded   = true,
                           .bug      = 126,
                           .keys     = "RocketPanel.3DRenderQuality"},
};

/// A place where the reference of the scenario of version 6 is OpenRocket's with one of QtRocket's
/// fixes, which the tool made in OpenRocket's run (tools/openrocket-gui-reference/README.md,
/// "QtRocket's fixes of OpenRocket's bugs (version 6)"): the record of the step @p step, or the
/// load of the save (@p loaded: state.json's "loaded"), lists the fix of the OpenRocket bug @p bug
/// @p times times (one per edit it fixes), for bug 126 naming the document preferences @p keys
/// (separated by blanks, in the file's order):
/// - bug 126: File > Open of the input and the load of the save keep the document preferences of
///   the types integer and double (the level of detail, RocketPanel.3DRenderQuality), as
///   QtRocket's loader does (OpenRocket's drops them);
/// - bug 151: a change of the custom expressions marks the design modified, as QtRocket's
///   OpenRocketDocument::setCustomExpressions() does (OpenRocket's dialog tells nobody), listed in
///   the record of the step whose change made the saved design modified (the later records keep it
///   modified without listing the fix again);
/// - bug 136: an extension added, copied, configured or deleted is a change of its simulation, as
///   QtRocket's Simulation::notifyExtensionsChanged() makes it (OpenRocket's panel tells nobody),
///   one per edit of the extensions of the step's settings dialog;
/// - bug 6: Apply optimization keeps the motor mounts' default ignitions, as QtRocket's copies of a
///   rocket keep them (OpenRocket's applyDesign() moves the components of a copy of the working
///   copy's rocket into the design, and its copy gives every mount a new default ignition,
///   AUTOMATIC without delay: the inner tube's "Launch + 1 s" of the flight-configurations scenario
///   would be lost).
/// analysis_tools_reference_golden_tests.cpp checks that the reference lists exactly these.
struct GuiAnalysisToolsToolFix
{
    std::string_view scenario;
    std::size_t      step{0};
    bool             loaded{false};
    int              bug{0};
    std::size_t      times{1};
    std::string_view keys;
};

/// The fixes of the tool in the reference of the scenario of version 6 (GuiAnalysisToolsToolFix).
inline constexpr std::array kGuiAnalysisToolsToolFixes{
    // File > Open of the design-view-3d reference's save, which holds the level of detail.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 0,
                            .loaded   = false,
                            .bug      = 126,
                            .times    = 1,
                            .keys     = "RocketPanel.3DRenderQuality"},
    // The first new expression: the saved design becomes modified.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 2,
                            .loaded   = false,
                            .bug      = 151,
                            .times    = 1,
                            .keys     = ""},
    // Simulation 1: Air-start and Roll Control added.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 13,
                            .loaded   = false,
                            .bug      = 136,
                            .times    = 2,
                            .keys     = ""},
    // Simulation 2: Stop Simulation added, the Air-start copied.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 15,
                            .loaded   = false,
                            .bug      = 136,
                            .times    = 2,
                            .keys     = ""},
    // Simulation 2: the Stop Simulation configured, the copied Air-start deleted.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 16,
                            .loaded   = false,
                            .bug      = 136,
                            .times    = 2,
                            .keys     = ""},
    // Apply optimization: the inner tube's default ignition, Launch + 1 s.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 25,
                            .loaded   = false,
                            .bug      = 6,
                            .times    = 1,
                            .keys     = ""},
    // The reload of the save: the level of detail.
    GuiAnalysisToolsToolFix{.scenario = kGuiAnalysisToolsScenario,
                            .step     = 0,
                            .loaded   = true,
                            .bug      = 126,
                            .times    = 1,
                            .keys     = "RocketPanel.3DRenderQuality"},
};

/// @p lines, options lines of describeConditions() (GuiSimulationState::options), with the
/// repository's root (the parent of data/, '/' between its names, then '/') removed where it
/// follows "path:": a lookup table's file inside the repository as the records write it
/// ("path:tests/data/..."; OpenRocket and QtRocket store the absolute path).
[[nodiscard]] std::vector<std::string> guiRelativeLookupPaths(std::vector<std::string> lines);

/// The simulations of @p document as the records of version 3 have them (GuiSimulationState),
/// in its order: each one's name, its configuration's place among the rocket's ids (-1 for one
/// the rocket does not have), the name of its status (getStatus(), which works the status out and
/// may change it, as Java's does), the lines of describeConditions() with
/// guiRelativeLookupPaths(), and its extensions' names. What the exit test compares with the
/// records' "simulations", and the golden test with QtRocket's loads of the input and the save.
[[nodiscard]] std::vector<GuiSimulationState> guiSimulationStates(OpenRocketDocument& document);

/// @p text, the text or the tool tip of a lookup summary, with its column list sorted, as the
/// records have it (the tool's SimulationQuestions.sortedColumns(): OpenRocket lists a stability
/// table's columns in the order of a Set.copyOf(), which changes from one JVM to the next): the
/// names after "columns: " up to " <i>(modified)</i>", " (modified)", "</html>" or the end,
/// separated by ", ", sorted by their UTF-16 code units (Java's String.compareTo); @p text as it
/// is when it has no such list.
[[nodiscard]] std::string guiSortedLookupColumns(std::string_view text);

/// @p text, the text of an .ork document, with the <pref> lines of its <docprefs> sorted (as
/// strings), each line ended. OpenRocket writes the document preferences in the order of their
/// HashMap (DocumentPreferences.getPreferencesMap(): unspecified), QtRocket by key
/// (DocumentPreferences::preferences(), its documented difference): a comparison of the two saves
/// of a design with several document preferences compares their lines whatever their order through
/// this normalisation (DesignTabExitGolden, DesignView3DExitGolden).
[[nodiscard]] std::string guiWithSortedDocumentPreferences(std::string_view text);

/// The member @p member of @p question as its text ("scope", "event", "delay", "altitude",
/// "defaultText", "overrideText", "name", "text", "title"); nullopt for another name.
[[nodiscard]] std::optional<std::string> guiQuestionMember(const GuiQuestion& question,
                                                           std::string_view   member);

/// What QtRocket's GUI is to show where OpenRocket's GUI recorded @p record, a record of the
/// scenario @p scenario: @p record with the expected differences of its step
/// (kGuiExpectedDifferences) made, each question's member set to QtRocket's value, and every cell
/// of the Recovery and Stages tables shaded exactly when its configuration has no override of its
/// own (bug 1: OpenRocket shades none; GuiValueCell). A difference whose question or member does
/// not hold OpenRocket's value, and a cell OpenRocket shaded, is a line of @p problems, and is not
/// made. A record of version 3 also gets the rule of the simulations tab of bug 27: OpenRocket's
/// Paste needs simulations on the clipboard and a selected row, QtRocket's is enabled while
/// simulations are on the clipboard and a row is selected or the table is shown
/// (SimulationPanel::updateActions()); a Paste state that is not OpenRocket's rule is a line of
/// @p problems and is left as it is. Its other actions, the Monte Carlo action
/// ("landingDispersion", which Milestone 7 brought) among them, stay as OpenRocket recorded them.
[[nodiscard]] GuiStepRecord guiExpectedRecord(std::string_view scenario, GuiStepRecord record,
                                              std::string& problems);

/// The members of versions 2 to 4 of @p record as lines, one per member and per table row ("tab:
/// ...", "question 0: motor 'Select a rocket motor'", "motors row 0: [D12-5] | D12-5 / Automatic",
/// ...): the window's tab, the questions, what the Motors & Configuration tab showed, in version
/// 3 what the simulations tab showed ("simulationsTab row 0: ..."), every simulation
/// ("simulation 0: ...", a line per option) and the clipboard's text, and in version 4 the
/// questions of the Design tab and its state ("materials document: ...", "defaultStyles
/// componentColors: ...", "display document: ...", "exportDecals file: ..."); in the texts of
/// versions 3 and 4 a backslash, a line feed and a tab are written as \\, \n and \t; in version
/// 5 also the questions of the 3D controls of View settings and of the Graphics page, and the
/// design view ("designView view: ...", "designView ribbon: ...", "designView canvas: ...",
/// "designView camera: ..." with the camera's viewport and fitting only, "designView doubleClick:
/// ...", "designView newWindow: ...", "designView documentPreferences: ...", "designView
/// applicationPreferences: ..."); in version 6 also the questions of the analysis tools, the
/// settings dialog's extensions ("question 0 shown extensions: ..."), and what the analysis tools
/// leave ("customExpression 0: ...", "simulationExtensions 0 0: ...", "landingDispersionSettings
/// 1: ...", "cpConditions: ...", "figureRotation: ...", "customExpressionsDialog ...",
/// "optimizationDialog ..."). The tool's fixes (toolFixes) are not a line: they say where the
/// record came from, not what a GUI shows. None for a record of version 1.
[[nodiscard]] std::vector<std::string> guiRecordLines(const GuiStepRecord& record);

/// What differs between @p expected, OpenRocket's record of a step, and @p found, what another
/// GUI showed after the same step, one line each ("undo: OpenRocket ..., QtRocket ..."): the
/// texts and states of Undo and Redo, whether the design is saved, the selection, the open window
/// and the component tree (its digest; where they differ, the first line that differs when
/// @p expected has the lines, else @p found's tree), then (version 5) each float of the 3D
/// view's camera outside kSceneValueTolerance max(1, |OpenRocket's|) ("camera distance: OpenRocket
/// ..., QtRocket ..."), then the lines of guiRecordLines() that differ (at most
/// kGuiRecordDifferenceLines of them). Empty when they agree.
[[nodiscard]] std::vector<std::string> guiRecordDifferences(const GuiStepRecord& expected,
                                                            const GuiStepRecord& found);

/// The most lines of guiRecordLines() guiRecordDifferences() names; the others are counted.
inline constexpr std::size_t kGuiRecordDifferenceLines = 20;

}  // namespace QtRocket::Test
