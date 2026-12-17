#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QDialog>
#include <QObject>
#include <QString>
#include <QTimer>

#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"

class QCheckBox;
class QCloseEvent;
class QComboBox;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
class OptimizableParameter;
class Rocket;
class Simulation;
class SimulationDomain;
class SimulationModifier;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

struct CsvOptionValues;
class DescriptionArea;
class DoubleBinding;
class OptimizationWorker;
class ParameterSelectionTable;
class ParameterSelectionTableModel;
class RocketFigure;
class ScaleScrollArea;
class SimulationModifierTree;
class SimulationModifierTreeModel;
class StyledLabel;
class UnitSelector;
class UnitSpinBox;

/// The Rocket optimization dialog (OpenRocket's GeneralOptimizationDialog, swing
/// gui/dialogs/optimization/GeneralOptimizationDialog.java; Tools > Rocket optimization): a
/// modeless dialog "Rocket optimization" over a working copy of a design (OpenRocketDocument::
/// copy(), OpenRocket bug 162: nothing of the dialog changes the design or tells it of a change),
/// in which the user chooses the parameters to optimize, the simulation, the value to optimize,
/// the goal and the required stability, and runs the optimization (OptimizationWorker).
///
/// The layout (Java's MigLayout "fill, w 1200" in a scroll pane; kPreferredWidth), row by row:
/// - "Parameters to optimize:" (bold) over the table of the chosen modifiers
///   (ParameterSelectionTable over ParameterSelectionTableModel, "selectedModifierTable": the
///   current values of the selected simulation, Minimum and Maximum editable) over the
///   description of the one selected row (DescriptionArea of two rows, three points smaller,
///   "selectedModifierDescription"); the buttons "<- Add" ("addButton"), "Delete ->"
///   ("removeButton") and "Delete all" ("removeAllButton"); "Available parameters:" (bold) over
///   the tree of the working copy's modifiers (SimulationModifierTree over
///   SimulationModifierTreeModel, "availableModifierTree", whose double-click adds one);
/// - the titled box "Optimization options" ("Optimize simulation:", the simulations of the copy
///   as "<name> (<configuration>)", simulationName(), "simulationSelectionCombo"; "Optimized
///   value:", the optimizable parameters sorted by their shown names with "Apogee altitude"
///   chosen, "optimizationParameterCombo"; "Optimization goal:", Maximize value / Minimize value /
///   Seek value of, "optimizationGoalCombo", with the sought value and its unit
///   ("optimizationGoalSpinner", "optimizationGoalUnitSelector", in the parameter's unit group,
///   0 whenever the parameter is chosen anew, shown only for Seek value of) and the titled box
///   "Required stability" ("Minimum stability:" ticked with 1 caliber, "Maximum stability:" with
///   5 calibers, each spin box and unit selector enabled while its box is ticked; the calibers of
///   the design's own rocket, UnitGroup::stabilityUnits() of its caliber);
/// - the 2D figure of the selected simulation's rocket (the working copy's, RocketFigure in a
///   fitted ScaleScrollArea, 200 pixels high: "figure"), then the status ("Best value:" in the
///   goal's unit, "Step count:", "Evaluations:", "Step size:" in percent of the ranges), the
///   toggle "Start optimization" / "Stop optimization" ("startButton"), "Plot path"
///   ("plotButton") and "Save path" ("saveButton");
/// - "Apply optimization" ("applyButton"), "Reset" ("resetButton") and "Close" ("closeButton")
///   at the bottom right.
/// No button is the default (Enter clicks nothing); Escape, Close and the window's close button
/// close the dialog.
///
/// The history (Java's evaluationHistory, optimizationPath and counters; clearHistory()) is
/// cleared by Add, Delete, Delete all, a double-click's add, a choice of the simulation, the
/// parameter or the goal, a change of the sought value or its unit, a change of a stability
/// limit's value or unit, a tick of a stability box and a change of a Minimum or a Maximum (the
/// last two: OpenRocket bug 164, below), and when a run starts.
///
/// What is enabled (updateComponents(), Java's): Add while the tree's selection holds a modifier
/// that is not chosen yet; Delete while a row of the table is selected; Delete all while a
/// modifier is chosen; Plot path while the path is not empty and one or two modifiers are
/// chosen; Save path while the history is not empty. While a run goes on, everything but the
/// figure, the status, the toggle and Close is disabled.
///
/// A run (Start, Java's startOptimization()): without a chosen modifier the message "Select
/// optimization parameters" (an error) and nothing else; otherwise an OptimizationWorker of the
/// chosen parameter, goal (MaximizationGoal, MinimizationGoal or ValueSeekGoal of the sought
/// value) and domain (a StabilityDomain of the ticked limits, each in calibers when its unit is
/// the caliber, else absolute in metres, a limit not ticked NaN and of the other's kind; the
/// IdentitySimulationDomain without a ticked limit) over the chosen modifiers, started on the
/// selected simulation of the working copy, its flights jobs of the dialog's window on the
/// services' SimulationExecutor. What the worker hands over is kept and shown: each evaluation in
/// the history (each point once, at its first place, as Java's LinkedHashMap; "Evaluations:"
/// counts every one); each step's new point on the path (after the first step's old point), the
/// best value (the parameter's value at the newest point, or NaN outside the domain), the step
/// count and size, and the newest point written into the selected simulation of the working copy
/// with the modifiers (its figure, the table's current values and Apply follow it; the run reads
/// a frozen copy, OpenRocket bug 163). Stop (the toggle again, Java's two-phase stop) stops the
/// worker; the toggle shows "Start optimization" once the worker is done (a second click before
/// that resets it at once, as Java's). The worker done, a failure is shown ("The optimization
/// failed to run:" with its message, "Optimization failed"), the toggle is reset and disabled for
/// startLockInterval() (Java's 750 ms Timer: "to prevent accidentally starting a new optimization
/// when trying to stop it").
///
/// The results (GeneralOptimizationDialog.java:558-602, :866-930, :1144-1242):
/// - "Plot path" shows the path and the history in OptimizationPlotDialog (showPlot(): over the
///   dialog, modal to the application, deleted once closed), the parameter's values in the sought
///   value's unit, the modifiers' components named as the working copy names them.
/// - "Save path" (Java's savePath()) asks for a CSV file (UserPrompts::askSaveFile(): without a
///   title of its own, as Java's SaveFileChooser, a SaveFileChooser's illegal names, the CSV
///   filter and every file, the default directory, then the CSV options of
///   CsvOptionPreferences::kGeneralOptimizationDialog with the comment option "Include header
///   line"), forces the extension ".csv", asks before it overwrites a file
///   (FileHelper.confirmWrite()), stores the options and writes the history (pathText()): with
///   the header, the comment character and "<component>: <modifier> / <unit>", "Stability /
///   <unit>" while a stability box is ticked and "<parameter> / <sought value's unit>", separated
///   by the field separator; then a row per evaluation in the history's order: each modifier's
///   value in its unit, the stability in its unit while a box is ticked and the parameter's value
///   in the sought value's unit ("N/A" outside the domain), each TextUtil.doubleToString()
///   (Strings::doubleToString(): the decimal places and the notation of the options are not
///   used, as in OpenRocket); lines end with '\n'. A file that cannot be written shows "Error
///   writing file" (FileHelper.errorWriting()).
/// - "Apply optimization" (Java's applyDesign()) replaces the stages of the design's rocket by
///   copies of those of the selected simulation's rocket of the working copy, with their ids
///   (copyRocketWithOriginalId()): one undoable step "Apply optimization" (startUndo(),
///   stopUndo()), the design's rocket frozen meanwhile, so that its listeners hear one change of
///   the tree, by which time every component they knew is replaced (they keep ids: the design
///   window's selection, its 3D view; an open configuration dialog closes). The replaced
///   components go once that event was heard (as Rocket::loadFrom()). Only the rocket is applied,
///   not the simulations (Java's TODO).
/// - "Reset" (Java's resetDesign()) clears the history and makes a new working copy of the design
///   (OpenRocketDocument::copy()) with its parameters and modifiers; the chosen modifiers become
///   the new copy's equal ones (SimulationModifierTreeModel::findModifier()), each with the old
///   one's Minimum and Maximum (those whose component the design no longer has go); the simulation
///   and the parameter of the same texts are chosen again, which, as Java's setSelectedIndex(),
///   answers both choices (the sought value back to 0 in the parameter's unit); and the figure
///   shows the new copy (OpenRocket bug 165, below). The old copy lives until the figure that
///   showed it is gone.
///
/// Lifetime and ownership: the dialog is made for a design window (the parent given; its flights
/// are jobs of the parent's window, abandoned when that window goes; a dialog without a parent
/// uses itself) and the window's document (Java's baseDocument), which must outlive it, as must
/// the services' objects (the preferences, the prompts, the executor). It holds the working copy
/// (made by its constructor, before which the document must hold a simulation), the copy's
/// modifiers and parameters, and the worker of a run (its child). showDialog() makes and shows the
/// dialog of a window as Tools > Rocket optimization does, deleted once closed.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 160: closing the dialog (Escape, the window's close button, Close) or its
///   window during a run stops the run, its flights abandoned and nothing of it heard again
///   (end()). In OpenRocket only Close stops it: Escape and the close button dispose the dialog,
///   whose emptied combo boxes make the worker's next hand-over throw ("Selected simulation is
///   null"), the bug report dialog shown, while the run goes on.
/// - OpenRocket bug 164: a tick or untick of a stability box and a change of a Minimum or a
///   Maximum of the table clear the history too (Java's clear it not), so that the history, the
///   path and Save path always belong to the settings shown: after a run without a stability
///   limit, ticking one left the evaluations without a stability, and Save path then threw a
///   NullPointerException (the bug report dialog) writing the stability column; the plot showed
///   ranges the run did not use.
/// - OpenRocket bug 168: the tool tip of "Optimization goal:" and of its combo box is
///   GeneralOptimizationDialog.lbl.optimizeGoal.ttip ("Select the goal of the optimization"), a
///   key OpenRocket never reads: Java's is the label's own text.
/// - The combo boxes answer the user's choice (QComboBox::activated(), also of the item shown:
///   Java's action listeners hear every setSelectedItem()); a change made by the code calls the
///   handlers itself.
/// - The parameters are those of the Mach number of the preferences when the dialog is made (Java
///   reads it at every evaluation).
/// - A stopped run whose worker is done after a new run started (Java's toggle clicked three
///   times before the stopped worker ends) leaves the new run alone: neither what it hands over
///   at its end (the new run's history, path, counters and the simulation of the copy) nor its
///   done() reach the new run; Java's handed it into the new run's history and path, and its
///   done() then forgot the new worker, which ran on unseen. What the stopped worker hands over
///   before another run starts is kept, as in Java.
/// - The dialog is a child of its window (Java: owned by it), centred over it by Qt where Java
///   places it at ((parent width - 1200) / 2, 100) of the screen; its first size is its contents'
///   (Java's pack()), at most the screen's available size.
/// - A modifier that cannot initialize the selected simulation at Start (a BugError, Java's
///   BugException) resets the toggle and the run.
/// - OpenRocket bug 165: after Reset the figure shows the new working copy, and so follows the
///   later runs; OpenRocket's figure, made once, keeps showing the previous copy (the rocket of
///   the last run, or of the design when Reset was clicked), which no later run changes.
/// - Reset commits the table's open editor itself before it maps the ranges (as Add does), so
///   that a Minimum or a Maximum being typed goes to the new copy's modifier; Java's table commits
///   it when the click takes the focus (terminateEditOnFocusLost): the same for the user.
/// - Save path asks its CSV options after the file (CsvOptionsDialog, U-M4-6), where Java's
///   SaveFileChooser shows its CsvOptionPanel as an accessory.
/// - Save path with a stability box ticked and an evaluation without a stability (unreachable:
///   OpenRocket bug 164's fix clears the history when a box is ticked, and every evaluation of a
///   stability domain has one) is a BugError, Java's NullPointerException.
class GeneralOptimizationDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The goals, in the order of the goal combo box.
    enum class Goal
    {
        MAXIMIZE,  ///< "Maximize value" (MaximizationGoal)
        MINIMIZE,  ///< "Minimize value" (MinimizationGoal)
        SEEK,      ///< "Seek value of" (ValueSeekGoal)
    };

    /// How long the toggle stays disabled once a run is done (Java's Timer(750, ...)).
    static constexpr std::chrono::milliseconds kStartLockInterval{750};
    /// The width of the dialog's contents (MigLayout's "w 1200").
    static constexpr int kPreferredWidth = 1200;
    /// The table's least width and its height ("wmin 300lp, height 150lp").
    static constexpr int kTableMinWidth = 300;
    static constexpr int kTableHeight   = 150;
    /// The tree's width and height ("width 300lp, height 200lp").
    static constexpr int kTreeWidth  = 300;
    static constexpr int kTreeHeight = 200;
    /// The figure's height ("height 200lp").
    static constexpr int kFigureHeight = 200;
    /// The least width of the best value ("wmin 60lp").
    static constexpr int kBestValueMinWidth = 60;
    /// The sought value's and its unit selector's widths ("width 30lp", "width 20lp"; the spin
    /// box is as wide as its values need, where Java's SpinnerEditor(spinner, 4) makes its editor
    /// four columns wide).
    static constexpr int kSeekSpinnerWidth = 30;
    static constexpr int kSeekUnitWidth    = 20;
    /// MigLayout's gaps: related, unrelated and paragraph.
    static constexpr int kRelatedGap   = 4;
    static constexpr int kUnrelatedGap = 8;
    static constexpr int kParagraphGap = 12;
    /// The description's rows and its text's size (DescriptionArea(2, -3)).
    static constexpr int    kDescriptionRows = 2;
    static constexpr double kDescriptionSize = -3.0;
    /// The maximum stability's default, in calibers (Java: 5 * ref).
    static constexpr double kMaximumStabilityCalibers = 5.0;

    /// The dialog of @p document's optimization, a child of @p parent (its design window; null
    /// for none), with @p services (see the class comment). Not shown yet.
    /// @throws BugError when @p document holds no simulation or the services have no
    ///         SimulationExecutor
    GeneralOptimizationDialog(OpenRocketDocument& document, const GuiServices& services,
                              QWidget* parent);
    /// Lets go of the run, emitting nothing (end()).
    ~GeneralOptimizationDialog() override;
    GeneralOptimizationDialog(const GeneralOptimizationDialog&)            = delete;
    GeneralOptimizationDialog& operator=(const GeneralOptimizationDialog&) = delete;
    GeneralOptimizationDialog(GeneralOptimizationDialog&&)                 = delete;
    GeneralOptimizationDialog& operator=(GeneralOptimizationDialog&&)      = delete;

    /// What Tools > Rocket optimization does for @p window (BasicFrame.java:832-845: new
    /// GeneralOptimizationDialog(document, frame).setVisible(true)): without a simulation in
    /// @p document, the message "No simulations created yet to optimize" ("No simulations", an
    /// information; GeneralOptimizationDialog.info.noSims.*) and no dialog (null); otherwise a new
    /// dialog of @p document over @p window, shown, deleted once it is closed (DISPOSE_ON_CLOSE).
    /// @p window and @p document must outlive the dialog (the dialog is @p window's child).
    static GeneralOptimizationDialog* showDialog(OpenRocketDocument& document,
                                                 const GuiServices& services, QWidget& window);

    /// The dialog's title: "Rocket optimization" (GeneralOptimizationDialog.title).
    [[nodiscard]] static QString title();

    /// The text of a simulation in the simulation combo box (Java's createSimulationName()):
    /// @p simulationName, a space and @p configurationName, the latter in parentheses unless it
    /// begins with '[' or '(' and ends with ']' or ')' (Java's "^[\\[\\(].*[\\]\\)]$", without a
    /// line break inside).
    [[nodiscard]] static QString simulationName(const QString& simulationName,
                                                const QString& configurationName);

    /// The toggle's two texts (btn.start, btn.stop).
    [[nodiscard]] static QString startText();
    [[nodiscard]] static QString stopText();

    // ------------------------------------------------------------------------- the design

    /// The design (Java's baseDocument) and its working copy (Java's documentCopy).
    [[nodiscard]] OpenRocketDocument& baseDocument() const noexcept { return *m_baseDocument; }
    [[nodiscard]] OpenRocketDocument& workingCopy() const noexcept { return *m_documentCopy; }
    [[nodiscard]] const GuiServices&  services() const noexcept { return m_services; }

    /// The simulation of the working copy the simulation combo box shows (Java's
    /// getSelectedSimulation()).
    /// @throws BugError when it shows none
    [[nodiscard]] Simulation& selectedSimulation() const;
    /// The parameter the parameter combo box shows (Java's getSelectedParameter()).
    /// @throws BugError when it shows none
    [[nodiscard]] const OptimizableParameter& selectedParameter() const;
    /// The goal the goal combo box shows.
    [[nodiscard]] Goal selectedGoal() const;
    /// The optimizable parameters of the parameter combo box, in its order.
    [[nodiscard]] const std::vector<std::shared_ptr<const OptimizableParameter>>& parameters()
        const noexcept
    {
        return m_parameters;
    }
    /// The chosen modifiers, in the table's order (Java's selectedModifiers).
    [[nodiscard]] const std::vector<std::shared_ptr<SimulationModifier>>& selectedModifiers() const;

    // ------------------------------------------------------------------------- the history

    /// Every evaluation handed over since the history was cleared, each point once at its first
    /// place (Java's LinkedHashMap evaluationHistory; OptimizationPlotModel::findEvaluation()).
    [[nodiscard]] const std::vector<FunctionEvaluationData>& evaluationHistory() const noexcept
    {
        return m_evaluationHistory;
    }
    /// The path: the first step's old point, then every step's new point (Java's
    /// optimizationPath).
    [[nodiscard]] const std::vector<OptimizationPoint>& optimizationPath() const noexcept
    {
        return m_optimizationPath;
    }
    /// The status: the best value (SI; NaN for none) and the unit it shows in (the sought value's
    /// unit when the history was cleared last), the step count, the evaluations heard and the
    /// step size (relative to the ranges).
    [[nodiscard]] double      bestValue() const noexcept { return m_bestValue; }
    [[nodiscard]] const Unit& bestValueUnit() const noexcept { return *m_bestValueUnit; }
    [[nodiscard]] int         stepCount() const noexcept { return m_stepCount; }
    [[nodiscard]] int         evaluationCount() const noexcept { return m_evaluationCount; }
    [[nodiscard]] double      stepSize() const noexcept { return m_stepSize; }

    // ------------------------------------------------------------------------- the run

    /// Whether a run goes on (Java's running): from Start until its worker is done or a second
    /// click of the toggle resets it.
    [[nodiscard]] bool isRunning() const noexcept { return m_running; }
    /// The worker of the run going on and not stopped (Java's worker), or null.
    [[nodiscard]] OptimizationWorker* worker() const noexcept { return m_worker; }
    /// Whether the dialog was closed (end()).
    [[nodiscard]] bool isClosed() const noexcept { return m_closed; }

    /// The purge interval of the workers of later runs (OptimizationWorker::setPurgeInterval();
    /// OptimizationWorker::kPurgeInterval by default, 0 in the tests).
    void setPurgeInterval(std::chrono::milliseconds interval) noexcept
    {
        m_purgeInterval = interval;
    }
    [[nodiscard]] std::chrono::milliseconds purgeInterval() const noexcept
    {
        return m_purgeInterval;
    }
    /// How long the toggle stays disabled once a run is done (kStartLockInterval by default; 0 in
    /// the tests: enabled again in the next turn of the event loop).
    void setStartLockInterval(std::chrono::milliseconds interval);
    [[nodiscard]] std::chrono::milliseconds startLockInterval() const noexcept;

    // ------------------------------------------------------------------------- the widgets

    [[nodiscard]] ParameterSelectionTableModel& tableModel() const noexcept
    {
        return *m_tableModel;
    }
    [[nodiscard]] ParameterSelectionTable& table() const noexcept { return *m_table; }
    [[nodiscard]] DescriptionArea&         description() const noexcept { return *m_description; }
    [[nodiscard]] SimulationModifierTreeModel& treeModel() const noexcept { return *m_treeModel; }
    [[nodiscard]] SimulationModifierTree&      tree() const noexcept { return *m_tree; }
    [[nodiscard]] QPushButton&                 addButton() const noexcept { return *m_addButton; }
    [[nodiscard]] QPushButton&  removeButton() const noexcept { return *m_removeButton; }
    [[nodiscard]] QPushButton&  removeAllButton() const noexcept { return *m_removeAllButton; }
    [[nodiscard]] QComboBox&    simulationCombo() const noexcept { return *m_simulationCombo; }
    [[nodiscard]] QComboBox&    parameterCombo() const noexcept { return *m_parameterCombo; }
    [[nodiscard]] QComboBox&    goalCombo() const noexcept { return *m_goalCombo; }
    [[nodiscard]] QLabel&       goalLabel() const noexcept { return *m_goalLabel; }
    [[nodiscard]] UnitSpinBox&  seekSpinBox() const noexcept { return *m_seekSpinBox; }
    [[nodiscard]] UnitSelector& seekUnitSelector() const noexcept { return *m_seekUnitSelector; }
    [[nodiscard]] QCheckBox&    minimumStabilityBox() const noexcept { return *m_minimumBox; }
    [[nodiscard]] UnitSpinBox&  minimumStabilitySpinBox() const noexcept { return *m_minimumSpin; }
    [[nodiscard]] UnitSelector& minimumStabilityUnitSelector() const noexcept
    {
        return *m_minimumUnit;
    }
    [[nodiscard]] QCheckBox&    maximumStabilityBox() const noexcept { return *m_maximumBox; }
    [[nodiscard]] UnitSpinBox&  maximumStabilitySpinBox() const noexcept { return *m_maximumSpin; }
    [[nodiscard]] UnitSelector& maximumStabilityUnitSelector() const noexcept
    {
        return *m_maximumUnit;
    }
    /// The figure of the working copy's rocket and its scroll area.
    [[nodiscard]] RocketFigure&    figure() const noexcept { return *m_figure; }
    [[nodiscard]] ScaleScrollArea& figureScrollArea() const noexcept { return *m_figureScroll; }
    [[nodiscard]] QLabel&          bestValueLabel() const noexcept { return *m_bestValueLabel; }
    [[nodiscard]] QLabel&          stepCountLabel() const noexcept { return *m_stepCountLabel; }
    [[nodiscard]] QLabel& evaluationCountLabel() const noexcept { return *m_evaluationCountLabel; }
    [[nodiscard]] QLabel& stepSizeLabel() const noexcept { return *m_stepSizeLabel; }
    [[nodiscard]] QPushButton& startButton() const noexcept { return *m_startButton; }
    [[nodiscard]] QPushButton& plotButton() const noexcept { return *m_plotButton; }
    [[nodiscard]] QPushButton& saveButton() const noexcept { return *m_saveButton; }
    [[nodiscard]] QPushButton& applyButton() const noexcept { return *m_applyButton; }
    [[nodiscard]] QPushButton& resetButton() const noexcept { return *m_resetButton; }
    [[nodiscard]] QPushButton& closeButton() const noexcept { return *m_closeButton; }

    /// Closes the dialog (QDialog::done()), ending it first (end()).
    void done(int result) override;

protected:
    /// Ends a dialog that is closed while it is hidden too (QDialog's close of a shown dialog is
    /// done()).
    void closeEvent(QCloseEvent* event) override;

private:
    /// The status' rows: a label and its value, both with the tool tip.
    struct StatusRow
    {
        QLabel* label;
        QLabel* value;
    };

    // ---------------------------------------------------------------- building the dialog

    /// Java's loadOptimizationParameters(): the services' parameters sorted by their shown names.
    void loadOptimizationParameters();
    /// Java's loadSimulationModifiers() and the tree's populateTree(): the working copy's
    /// modifiers in the tree.
    void loadSimulationModifiers();
    /// The left column: the label, the table and the description.
    [[nodiscard]] QWidget* makeSelectedColumn(QWidget& content);
    /// The middle column: Add, Delete and Delete all.
    [[nodiscard]] QWidget* makeButtonColumn(QWidget& content);
    /// The right column: the label and the tree.
    [[nodiscard]] QWidget* makeAvailableColumn(QWidget& content);
    /// The titled box "Optimization options".
    [[nodiscard]] QWidget* makeOptionsBox(QWidget& content);
    /// The titled box "Required stability".
    [[nodiscard]] QWidget* makeStabilityBox(QWidget& content);
    /// One row of the stability box: its check box, spin box and unit selector, over @p limit.
    void addStabilityRow(QGridLayout& grid, int row, QWidget& parent, const QString& text,
                         const QString& tip, const std::shared_ptr<DoubleBinding>& limit,
                         QCheckBox*& box, UnitSpinBox*& spinBox, UnitSelector*& unitSelector,
                         const QString& name);
    /// The figure's row: the figure and the status.
    [[nodiscard]] QWidget* makeFigureRow(QWidget& content);
    /// A row of the status.
    [[nodiscard]] static StatusRow addStatusRow(QGridLayout& grid, int row, QWidget& parent,
                                                const QString& text, const QString& tip,
                                                const QString& name);
    /// The bottom row: Apply optimization, Reset and Close.
    [[nodiscard]] QWidget* makeBottomRow(QWidget& content);
    /// A button with @p text, @p tip and the object name @p name, which is no default button.
    [[nodiscard]] static QPushButton* makeButton(QWidget& parent, const QString& text,
                                                 const QString& tip, const QString& name);
    /// The connections of the widgets.
    void connectWidgets();

    /// Shows the 2D figure of @p rocket (a rocket of the working copy) in place of the one shown,
    /// fitted, the old one hidden and deleted later (Java builds its figure once; Reset shows the
    /// new copy's, OpenRocket bug 165).
    void showFigureOf(Rocket& rocket);

    // ---------------------------------------------------------------- Java's methods

    /// Java's populateSimulations(): the working copy's simulations, the one of the same text
    /// chosen again (the first otherwise).
    void populateSimulations();
    /// Java's populateParameters(): the parameters, the one of the same text chosen again
    /// ("Apogee altitude" at first).
    void populateParameters();
    /// Java's startOptimization().
    void startOptimization();
    /// Java's stopOptimization(): the first time during a run, the worker stopped (its done()
    /// follows); then the toggle reset.
    void stopOptimization();
    /// Java's clearHistory().
    void clearHistory();
    /// Java's updateSeekValueUnits(): the sought value 0 in the selected parameter's unit group.
    void updateSeekValueUnits();
    /// Java's updateCounters().
    void updateCounters();
    /// Java's updateComponents().
    void updateComponents();
    /// Java's addModifiers() of the tree's selection, and the history cleared.
    void addSelectedModifiers();
    /// Java's removeModifiers() of the table's selection, and the history cleared.
    void removeSelectedModifiers();
    /// "Delete all", and the history cleared.
    void removeAllModifiers();
    /// The toggle was clicked.
    void startButtonClicked();
    /// The user chose a simulation, a parameter or a goal.
    void simulationChosen();
    void parameterChosen();
    void goalChosen();
    /// Sets the toggle's state and text without answering it (Java's updating = true ...).
    void setStartButton(bool running);

    /// The domain of the stability limits now (see the class comment).
    [[nodiscard]] std::shared_ptr<const SimulationDomain> stabilityDomain() const;

    // ---------------------------------------------------------------- the results

    /// "Plot path" (Java's plotButton action).
    void plotPath();
    /// Java's savePath(): the questions, then the file (see the class comment).
    void savePath();
    /// The text "Save path" writes of the history with the field separator and the comment
    /// character of @p options, the header line when @p includeHeader (see the class comment).
    /// @throws BugError when the history is empty, or an evaluation has no stability while a
    ///         stability box is ticked
    [[nodiscard]] std::string pathText(const CsvOptionValues& options, bool includeHeader) const;
    /// Java's applyDesign().
    void applyDesign();
    /// Java's applyDesign()'s finally: the design's rocket thawed, then the undo step ended (also
    /// when the thaw throws).
    void endApply(Rocket& destination);
    /// Java's resetDesign().
    void resetDesign();

    // ---------------------------------------------------------------- the worker's hand-overs

    /// Whether @p worker is a stopped run's while another run goes on (its hand-overs and its
    /// done() are not that run's).
    [[nodiscard]] bool isOfAnotherRun(const OptimizationWorker& worker) const noexcept;
    void               functionEvaluated(const std::vector<FunctionEvaluationData>& evaluations);
    void               optimizationStepTaken(const OptimizationWorker&                worker,
                                             const std::vector<OptimizationStepData>& steps);
    void               workerDone(OptimizationWorker& worker, const std::optional<Error>& error);

    /// Ends the dialog (done(), closeEvent(), the destructor): every worker stopped and dropped
    /// (OpenRocket bug 160), nothing of it heard again. Nothing the second time.
    void end();
    /// Stops @p worker and lets it go: its signals no longer reach the dialog, and it is deleted
    /// later.
    void dropWorker(OptimizationWorker& worker);

    GuiServices                         m_services;
    OpenRocketDocument*                 m_baseDocument;
    std::unique_ptr<OpenRocketDocument> m_documentCopy;
    /// The window whose jobs the flights are.
    const QObject* m_jobWindow;

    std::vector<std::shared_ptr<const OptimizableParameter>> m_parameters;
    /// The simulations of the simulation combo box, in its order.
    std::vector<std::shared_ptr<Simulation>> m_simulations;

    /// The stability limits' units (UnitGroup::stabilityUnits() of the design's caliber) and the
    /// limits; the sought value.
    std::shared_ptr<UnitGroup::StabilityUnitGroup> m_stabilityUnits;
    std::shared_ptr<DoubleBinding>                 m_minimumStability;
    std::shared_ptr<DoubleBinding>                 m_maximumStability;
    std::shared_ptr<DoubleBinding>                 m_seekValue;
    std::vector<Signal<>::ScopedConnection>        m_stabilityConnections;
    Signal<>::ScopedConnection                     m_seekConnection;

    ParameterSelectionTableModel* m_tableModel{nullptr};
    SimulationModifierTreeModel*  m_treeModel{nullptr};
    ParameterSelectionTable*      m_table{nullptr};
    DescriptionArea*              m_description{nullptr};
    StyledLabel*                  m_selectedLabel{nullptr};
    SimulationModifierTree*       m_tree{nullptr};
    StyledLabel*                  m_availableLabel{nullptr};
    QPushButton*                  m_addButton{nullptr};
    QPushButton*                  m_removeButton{nullptr};
    QPushButton*                  m_removeAllButton{nullptr};
    QComboBox*                    m_simulationCombo{nullptr};
    QComboBox*                    m_parameterCombo{nullptr};
    QComboBox*                    m_goalCombo{nullptr};
    QLabel*                       m_goalLabel{nullptr};
    UnitSpinBox*                  m_seekSpinBox{nullptr};
    UnitSelector*                 m_seekUnitSelector{nullptr};
    QCheckBox*                    m_minimumBox{nullptr};
    UnitSpinBox*                  m_minimumSpin{nullptr};
    UnitSelector*                 m_minimumUnit{nullptr};
    QCheckBox*                    m_maximumBox{nullptr};
    UnitSpinBox*                  m_maximumSpin{nullptr};
    UnitSelector*                 m_maximumUnit{nullptr};
    QHBoxLayout*                  m_figureHolder{nullptr};
    RocketFigure*                 m_figure{nullptr};
    ScaleScrollArea*              m_figureScroll{nullptr};
    QLabel*                       m_bestValueLabel{nullptr};
    QLabel*                       m_stepCountLabel{nullptr};
    QLabel*                       m_evaluationCountLabel{nullptr};
    QLabel*                       m_stepSizeLabel{nullptr};
    QPushButton*                  m_startButton{nullptr};
    QPushButton*                  m_plotButton{nullptr};
    QPushButton*                  m_saveButton{nullptr};
    QPushButton*                  m_applyButton{nullptr};
    QPushButton*                  m_resetButton{nullptr};
    QPushButton*                  m_closeButton{nullptr};
    /// What a run disables (Java's disableComponents).
    std::vector<QWidget*> m_disableComponents;

    bool                      m_running{false};
    bool                      m_updating{false};
    bool                      m_closed{false};
    OptimizationWorker*       m_worker{nullptr};
    std::chrono::milliseconds m_purgeInterval;

    double      m_bestValue{0.0};
    const Unit* m_bestValueUnit;
    int         m_stepCount{0};
    int         m_evaluationCount{0};
    double      m_stepSize{0.0};

    std::vector<FunctionEvaluationData> m_evaluationHistory;
    std::vector<OptimizationPoint>      m_optimizationPath;

    /// Java's 750 ms Timer of done() (declared last: it goes first).
    QTimer m_startLock;
};

}  // namespace QtRocket::Gui
