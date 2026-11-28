#pragma once

// OpenRocket's scale dialog on loaded designs: the pins of the gui-pins family scale-dialog,
// tests/data/goldens/gui/scale-dialog/scale-dialog.json (tools/openrocket-gui-pins: its README.md,
// "scale-dialog", and ScaleDialogProbe's class comment say what the file holds; the cases are the
// family's cases.txt). Test-only and Qt-free, in QtRocket_test_support: the core's
// ComponentScalerGolden (component_scaler_golden_tests.cpp) scales each case's design with
// ComponentScaler and compares the save, and the GUI's tests of the scale dialog (Milestone 5,
// run 2: DesignScaling and ScaleDialog) compare the dialog's texts, states and steps and its
// Scale with the same cases.
//
// - The file (scaleDialogPins(), read once per test process; parseScaleDialogPins()): per case
//   the design and its selection, the dialog's title, window options, walk and state before and
//   after each step, the initial "Scale from" of QtRocket's fix of OpenRocket bug 71
//   (fixedInitialSize), the events of the click on Scale or Cancel, the document's undo state,
//   the fin sets' tabs and the lines of the save that the click changed.
// - A case's design as the probe had it (loadScaleDialogDesign(): loaded in the environment of
//   its kind and settled), its selection (scaleDialogSelection()), the probe's save
//   (scaleDialogSave()) and what the probe read of it (scaleDialogChanges(),
//   scaleDialogFinTabs(), scaleDialogDiameters()).
// - QtRocket's deliberate differences from OpenRocket's scale, the fixes of OpenRocket bugs 67, 70
//   and 72 (kScaleSaveDifferences, with their reasons), and the comparisons that apply them
//   (compareScaledSave(), compareScaledFinTabs()).

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/motor/MotorDatabase.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Test
{

// ================================================================================== the file

/// tests/data/goldens/gui/scale-dialog/scale-dialog.json in the source tree.
[[nodiscard]] std::filesystem::path scaleDialogPinsFile();

/// The schema the generator writes (gen_scale_dialog_pins.py: SCHEMA_VERSION).
inline constexpr std::string_view kScaleDialogSchema        = "scale-dialog";
inline constexpr int              kScaleDialogSchemaVersion = 1;

/// What a step of a case does (cases.txt: the step's key).
enum class ScaleDialogStepKind
{
    SCOPE,       ///< "scope=<item>": the item chosen in the "Scale:" combo
    MASS,        ///< "mass=0|1": a click on "Update explicit mass values" unless it is so
    OFFSETS,     ///< "offsets=0|1": a click on "Scale component offsets" unless it is so
    MULTIPLIER,  ///< "multiplier=<text>": text typed into the multiplier's spinner (in %)
    FROM,        ///< "from=<text>": text typed into "Scale from" (in the default length unit)
    TO,          ///< "to=<text>": text typed into "to"
    SLIDER,      ///< "slider=<0 to 1000>": the slider moved to that value
    SCALE,       ///< "scale": the Scale button (the last step)
    CANCEL,      ///< "cancel": the Cancel button (the last step)
};

/// A step of a case.
struct ScaleDialogStep
{
    ScaleDialogStepKind kind{ScaleDialogStepKind::SCALE};
    /// What follows the '=': the item, "0" or "1", the typed text, the slider's value; empty for
    /// SCALE and CANCEL.
    std::string value;
    /// The step as cases.txt gives it ("multiplier=200").
    std::string text;
};

/// A check box of the dialog.
struct ScaleDialogCheckBox
{
    bool enabled{false};
    bool selected{false};

    friend bool operator==(const ScaleDialogCheckBox&, const ScaleDialogCheckBox&) = default;
};

/// The dialog's state (the probe's STATE): when it opens, and after each step but the last.
struct ScaleDialogState
{
    /// The items of the "Scale:" combo, in order, and the one selected.
    std::vector<std::string> options;
    std::string              selected;
    /// The three values in SI units: "Scale from", "to" (metres) and the multiplier (1 = 100 %).
    double from{0.0};
    double to{0.0};
    double multiplier{0.0};
    /// The three spinners' texts and their unit selectors' units ("2.5", "cm"; "100", "%").
    std::string fromText;
    std::string toText;
    std::string multiplierText;
    std::string fromUnit;
    std::string toUnit;
    std::string multiplierUnit;
    /// The slider's value, 0 to 1000 (DoubleModel's ValueSliderModel over 0.25, 1 and 4).
    int                 slider{0};
    ScaleDialogCheckBox scaleMass;     ///< "Update explicit mass values"
    ScaleDialogCheckBox scaleOffsets;  ///< "Scale component offsets"
};

/// A symmetric component's diameter as the dialog's initial size reads it: max(2 fore radius,
/// 2 aft radius).
struct ScaleDialogDiameter
{
    GuiComponentPath path;
    double           diameter{0.0};
};

/// A change event the rocket fired from the click on Scale or Cancel until it returned.
struct ScaleDialogEvent
{
    int         type{0};  ///< ComponentChangeEvent's type (6: AEROMASS_CHANGE)
    std::string source;   ///< the name of the event's source
};

/// The document's undo state (OpenRocketDocument's private undo fields, then its accessors).
struct ScaleDialogUndoState
{
    int                                     position{0};
    std::vector<std::optional<std::string>> descriptions;  ///< of each state of the history
    std::optional<std::string>              next;
    std::optional<std::string>              stored;
    bool                                    clean{false};
    bool                                    saved{false};
    bool                                    undoAvailable{false};
    std::optional<std::string>              undoDescription;
    bool                                    redoAvailable{false};
    std::optional<std::string>              redoDescription;
};

/// A fin set's tab (the probe's FIN line), every value as its getter returns it.
struct ScaleDialogFinTab
{
    GuiComponentPath path;
    double           length{0.0};
    double           tabOffset{0.0};
    std::string      tabOffsetMethod;  ///< Java's AxialMethod name ("MIDDLE")
    double           tabFrontEdge{0.0};
    double           tabTrailingEdge{0.0};
    double           tabHeight{0.0};
    double           tabLength{0.0};
    double           thickness{0.0};
};

/// A line of the save that differs between two texts, placed as placedLineChanges() of
/// GoldenResaves.h places it: '-' for a line of the text before, '+' for one of the text
/// after, its number in its text (from 1), the line without its indentation.
struct ScaleDialogLineChange
{
    char        sign{'-'};
    int         line{0};
    std::string text;

    friend bool operator==(const ScaleDialogLineChange&, const ScaleDialogLineChange&) = default;
};

/// A case of the file: OpenRocket's dialog on a design, the steps a user took in it, and what
/// the click on Scale or Cancel did.
struct ScaleDialogCase
{
    std::string id;
    /// The environment of the design: "example", "testrocket", "legacy", "coverage" or "gui"
    /// (loadScaleDialogDesign()).
    std::string kind;
    /// The design, relative to the repository's root (guiRepositoryFile()).
    std::string file;
    /// Whether the dialog is Scale Fin's (FreeformFinSetConfig: ScaleDialog(..., true)).
    bool onlySelection{false};
    /// The steps, the last of them SCALE or CANCEL.
    std::vector<ScaleDialogStep> steps;
    /// The components selected when the dialog opens, in the selection's order.
    std::vector<GuiComponentPath> selection;

    std::string title;           ///< "Scale design"
    std::string modality;        ///< "APPLICATION_MODAL"
    std::string closeOperation;  ///< "DISPOSE_ON_CLOSE"
    std::string defaultButton;   ///< the root pane's default button: "Scale"
    std::string escape;          ///< the action key the root pane binds to Escape
    /// The walk of the dialog when it opens, in the simulation-dialog family's format ("LABEL
    /// Scale: tip=...", "COMBO selected=... items=...", "SPINNER 2.5 tip=...", ...).
    std::vector<std::string> walk;

    /// For a selection of other than one component, every symmetric component's diameter in tree
    /// order, as the dialog reads them for its initial size (OpenRocket takes the last one);
    /// empty for one selected component.
    std::vector<ScaleDialogDiameter> diameters;
    /// The initial "Scale from" of QtRocket's fix of OpenRocket bug 71: the largest of the
    /// diameters for no or several selected components (below 1 mm the dialog's fallback, 10 cm
    /// rounded in the default length unit); OpenRocket's own initial size for one.
    double fixedInitialSize{0.0};

    /// The dialog's state when it opens (states[0]) and after each step but the last
    /// (states[i + 1] after steps[i]).
    std::vector<ScaleDialogState> states;
    std::vector<ScaleDialogEvent> events;
    ScaleDialogUndoState          undoBefore;  ///< before the dialog was made
    ScaleDialogUndoState          undoAfter;   ///< after the click on Scale or Cancel
    /// Every fin set's tab in tree order, before the dialog was made and after the click.
    std::vector<ScaleDialogFinTab> finsBefore;
    std::vector<ScaleDialogFinTab> finsAfter;
    /// The lines of the save (scaleDialogSave()) that differ after the click from the save of the
    /// settled design before the dialog.
    std::vector<ScaleDialogLineChange> changes;
    /// With an undo available after the click: the lines of the save after the document's Undo
    /// that differ from the save before the dialog (OpenRocket's undo does not give back
    /// everything: bug 6, the default ignition, and an automatic packed length); nullopt when no
    /// undo was available.
    std::optional<std::vector<ScaleDialogLineChange>> undone;

    /// Whether the last step is SCALE.
    [[nodiscard]] bool scales() const;
    /// The state the last step was taken in: states.back().
    [[nodiscard]] const ScaleDialogState& finalState() const;
    /// The scope of finalState()'s combo item (scaleScopeOf()); a BugError for another text.
    [[nodiscard]] ComponentScaler::Scope scope() const;
};

/// The file.
struct ScaleDialogPins
{
    std::string                  commit;  ///< OpenRocket's commit ("openrocket.commit")
    std::vector<ScaleDialogCase> cases;   ///< in the order of cases.txt
};

/// Interprets the parsed file @p document (ErrorCode::PARSE for another schema or version, a
/// missing member or one of the wrong type, a walk line that is not in "lines", a step or path
/// that is not well formed, a case without states for its steps).
[[nodiscard]] Result<ScaleDialogPins> parseScaleDialogPins(const nlohmann::json& document);

/// scaleDialogPinsFile(), read and interpreted once per test process.
[[nodiscard]] const Result<ScaleDialogPins>& scaleDialogPins();

/// The case @p id of scaleDialogPins(), or null.
[[nodiscard]] const ScaleDialogCase* scaleDialogCase(std::string_view id);

/// The scope of the "Scale:" combo's item @p item ("Entire rocket", "Selection and all
/// subcomponents", "Only selected component(s)"); nullopt for another text.
[[nodiscard]] std::optional<ComponentScaler::Scope> scaleScopeOf(std::string_view item);

// ========================================================================= a case's design

/// A case's design as the probe had it when it made the dialog, with the environment of its load.
struct LoadedScaleDesign
{
    /// Declared first, and so destroyed last: the document's simulations keep its preferences.
    std::unique_ptr<DesignFileEnvironment> environment;
    LoadedDocument                         loaded;
};

/// The motors of a design of @p kind: testRocketMotors() (GoldenResaves.h) for "testrocket",
/// bundledMotorDatabase() for any other kind.
[[nodiscard]] const MotorDatabase& scaleDialogMotors(std::string_view kind);

/// Loads the design of @p scaleCase as the probe loads it: in a DesignFileEnvironment of its own
/// (Presets::EXAMPLES, scaleDialogMotors() of its kind), then settled
/// (settleAutomaticDimensions(): OpenRocket's window paints the design, which refreshes its
/// automatic dimensions, before a user can open the dialog). The errors of the load or the
/// settling; ErrorCode::PARSE for a file outside the repository (guiRepositoryFile()).
[[nodiscard]] Result<LoadedScaleDesign> loadScaleDialogDesign(const ScaleDialogCase& scaleCase);

/// The components @p scaleCase selects, resolved in @p rocket, in the selection's order
/// (ErrorCode::NOT_FOUND for a path that is not there).
[[nodiscard]] Result<std::vector<RocketComponent*>> scaleDialogSelection(
    Rocket& rocket, const ScaleDialogCase& scaleCase);

/// The probe's save of @p document: OpenRocketSaver's text without simulation data, with
/// @p preferences (an error of the save; ErrorCode::UNKNOWN when it reports errors).
[[nodiscard]] Result<std::string> scaleDialogSave(OpenRocketDocument& document,
                                                  const Preferences&  preferences);

/// The lines that differ between the saves @p before and @p after as the file has them (the
/// probe's CHANGE lines: placedLineChanges(), each line without its indentation); an error for
/// texts too long to compare.
[[nodiscard]] Result<std::vector<ScaleDialogLineChange>> scaleDialogChanges(std::string_view before,
                                                                            std::string_view after);

/// Every fin set's tab of @p rocket in tree order, as the probe's FIN lines read them.
[[nodiscard]] std::vector<ScaleDialogFinTab> scaleDialogFinTabs(const Rocket& rocket);

/// Every symmetric component's diameter of @p rocket in tree order, the rocket's iterator, as the
/// probe's SYM lines (and the dialog's initial size) read them.
[[nodiscard]] std::vector<ScaleDialogDiameter> scaleDialogDiameters(const Rocket& rocket);

// ============================================================ QtRocket's differences (67, 70, 72)

/// The OpenRocket bug whose fix makes QtRocket's scale differ.
enum class ScaleBug
{
    /// Bug 67: Java's FinSetScaler restores the tab's offset method before a trapezoidal fin's
    /// root chord is scaled, so setRootChord() moves a tab positioned from the MIDDLE back by
    /// (multiplier - 1) * root chord / 2 (from the BOTTOM by twice that), off the fin; QtRocket
    /// scales the tab in place (ComponentScaler.h).
    BUG_67,
    /// Bug 70: Java scales override masses and CG overrides only with "Scale component offsets"
    /// (its OverrideScaler sits among the offset scalers); QtRocket scales them with the
    /// dimensions, the mass with "Update explicit mass values".
    BUG_70,
    /// Bug 72: Java never scales a tube fin set; QtRocket scales its length, outer radius (unless
    /// automatic) and wall thickness.
    BUG_72,
};

/// "bug 67", "bug 70", "bug 72".
[[nodiscard]] std::string_view scaleBugName(ScaleBug bug);

/// How a line of QtRocket's save differs from OpenRocket's.
enum class ScaleDifferenceKind
{
    /// OpenRocket's scale left the line as it was, QtRocket's scales it (bugs 70, 72): the line of
    /// QtRocket's save after the scale is @c scaled, OpenRocket's has no change there.
    SCALED,
    /// OpenRocket's scale moved a tab off its fin (bug 67): its line says where; QtRocket's keeps
    /// the text around the number and the number is the one before the scale times the multiplier,
    /// within kScaledTabTolerance (the saved offset is worked out from the tab's position).
    TAB_IN_PLACE,
};

/// A line where QtRocket's save of a case's scale differs from OpenRocket's.
struct ScaleSaveDifference
{
    std::string_view    caseId;
    int                 line{0};  ///< the line of the save after the scale (from 1)
    ScaleBug            bug{ScaleBug::BUG_67};
    ScaleDifferenceKind kind{ScaleDifferenceKind::SCALED};
    /// SCALED: the line of QtRocket's save, without its indentation; TAB_IN_PLACE: empty.
    std::string_view scaled;
};

/// How far a tab's offset or edge, scaled in place, may be from its value before the scale times
/// the multiplier: QtRocket works one out from the other (a trapezoidal fin's position from its
/// scaled offset, an elliptical or freeform fin's offset from its scaled position) in sums of
/// lengths of the order of a metre, which come back within a few units in the last place; far
/// below anything a design shows (0.01 mm).
inline constexpr double kScaledTabTolerance = 1e-12;

/// The lines of the saves where QtRocket's scale differs from OpenRocket's, by case in the file's
/// order. Each is checked: the difference has to be there as listed, and no other line may
/// differ. A tab's position is written twice (<tabposition relativeto=...>: the legacy name of
/// the offset method, then its own name), so bug 67 shows in two lines.
inline constexpr std::array<ScaleSaveDifference, 24> kScaleSaveDifferences{{
    // Bug 67, the trapezoidal fin set's tab (from the middle, 4.76 mm in front of it).
    {.caseId = "ex-airstart-x2",
     .line   = 258,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-airstart-x2",
     .line   = 259,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    // Bug 67, the trapezoidal fin set's tab of the aft body tube.
    {.caseId = "ex-chute-release-x2",
     .line   = 218,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-chute-release-x2",
     .line   = 219,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    // Bug 67, the trapezoidal fin set's tab in the middle of the fin, which stays there (an
    // offset of exactly 0 in QtRocket's save: the line does not change).
    {.caseId = "ex-dual-parachute-x2",
     .line   = 310,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-dual-parachute-x2",
     .line   = 311,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    // Bug 72, the tube fin set's length and wall (its outer radius is automatic).
    {.caseId = "ex-tube-fin-x2",
     .line   = 158,
     .bug    = ScaleBug::BUG_72,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<length>0.15239999999999998</length>"},
    {.caseId = "ex-tube-fin-x2",
     .line   = 159,
     .bug    = ScaleBug::BUG_72,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<thickness>6.60399999999995E-4</thickness>"},
    // Bug 67, the tabs of the sustainer's and the booster's trapezoidal fin sets, in the middle of
    // their fins (the file's offsets, 5.551115123125783E-17 and 1.3877787807814457E-17, are the
    // rounding residues of an earlier save; QtRocket's are those times 2).
    {.caseId = "ex-two-stage-x2",
     .line   = 391,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-two-stage-x2",
     .line   = 392,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-two-stage-x2",
     .line   = 906,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-two-stage-x2",
     .line   = 907,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    // Bug 67, as ex-chute-release-x2 and ex-dual-parachute-x2, shrunk (Java's tab moves forward).
    {.caseId = "ex-chute-release-x0.5",
     .line   = 218,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-chute-release-x0.5",
     .line   = 219,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-dual-parachute-x0.5",
     .line   = 310,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "ex-dual-parachute-x0.5",
     .line   = 311,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    // Bug 70, the body tube's CG override, with "Scale component offsets" unticked ("Only selected
    // component(s)").
    {.caseId = "cov-kitchen-sink-bt-only-x2",
     .line   = 56,
     .bug    = ScaleBug::BUG_70,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<overridecg>0.246</overridecg>"},
    // Bug 70, the main parachute's override mass, times 8, with the offsets unticked.
    {.caseId = "mass-dual-chute-x2",
     .line   = 105,
     .bug    = ScaleBug::BUG_70,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<overridemass>0.6010098897199999</overridemass>"},
    // Bug 67, as ex-airstart-x2, with "Update explicit mass values" unticked.
    {.caseId = "mass-airstart-nomass-x2",
     .line   = 258,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    {.caseId = "mass-airstart-nomass-x2",
     .line   = 259,
     .bug    = ScaleBug::BUG_67,
     .kind   = ScaleDifferenceKind::TAB_IN_PLACE,
     .scaled = ""},
    // Bug 72, the tube fin set alone, as ex-tube-fin-x2, and shrunk.
    {.caseId = "tube-fins-only-x2",
     .line   = 158,
     .bug    = ScaleBug::BUG_72,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<length>0.15239999999999998</length>"},
    {.caseId = "tube-fins-only-x2",
     .line   = 159,
     .bug    = ScaleBug::BUG_72,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<thickness>6.60399999999995E-4</thickness>"},
    {.caseId = "tube-fins-only-x0.5",
     .line   = 158,
     .bug    = ScaleBug::BUG_72,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<length>0.038099999999999995</length>"},
    {.caseId = "tube-fins-only-x0.5",
     .line   = 159,
     .bug    = ScaleBug::BUG_72,
     .kind   = ScaleDifferenceKind::SCALED,
     .scaled = "<thickness>1.6509999999999875E-4</thickness>"},
}};

/// What comparing QtRocket's scale of a case with OpenRocket's gave.
struct ScaleComparison
{
    std::size_t lines{0};     ///< OpenRocket's changed lines compared
    std::size_t byValue{0};   ///< lines that differ only in numbers of the same value
    std::size_t expected{0};  ///< lines of kScaleSaveDifferences found as listed
    /// The fin sets whose tab OpenRocket moved off the fin and QtRocket scaled in place (bug 67).
    std::size_t movedTabs{0};
    /// The mismatches, one per line; empty when QtRocket's scale is OpenRocket's but for the
    /// listed differences.
    std::string report;
};

/// Compares QtRocket's save after a scale of @p scaleCase's design with OpenRocket's: the lines
/// that differ between @p before and @p after (scaleDialogSave() of the settled design before the
/// dialog and after the scale) with the case's changes, line for line, the case's
/// kScaleSaveDifferences applied. A line that differs only in numbers of the same value
/// (sameByValue()) counts apart (the user's decision U10 of 2026-10-08).
[[nodiscard]] ScaleComparison compareScaledSave(const ScaleDialogCase& scaleCase,
                                                std::string_view before, std::string_view after);

/// Compares QtRocket's fin tabs of @p scaleCase's design before the dialog (@p before) and after
/// the scale (@p after) with OpenRocket's, adding to @p comparison: the tabs before exactly; after
/// the scale, a fin set of @p scaled (the paths of the fin sets the scale covered) whose tab
/// OpenRocket's scale left in place (its offset and edges within kScaledTabTolerance of their
/// values before times the multiplier) exactly, one whose tab OpenRocket moved off the fin (bug
/// 67, counted in movedTabs) with QtRocket's offset and edges within kScaledTabTolerance of their
/// values before times the multiplier and every other value exactly; a fin set the scale did not
/// cover exactly.
void compareScaledFinTabs(const ScaleDialogCase&             scaleCase,
                          std::span<const ScaleDialogFinTab> before,
                          std::span<const ScaleDialogFinTab> after,
                          std::span<const GuiComponentPath> scaled, ScaleComparison& comparison);

}  // namespace QtRocket::Test
