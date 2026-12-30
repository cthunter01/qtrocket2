#include "QtRocket/gui/dialogs/print/MonteCarloReportRunDialog.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QLabel>
#include <QObject>
#include <QProgressBar>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "dialogs/print/MonteCarloReportOptionsPins.h"
#include "dialogs/simulation/EndingExtension.h"
#include "dialogs/simulation/FaultyExecutor.h"

// The run dialog of the printed Monte Carlo report (swing gui/dialogs/MonteCarloReportRunDialog):
// what it shows, its analyses one after another into the cache, Cancel at every moment, its
// failures and what it refuses. The analyses fly 'A simple model rocket' #1 and a duplicate of it,
// a few runs each, on the tests' executor, which runs a trajectory when the test says; nothing of
// a flight's values is checked (the chaotic-flight rule). MonteCarloReportRunDialogThreadsTest
// (QTROCKET_GUI_THREADED_SUITES) runs them on the application's executor.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloReportRunDialogTest        = Gui::Test::GuiTest;
using MonteCarloReportRunDialogThreadsTest = Gui::Test::GuiTest;
using Executor                             = Gui::Test::ManualSimulationExecutor;
using Kind                                 = Gui::Test::ScriptedUserPrompts::Kind;
using Gui::Test::Ending;
using Gui::Test::EndingExtension;

/// Passes the questions on, and notes over what a message is shown and whether a dialog is open
/// then.
class MessageWatch final : public Gui::Test::ForwardingUserPrompts
{
public:
    using ForwardingUserPrompts::ForwardingUserPrompts;

    void showMessage(QWidget* parent, const Message& message) override
    {
        messageParent    = parent;
        dialogWasStillUp = QApplication::activeModalWidget() != nullptr;
        ForwardingUserPrompts::showMessage(parent, message);
    }

    const QWidget* messageParent{nullptr};
    bool           dialogWasStillUp{false};
};

/// What the run dialog needs: the example's design (declared first: its preference store outlives
/// every trajectory) with its first simulation and a duplicate of it, both with settings, the test
/// services (their executor stepped), the application's executor when the test asks for one, the
/// window, the cache, and the dialog's owner.
struct ReportRunScene
{
    explicit ReportRunScene(int firstRuns = 2, int secondRuns = 3, std::size_t realThreads = 0)
      : design(Gui::Test::ExampleDesign::kSimpleModelRocket),
        simulations{design.simulation(0), design.addCopyOf(0, "The duplicate")},
        realExecutor(realThreads > 0 ? std::make_unique<PollingSimulationExecutor>(realThreads)
                                     : nullptr),
        watch(services.prompts()),
        dialogServices(services.services().withPrompts(watch))
    {
        first().setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(firstRuns));
        second().setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(secondRuns));
        executor().setMode(Executor::Mode::STEPPED);
        if (realExecutor != nullptr)
        {
            dialogServices.setSimulationExecutor(realExecutor.get());
        }
    }

    [[nodiscard]] Simulation& first() const { return *simulations.at(0); }
    [[nodiscard]] Simulation& second() const { return *simulations.at(1); }
    [[nodiscard]] Executor&   executor() { return services.executor(); }

    /// MonteCarloReportRunDialog::run() of the simulations; @p during does what the user and the
    /// executor do while the dialog is open.
    [[nodiscard]] bool run(const std::function<void(MonteCarloReportRunDialog&)>& during)
    {
        const Gui::Test::NextModalDialog user([&during](QWidget& widget) {
            auto* const dialog = qobject_cast<MonteCarloReportRunDialog*>(&widget);
            ASSERT_NE(dialog, nullptr) << widget.objectName().toStdString();
            during(*dialog);
        });
        return MonteCarloReportRunDialog::run(owner.get(), dialogServices, &window, cache,
                                              simulations);
    }

    /// Whether the cache holds a result of @p simulation for its settings.
    [[nodiscard]] bool isCached(const Simulation& simulation)
    {
        return cache.get(simulation, simulation.getLandingDispersionSettings()) != nullptr;
    }

    /// Has the simulation @p simulation end its trajectory number @p call as @p ending says.
    static void addEnding(Simulation& simulation, int call, Ending ending,
                          const std::string& message)
    {
        simulation.getSimulationExtensions().push_back(
            std::make_shared<EndingExtension>(call, ending, message));
        simulation.notifyExtensionsChanged();
    }

    Gui::Test::ExampleDesign                   design;
    std::vector<std::shared_ptr<Simulation>>   simulations;
    Gui::Test::TestGuiServices                 services;
    std::unique_ptr<PollingSimulationExecutor> realExecutor;
    MessageWatch                               watch;
    GuiServices                                dialogServices;
    QWidget                                    window;
    LandingDispersionAnalysisCache             cache;
    std::unique_ptr<QWidget>                   owner = std::make_unique<QWidget>();
};

/// Lets the next analysis start (it does in a turn of the event loop of its own).
void nextTurn()
{
    QCoreApplication::processEvents();
}

/// Whether @p dialog says that it cancels: its label, and its button disabled.
[[nodiscard]] testing::AssertionResult saysItCancels(const MonteCarloReportRunDialog& dialog)
{
    if (dialog.progressLabel().text() !=
        QStringLiteral("Cancelling after the current simulation step\u2026"))
    {
        return testing::AssertionFailure() << dialog.progressLabel().text().toStdString();
    }
    if (dialog.cancelButton().isEnabled())
    {
        return testing::AssertionFailure() << "the button is enabled";
    }
    return testing::AssertionSuccess();
}

/// Whether the only prompt of @p scene is the failure's message with @p line, over the dialog's
/// owner and after the dialog has closed.
[[nodiscard]] testing::AssertionResult toldTheFailure(const ReportRunScene& scene,
                                                      const QString&        line)
{
    const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& prompts =
        scene.services.prompts().prompts();
    if (prompts.size() != 1 || prompts.front().kind != Kind::MESSAGE)
    {
        return testing::AssertionFailure() << prompts.size() << " prompts";
    }
    if (prompts.front().title != QStringLiteral("Monte Carlo analysis failed") ||
        prompts.front().texts != QStringList{QStringLiteral("ERROR"), line})
    {
        return testing::AssertionFailure() << prompts.front().title.toStdString() << ": "
                                           << prompts.front().texts.join(u'|').toStdString();
    }
    if (scene.watch.messageParent != scene.owner.get() || scene.watch.dialogWasStillUp)
    {
        return testing::AssertionFailure() << "not over the owner, or before the dialog closed";
    }
    return testing::AssertionSuccess();
}

// ------------------------------------------------------------------------------ what it shows

TEST_F(MonteCarloReportRunDialogTest, ItIsOpenRocketsWindow)
{
    ReportRunScene            scene;
    MonteCarloReportRunDialog dialog(scene.executor(), &scene.window, scene.cache,
                                     scene.simulations, scene.owner.get());
    dialog.show();
    EXPECT_EQ(dialog.objectName(), QStringLiteral("MonteCarloReportRunDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Running Monte Carlo analyses"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.parentWidget(), scene.owner.get());
    // setSize(500, 155), setResizable(false).
    EXPECT_EQ(dialog.size(), QSize(500, 155));
    EXPECT_EQ(dialog.minimumSize(), dialog.maximumSize());
    // new JLabel(" "), JProgressBar(0, the runs and the nominal one of both).
    EXPECT_EQ(dialog.progressLabel().text(), QStringLiteral(" "));
    EXPECT_EQ(dialog.progressBar().minimum(), 0);
    EXPECT_EQ(dialog.progressBar().maximum(), 7);
    EXPECT_EQ(dialog.progressBar().value(), 0);
    EXPECT_TRUE(dialog.progressBar().isTextVisible());
    EXPECT_EQ(dialog.progressBar().text(), QStringLiteral("0%"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_FALSE(dialog.cancelButton().isDefault());
    EXPECT_FALSE(dialog.cancelButton().autoDefault());
}

TEST_F(MonteCarloReportRunDialogTest, TheProgressIsJavas)
{
    // %s: %,d of %,d trajectories: the name as it is, the digits grouped.
    ReportRunScene scene(1500, 2);
    scene.first().setName("100%2 of <b>%1</b>");
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(dialog.progressLabel().text(), QStringLiteral(" "));
        EXPECT_TRUE(scene.executor().runNext());
        EXPECT_EQ(dialog.progressLabel().text(),
                  QStringLiteral("100%2 of <b>%1</b>: 1 of 1,504 trajectories"));
        EXPECT_EQ(dialog.progressLabel().textFormat(), Qt::PlainText);
        EXPECT_EQ(dialog.progressBar().value(), 1);
        dialog.cancelButton().click();
        nextTurn();
    }));
}

// ------------------------------------------------------------------------------ the analyses

/// Whether every job of @p scene's executor was submitted for the design's window.
[[nodiscard]] bool everyJobIsTheWindows(ReportRunScene& scene)
{
    return std::ranges::all_of(
        scene.executor().submittedJobs(),
        [&scene](const Executor::SubmittedJob& job) { return job.window == &scene.window; });
}

TEST_F(MonteCarloReportRunDialogTest, TheAnalysesRunOneAfterAnotherIntoTheCache)
{
    ReportRunScene            scene;
    const QString             firstName = QtStrings::fromUtf8(scene.first().getName());
    MonteCarloReportRunDialog dialog(scene.executor(), &scene.window, scene.cache,
                                     scene.simulations);
    dialog.show();
    nextTurn();
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    EXPECT_EQ(dialog.jobsInFlight(), 3U);
    EXPECT_EQ(scene.executor().runAll(), 3U);
    EXPECT_EQ(dialog.progressLabel().text(), firstName + QStringLiteral(": 3 of 7 trajectories"));
    EXPECT_EQ(dialog.progressBar().value(), 3);
    // The first result is cached at once; the second analysis starts in a turn of its own.
    EXPECT_TRUE(scene.isCached(scene.first()));
    EXPECT_FALSE(scene.isCached(scene.second()));
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    EXPECT_EQ(dialog.jobsInFlight(), 0U);
    nextTurn();
    EXPECT_EQ(scene.executor().submittedJobs().size(), 7U);
    EXPECT_TRUE(scene.executor().runNext());
    EXPECT_EQ(dialog.progressLabel().text(), QStringLiteral("The duplicate: 4 of 7 trajectories"));
    EXPECT_EQ(dialog.progressBar().value(), 4);
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_EQ(scene.executor().runAll(), 3U);
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_TRUE(scene.isCached(scene.first()));
    EXPECT_TRUE(scene.isCached(scene.second()));
    // Each with its own settings, and each trajectory a job of the design's window.
    const std::shared_ptr<const MonteCarloResult> result = scene.cache.get(scene.second());
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->getSettings(), Gui::Test::monteCarloReportSettings(3));
    EXPECT_EQ(result->getRunResults().size(), 3U);
    EXPECT_TRUE(everyJobIsTheWindows(scene));
}

TEST_F(MonteCarloReportRunDialogTest, NothingToRunNeedsNoDialog)
{
    // Not even an executor.
    ReportRunScene scene;
    scene.dialogServices.setSimulationExecutor(nullptr);
    EXPECT_TRUE(MonteCarloReportRunDialog::run(scene.owner.get(), scene.dialogServices,
                                               &scene.window, scene.cache, {}));
}

// ------------------------------------------------------------------------------------ Cancel

TEST_F(MonteCarloReportRunDialogTest, CancelInTheFirstAnalysisWaitsForItsJobs)
{
    ReportRunScene            scene;
    MonteCarloReportRunDialog dialog(scene.executor(), &scene.window, scene.cache,
                                     scene.simulations);
    dialog.show();
    nextTurn();
    EXPECT_TRUE(scene.executor().runNext());
    dialog.cancelButton().click();
    EXPECT_TRUE(saysItCancels(dialog));
    EXPECT_EQ(scene.executor().cancelledJobs().size(), 2U);
    // Escape and the close button meanwhile change nothing.
    QTest::keyClick(&dialog, Qt::Key_Escape);
    EXPECT_FALSE(dialog.close());
    EXPECT_TRUE(scene.executor().runNext());
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(saysItCancels(dialog));
    EXPECT_TRUE(scene.executor().runNext());
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    nextTurn();
    EXPECT_FALSE(scene.isCached(scene.first()));
    // The second analysis never started.
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
}

TEST_F(MonteCarloReportRunDialogTest, CancelInTheSecondAnalysisKeepsTheFirstResult)
{
    ReportRunScene scene;
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        scene.executor().runAll();
        nextTurn();
        EXPECT_EQ(dialog.jobsInFlight(), 4U);
        dialog.cancelButton().click();
        EXPECT_TRUE(dialog.isVisible());
        EXPECT_EQ(scene.executor().runAll(), 4U);
        EXPECT_FALSE(dialog.isVisible());
    }));
    EXPECT_TRUE(scene.isCached(scene.first()));
    EXPECT_FALSE(scene.isCached(scene.second()));
    // The user is told nothing.
    EXPECT_TRUE(scene.services.prompts().prompts().empty());
}

TEST_F(MonteCarloReportRunDialogTest, CancelBetweenTwoAnalysesClosesAtOnce)
{
    ReportRunScene scene;
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(scene.executor().runAll(), 3U);
        EXPECT_TRUE(dialog.isVisible());
        dialog.cancelButton().click();
        EXPECT_FALSE(dialog.isVisible());
        nextTurn();
    }));
    nextTurn();
    EXPECT_TRUE(scene.isCached(scene.first()));
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
}

TEST_F(MonteCarloReportRunDialogTest, CancelBeforeTheFirstAnalysisClosesAtOnce)
{
    // The first analysis starts in the dialog's event loop too.
    ReportRunScene            scene;
    MonteCarloReportRunDialog dialog(scene.executor(), &scene.window, scene.cache,
                                     scene.simulations);
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
    dialog.show();
    dialog.cancelButton().click();
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    nextTurn();
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
}

TEST_F(MonteCarloReportRunDialogTest, EscapeAndTheCloseButtonCancel)
{
    const std::vector<std::function<void(MonteCarloReportRunDialog&)>> ways{
        [](MonteCarloReportRunDialog& dialog) { QTest::keyClick(&dialog, Qt::Key_Escape); },
        [](MonteCarloReportRunDialog& dialog) { EXPECT_FALSE(dialog.close()); }};
    for (const auto& cancels : ways)
    {
        ReportRunScene scene;
        EXPECT_FALSE(scene.run([&](MonteCarloReportRunDialog& dialog) {
            nextTurn();
            cancels(dialog);
            EXPECT_TRUE(dialog.isVisible());
            EXPECT_TRUE(saysItCancels(dialog));
            EXPECT_EQ(scene.executor().cancelledJobs().size(), 3U);
            nextTurn();
            EXPECT_FALSE(dialog.isVisible());
        }));
        EXPECT_FALSE(scene.isCached(scene.first()));
    }
}

// ----------------------------------------------------------------------------- the failures

TEST_F(MonteCarloReportRunDialogTest, AFailureEndsTheRunsAndIsToldAfterwards)
{
    ReportRunScene scene;
    ReportRunScene::addEnding(scene.first(), 2, Ending::CANCEL, "stopped by the extension");
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(scene.executor().runAll(), 2U);
        EXPECT_FALSE(dialog.isVisible());
        // Not from inside the executor's callback.
        EXPECT_TRUE(scene.services.prompts().prompts().empty());
    }));
    EXPECT_TRUE(toldTheFailure(scene, QStringLiteral("stopped by the extension")));
    EXPECT_FALSE(scene.isCached(scene.first()));
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    EXPECT_EQ(scene.executor().abandonedJobs().size(), 1U);
}

TEST_F(MonteCarloReportRunDialogTest, AFailureInTheSecondAnalysisKeepsTheFirstResult)
{
    ReportRunScene scene;
    ReportRunScene::addEnding(scene.second(), 1, Ending::CANCEL, "");
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& /*dialog*/) {
        nextTurn();
        scene.executor().runAll();
        nextTurn();
        EXPECT_TRUE(scene.executor().runNext());
    }));
    EXPECT_TRUE(toldTheFailure(scene, QStringLiteral("CancellationException")));
    EXPECT_TRUE(scene.isCached(scene.first()));
    EXPECT_FALSE(scene.isCached(scene.second()));
}

TEST_F(MonteCarloReportRunDialogTest, AnExceptionIsReported)
{
    const Gui::Test::RecordingGuardHook hook;
    ReportRunScene                      scene;
    ReportRunScene::addEnding(scene.first(), 1, Ending::BUG, "the extension broke");
    EXPECT_FALSE(scene.run([&](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_TRUE(scene.executor().runNext());
        EXPECT_FALSE(dialog.isVisible());
        EXPECT_TRUE(hook.failures().empty());
    }));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Monte Carlo analysis"));
    EXPECT_TRUE(hook.failures().front().message.contains(QStringLiteral("the extension broke")));
    EXPECT_TRUE(scene.services.prompts().prompts().empty());
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    EXPECT_FALSE(scene.isCached(scene.first()));
}

TEST_F(MonteCarloReportRunDialogTest, AnAnalysisThatCannotBeMadeIsAFailure)
{
    // "Simulation extensions" #2 flies with Roll Control; whoever asks leaves it out
    // (main/PrintDesignInfo). Nothing of that design flies.
    const Gui::Test::ExampleDesign    design("Simulation extensions.ork");
    const std::shared_ptr<Simulation> unsafe = design.simulation(1);
    ReportRunScene                    scene;
    unsafe->setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(2));
    scene.simulations.back() = unsafe;
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(scene.executor().runAll(), 3U);
        nextTurn();
        EXPECT_FALSE(dialog.isVisible());
    }));
    EXPECT_TRUE(toldTheFailure(
        scene,
        QStringLiteral("Landing-dispersion analysis cannot run extensions with possible external "
                       "side effects: Roll Control. Disable them before starting the analysis.")));
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    EXPECT_TRUE(scene.isCached(scene.first()));
}

TEST_F(MonteCarloReportRunDialogTest, AnAnalysisThatCannotStartEndsTheDialog)
{
    // Whatever is thrown where the next analysis starts is told as a defect once the dialog has
    // closed: here its simulation lost its settings since run() looked.
    const Gui::Test::RecordingGuardHook hook;
    ReportRunScene                      scene;
    EXPECT_FALSE(scene.run([&](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(scene.executor().runAll(), 3U);
        scene.second().setLandingDispersionSettings(std::nullopt);
        nextTurn();
        EXPECT_FALSE(dialog.isVisible());
    }));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_TRUE(scene.isCached(scene.first()));
}

/// Ends the runs of @p dialog as the user's Cancel does when it is still open, where a test expects
/// it to have closed by itself: that test fails instead of waiting for good.
void closeWhatStayedOpen(ReportRunScene& scene, const MonteCarloReportRunDialog& dialog)
{
    if (!dialog.isVisible())
    {
        return;
    }
    ADD_FAILURE() << "the dialog is still open";
    dialog.cancelButton().click();
    scene.executor().runAll();
}

TEST_F(MonteCarloReportRunDialogTest, ADefectBetweenTwoTrajectoriesEndsTheDialog)
{
    // The executor refuses the ninth trajectory, submitted when the first one has come back.
    const Gui::Test::RecordingGuardHook hook;
    ReportRunScene                      scene(11, 2);
    Gui::Test::FaultyExecutor faulty(scene.executor(), Gui::Test::FaultyExecutor::Fault::REFUSES,
                                     9);
    scene.dialogServices.setSimulationExecutor(&faulty);
    EXPECT_FALSE(scene.run([&](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(dialog.jobsInFlight(), 8U);
        EXPECT_TRUE(scene.executor().runNext());
        EXPECT_TRUE(hook.failures().empty());
        closeWhatStayedOpen(scene, dialog);
    }));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Monte Carlo analysis"));
    EXPECT_TRUE(
        hook.failures().front().message.contains(QStringLiteral("the executor refused the job")));
    EXPECT_TRUE(scene.services.prompts().prompts().empty());
    EXPECT_EQ(scene.executor().abandonedJobs().size(), 7U);
    EXPECT_TRUE(scene.executor().waitingJobs().empty());
    EXPECT_FALSE(scene.isCached(scene.first()));
}

/// An extension, safe for an analysis, whose configuration cannot be read any more once @p broken
/// is true: the cache reads it when it keeps a result.
class UnreadableExtension final : public AbstractSimulationExtension
{
public:
    explicit UnreadableExtension(std::shared_ptr<bool> broken)
      : AbstractSimulationExtension("test.UnreadableExtension", "Unreadable extension"),
        m_broken(std::move(broken))
    {
    }

    [[nodiscard]] bool isMonteCarloSafe() const override { return true; }

    void initialize(SimulationConditions& /*conditions*/) override { }

    [[nodiscard]] Config getConfig() const override
    {
        if (*m_broken)
        {
            bug("the configuration cannot be read");
        }
        return AbstractSimulationExtension::getConfig();
    }

    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override
    {
        return std::make_unique<UnreadableExtension>(*this);
    }

private:
    std::shared_ptr<bool> m_broken;
};

TEST_F(MonteCarloReportRunDialogTest, AResultThatCannotBeKeptEndsTheDialog)
{
    const Gui::Test::RecordingGuardHook hook;
    ReportRunScene                      scene;
    const auto                          broken = std::make_shared<bool>(false);
    scene.first().getSimulationExtensions().push_back(
        std::make_shared<UnreadableExtension>(broken));
    scene.first().notifyExtensionsChanged();
    EXPECT_FALSE(scene.run([&](MonteCarloReportRunDialog& dialog) {
        // The runs read the configuration too: it breaks once the last trajectory of the first
        // analysis has come back well.
        QObject::connect(&dialog.progressBar(), &QProgressBar::valueChanged, &dialog,
                         [&broken](int completed) { *broken = completed == 3; });
        nextTurn();
        EXPECT_EQ(scene.executor().runAll(), 3U);
        EXPECT_EQ(dialog.progressBar().value(), 3);
        nextTurn();
        closeWhatStayedOpen(scene, dialog);
    }));
    *broken = false;
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Monte Carlo analysis"));
    EXPECT_TRUE(hook.failures().front().message.contains(
        QStringLiteral("the configuration cannot be read")));
    EXPECT_FALSE(scene.isCached(scene.first()));
    // The second analysis never started.
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
}

TEST_F(MonteCarloReportRunDialogTest, TheDialogMayGoWithItsOwner)
{
    ReportRunScene scene;
    EXPECT_FALSE(scene.run([&scene](MonteCarloReportRunDialog& /*dialog*/) {
        nextTurn();
        EXPECT_TRUE(scene.executor().runNext());
        scene.owner.reset();
    }));
    EXPECT_EQ(scene.executor().abandonedJobs().size(), 2U);
    EXPECT_EQ(scene.executor().runAll(), 0U);
    nextTurn();
    EXPECT_FALSE(scene.isCached(scene.first()));
    EXPECT_TRUE(scene.services.prompts().prompts().empty());
}

// --------------------------------------------------------------------------- what it refuses

/// Runs the report's analyses of the scene from inside a callback of the executor.
struct RunReportFromACallback
{
    ReportRunScene* scene;

    void operator()(const std::exception_ptr& /*exception*/) const
    {
        static_cast<void>(MonteCarloReportRunDialog::run(scene->owner.get(), scene->dialogServices,
                                                         &scene->window, scene->cache,
                                                         scene->simulations));
    }
};

TEST_F(MonteCarloReportRunDialogTest, ItIsNotOpenedFromInsideACallbackOfTheExecutor)
{
    const Gui::Test::RecordingGuardHook hook;
    ReportRunScene                      scene;
    static_cast<void>(scene.executor().submit(
        nullptr, std::make_shared<SimulationRun>(scene.first()), nullptr, {}, std::stop_source{},
        {.progressed = {}, .finished = RunReportFromACallback{.scene = &scene}}));
    EXPECT_TRUE(scene.executor().runNext());
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_TRUE(hook.failures().front().message.contains(
        QStringLiteral("not opened from inside a callback of the simulation executor")));
    // Before the dialog was made.
    EXPECT_TRUE(scene.owner->children().isEmpty());
    EXPECT_EQ(scene.executor().submittedJobs().size(), 1U);
}

/// MonteCarloReportRunDialog::run() of @p scene's simulations, where it shows no dialog.
void runWithoutADialog(ReportRunScene& scene)
{
    static_cast<void>(MonteCarloReportRunDialog::run(
        scene.owner.get(), scene.dialogServices, &scene.window, scene.cache, scene.simulations));
}

TEST_F(MonteCarloReportRunDialogTest, WhatCannotRunIsABugErrorBeforeTheDialogIsMade)
{
    ReportRunScene scene;
    // Without settings, though it is not the first.
    scene.second().setLandingDispersionSettings(std::nullopt);
    EXPECT_THROW(runWithoutADialog(scene), BugError);
    scene.simulations.back() = nullptr;
    EXPECT_THROW(runWithoutADialog(scene), BugError);
    scene.simulations.pop_back();
    scene.dialogServices.setSimulationExecutor(nullptr);
    EXPECT_THROW(runWithoutADialog(scene), BugError);
    EXPECT_TRUE(scene.owner->children().isEmpty());
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
}

// ------------------------------------------------------------------------------ real threads

TEST_F(MonteCarloReportRunDialogThreadsTest, TheAnalysesRunOnTheApplicationsExecutor)
{
    ReportRunScene scene(3, 3, 2);
    // Nothing to do for the user: the dialog closes by itself.
    EXPECT_TRUE(scene.run([](MonteCarloReportRunDialog& /*dialog*/) { }));
    EXPECT_TRUE(scene.isCached(scene.first()));
    EXPECT_TRUE(scene.isCached(scene.second()));
    EXPECT_FALSE(scene.realExecutor->isPolling());
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
}

TEST_F(MonteCarloReportRunDialogThreadsTest, CancelLeavesNoJobOnTheApplicationsExecutor)
{
    ReportRunScene scene(1000, 1000, 2);
    EXPECT_FALSE(scene.run([](MonteCarloReportRunDialog& dialog) {
        nextTurn();
        EXPECT_EQ(dialog.jobsInFlight(), 16U);
        dialog.cancelButton().click();
        EXPECT_TRUE(saysItCancels(dialog));
        EXPECT_TRUE(dialog.isVisible());
    }));
    EXPECT_FALSE(scene.isCached(scene.first()));
    EXPECT_FALSE(scene.realExecutor->isPolling());
    EXPECT_TRUE(scene.services.prompts().prompts().empty());
}

}  // namespace

}  // namespace QtRocket::Gui
