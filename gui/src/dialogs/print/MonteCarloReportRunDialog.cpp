#include "QtRocket/gui/dialogs/print/MonteCarloReportRunDialog.h"

#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QObject>
#include <QProgressBar>
#include <QPushButton>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloAnalysisDriver.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// What a defect in an analysis is reported with, as the setup dialog's.
[[nodiscard]] QString analysisContext()
{
    return QStringLiteral("Monte Carlo analysis");
}

/// Java's %,d of @p count.
[[nodiscard]] QString groupedCount(int count)
{
    return QtStrings::fromUtf8(DecimalFormat("#,##0").format(count));
}

/// The settings of @p simulation, which has some (run() has checked them).
[[nodiscard]] const MonteCarloSettings& settingsOf(const Simulation& simulation)
{
    const std::optional<MonteCarloSettings>& settings = simulation.getLandingDispersionSettings();
    if (!settings.has_value())
    {
        bug("MonteCarloReportRunDialog: a simulation without landing-dispersion settings");
    }
    return *settings;
}

/// The trajectories of the analysis of @p simulation: the nominal one and the dispersed runs.
[[nodiscard]] int trajectoriesOf(const Simulation& simulation)
{
    return settingsOf(simulation).getRunCount() + 1;
}

}  // namespace

bool MonteCarloReportRunDialog::run(QWidget* owner, const GuiServices& services, QWidget* window,
                                    LandingDispersionAnalysisCache&          cache,
                                    std::vector<std::shared_ptr<Simulation>> simulations)
{
    if (simulations.empty())
    {
        return true;
    }
    SimulationExecutor* const executor = services.simulationExecutor();
    if (executor == nullptr)
    {
        bug("MonteCarloReportRunDialog: the services have no simulation executor");
    }
    // The executor hands no news over while one of its callbacks runs: the dialog would never
    // close (SimulationExecutor's class comment).
    if (executor->isHandingOver())
    {
        bug("A run dialog is not opened from inside a callback of the simulation executor");
    }
    for (const std::shared_ptr<Simulation>& simulation : simulations)
    {
        QTROCKET_ASSERT(simulation != nullptr);
        static_cast<void>(settingsOf(*simulation));
    }

    ModalDialog<MonteCarloReportRunDialog> dialog(owner, *executor, window, cache,
                                                  std::move(simulations));
    dialog.exec();
    const MonteCarloReportRunDialog* const ended = dialog.get();
    if (ended == nullptr || !ended->m_end.has_value())
    {
        // Gone with its owner: its trajectories were abandoned with its driver.
        return false;
    }
    const End end = *ended->m_end;
    switch (end.kind)
    {
        case End::Kind::SUCCEEDED:
            return true;
        case End::Kind::CANCELLED:
            return false;
        case End::Kind::FAILED:
            services.prompts().showMessage(
                owner, {.severity = UserPrompts::Severity::ERROR,
                        //: printdlg.monteCarlo.running.failed.title
                        .title = tr("Monte Carlo analysis failed"),
                        .lines = QStringList{QtStrings::fromUtf8(end.message)}});
            return false;
        case End::Kind::EXCEPTION:
            Guard::report(Guard::failureOf(end.exception, analysisContext()));
            return false;
    }
    QTROCKET_UNREACHABLE();
}

MonteCarloReportRunDialog::MonteCarloReportRunDialog(
    SimulationExecutor& executor, QWidget* window, LandingDispersionAnalysisCache& cache,
    std::vector<std::shared_ptr<Simulation>> simulations, QWidget* parent)
  : QDialog(parent),
    m_executor(&executor),
    m_window(window),
    m_cache(&cache),
    m_simulations(std::move(simulations))
{
    QTROCKET_ASSERT(!m_simulations.empty());
    setObjectName(QStringLiteral("MonteCarloReportRunDialog"));
    //: printdlg.monteCarlo.running.title
    setWindowTitle(tr("Running Monte Carlo analyses"));
    // ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);
    makeContent();
    // setSize(500, 155), setResizable(false).
    setFixedSize(kWidth, kHeight);
    startLater();
}

// The driver's callbacks capture this dialog: none comes after it, as the driver goes with it. The
// cache is not touched here (it may have gone with its window already).
MonteCarloReportRunDialog::~MonteCarloReportRunDialog() = default;

void MonteCarloReportRunDialog::makeContent()
{
    auto* const column = makeChild<QVBoxLayout>(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);

    // The panel of the label over the bar, both "growx".
    auto* const content = makeChild<QWidget>(this);
    content->setObjectName(QStringLiteral("content"));
    auto* const rows = makeChild<QVBoxLayout>(content);
    rows->setContentsMargins(kContentMargin, kContentMargin, kContentMargin, kContentMargin);
    m_progressLabel = makeChild<QLabel>(content, QStringLiteral(" "));
    m_progressLabel->setObjectName(QStringLiteral("progressLabel"));
    // The name of a simulation, whatever it holds, cut at the dialog's side when it is too long.
    m_progressLabel->setTextFormat(Qt::PlainText);
    m_progressLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    rows->addWidget(m_progressLabel);
    m_progressBar = makeChild<QProgressBar>(content);
    m_progressBar->setObjectName(QStringLiteral("progressBar"));
    int total = 0;
    for (const std::shared_ptr<Simulation>& simulation : m_simulations)
    {
        total += trajectoriesOf(*simulation);
    }
    m_progressBar->setRange(0, total);
    m_progressBar->setValue(0);
    // setStringPainted(true): the percentage.
    m_progressBar->setTextVisible(true);
    rows->addWidget(m_progressBar);
    column->addWidget(content);
    column->addStretch(1);

    auto* const buttons = makeChild<QWidget>(this);
    buttons->setObjectName(QStringLiteral("buttons"));
    auto* const buttonRow = makeChild<QHBoxLayout>(buttons);
    buttonRow->setContentsMargins(kButtonMargin, 0, kButtonMargin, kButtonMargin);
    buttonRow->addStretch(1);
    //: button.cancel
    m_cancelButton = makeChild<QPushButton>(buttons, tr("Cancel"));
    m_cancelButton->setObjectName(QStringLiteral("cancelButton"));
    // No default button, as in Java: Return does not cancel.
    m_cancelButton->setAutoDefault(false);
    buttonRow->addWidget(m_cancelButton);
    column->addWidget(buttons);
    connect(m_cancelButton, &QPushButton::clicked, this,
            guarded([this] { cancel(); }, analysisContext()));
}

std::size_t MonteCarloReportRunDialog::jobsInFlight() const noexcept
{
    return m_driver != nullptr ? m_driver->jobsInFlight() : 0;
}

void MonteCarloReportRunDialog::reject()
{
    if (m_end.has_value())
    {
        QDialog::reject();
        return;
    }
    Guard::run([this] { cancel(); }, analysisContext());
}

void MonteCarloReportRunDialog::startLater()
{
    QTimer::singleShot(0, this, guarded([this] { startNext(); }, analysisContext()));
}

void MonteCarloReportRunDialog::startNext()
{
    if (m_end.has_value())
    {
        // The user cancelled between two analyses.
        return;
    }
    try
    {
        startAnalysis();
    }
    catch (...)
    {
        // Nothing else would close the dialog. The jobs that were submitted go with the driver.
        m_driver.reset();
        finish({.kind      = End::Kind::EXCEPTION,
                .result    = nullptr,
                .message   = {},
                .exception = std::current_exception()});
    }
}

void MonteCarloReportRunDialog::startAnalysis()
{
    const Simulation& simulation = *m_simulations.at(m_current);
    // The driver goes with this dialog, and its callbacks with it.
    Result<std::unique_ptr<MonteCarloAnalysisDriver>> driver = MonteCarloAnalysisDriver::create(
        *m_executor, m_window.data(), simulation, settingsOf(simulation),
        {.progressed = [this](int completed, int /*total*/) { showProgress(completed); },
         .ended      = [this](const End& end) { analysisEnded(end); }});
    if (!driver.has_value())
    {
        // validateExtensions()'s UnsafeSimulationExtensionException, which ends Java's worker as
        // any failure does.
        finish({.kind      = End::Kind::FAILED,
                .result    = nullptr,
                .message   = driver.error().message,
                .exception = nullptr});
        return;
    }
    m_driver = std::move(*driver);
    m_driver->start();
}

void MonteCarloReportRunDialog::showProgress(int completed)
{
    const int overall = m_completedBefore + completed;
    m_progressBar->setValue(overall);
    // One call of arg(): a name may hold a "%2".
    //: printdlg.monteCarlo.running.progress
    m_progressLabel->setText(tr("%1: %2 of %3 trajectories")
                                 .arg(QtStrings::fromUtf8(m_simulations.at(m_current)->getName()),
                                      groupedCount(overall),
                                      groupedCount(m_progressBar->maximum())));
}

void MonteCarloReportRunDialog::analysisEnded(const End& end)
{
    // The driver lives until this returns: it is calling.
    const std::unique_ptr<MonteCarloAnalysisDriver> driver = std::move(m_driver);
    if (end.kind != End::Kind::SUCCEEDED)
    {
        finish(end);
        return;
    }
    try
    {
        takeResult(*driver, end);
    }
    catch (...)
    {
        if (m_end.has_value())
        {
            throw;
        }
        // Nothing else would close the dialog, as in startNext().
        finish({.kind      = End::Kind::EXCEPTION,
                .result    = nullptr,
                .message   = {},
                .exception = std::current_exception()});
    }
}

void MonteCarloReportRunDialog::takeResult(const MonteCarloAnalysisDriver& driver, const End& end)
{
    m_cache->put(m_simulations.at(m_current), end.result);
    m_completedBefore += driver.trajectoryCount();
    ++m_current;
    if (m_current == m_simulations.size())
    {
        finish(end);
        return;
    }
    startLater();
}

void MonteCarloReportRunDialog::cancel()
{
    if (m_cancelling || m_end.has_value())
    {
        return;
    }
    m_cancelling = true;
    m_cancelButton->setEnabled(false);
    //: LandingDispersionDlg.lbl.cancelling
    m_progressLabel->setText(tr("Cancelling after the current simulation step\u2026"));
    if (m_driver == nullptr)
    {
        // Before the first analysis or between two: nothing runs.
        finish(
            {.kind = End::Kind::CANCELLED, .result = nullptr, .message = {}, .exception = nullptr});
        return;
    }
    // The end comes once every job has come back (analysisEnded()).
    m_driver->cancel();
}

void MonteCarloReportRunDialog::finish(End end)
{
    const bool succeeded = end.kind == End::Kind::SUCCEEDED;
    m_end                = std::move(end);
    done(succeeded ? QDialog::Accepted : QDialog::Rejected);
}

}  // namespace QtRocket::Gui
