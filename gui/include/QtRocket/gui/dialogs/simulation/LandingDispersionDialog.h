#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>

#include <QDialog>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTableView>

#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QWidget;

namespace QtRocket
{
class MonteCarloResult;
class SimulationRun;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;
class LandingDispersionAnalysisCache;
class LandingDispersionParameterModel;

/// OpenRocket's Monte Carlo setup dialog (swing gui/simulation/LandingDispersionDialog.java):
/// "Monte Carlo analysis (em dash) <simulation>" (title()), which configures a landing-dispersion
/// analysis of one simulation, saves its settings into the simulation, runs it without changing
/// the simulation, keeps its result in the window's cache and opens the results dialog. Modal to
/// the application, kWidth x kHeight and at least kMinimumWidth x kMinimumHeight, centred over its
/// window; kContentMargin of margin, the cards and their buttons kCardGap apart. Two cards
/// ("cards", a QStackedWidget: CardLayout), each with a row of buttons under it ("buttonCards"):
///
/// The setup card ("setupPanel", kSetupCard; its parts kSetupGap apart):
/// - the introduction ("introduction": LandingDispersionDlg.lbl.introduction, wrapped);
/// - "Dispersed runs:" ("runsLabel") with its spin box ("runCountSpinner", kRunCountWidth wide:
///   MonteCarloSettings::kMinRunCount to kMaxRunCount, steps of kRunCountStep, its numbers
///   grouped as Java's NumberEditor shows them; both with the runs' HTML tool tip; Enter while its
///   text has been edited commits that text, or refuses one it cannot take, and goes no further,
///   as JFormattedTextField's CommitAction, and else presses the default button); "Master seed:"
///   ("seedLabel") with its field ("seedField", kSeedFieldWidth wide) and "New seed"
///   ("newSeedButton": a random signed 32-bit seed, Java's ThreadLocalRandom.nextInt()), both
///   with the seed's tool tip;
/// - "Input spreads:" ("spreadsLabel") with "Reset to default" ("defaultValuesButton":
///   LandingDispersionParameterModel::setDefaultValues()) and "All fixed"
///   ("allFixedButton": setAllFixed()), each with its tool tip;
/// - the parameter table ("parameterTable", a MonteCarloTableView over a
///   LandingDispersionParameterModel, its header without tool tips: one row selected at a time,
///   the first when the dialog opens (setRowSelectionInterval(0, 0): no lead column yet); rows at
///   least kRowHeight high; the columns' starting widths Java's preferred ones (kGroupColumnWidth
///   to kUnitColumnWidth), the last stretched, the columns dragged into another order and resized
///   as a JTable's; JTable's keys: Enter and Shift+Enter move to the next and the previous cell,
///   never pressing the default button, and typed text starts no search; the distribution edited
///   through a MonteCarloDistributionDelegate, which a single click opens with its list dropped
///   down (BasicTableUI starts DefaultCellEditor's combo box and reposts the press to it, whose
///   popup opens), the spread through a text editor (DoubleCellDelegate, a double click, a key or
///   F2) parsed as Java's Double);
/// - the "Selected parameter" box ("parameterHelp", kHelpHeight high) with the selected row's help,
///   two spaces and its distribution's explanation (distributionExplanation()), or nothing
///   ("parameterDescription", read-only, wrapped at words, scrolled to its start), renewed with
///   every change of the selection or of the table;
/// - the buttons: "Plot cached analysis" ("plotCachedButton", its tool tip; shown only while the
///   window's cache holds a result for the simulation and the settings shown: renewed with every
///   change of the run count, the seed or the table), Close ("closeButton") and "Run analysis"
///   ("runButton", the default button).
///
/// The progress card ("progressPanel", kProgressCard; kProgressMargin of margin, its content
/// centred): "Running Monte Carlo trajectories..." ("heading", bold and 2 points larger), the
/// percentage bar ("progressBar", 0 to 100, at least kProgressBarMinimumWidth wide) and "Completed
/// trajectory <n> of <total>" ("progressLabel"), and the Cancel button under it ("cancelButton",
/// then the default button).
///
/// The settings (Java's buildSettings()): the run count, the seed (the field's text as Java's
/// Integer.parseInt(text.trim()) reads it: RandomSeedControls::parseRandomSeed()) and every row's
/// distribution and spread times its unit's multiplier (MonteCarloSettings::Builder; a spread of 0
/// fixes the parameter). The dialog opens with the simulation's saved settings, or else those of
/// the cached result valid for the simulation (selectInitialSettings()), or else 500 runs, a new
/// seed and the default spreads. Run, "Plot cached analysis" and Close (when the settings shown
/// differ from those saved last: LandingDispersionAnalysisCache::settingsMatch()) save the settings
/// into the simulation when they differ from its own (persistSettings()): a change of the
/// simulation (Simulation::setLandingDispersionSettings()), which the document hears as Java's
/// stateChanged() does (not saved since, the redo history dropped).
///
/// Run analysis (Java's startAnalysis()):
/// - an open cell editor is committed first; a run count the spin box cannot read, a seed that is
///   no signed 32-bit integer or a spread that is not finite or negative is refused with its
///   message under "Invalid Monte Carlo input" (an ERROR message through the services' prompts);
/// - when every spread is zero, the yes/no question "No explicit uncertainties" (a WARNING) asks
///   whether to go on;
/// - the settings are saved, then the analysis is made (MonteCarloAnalysis::create(): one template
///   duplicate of the simulation, every sample drawn); a simulation with an extension that is not
///   safe for an analysis is refused with the analysis' text under "Monte Carlo analysis failed"
///   (an ERROR message), and the setup card stays;
/// - the progress card shows, "Completed trajectory 0 of <runs + 1>", and the analysis runs on the
///   services' SimulationExecutor: the dialog keeps at most MonteCarloAnalysis::maxJobsInFlight(
///   threadCount()) trajectories submitted (decision O-M7-22), each its job's SimulationRun with
///   the job's extra listeners (its fresh variation listener), as a job of the window, never
///   adopted, outside UserPrompts::runSimulations(), and submits the next as one comes back; every
///   job that comes back is handed to MonteCarloAnalysis::complete() (also after the analysis has
///   ended: it is only counted back then), and each that counts moves the bar
///   (MathUtil::javaRound(100 * completed / total)) and the label.
/// The end, handled once, in the callback whose complete() ended the analysis (Java's done()):
/// - SUCCEEDED: the result (MonteCarloAnalysis::takeResult(), its elapsed time measured from Run
///   with std::chrono::steady_clock) goes into the window's cache
///   (LandingDispersionAnalysisCache::put()), the dialog closes (accepted), and the results dialog
///   of the result opens (LandingDispersionResultsDialog::showResults(), a child of the window) in
///   a turn of the event loop of its own (a zero-time QTimer whose context is the window: never
///   inside the executor's callback);
/// - FAILED (an exception: a BugError of the program, an extension or a listener): the jobs still
///   out are abandoned, the setup card comes back (restoreSetupAfterFailure()) and the exception is
///   reported through Guard (Guard::failureOf(), the internal error dialog), where Java shows its
///   message under "Monte Carlo analysis failed";
/// - CANCELLED by a trajectory (a listener's or an extension's SimulationCancelledException, not
///   the user's Cancel): as FAILED, but the message is the cancellation's under "Monte Carlo
///   analysis failed" (Java's ExecutionException of its CancellationException).
/// Cancel (and Close, Escape or the window's close button while the analysis runs: Java's
/// closeDialog()) cancels the analysis (MonteCarloAnalysis::cancel()) and every job still out
/// (SimulationExecutor::cancel()), disables itself and shows "Cancelling after the current
/// simulation step..."; the dialog closes once every job has come back (each counted back), with
/// nothing cached (the settings were saved at Run).
///
/// "Plot cached analysis" (Java's plotCachedAnalysis()): the cached result of the settings shown
/// (refused as Run refuses, and the button renewed, when they cannot be read or have none), the
/// settings saved, the dialog closed (accepted) and the results dialog opened as after a run.
///
/// The window's estimate: the dialog calls the opener's pause function with true as the last step
/// of its making, and with false once: when it closes without opening the results dialog, or
/// when the results dialog it opened closes (never when either is destroyed open with its
/// window), so that the estimate of the flight stays paused while the Monte Carlo dialogs are open
/// (decision O-M7-2, as SimulationDialogs::EditRequest::pauseBackgroundRuns).
///
/// Threads: everything happens on the GUI thread; the trajectories run on the executor's threads
/// (a duplicate each, owned by its job), and their results come back in the executor's callbacks.
/// The dialog abandons the jobs it still has out when it is destroyed (with its window: the
/// window abandons them first, MainWindow's destructor). Neither the destructor nor anything
/// after the window's members are gone touches the cache.
///
/// Deviations from OpenRocket:
/// - showDialog() shows the dialog and returns at once, the dialog deleted once it is closed
///   (Java's setVisible(true) waits until it is closed; it is modal to the application either
///   way); the results dialog opens in the next turn of the event loop instead of inside done().
/// - The analysis runs on the application's shared executor, not on a pool of the settings' thread
///   count (the settings have none: MonteCarloSettings); the template is taken at Run (the
///   simulation cannot change while the dialog is modal anyway).
/// - A seed draws QtRocket's own samples (decision U-M7-2): the same seed gives other landing
///   points than OpenRocket's.
/// - Cancel closes the dialog once the trajectories that were out have come back (Java closes it
///   at once, its trajectories still running): the "Cancelling..." label shows meanwhile.
/// - A failure of the analysis that is an exception (a defect) is reported as an internal error;
///   the refusal of an unsafe extension comes at Run, before the progress card shows (Java shows
///   the progress card first and the message when the worker fails).
/// - The table's columns start at Java's preferred widths, the last stretched (a JTable with
///   AUTO_RESIZE_ALL_COLUMNS shares its width among them); a spread that is no number closes its
///   editor unchanged (Java keeps the editor open with a red border).
/// - The panels are Qt's: a QStackedWidget for each CardLayout, a QGroupBox for the titled border,
///   the introduction a word-wrapped label.
class LandingDispersionDialog final : public QDialog
{
    Q_OBJECT

public:
    /// What pauses the window's estimate (true) and ends that pause (false); may be empty.
    using PauseBackgroundRuns = std::function<void(bool paused)>;

    /// The dialog's objectName.
    static constexpr const char* kObjectName = "LandingDispersionDialog";
    /// setSize(800, 590) and setMinimumSize(620, 470).
    static constexpr int kWidth         = 800;
    static constexpr int kHeight        = 590;
    static constexpr int kMinimumWidth  = 620;
    static constexpr int kMinimumHeight = 470;
    /// The cards' indices.
    static constexpr int kSetupCard    = 0;
    static constexpr int kProgressCard = 1;
    /// The content's empty border (12) and the gap above the buttons (BorderLayout(0, 10)).
    static constexpr int kContentMargin = 12;
    static constexpr int kCardGap       = 10;
    /// The setup card's gaps (BorderLayout(0, 8)).
    static constexpr int kSetupGap = 8;
    /// The run count's spin box ("w 90!") and its step (SpinnerNumberModel's 50).
    static constexpr int kRunCountWidth = 90;
    static constexpr int kRunCountStep  = 50;
    /// The seed field's width ("[110!]").
    static constexpr int kSeedFieldWidth = 110;
    /// The help box's height (setPreferredSize(0, 90)) and its text's margins (3, 5, 3, 5).
    static constexpr int kHelpHeight         = 90;
    static constexpr int kHelpVerticalMargin = 3;
    static constexpr int kHelpSideMargin     = 5;
    /// The rows' least height (Math.max(rowHeight, 22)).
    static constexpr int kRowHeight = 22;
    /// The columns' preferred widths: 85, 220, 145, 90, 85.
    static constexpr int kGroupColumnWidth        = 85;
    static constexpr int kParameterColumnWidth    = 220;
    static constexpr int kDistributionColumnWidth = 145;
    static constexpr int kSpreadColumnWidth       = 90;
    static constexpr int kUnitColumnWidth         = 85;
    /// The progress card's margin ("ins 30") and the bar's least width ("w 500::").
    static constexpr int kProgressMargin          = 30;
    static constexpr int kProgressBarMinimumWidth = 500;
    /// How much larger the heading's font is (getSize2D() + 2).
    static constexpr int kHeadingSizeIncrease = 2;

    /// The dialog of @p simulation (which must not be null; the document's), as a child of
    /// @p window (the design's window, which must not be null: the dialog is a window of its own,
    /// centred over it, its trajectories are jobs of it, and the results dialog is its child),
    /// with the services @p services (its questions, its executor; they must outlive the dialog
    /// and the results dialog), the window's cache @p cache (which outlives it) and the opener's
    /// @p pauseBackgroundRuns (see the class comment). Not shown yet.
    /// @throws BugError when @p simulation or @p window is null
    LandingDispersionDialog(const GuiServices& services, std::shared_ptr<Simulation> simulation,
                            LandingDispersionAnalysisCache& cache,
                            PauseBackgroundRuns pauseBackgroundRuns, QWidget* window);
    /// Abandons the jobs still out (see the class comment).
    ~LandingDispersionDialog() override;
    LandingDispersionDialog(const LandingDispersionDialog&)            = delete;
    LandingDispersionDialog& operator=(const LandingDispersionDialog&) = delete;
    LandingDispersionDialog(LandingDispersionDialog&&)                 = delete;
    LandingDispersionDialog& operator=(LandingDispersionDialog&&)      = delete;

    /// What OpenRocket's new LandingDispersionDialog(window, simulation).setVisible(true) does,
    /// for the Simulations tab's Monte Carlo button and popup item (util/SimulationDialogs'
    /// opener): makes the dialog (the arguments of the constructor), shows it modal to the
    /// application and returns at once; the dialog is deleted once it is closed, however it is
    /// closed.
    static LandingDispersionDialog& showDialog(const GuiServices&              services,
                                               std::shared_ptr<Simulation>     simulation,
                                               LandingDispersionAnalysisCache& cache,
                                               PauseBackgroundRuns             pauseBackgroundRuns,
                                               QWidget&                        window);

    /// "Monte Carlo analysis (em dash) <simulation>" (LandingDispersionDlg.title).
    [[nodiscard]] static QString title(const QString& simulationName);

    /// Java's selectInitialSettings(): @p saved when there are, else those of @p cached (null:
    /// none), else none.
    [[nodiscard]] static std::optional<MonteCarloSettings> selectInitialSettings(
        const std::optional<MonteCarloSettings>& saved, const MonteCarloResult* cached);

    /// Java's persistSettings(): saves @p settings into @p simulation unless it has settings that
    /// match them (LandingDispersionAnalysisCache::settingsMatch()), so that settings the user did
    /// not change neither change nor dirty the simulation.
    static void persistSettings(Simulation& simulation, const MonteCarloSettings& settings);

    /// Java's distributionExplanation(): LandingDispersionDlg.distribution.<key>.help.
    [[nodiscard]] static QString distributionExplanation(MonteCarloDistribution distribution);

    /// The simulation analysed.
    [[nodiscard]] const std::shared_ptr<Simulation>& simulation() const noexcept
    {
        return m_simulation;
    }

    /// Whether an analysis runs (its trajectories out, or coming back after a Cancel).
    [[nodiscard]] bool isRunning() const noexcept { return m_session != nullptr; }
    /// How many trajectories are out (submitted and not come back); 0 while nothing runs.
    [[nodiscard]] std::size_t jobsInFlight() const noexcept;

    /// The controls (see the class comment).
    [[nodiscard]] QStackedWidget& cards() const noexcept { return *m_cards; }
    [[nodiscard]] QStackedWidget& buttonCards() const noexcept { return *m_buttonCards; }
    [[nodiscard]] QLabel&         introduction() const noexcept { return *m_introduction; }
    [[nodiscard]] QLabel&         runsLabel() const noexcept { return *m_runsLabel; }
    [[nodiscard]] QSpinBox&       runCountSpinner() const noexcept { return *m_runCount; }
    [[nodiscard]] QLabel&         seedLabel() const noexcept { return *m_seedLabel; }
    [[nodiscard]] QLineEdit&      seedField() const noexcept { return *m_seedField; }
    [[nodiscard]] QPushButton&    newSeedButton() const noexcept { return *m_newSeed; }
    [[nodiscard]] QLabel&         spreadsLabel() const noexcept { return *m_spreadsLabel; }
    [[nodiscard]] QPushButton&    defaultValuesButton() const noexcept { return *m_defaultValues; }
    [[nodiscard]] QPushButton&    allFixedButton() const noexcept { return *m_allFixed; }
    [[nodiscard]] QTableView&     parameterTable() const noexcept { return *m_parameterTable; }
    [[nodiscard]] LandingDispersionParameterModel& parameterModel() const noexcept
    {
        return *m_parameterModel;
    }
    [[nodiscard]] QWidget&        parameterHelp() const noexcept { return *m_parameterHelp; }
    [[nodiscard]] QPlainTextEdit& parameterDescription() const noexcept
    {
        return *m_parameterDescription;
    }
    [[nodiscard]] QLabel&       heading() const noexcept { return *m_heading; }
    [[nodiscard]] QProgressBar& progressBar() const noexcept { return *m_progressBar; }
    [[nodiscard]] QLabel&       progressLabel() const noexcept { return *m_progressLabel; }
    [[nodiscard]] QPushButton&  runButton() const noexcept { return *m_runButton; }
    [[nodiscard]] QPushButton&  plotCachedButton() const noexcept { return *m_plotCachedButton; }
    [[nodiscard]] QPushButton&  closeButton() const noexcept { return *m_closeButton; }
    [[nodiscard]] QPushButton&  cancelButton() const noexcept { return *m_cancelButton; }

    /// Escape and the window's close button (QDialog::closeEvent() calls it; Java's escape close
    /// operation and windowClosing()): closeDialog(), the dialog staying open while it cancels.
    void reject() override;

private:
    /// One run of the analysis: the analysis, its jobs out by trajectory index, its start.
    struct Session;

    /// The setup card.
    [[nodiscard]] QWidget* makeSetupPanel();
    /// The run count, seed and spread controls.
    [[nodiscard]] QWidget* makeConfigurationControls(QWidget* parent);
    /// The parameter table.
    void makeParameterTable(QWidget* parent);
    /// The help box.
    [[nodiscard]] QWidget* makeHelpPanel(QWidget* parent);
    /// The progress card.
    [[nodiscard]] QWidget* makeProgressPanel();
    /// The setup card's buttons.
    [[nodiscard]] QWidget* makeSetupButtons();
    /// The progress card's button.
    [[nodiscard]] QWidget* makeProgressButtons();

    /// Java's updateParameterDescription() of the selected row.
    void updateParameterDescription();
    /// The settings shown, or nullopt (with the message when @p showErrors) when they cannot be
    /// read; an open editor committed first (Java's readSettings()).
    [[nodiscard]] std::optional<MonteCarloSettings> readSettings(bool showErrors);
    /// The settings shown (Java's buildSettings()).
    [[nodiscard]] std::optional<MonteCarloSettings> buildSettings(bool showErrors);
    /// Shows @p settings (Java's loadSettings()).
    void loadSettings(const MonteCarloSettings& settings);
    /// Commits the table's open cell editor, if any.
    void commitTableEdit();
    /// Shows or hides "Plot cached analysis" (Java's updateCachedAnalysisButton()).
    void updateCachedAnalysisButton();
    /// "Invalid Monte Carlo input" with @p message.
    void showInputError(const QString& message);
    /// "Monte Carlo analysis failed" with @p message.
    void showFailure(const QString& message);
    /// Saves @p settings (Java's saveSettings()).
    void saveSettings(const MonteCarloSettings& settings);

    /// "Run analysis" (Java's startAnalysis()).
    void startAnalysis();
    /// "Plot cached analysis".
    void plotCachedAnalysis();
    /// Cancel (Java's cancelAnalysis()).
    void cancelAnalysis();
    /// Close, Escape, the window's close button (Java's closeDialog()).
    void closeDialog();

    /// Submits the next jobs of @p session up to the cap (the header's submitMore()).
    void submitMore(const std::shared_ptr<Session>& session);
    /// The job @p index of @p session came back with @p run and @p exception.
    void trajectoryEnded(const std::shared_ptr<Session>& session, int index,
                         const SimulationRun& run, const std::exception_ptr& exception);
    /// Shows how many trajectories have completed.
    void updateProgress(const Session& session);
    /// The analysis of @p session succeeded: cached, closed, the results opened.
    void analysisSucceeded(Session& session);
    /// The analysis of @p session ended otherwise than by the user: the jobs out abandoned, the
    /// setup card back, the failure shown.
    void analysisFailed(Session& session);
    /// The jobs of the user's Cancel have all come back: the dialog closes.
    void cancellationDone();
    /// Abandons every job of @p session still out.
    void abandonJobs(Session& session);
    /// Java's restoreSetupAfterFailure().
    void restoreSetupAfterFailure();
    /// Opens the results dialog of @p result in the next turn of the event loop and closes this
    /// dialog (accepted); the pause then ends when the results dialog closes.
    void showResultsLater(std::shared_ptr<const MonteCarloResult> result);
    /// Closes the dialog (Java's dispose()) with @p result.
    void dispose(int result);
    /// The dialog has closed: the pause ends unless the results dialog follows.
    void dialogFinished();

    const GuiServices*              m_services;
    std::shared_ptr<Simulation>     m_simulation;
    LandingDispersionAnalysisCache* m_cache;
    PauseBackgroundRuns             m_pauseBackgroundRuns;
    QPointer<QWidget>               m_window;
    /// The settings saved last (Java's settingsAtLastSave).
    std::optional<MonteCarloSettings> m_settingsAtLastSave;
    /// The analysis running, or null (Java's worker).
    std::shared_ptr<Session> m_session;
    /// Whether the results dialog follows this one (the pause ends with it).
    bool m_resultsFollow{false};
    /// Whether the pause has begun and not ended.
    bool m_paused{false};

    LandingDispersionParameterModel* m_parameterModel       = nullptr;
    QStackedWidget*                  m_cards                = nullptr;
    QStackedWidget*                  m_buttonCards          = nullptr;
    QLabel*                          m_introduction         = nullptr;
    QLabel*                          m_runsLabel            = nullptr;
    QSpinBox*                        m_runCount             = nullptr;
    QLabel*                          m_seedLabel            = nullptr;
    QLineEdit*                       m_seedField            = nullptr;
    QPushButton*                     m_newSeed              = nullptr;
    QLabel*                          m_spreadsLabel         = nullptr;
    QPushButton*                     m_defaultValues        = nullptr;
    QPushButton*                     m_allFixed             = nullptr;
    MonteCarloTableView*             m_parameterTable       = nullptr;
    QWidget*                         m_parameterHelp        = nullptr;
    QPlainTextEdit*                  m_parameterDescription = nullptr;
    QLabel*                          m_heading              = nullptr;
    QProgressBar*                    m_progressBar          = nullptr;
    QLabel*                          m_progressLabel        = nullptr;
    QPushButton*                     m_runButton            = nullptr;
    QPushButton*                     m_plotCachedButton     = nullptr;
    QPushButton*                     m_closeButton          = nullptr;
    QPushButton*                     m_cancelButton         = nullptr;
};

}  // namespace QtRocket::Gui
