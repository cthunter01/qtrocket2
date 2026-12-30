#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include <QDialog>
#include <QObject>
#include <QPointer>

#include "QtRocket/gui/dialogs/simulation/MonteCarloAnalysisDriver.h"

class QLabel;
class QProgressBar;
class QPushButton;
class QWidget;

namespace QtRocket
{
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;
class LandingDispersionAnalysisCache;
class SimulationExecutor;

/// OpenRocket's "Running Monte Carlo analyses" (swing gui/dialogs/MonteCarloReportRunDialog.java):
/// runs the analyses that a printed Monte Carlo report lacks, one after another in the order
/// given, each with its simulation's own landing-dispersion settings, and puts each result into
/// the window's cache as soon as it is there. Modal to the application, kWidth x kHeight and not
/// resizable: a label ("progressLabel", a blank until the first trajectory has completed, then
/// "<simulation>: <completed> of <total> trajectories", both counted over every analysis, the
/// nominal trajectories included, their digits grouped), a bar over the same count with its
/// percentage ("progressBar") and Cancel ("cancelButton"; no default button).
///
/// Each analysis is a MonteCarloAnalysisDriver's, its trajectories jobs of the design's window on
/// the services' executor. The next one starts in a turn of the event loop of its own, never
/// inside the executor's callback that ended the one before.
///
/// Cancel, Escape and the window's close button cancel the analysis that runs, and no further one
/// starts: the button is disabled, the label says "Cancelling after the current simulation
/// step...", and the dialog closes when every trajectory out has come back. The results of the
/// analyses that had finished stay in the cache.
///
/// Deviations from OpenRocket:
/// - The analyses fly duplicates of the simulations on the application's executor, the cache is
///   touched on the GUI thread only, and a cancelled dialog closes when its trajectories have
///   ended (OpenRocket bug 245: Java's worker flies the document's own simulation and writes the
///   cache, from its own thread, and done() closes the dialog at once while the analysis runs on,
///   beside whatever the user does next).
/// - A simulation without landing-dispersion settings is a BugError (Java leaves it out without a
///   word; nobody asks for one: MonteCarloReportOptionsDialog::ask() gives none).
/// - An exception that leaves a trajectory, or that starting an analysis, dealing with a trajectory
///   that came back or keeping a result throws (a defect), is reported as an internal error, as the
///   setup dialog's (LandingDispersionDialog), where Java shows its message.
class MonteCarloReportRunDialog final : public QDialog
{
    Q_OBJECT

public:
    /// setSize(500, 155).
    static constexpr int kWidth  = 500;
    static constexpr int kHeight = 155;
    /// The content's margin: MigLayout's "ins 12" in an empty border of 4; and the buttons', "ins
    /// 0 12 12 12".
    static constexpr int kContentMargin = 16;
    static constexpr int kButtonMargin  = 12;

    /// Runs the analyses of @p simulations (the document's, each with landing-dispersion settings
    /// that MonteCarloTrajectory::validateExtensions() lets fly) over @p owner, which may be null,
    /// as jobs of @p window, and puts their results into @p cache (the window's). True when every
    /// one is in it; true at once, without a dialog, for no simulation. False when the user
    /// cancelled, when the dialog went with its owner, and after a failure, which ends the runs
    /// and is told once the dialog has closed: a trajectory that cancelled itself or an analysis
    /// that cannot be made by an ERROR message over @p owner, an exception through Guard.
    /// @throws BugError, before the dialog is made, without an executor in the services, while it
    ///         hands news over (SimulationExecutor::isHandingOver(): the dialog would never close)
    ///         and for a simulation that is null or without settings
    [[nodiscard]] static bool run(QWidget* owner, const GuiServices& services, QWidget* window,
                                  LandingDispersionAnalysisCache&          cache,
                                  std::vector<std::shared_ptr<Simulation>> simulations);

    /// The dialog of run(), not shown yet: the first analysis starts in the next turn of the event
    /// loop. @p simulations is not empty.
    MonteCarloReportRunDialog(SimulationExecutor& executor, QWidget* window,
                              LandingDispersionAnalysisCache&          cache,
                              std::vector<std::shared_ptr<Simulation>> simulations,
                              QWidget*                                 parent = nullptr);
    /// Abandons the trajectories still out.
    ~MonteCarloReportRunDialog() override;
    MonteCarloReportRunDialog(const MonteCarloReportRunDialog&)            = delete;
    MonteCarloReportRunDialog& operator=(const MonteCarloReportRunDialog&) = delete;
    MonteCarloReportRunDialog(MonteCarloReportRunDialog&&)                 = delete;
    MonteCarloReportRunDialog& operator=(MonteCarloReportRunDialog&&)      = delete;

    [[nodiscard]] QLabel&       progressLabel() const noexcept { return *m_progressLabel; }
    [[nodiscard]] QProgressBar& progressBar() const noexcept { return *m_progressBar; }
    [[nodiscard]] QPushButton&  cancelButton() const noexcept { return *m_cancelButton; }
    /// How many trajectories are out.
    [[nodiscard]] std::size_t jobsInFlight() const noexcept;

    /// Escape and the close button (Java's windowClosing()): cancel(), the dialog staying open
    /// until the trajectories out have come back.
    void reject() override;

private:
    using End = MonteCarloAnalysisDriver::End;

    /// The label, the bar and the button.
    void makeContent();
    /// The analysis m_current starts in the next turn of the event loop.
    void startLater();
    /// Starts the analysis m_current; what it throws ends the dialog.
    void startNext();
    /// Makes the driver of the analysis m_current and starts it.
    void startAnalysis();
    /// The trajectory number @p completed of the analysis m_current has completed (Java's
    /// process()).
    void showProgress(int completed);
    /// The analysis m_current has ended (Java's done()); what taking its result throws ends the
    /// dialog.
    void analysisEnded(const End& end);
    /// The analysis m_current, @p driver's, SUCCEEDED as @p end says: its result into the cache,
    /// and the next analysis or the end.
    void takeResult(const MonteCarloAnalysisDriver& driver, const End& end);
    /// The user's Cancel (Java's cancel()).
    void cancel();
    /// Closes the dialog, whose runs have ended as @p end says.
    void finish(End end);

    SimulationExecutor*                      m_executor;
    QPointer<QWidget>                        m_window;
    LandingDispersionAnalysisCache*          m_cache;
    std::vector<std::shared_ptr<Simulation>> m_simulations;
    /// The analysis that runs or starts next.
    std::size_t m_current{0};
    /// The trajectories of the analyses before it.
    int m_completedBefore{0};
    /// The analysis that runs; null before the first one and between two.
    std::unique_ptr<MonteCarloAnalysisDriver> m_driver;
    /// The user's Cancel: the dialog closes once the driver has ended.
    bool m_cancelling{false};
    /// How the runs ended; none while they go on.
    std::optional<End> m_end;

    QLabel*       m_progressLabel{nullptr};
    QProgressBar* m_progressBar{nullptr};
    QPushButton*  m_cancelButton{nullptr};
};

}  // namespace QtRocket::Gui
