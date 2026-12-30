#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QGroupBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QModelIndex>
#include <QModelIndexList>
#include <QObject>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRect>
#include <QSize>
#include <QSpinBox>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSampler.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Signal.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "dialogs/simulation/EndingExtension.h"
#include "dialogs/simulation/FaultyExecutor.h"
#include "dialogs/simulation/UnreadableExtension.h"
#include "rocket/TestRockets.h"
#include "widgets/WidgetTestSupport.h"

// OpenRocket's Monte Carlo setup dialog (swing gui/simulation/LandingDispersionDialog): the setup
// card, its settings saved into the simulation, and the analysis run on the services' executor
// through to the results dialog or back to the setup card. Port of LandingDispersionDialogTest
// (its testSimulationPanelEntryPointDescribesTheWholeAnalysis is the Simulations tab's) with the
// dialog's own tests. The analyses fly 'A simple model rocket' #1 at its stored options, at most
// five dispersed runs, and are checked for their structure only (the chaotic-flight rule); the
// cap of the jobs out is checked with runs that never run. LandingDispersionDialogThreadsTest
// (QTROCKET_GUI_THREADED_SUITES) runs an analysis on the application's executor.

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionDialogTest        = Gui::Test::GuiTest;
using LandingDispersionDialogThreadsTest = Gui::Test::GuiTest;
using Executor                           = Gui::Test::ManualSimulationExecutor;
using Model                              = LandingDispersionParameterModel;
using Kind                               = Gui::Test::ScriptedUserPrompts::Kind;
using Gui::Test::Ending;
using Gui::Test::EndingExtension;

/// Settings of @p runs runs, the seed @p seed and AXIAL_DRAG NORMAL with @p spread (the Java
/// test's settings(seed, threadCount, spread) without the thread count).
[[nodiscard]] MonteCarloSettings dialogSettings(int runs, std::int32_t seed, double spread)
{
    auto built =
        MonteCarloSettings::builder(seed)
            .runCount(runs)
            .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, spread)
            .build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(seed).build().value();
    }
    return *built;
}

/// A result of @p settings without runs (Java's new MonteCarloResult(settings, null, List.of(),
/// 0), a nominal run that landed nowhere in place of null).
[[nodiscard]] std::shared_ptr<const MonteCarloResult> emptyResult(
    const MonteCarloSettings& settings)
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(settings.getSeed()), {},
                                      std::numeric_limits<double>::quiet_NaN(),
                                      std::numeric_limits<double>::quiet_NaN(), std::nullopt);
    return std::make_shared<const MonteCarloResult>(settings, nominal,
                                                    std::vector<MonteCarloRunResult>{}, 0);
}

/// What a setup dialog needs: an example's design (declared first: its preference store outlives
/// every trajectory), the simulation, the test services, the application's executor when the test
/// asks for one (its threads' count; declared before the window, whose dialogs abandon their jobs
/// on it, and after the design), the services the dialog gets, the window's cache, the pauses of
/// the window's estimate the dialogs ask for, and the window (declared last: its dialogs go
/// first).
struct SetupScene
{
    explicit SetupScene(const std::string& example = Gui::Test::ExampleDesign::kSimpleModelRocket,
                        std::size_t index = 0, std::size_t realThreads = 0)
      : design(example),
        simulation(design.simulation(index)),
        realExecutor(realThreads > 0 ? std::make_unique<PollingSimulationExecutor>(realThreads)
                                     : nullptr),
        dialogServices(servicesWith(services, realExecutor.get()))
    {
    }

    /// The dialog of the simulation, shown (LandingDispersionDialog::showDialog()).
    LandingDispersionDialog& open()
    {
        return LandingDispersionDialog::showDialog(
            dialogServices, simulation, cache, [this](bool paused) { pauses.push_back(paused); },
            window);
    }

    /// The results dialog the setup dialog opened; null for none.
    [[nodiscard]] LandingDispersionResultsDialog* results() const
    {
        return window.findChild<LandingDispersionResultsDialog*>(QString(),
                                                                 Qt::FindDirectChildrenOnly);
    }

    /// The setup dialogs that are open (not deleted yet).
    [[nodiscard]] qsizetype openDialogs() const
    {
        return window.findChildren<LandingDispersionDialog*>(QString(), Qt::FindDirectChildrenOnly)
            .size();
    }

    [[nodiscard]] Executor& executor() { return services.executor(); }

    [[nodiscard]] const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& prompts() const
    {
        return services.prompts().prompts();
    }

    /// The services of @p test, with @p executor when there is one.
    [[nodiscard]] static GuiServices servicesWith(const Gui::Test::TestGuiServices& test,
                                                  SimulationExecutor*               executor)
    {
        GuiServices made = test.services();
        if (executor != nullptr)
        {
            made.setSimulationExecutor(executor);
        }
        return made;
    }

    Gui::Test::ExampleDesign                   design;
    std::shared_ptr<Simulation>                simulation;
    Gui::Test::TestGuiServices                 services;
    std::unique_ptr<PollingSimulationExecutor> realExecutor;
    GuiServices                                dialogServices;
    LandingDispersionAnalysisCache             cache;
    std::vector<bool>                          pauses;
    QWidget                                    window;
};

/// Sets @p dialog's run count and seed.
void setRunsAndSeed(const LandingDispersionDialog& dialog, int runs, std::int32_t seed)
{
    dialog.runCountSpinner().setValue(runs);
    dialog.seedField().setText(QString::number(seed));
}

/// Deletes what was given to deleteLater() (closed dialogs).
void deleteClosedDialogs()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// Whether @p dialog shows its setup card with Run, Close and (as @p plotCached says) "Plot
/// cached analysis", Run the default button.
[[nodiscard]] testing::AssertionResult showsTheSetupCard(const LandingDispersionDialog& dialog,
                                                         bool                           plotCached)
{
    if (dialog.cards().currentIndex() != LandingDispersionDialog::kSetupCard ||
        dialog.buttonCards().currentIndex() != LandingDispersionDialog::kSetupCard)
    {
        return testing::AssertionFailure() << "not the setup card";
    }
    if (dialog.runButton().isHidden() || dialog.closeButton().isHidden() ||
        !dialog.cancelButton().isHidden() || dialog.plotCachedButton().isHidden() == plotCached)
    {
        return testing::AssertionFailure()
               << "the buttons: run " << !dialog.runButton().isHidden() << ", close "
               << !dialog.closeButton().isHidden() << ", cancel "
               << !dialog.cancelButton().isHidden() << ", plot cached "
               << !dialog.plotCachedButton().isHidden();
    }
    if (!dialog.runButton().isDefault() || dialog.cancelButton().isDefault())
    {
        return testing::AssertionFailure() << "Run is not the default button";
    }
    return testing::AssertionSuccess();
}

/// Whether @p dialog shows its progress card with @p label and the bar at @p percent, Cancel the
/// default button and enabled as @p cancelEnabled says.
[[nodiscard]] testing::AssertionResult showsTheProgress(const LandingDispersionDialog& dialog,
                                                        const QString& label, int percent,
                                                        bool cancelEnabled = true)
{
    if (dialog.cards().currentIndex() != LandingDispersionDialog::kProgressCard ||
        dialog.buttonCards().currentIndex() != LandingDispersionDialog::kProgressCard)
    {
        return testing::AssertionFailure() << "not the progress card";
    }
    if (dialog.progressLabel().text() != label || dialog.progressBar().value() != percent)
    {
        return testing::AssertionFailure() << dialog.progressLabel().text().toStdString() << " at "
                                           << dialog.progressBar().value() << " %";
    }
    if (dialog.cancelButton().isHidden() || dialog.cancelButton().isEnabled() != cancelEnabled ||
        !dialog.cancelButton().isDefault() || !dialog.runButton().isHidden() ||
        !dialog.closeButton().isHidden() || !dialog.plotCachedButton().isHidden())
    {
        return testing::AssertionFailure() << "the buttons";
    }
    return testing::AssertionSuccess();
}

/// Whether @p result is the result of an analysis with @p settings: its settings, its runs with
/// the samples QtRocket's sampler draws for them (in run order), the nominal run first, and a
/// landing body. Nothing of the flights' values (the chaotic-flight rule).
[[nodiscard]] testing::AssertionResult hasTheStructureOf(const MonteCarloResult&   result,
                                                         const MonteCarloSettings& settings)
{
    if (!(result.getSettings() == settings))
    {
        return testing::AssertionFailure() << "other settings";
    }
    const std::vector<MonteCarloSample> samples = MonteCarloSampler::drawSamples(settings);
    if (result.getRunResults().size() != samples.size())
    {
        return testing::AssertionFailure() << result.getRunResults().size() << " runs";
    }
    for (std::size_t index = 0; index < samples.size(); ++index)
    {
        const MonteCarloSample& sample = result.getRunResults().at(index).sample();
        if (sample.getRunNumber() != samples.at(index).getRunNumber() ||
            sample.getSimulationSeed() != samples.at(index).getSimulationSeed() ||
            sample.getVariations() != samples.at(index).getVariations())
        {
            return testing::AssertionFailure() << "run " << index + 1 << " has another sample";
        }
    }
    if (result.getNominalResult().sample().getRunNumber() != 0 ||
        result.getNominalResult().sample().getSimulationSeed() != settings.getSeed())
    {
        return testing::AssertionFailure() << "the nominal run";
    }
    if (result.getLandingBodies().empty())
    {
        return testing::AssertionFailure() << "no landing body";
    }
    return testing::AssertionSuccess();
}

/// Whether the last prompt of @p scene is a message @p title with the ERROR @p line.
[[nodiscard]] testing::AssertionResult lastMessageIs(const SetupScene& scene, const QString& title,
                                                     const QString& line)
{
    if (scene.prompts().empty())
    {
        return testing::AssertionFailure() << "no prompt";
    }
    const Gui::Test::ScriptedUserPrompts::Prompt& prompt = scene.prompts().back();
    if (prompt.kind != Kind::MESSAGE || prompt.title != title ||
        prompt.texts != QStringList{QStringLiteral("ERROR"), line})
    {
        return testing::AssertionFailure()
               << Gui::Test::ScriptedUserPrompts::kindName(prompt.kind) << " "
               << prompt.title.toStdString() << ": " << prompt.texts.join(u'|').toStdString();
    }
    return testing::AssertionSuccess();
}

/// The settings of @p scene's simulation; a failure and some without.
[[nodiscard]] MonteCarloSettings savedSettings(const SetupScene& scene)
{
    const std::optional<MonteCarloSettings>& saved =
        scene.simulation->getLandingDispersionSettings();
    if (!saved.has_value())
    {
        ADD_FAILURE() << "no settings saved";
        return dialogSettings(2, 0, 0.1);
    }
    return *saved;
}

/// Whether the dialog @p watched has been closed or deleted.
[[nodiscard]] bool isClosedOrGone(const QPointer<LandingDispersionDialog>& watched)
{
    const LandingDispersionDialog* const dialog = watched.data();
    return dialog == nullptr || !dialog->isVisible();
}

/// Closes the results dialog of @p scene (its Close button) and deletes it; false without one.
bool closeResults(const SetupScene& scene)
{
    const LandingDispersionResultsDialog* const results = scene.results();
    if (results == nullptr)
    {
        return false;
    }
    results->closeButton().click();
    deleteClosedDialogs();
    return true;
}

/// Whether the rule of isDistributionAvailable() is Java's: a log-normal spread exactly for the
/// relative parameters, the symmetric ones for all.
[[nodiscard]] testing::AssertionResult logNormalFollowsIsRelative()
{
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
        {
            const bool available = isDistributionAvailable(distribution, parameter);
            const bool expected =
                distribution != MonteCarloDistribution::LOG_NORMAL || isRelative(parameter);
            if (available != expected)
            {
                return testing::AssertionFailure()
                       << monteCarloDistributionName(distribution) << " on "
                       << monteCarloParameterName(parameter) << " must follow isRelative()";
            }
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every row of @p model has its default spread and NORMAL.
[[nodiscard]] testing::AssertionResult hasTheDefaultSpreads(const Model& model)
{
    for (const Model::Row& row : model.rows())
    {
        if (row.spread != row.defaultSpread || row.distribution != MonteCarloDistribution::NORMAL)
        {
            return testing::AssertionFailure() << row.name.toStdString() << ": " << row.spread;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every row of @p model has the spread 0.
[[nodiscard]] testing::AssertionResult hasEverySpreadFixed(const Model& model)
{
    for (const Model::Row& row : model.rows())
    {
        if (row.spread != 0)
        {
            return testing::AssertionFailure() << row.name.toStdString() << ": " << row.spread;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether a dialog of @p scene's simulation offers "Plot cached analysis" (opened, read, closed).
[[nodiscard]] bool showsCachedResult(SetupScene& scene)
{
    const LandingDispersionDialog& dialog = scene.open();
    const bool                     shown  = !dialog.plotCachedButton().isHidden();
    dialog.closeButton().click();
    deleteClosedDialogs();
    return shown;
}

/// Whether a dialog of @p scene, whose executor runs nothing, run with 100 runs at @p threads
/// threads keeps @p expected jobs out, and its Cancel gets every one of them back and closes it,
/// nothing cached.
[[nodiscard]] testing::AssertionResult keepsOut(SetupScene& scene, std::size_t threads,
                                                std::size_t expected)
{
    const std::size_t              submittedBefore = scene.executor().submittedJobs().size();
    const std::size_t              cancelledBefore = scene.executor().cancelledJobs().size();
    const LandingDispersionDialog& dialog          = scene.open();
    setRunsAndSeed(dialog, 100, 7);
    dialog.runButton().click();
    const std::size_t submitted = scene.executor().submittedJobs().size() - submittedBefore;
    if (submitted != expected || dialog.jobsInFlight() != expected)
    {
        return testing::AssertionFailure() << submitted << " submitted at " << threads
                                           << " threads, " << dialog.jobsInFlight() << " out";
    }
    dialog.cancelButton().click();
    QCoreApplication::processEvents();
    const std::size_t cancelled = scene.executor().cancelledJobs().size() - cancelledBefore;
    const bool        closed    = !dialog.isVisible() && !dialog.isRunning();
    deleteClosedDialogs();
    if (cancelled != expected || !closed || !scene.executor().waitingJobs().empty() ||
        scene.cache.get(*scene.simulation) != nullptr)
    {
        return testing::AssertionFailure() << cancelled << " cancelled, closed " << closed;
    }
    return testing::AssertionSuccess();
}

/// Whether the results dialog of @p scene shows @p result, visible, titled after the simulation.
[[nodiscard]] testing::AssertionResult resultsShow(const SetupScene&       scene,
                                                   const MonteCarloResult* result)
{
    const LandingDispersionResultsDialog* const results = scene.results();
    if (results == nullptr)
    {
        return testing::AssertionFailure() << "no results dialog";
    }
    if (&results->monteCarloResult() != result || !results->isVisible() ||
        results->windowTitle() !=
            LandingDispersionResultsDialog::title(QtStrings::fromUtf8(scene.simulation->getName())))
    {
        return testing::AssertionFailure() << results->windowTitle().toStdString();
    }
    return testing::AssertionSuccess();
}

// ------------------------------------------------------------------------ the Java tests

// Port of LandingDispersionDialogTest.testSavedSettingsTakePrecedenceOverCachedSettings.
TEST_F(LandingDispersionDialogTest, SavedSettingsTakePrecedenceOverCachedSettings)
{
    const MonteCarloSettings saved  = dialogSettings(20, 101, 0.1);
    const MonteCarloSettings cached = dialogSettings(20, 202, 0.2);
    const auto               result = emptyResult(cached);

    EXPECT_EQ(LandingDispersionDialog::selectInitialSettings(saved, result.get()), saved);
    EXPECT_EQ(LandingDispersionDialog::selectInitialSettings(std::nullopt, result.get()), cached);
    EXPECT_EQ(LandingDispersionDialog::selectInitialSettings(std::nullopt, nullptr), std::nullopt);
}

// Port of LandingDispersionDialogTest.testPersistSettingsIgnoresExecutionOnlyWorkerCount, adapted:
// QtRocket's settings have no worker count; settings that match the saved ones (within 4 ulps)
// neither change nor dirty the simulation.
TEST_F(LandingDispersionDialogTest, AnUnchangedSettingDoesNotDirtyTheSimulation)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    Simulation                              simulation(*alpha.rocket);
    int                                     changes = 0;
    const Signal<>::ScopedConnection        counting(
        simulation.changed().connect([&changes] { ++changes; }));

    const MonteCarloSettings original = dialogSettings(20, 303, 0.1);
    LandingDispersionDialog::persistSettings(simulation, original);
    EXPECT_EQ(simulation.getLandingDispersionSettings(), original);
    EXPECT_EQ(changes, 1);

    // The same definition a few ulps apart (what a unit's round trip gives): no change.
    LandingDispersionDialog::persistSettings(simulation,
                                             dialogSettings(20, 303, std::nextafter(0.1, 1.0)));
    EXPECT_EQ(simulation.getLandingDispersionSettings(), original);
    EXPECT_EQ(changes, 1);

    const MonteCarloSettings changed = dialogSettings(20, 303, 0.2);
    LandingDispersionDialog::persistSettings(simulation, changed);
    EXPECT_EQ(simulation.getLandingDispersionSettings(), changed);
    EXPECT_EQ(changes, 2);
}

// Port of LandingDispersionDialogTest.testLogNormalIsAvailableOnlyForRelativeParameters: the
// rule the dialog's table and editor follow (QtRocket's free isDistributionAvailable(), the name
// of Java's static method kept).
TEST_F(LandingDispersionDialogTest, LogNormalIsAvailableOnlyForRelativeParameters)
{
    EXPECT_TRUE(logNormalFollowsIsRelative());
    EXPECT_TRUE(isDistributionAvailable(MonteCarloDistribution::LOG_NORMAL,
                                        MonteCarloParameter::RECOVERY_DRAG));
    EXPECT_FALSE(isDistributionAvailable(MonteCarloDistribution::LOG_NORMAL,
                                         MonteCarloParameter::WIND_DIRECTION));
}

// ------------------------------------------------------------------------ the setup card

TEST_F(LandingDispersionDialogTest, ItIsOpenRocketsWindow)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    EXPECT_EQ(dialog.objectName(), QStringLiteral("LandingDispersionDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Monte Carlo analysis \u2014 ") +
                                        QtStrings::fromUtf8(scene.simulation->getName()));
    EXPECT_EQ(dialog.parentWidget(), &scene.window);
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.minimumSize(), QSize(620, 470));
    EXPECT_EQ(dialog.size(), QSize(800, 590));
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_FALSE(dialog.isRunning());
    // The window's estimate pauses as the dialog is made.
    EXPECT_EQ(scene.pauses, std::vector<bool>{true});
}

TEST_F(LandingDispersionDialogTest, TheSetupTextsAreJavas)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    EXPECT_EQ(dialog.introduction().text(),
              QStringLiteral("Run a nominal trajectory and a reproducible set of dispersed "
                             "trajectories. Set each input\u2019s distribution and spread; zero "
                             "keeps it fixed."));
    EXPECT_TRUE(dialog.introduction().wordWrap());
    EXPECT_EQ(dialog.runsLabel().text(), QStringLiteral("Dispersed runs:"));
    EXPECT_TRUE(dialog.runsLabel().toolTip().startsWith(
        QStringLiteral("<html><b>100\u2013500 runs:</b> Good for a quick")));
    EXPECT_EQ(dialog.runCountSpinner().toolTip(), dialog.runsLabel().toolTip());
    EXPECT_EQ(dialog.seedLabel().text(), QStringLiteral("Master seed:"));
    EXPECT_EQ(dialog.seedField().toolTip(),
              QStringLiteral("Signed 32-bit value used to reproduce the same uncertainty samples "
                             "and simulation randomness"));
    EXPECT_EQ(dialog.newSeedButton().text(), QStringLiteral("New seed"));
    EXPECT_EQ(dialog.spreadsLabel().text(), QStringLiteral("Input spreads:"));
    EXPECT_EQ(dialog.defaultValuesButton().text(), QStringLiteral("Reset to default"));
    EXPECT_EQ(dialog.defaultValuesButton().toolTip(),
              QStringLiteral("Restore practical starter spreads; replace them with characterized "
                             "values when available"));
    EXPECT_EQ(dialog.allFixedButton().text(), QStringLiteral("All fixed"));
    EXPECT_EQ(dialog.allFixedButton().toolTip(),
              QStringLiteral("Set every spread to zero, leaving only the stochastic wind model to "
                             "vary between runs"));
    EXPECT_EQ(dialog.parameterHelp().property("title").toString(),
              QStringLiteral("Selected parameter"));
    EXPECT_EQ(dialog.plotCachedButton().text(), QStringLiteral("Plot cached analysis"));
    EXPECT_EQ(dialog.plotCachedButton().toolTip(),
              QStringLiteral("Open the last completed matching analysis without rerunning "
                             "trajectories"));
    EXPECT_EQ(dialog.closeButton().text(), QStringLiteral("Close"));
    EXPECT_EQ(dialog.runButton().text(), QStringLiteral("Run analysis"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_EQ(dialog.heading().text(), QStringLiteral("Running Monte Carlo trajectories\u2026"));
    EXPECT_TRUE(dialog.heading().font().bold());
}

TEST_F(LandingDispersionDialogTest, ANewDialogHasJavasDefaults)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    EXPECT_EQ(dialog.runCountSpinner().value(), 500);
    EXPECT_EQ(dialog.runCountSpinner().minimum(), 2);
    EXPECT_EQ(dialog.runCountSpinner().maximum(), 100000);
    EXPECT_EQ(dialog.runCountSpinner().singleStep(), 50);
    EXPECT_EQ(dialog.runCountSpinner().width(), LandingDispersionDialog::kRunCountWidth);
    EXPECT_EQ(dialog.seedField().width(), LandingDispersionDialog::kSeedFieldWidth);
    // A new seed of 32 bits (Java's ThreadLocalRandom.nextInt(): any value).
    bool isInt = false;
    static_cast<void>(dialog.seedField().text().toInt(&isInt));
    EXPECT_TRUE(isInt);
    EXPECT_TRUE(hasTheDefaultSpreads(dialog.parameterModel()));
    // Opening and closing changes nothing.
    EXPECT_FALSE(scene.simulation->getLandingDispersionSettings().has_value());
}

TEST_F(LandingDispersionDialogTest, TheTableIsJavas)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    const QTableView&              table  = dialog.parameterTable();
    EXPECT_EQ(table.model(), &dialog.parameterModel());
    EXPECT_EQ(table.selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(table.selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_TRUE(table.verticalHeader()->isHidden());
    EXPECT_GE(table.verticalHeader()->defaultSectionSize(), LandingDispersionDialog::kRowHeight);
    EXPECT_TRUE(table.horizontalHeader()->stretchLastSection());
    EXPECT_EQ(table.horizontalHeader()->sectionSize(Model::kParameterColumn), 220);
    EXPECT_EQ(table.horizontalHeader()->sectionSize(Model::kDistributionColumn), 145);
    // The first row is selected, its help shown.
    EXPECT_EQ(table.selectionModel()->selectedRows().size(), 1);
    EXPECT_EQ(table.currentIndex().row(), 0);
    EXPECT_EQ(dialog.parameterDescription().toPlainText(),
              QStringLiteral("Adds a sampled offset to average wind speed, or to every level of "
                             "a multilevel wind profile. Negative resulting speeds are clamped to "
                             "zero.  Normal spread is one standard deviation around the nominal "
                             "value."));
    EXPECT_TRUE(dialog.parameterDescription().isReadOnly());
    EXPECT_EQ(dialog.parameterHelp().height(), LandingDispersionDialog::kHelpHeight);
}

TEST_F(LandingDispersionDialogTest, TheHelpFollowsTheSelectionAndTheDistribution)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    dialog.parameterTable().selectRow(11);
    EXPECT_EQ(dialog.parameterDescription().toPlainText(),
              QStringLiteral("Scales axial drag while a recovery device is deployed, approximating "
                             "uncertainty in its effective drag area. One multiplier covers every "
                             "deployed device, so a drogue and a main vary together.  Normal "
                             "spread is one standard deviation around the nominal value."));
    ASSERT_TRUE(dialog.parameterModel().setDistribution(11, MonteCarloDistribution::LOG_NORMAL));
    EXPECT_TRUE(dialog.parameterDescription().toPlainText().endsWith(
        QStringLiteral("  Log-normal spread is one standard deviation of the natural logarithm of "
                       "the multiplier. The multiplier stays positive and its median is the "
                       "nominal value, so the mean sits slightly above nominal. Available for "
                       "relative parameters only.")));
    ASSERT_TRUE(dialog.parameterModel().setDistribution(11, MonteCarloDistribution::UNIFORM));
    EXPECT_TRUE(dialog.parameterDescription().toPlainText().endsWith(QStringLiteral(
        "  Uniform spread is the maximum positive or negative deviation from nominal.")));
    dialog.parameterTable().clearSelection();
    EXPECT_EQ(dialog.parameterDescription().toPlainText(), QString());
}

TEST_F(LandingDispersionDialogTest, AllFixedAndResetToDefault)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    ASSERT_TRUE(dialog.parameterModel().setDistribution(7, MonteCarloDistribution::LOG_NORMAL));
    QTest::mouseClick(&dialog.allFixedButton(), Qt::LeftButton);
    EXPECT_TRUE(hasEverySpreadFixed(dialog.parameterModel()));
    EXPECT_EQ(dialog.parameterModel().row(7).distribution, MonteCarloDistribution::LOG_NORMAL);
    QTest::mouseClick(&dialog.defaultValuesButton(), Qt::LeftButton);
    EXPECT_TRUE(hasTheDefaultSpreads(dialog.parameterModel()));
}

TEST_F(LandingDispersionDialogTest, NewSeedDrawsASignedThirtyTwoBitSeed)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    dialog.seedField().setText(QStringLiteral("not a seed"));
    QTest::mouseClick(&dialog.newSeedButton(), Qt::LeftButton);
    bool isInt = false;
    static_cast<void>(dialog.seedField().text().toInt(&isInt));
    EXPECT_TRUE(isInt);
}

TEST_F(LandingDispersionDialogTest, TheDialogOpensWithTheSavedSettings)
{
    SetupScene scene;
    auto       settings =
        MonteCarloSettings::builder(-77)
            .runCount(1250)
            .uncertainty(MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
                         MathUtil::javaToRadians(4))
            .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::LOG_NORMAL, 0.2)
            .build();
    ASSERT_TRUE(settings.has_value());
    scene.simulation->setLandingDispersionSettings(*settings);
    const LandingDispersionDialog& dialog = scene.open();
    EXPECT_EQ(dialog.runCountSpinner().value(), 1250);
    EXPECT_EQ(dialog.runCountSpinner().text(), QStringLiteral("1,250"));
    EXPECT_EQ(dialog.seedField().text(), QStringLiteral("-77"));
    const Model& model = dialog.parameterModel();
    EXPECT_EQ(model.row(1).distribution, MonteCarloDistribution::UNIFORM);
    EXPECT_EQ(model.index(1, Model::kSpreadColumn).data().toString(), QStringLiteral("4"));
    EXPECT_EQ(model.row(7).distribution, MonteCarloDistribution::LOG_NORMAL);
    EXPECT_EQ(model.index(7, Model::kSpreadColumn).data().toString(), QStringLiteral("20"));
    // A parameter the settings leave fixed: NORMAL, 0.
    EXPECT_EQ(model.row(0).distribution, MonteCarloDistribution::NORMAL);
    EXPECT_EQ(model.row(0).spread, 0.0);
}

TEST_F(LandingDispersionDialogTest, TheDialogOpensWithTheCachedResultsSettingsAndOffersThem)
{
    SetupScene               scene;
    const MonteCarloSettings cached = dialogSettings(4, 9090, 0.1);
    scene.cache.put(scene.simulation, emptyResult(cached));
    const LandingDispersionDialog& dialog = scene.open();
    EXPECT_EQ(dialog.runCountSpinner().value(), 4);
    EXPECT_EQ(dialog.seedField().text(), QStringLiteral("9090"));
    EXPECT_TRUE(showsTheSetupCard(dialog, true));
    // Another definition hides the cached result; the same one shows it again.
    dialog.seedField().setText(QStringLiteral("9091"));
    EXPECT_TRUE(dialog.plotCachedButton().isHidden());
    dialog.seedField().setText(QStringLiteral("9090"));
    EXPECT_FALSE(dialog.plotCachedButton().isHidden());
    dialog.runCountSpinner().setValue(5);
    EXPECT_TRUE(dialog.plotCachedButton().isHidden());
    dialog.runCountSpinner().setValue(4);
    EXPECT_FALSE(dialog.plotCachedButton().isHidden());
    dialog.parameterModel().setSpread(7, 11.0);
    EXPECT_TRUE(dialog.plotCachedButton().isHidden());
}

TEST_F(LandingDispersionDialogTest, ARocketOptionOrExtensionChangeHidesTheCachedResult)
{
    SetupScene scene;
    scene.simulation->setLandingDispersionSettings(dialogSettings(4, 1, 0.1));
    scene.cache.put(scene.simulation, emptyResult(dialogSettings(4, 1, 0.1)));
    EXPECT_TRUE(showsCachedResult(scene));
    scene.simulation->getOptions().setLaunchRodLength(
        scene.simulation->getOptions().getLaunchRodLength() + 0.5);
    EXPECT_FALSE(showsCachedResult(scene));

    scene.cache.put(scene.simulation, emptyResult(dialogSettings(4, 1, 0.1)));
    EXPECT_TRUE(showsCachedResult(scene));
    scene.simulation->getRocket().setName("Another name");
    EXPECT_FALSE(showsCachedResult(scene));

    scene.cache.put(scene.simulation, emptyResult(dialogSettings(4, 1, 0.1)));
    EXPECT_TRUE(showsCachedResult(scene));
    scene.simulation->getSimulationExtensions().push_back(
        std::make_shared<EndingExtension>(0, Ending::FAILURE, "unused"));
    scene.simulation->notifyExtensionsChanged();
    EXPECT_FALSE(showsCachedResult(scene));
}

// ------------------------------------------------------------------------ the settings saved

TEST_F(LandingDispersionDialogTest, CloseSavesOnlyChangedSettings)
{
    SetupScene scene;
    scene.design.document().setSaved(true);
    // Opened and closed: nothing saved, the document unchanged.
    scene.open().closeButton().click();
    EXPECT_FALSE(scene.simulation->getLandingDispersionSettings().has_value());
    EXPECT_TRUE(scene.design.document().isSaved());
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));

    // Changed and closed: saved into the simulation, the document modified.
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 30, 12);
    dialog.closeButton().click();
    EXPECT_EQ(savedSettings(scene).getRunCount(), 30);
    EXPECT_EQ(savedSettings(scene).getSeed(), 12);
    EXPECT_FALSE(scene.design.document().isSaved());
    deleteClosedDialogs();
    EXPECT_EQ(scene.openDialogs(), 0);
}

TEST_F(LandingDispersionDialogTest, EscapeAndTheCloseButtonCloseAsClose)
{
    SetupScene               scene;
    LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 40, 5);
    QTest::keyClick(&dialog, Qt::Key_Escape);
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(savedSettings(scene).getRunCount(), 40);
    deleteClosedDialogs();

    LandingDispersionDialog& again = scene.open();
    // The saved settings are shown.
    EXPECT_EQ(again.runCountSpinner().value(), 40);
    again.seedField().setText(QStringLiteral("6"));
    EXPECT_TRUE(again.close());
    EXPECT_EQ(savedSettings(scene).getSeed(), 6);
    deleteClosedDialogs();
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false, true, false}));
}

TEST_F(LandingDispersionDialogTest, InvalidInputIsRefused)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    const QString                  title  = QStringLiteral("Invalid Monte Carlo input");

    dialog.seedField().setText(QStringLiteral("2147483648"));
    dialog.runButton().click();
    EXPECT_TRUE(lastMessageIs(scene, title,
                              QStringLiteral("Enter a signed 32-bit master seed between "
                                             "-2,147,483,648 and 2,147,483,647.")));
    dialog.seedField().setText(QStringLiteral(" -2147483648 "));

    dialog.parameterModel().setSpread(2, -1.0);
    dialog.runButton().click();
    EXPECT_TRUE(lastMessageIs(
        scene, title, QStringLiteral("Enter a finite, non-negative spread for Air density.")));
    dialog.parameterModel().setSpread(2, std::numeric_limits<double>::infinity());
    dialog.runButton().click();
    EXPECT_TRUE(lastMessageIs(
        scene, title, QStringLiteral("Enter a finite, non-negative spread for Air density.")));
    dialog.parameterModel().setSpread(2, 2.0);

    // A run count the spin box cannot take (below its minimum).
    dialog.runCountSpinner().selectAll();
    QTest::keyClicks(&dialog.runCountSpinner(), QStringLiteral("1"));
    dialog.runButton().click();
    EXPECT_TRUE(lastMessageIs(scene, title, QStringLiteral("Enter a valid number of runs.")));

    EXPECT_EQ(scene.prompts().size(), 4U);
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_FALSE(scene.simulation->getLandingDispersionSettings().has_value());
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
}

TEST_F(LandingDispersionDialogTest, EveryZeroSpreadAsksFirst)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    scene.executor().setMode(Executor::Mode::NEVER);
    QTest::mouseClick(&dialog.allFixedButton(), Qt::LeftButton);
    scene.services.prompts().answerYesNo(false);
    dialog.runButton().click();
    ASSERT_EQ(scene.prompts().size(), 1U);
    EXPECT_EQ(scene.prompts().front().kind, Kind::YES_NO);
    EXPECT_EQ(scene.prompts().front().title, QStringLiteral("No explicit uncertainties"));
    EXPECT_EQ(scene.prompts().front().texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("Every spread is zero. Different random seeds may still "
                                          "vary stochastic wind, but deterministic models will "
                                          "produce identical flight metrics and landing points. "
                                          "Continue?")}));
    // No: nothing saved, nothing run.
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_FALSE(scene.simulation->getLandingDispersionSettings().has_value());

    // Yes: the analysis runs, every parameter fixed.
    setRunsAndSeed(dialog, 2, 3);
    scene.services.prompts().answerYesNo(true);
    dialog.runButton().click();
    EXPECT_TRUE(dialog.isRunning());
    EXPECT_TRUE(savedSettings(scene).getUncertainties().empty());
    dialog.cancelButton().click();
    QCoreApplication::processEvents();
    EXPECT_FALSE(dialog.isVisible());
    deleteClosedDialogs();
}

// ------------------------------------------------------------------------ the analysis

TEST_F(LandingDispersionDialogTest, RunFliesTheTrajectoriesAndOpensTheResults)
{
    SetupScene scene;
    scene.design.document().setSaved(true);
    scene.executor().setMode(Executor::Mode::STEPPED);
    const std::shared_ptr<FlightData> dataBefore = scene.simulation->getSimulatedData();
    const LandingDispersionDialog&    dialog     = scene.open();
    setRunsAndSeed(dialog, 2, 2468);
    dialog.runButton().click();

    // The settings are saved, the progress shows, the three trajectories are out.
    const MonteCarloSettings settings = savedSettings(scene);
    EXPECT_EQ(settings.getRunCount(), 2);
    EXPECT_FALSE(scene.design.document().isSaved());
    EXPECT_TRUE(showsTheProgress(dialog, QStringLiteral("Completed trajectory 0 of 3"), 0));
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    EXPECT_EQ(scene.executor().submittedJobs().front().window, &scene.window);
    EXPECT_EQ(dialog.jobsInFlight(), 3U);

    ASSERT_TRUE(scene.executor().runNext());
    EXPECT_TRUE(showsTheProgress(dialog, QStringLiteral("Completed trajectory 1 of 3"), 33));
    ASSERT_TRUE(scene.executor().runNext());
    EXPECT_TRUE(showsTheProgress(dialog, QStringLiteral("Completed trajectory 2 of 3"), 67));
    ASSERT_TRUE(scene.executor().runNext());

    // Done: cached, closed (accepted); the results open in the next turn of the event loop.
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    const std::shared_ptr<const MonteCarloResult> cached =
        scene.cache.get(*scene.simulation, settings);
    ASSERT_NE(cached, nullptr);
    EXPECT_TRUE(hasTheStructureOf(*cached, settings));
    EXPECT_EQ(scene.results(), nullptr);
    QCoreApplication::processEvents();
    deleteClosedDialogs();
    EXPECT_EQ(scene.openDialogs(), 0);
    EXPECT_TRUE(resultsShow(scene, cached.get()));
    // The estimate stays paused until the results close.
    EXPECT_EQ(scene.pauses, std::vector<bool>{true});
    EXPECT_TRUE(closeResults(scene));
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
    // No trajectory was adopted: the simulation keeps the data it had.
    EXPECT_EQ(scene.simulation->getSimulatedData(), dataBefore);
}

TEST_F(LandingDispersionDialogTest, PlotCachedAnalysisOpensTheCachedResult)
{
    SetupScene               scene;
    const MonteCarloSettings settings = dialogSettings(3, 55, 0.1);
    scene.simulation->setLandingDispersionSettings(settings);
    const auto result = emptyResult(settings);
    scene.cache.put(scene.simulation, result);
    const LandingDispersionDialog& dialog = scene.open();
    ASSERT_FALSE(dialog.plotCachedButton().isHidden());
    dialog.plotCachedButton().click();
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
    QCoreApplication::processEvents();
    deleteClosedDialogs();
    EXPECT_TRUE(resultsShow(scene, result.get()));
    EXPECT_EQ(scene.pauses, std::vector<bool>{true});
    EXPECT_TRUE(closeResults(scene));
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
}

TEST_F(LandingDispersionDialogTest, AtMostEightJobsPerThreadAreOut)
{
    SetupScene scene;
    scene.executor().setMode(Executor::Mode::NEVER);
    EXPECT_TRUE(keepsOut(scene, 1, 8));
    scene.executor().setThreadCount(2);
    EXPECT_TRUE(keepsOut(scene, 2, 16));
}

TEST_F(LandingDispersionDialogTest, EachTrajectoryThatComesBackIsReplaced)
{
    SetupScene scene;
    scene.executor().setMode(Executor::Mode::STEPPED);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 100, 8);
    dialog.runButton().click();
    EXPECT_EQ(scene.executor().submittedJobs().size(), 8U);
    // One trajectory flies (the nominal one); the next is submitted in its place.
    ASSERT_TRUE(scene.executor().runNext());
    EXPECT_EQ(scene.executor().submittedJobs().size(), 9U);
    EXPECT_EQ(dialog.jobsInFlight(), 8U);
    EXPECT_TRUE(showsTheProgress(dialog, QStringLiteral("Completed trajectory 1 of 101"), 1));
    // Cancel: the others come back cancelled, and the dialog closes then.
    scene.executor().setMode(Executor::Mode::NEVER);
    dialog.cancelButton().click();
    EXPECT_TRUE(showsTheProgress(
        dialog, QStringLiteral("Cancelling after the current simulation step\u2026"), 1, false));
    EXPECT_TRUE(dialog.isVisible());
    QCoreApplication::processEvents();
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(scene.executor().cancelledJobs().size(), 8U);
    EXPECT_EQ(scene.cache.get(*scene.simulation), nullptr);
    deleteClosedDialogs();
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
}

TEST_F(LandingDispersionDialogTest, CloseWhileRunningCancels)
{
    SetupScene scene;
    scene.executor().setMode(Executor::Mode::NEVER);
    LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 5, 8);
    dialog.runButton().click();
    ASSERT_TRUE(dialog.isRunning());
    // The window's close button and Escape cancel; the dialog stays open meanwhile.
    EXPECT_FALSE(dialog.close());
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_FALSE(dialog.cancelButton().isEnabled());
    QTest::keyClick(&dialog, Qt::Key_Escape);
    EXPECT_TRUE(dialog.isVisible());
    QCoreApplication::processEvents();
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    EXPECT_EQ(scene.executor().cancelledJobs().size(), 6U);
    deleteClosedDialogs();
}

TEST_F(LandingDispersionDialogTest, AFailedTrajectoryIsThatTrajectorysFailureOnly)
{
    SetupScene scene;
    scene.simulation->getSimulationExtensions().push_back(
        std::make_shared<EndingExtension>(2, Ending::FAILURE, "the extension gave up"));
    scene.simulation->notifyExtensionsChanged();
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 2, 99);
    dialog.runButton().click();
    QCoreApplication::processEvents();
    const std::shared_ptr<const MonteCarloResult> result = scene.cache.get(*scene.simulation);
    ASSERT_NE(result, nullptr);
    ASSERT_EQ(result->getRunResults().size(), 2U);
    EXPECT_EQ(result->getRunResults().front().failureMessage(),
              std::optional<std::string>("the extension gave up"));
    EXPECT_EQ(result->getRunResults().back().failureMessage(), std::nullopt);
    QCoreApplication::processEvents();
    EXPECT_NE(scene.results(), nullptr);
    EXPECT_TRUE(closeResults(scene));
    deleteClosedDialogs();
}

TEST_F(LandingDispersionDialogTest, AnExceptionIsReportedAndTheSetupComesBack)
{
    const Gui::Test::RecordingGuardHook hook;
    SetupScene                          scene;
    scene.simulation->getSimulationExtensions().push_back(
        std::make_shared<EndingExtension>(2, Ending::BUG, "the extension broke"));
    scene.simulation->notifyExtensionsChanged();
    scene.executor().setMode(Executor::Mode::STEPPED);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 2, 99);
    dialog.runButton().click();
    ASSERT_TRUE(scene.executor().runNext());
    ASSERT_TRUE(scene.executor().runNext());
    // The third trajectory is abandoned, the failure reported, the setup card back.
    EXPECT_FALSE(scene.executor().runNext());
    EXPECT_EQ(scene.executor().abandonedJobs().size(), 1U);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_TRUE(hook.failures().front().message.contains(QStringLiteral("the extension broke")));
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_EQ(scene.cache.get(*scene.simulation), nullptr);
    QCoreApplication::processEvents();
    EXPECT_EQ(scene.results(), nullptr);
    dialog.closeButton().click();
    deleteClosedDialogs();
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
}

TEST_F(LandingDispersionDialogTest, AnAnalysisThatCannotStartBringsTheSetupBack)
{
    // The executor refuses the third trajectory: the analysis could never end.
    const Gui::Test::RecordingGuardHook hook;
    SetupScene                          scene;
    Gui::Test::FaultyExecutor faulty(scene.executor(), Gui::Test::FaultyExecutor::Fault::REFUSES,
                                     3);
    scene.dialogServices.setSimulationExecutor(&faulty);
    scene.executor().setMode(Executor::Mode::STEPPED);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 5, 99);
    dialog.runButton().click();
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    // The two that were submitted are abandoned, and the defect is reported.
    EXPECT_EQ(scene.executor().abandonedJobs().size(), 2U);
    EXPECT_EQ(scene.executor().runAll(), 0U);
    EXPECT_EQ(hook.failures().size(), 1U);
    // Run works again, with an executor that takes the trajectories.
    dialog.runButton().click();
    EXPECT_TRUE(showsTheProgress(dialog, QStringLiteral("Completed trajectory 0 of 6"), 0));
    EXPECT_EQ(dialog.jobsInFlight(), 6U);
    dialog.cancelButton().click();
    QCoreApplication::processEvents();
    deleteClosedDialogs();
    EXPECT_EQ(scene.openDialogs(), 0);
    EXPECT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
}

/// Makes an UnreadableExtension's configuration unreadable once the progress bar is full.
struct BreakAtTheEnd
{
    std::shared_ptr<bool> broken;

    void operator()(int percent) const { *broken = percent == 100; }
};

TEST_F(LandingDispersionDialogTest, AResultThatCannotBeKeptBringsTheSetupBack)
{
    const Gui::Test::RecordingGuardHook hook;
    SetupScene                          scene;
    const auto                          broken = std::make_shared<bool>(false);
    scene.simulation->getSimulationExtensions().push_back(
        std::make_shared<Gui::Test::UnreadableExtension>(broken));
    scene.simulation->notifyExtensionsChanged();
    scene.executor().setMode(Executor::Mode::STEPPED);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 2, 99);
    // The runs read the configuration too: it breaks once the last trajectory has come back well.
    QObject::connect(&dialog.progressBar(), &QProgressBar::valueChanged, &dialog,
                     BreakAtTheEnd{broken});
    dialog.runButton().click();
    EXPECT_EQ(scene.executor().runAll(), 3U);
    EXPECT_EQ(dialog.progressBar().value(), 100);
    *broken = false;
    // The defect is reported once, the setup card is back and nothing is kept or opened.
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Monte Carlo analysis"));
    EXPECT_TRUE(hook.failures().front().message.contains(
        QStringLiteral("the configuration cannot be read")));
    EXPECT_FALSE(dialog.isRunning());
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_EQ(scene.cache.get(*scene.simulation), nullptr);
    QCoreApplication::processEvents();
    EXPECT_EQ(scene.results(), nullptr);
    dialog.closeButton().click();
    deleteClosedDialogs();
    EXPECT_EQ(scene.openDialogs(), 0);
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
}

TEST_F(LandingDispersionDialogTest, ATrajectoryThatCancelsItselfFailsTheAnalysisAsInJava)
{
    SetupScene scene;
    scene.simulation->getSimulationExtensions().push_back(
        std::make_shared<EndingExtension>(1, Ending::CANCEL, "stopped by the extension"));
    scene.simulation->notifyExtensionsChanged();
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 2, 99);
    dialog.runButton().click();
    QCoreApplication::processEvents();
    EXPECT_TRUE(lastMessageIs(scene, QStringLiteral("Monte Carlo analysis failed"),
                              QStringLiteral("stopped by the extension")));
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_EQ(scene.cache.get(*scene.simulation), nullptr);
    EXPECT_EQ(scene.executor().abandonedJobs().size(), 2U);
    dialog.closeButton().click();
    deleteClosedDialogs();
}

TEST_F(LandingDispersionDialogTest, AnUnsafeExtensionIsRefusedAtRun)
{
    SetupScene scene("Simulation extensions.ork", 1);
    scene.design.document().setSaved(true);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 2, 1);
    dialog.runButton().click();
    EXPECT_TRUE(lastMessageIs(
        scene, QStringLiteral("Monte Carlo analysis failed"),
        QStringLiteral("Landing-dispersion analysis cannot run extensions with possible external "
                       "side effects: Roll Control. Disable them before starting the analysis.")));
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
    // As in Java, the settings were saved before the analysis was refused.
    EXPECT_EQ(savedSettings(scene).getRunCount(), 2);
    dialog.closeButton().click();
    deleteClosedDialogs();
}

// ---------------------------------------------------------------- the keys and the editors

/// Whether @p table selects the row @p row alone and leads its cell of the model column @p column
/// (JTable's lead: the current index).
[[nodiscard]] testing::AssertionResult selectsTheParameterCell(const QTableView& table, int row,
                                                               int column)
{
    const QModelIndexList rows    = table.selectionModel()->selectedRows();
    const QModelIndex     current = table.currentIndex();
    if (rows.size() != 1 || rows.front().row() != row || current.row() != row ||
        current.column() != column)
    {
        return testing::AssertionFailure()
               << rows.size() << " rows selected (the first "
               << (rows.isEmpty() ? -1 : rows.front().row()) << "), the lead at row "
               << current.row() << ", column " << current.column();
    }
    return testing::AssertionSuccess();
}

/// Clicks the cell of the row @p row and the model column @p column of @p table.
void clickParameterCell(const QTableView& table, int row, int column)
{
    QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier,
                      table.visualRect(table.model()->index(row, column)).center());
}

/// Opens the spread editor of the row @p row of @p dialog's table as the user does (the cell
/// current, then edited: a double click or F2) and types @p text into it without Enter; false,
/// with a failure, without an editor.
bool typeIntoSpreadEditor(const LandingDispersionDialog& dialog, int row, const QString& text)
{
    QTableView&       table = dialog.parameterTable();
    const QModelIndex index = dialog.parameterModel().index(row, Model::kSpreadColumn);
    table.setCurrentIndex(index);
    table.edit(index);
    auto* const editor = qobject_cast<QLineEdit*>(table.indexWidget(index));
    if (editor == nullptr)
    {
        ADD_FAILURE() << "no spread editor in row " << row;
        return false;
    }
    editor->selectAll();
    QTest::keyClicks(editor, text);
    return true;
}

/// The distribution editor open in the row @p row of @p dialog's table; null for none.
[[nodiscard]] MonteCarloDistributionComboBox* openDistributionEditorOf(
    const LandingDispersionDialog& dialog, int row)
{
    return qobject_cast<MonteCarloDistributionComboBox*>(dialog.parameterTable().indexWidget(
        dialog.parameterModel().index(row, Model::kDistributionColumn)));
}

/// Whether the row @p row of @p dialog's table has its distribution editor open
/// ("distributionEditor", of the row's parameter) with its list dropped down; the list is closed
/// again.
[[nodiscard]] testing::AssertionResult showsTheDistributionList(
    const LandingDispersionDialog& dialog, int row)
{
    MonteCarloDistributionComboBox* const editor = openDistributionEditorOf(dialog, row);
    if (editor == nullptr)
    {
        return testing::AssertionFailure() << "no distribution editor in row " << row;
    }
    const bool dropped = editor->view()->isVisible();
    editor->hidePopup();
    if (editor->objectName() != QStringLiteral("distributionEditor") ||
        editor->parameter() != std::optional(dialog.parameterModel().row(row).parameter) ||
        !dropped)
    {
        return testing::AssertionFailure() << "editor " << editor->objectName().toStdString()
                                           << ", its list dropped down " << dropped;
    }
    return testing::AssertionSuccess();
}

/// Chooses @p distribution in the open distribution editor of the row @p row of @p dialog's
/// table, as the user does (the item, then the combo box's action); false, with a failure,
/// without an editor.
bool chooseInDistributionEditor(const LandingDispersionDialog& dialog, int row,
                                MonteCarloDistribution distribution)
{
    MonteCarloDistributionComboBox* const editor = openDistributionEditorOf(dialog, row);
    if (editor == nullptr)
    {
        ADD_FAILURE() << "no distribution editor in row " << row;
        return false;
    }
    editor->setCurrentIndex(MonteCarloDistributionComboBox::indexOf(distribution));
    Q_EMIT editor->activated(editor->currentIndex());
    return true;
}

TEST_F(LandingDispersionDialogTest, EnterInTheTableMovesToAnotherCellAndRunsNothing)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    QTableView&                    table  = dialog.parameterTable();
    // At first the first row is selected without a lead column (setRowSelectionInterval(0, 0)):
    // the first Enter leads its first cell, the next one goes down.
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsTheParameterCell(table, 0, Model::kGroupColumn));
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsTheParameterCell(table, 1, Model::kGroupColumn));
    // After a click, Enter (the keypad's too) goes down and Shift+Enter up.
    clickParameterCell(table, 4, Model::kParameterColumn);
    EXPECT_TRUE(selectsTheParameterCell(table, 4, Model::kParameterColumn));
    QTest::keyClick(&table, Qt::Key_Enter, Qt::KeypadModifier);
    EXPECT_TRUE(selectsTheParameterCell(table, 5, Model::kParameterColumn));
    QTest::keyClick(&table, Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClick(&table, Qt::Key_Return, Qt::ShiftModifier);
    EXPECT_TRUE(selectsTheParameterCell(table, 3, Model::kParameterColumn));
    // From the last row to the first row of the next column.
    table.setCurrentIndex(dialog.parameterModel().index(12, Model::kParameterColumn));
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsTheParameterCell(table, 0, Model::kDistributionColumn));
    // Nothing ran (the default button "Run analysis" was not pressed), nothing was saved, and no
    // editor opened.
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
    EXPECT_FALSE(scene.simulation->getLandingDispersionSettings().has_value());
    EXPECT_EQ(table.indexWidget(table.currentIndex()), nullptr);
}

TEST_F(LandingDispersionDialogTest, ShiftEnterAtFirstGoesToTheLastCell)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    QTest::keyClick(&dialog.parameterTable(), Qt::Key_Return, Qt::ShiftModifier);
    EXPECT_TRUE(selectsTheParameterCell(dialog.parameterTable(), 12, Model::kUnitColumn));
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
}

TEST_F(LandingDispersionDialogTest, EnterAfterTypingARunCountCommitsItFirst)
{
    SetupScene scene;
    scene.executor().setMode(Executor::Mode::NEVER);
    const LandingDispersionDialog& dialog = scene.open();
    QSpinBox&                      runs   = dialog.runCountSpinner();
    // A text the spin box cannot take (below its minimum): Enter refuses it (Java's invalidEdit())
    // and runs nothing, however often.
    runs.selectAll();
    QTest::keyClicks(&runs, QStringLiteral("1"));
    QTest::keyClick(&runs, Qt::Key_Return);
    QTest::keyClick(&runs, Qt::Key_Return);
    EXPECT_EQ(runs.text(), QStringLiteral("1"));
    EXPECT_EQ(runs.value(), 500);
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_TRUE(scene.prompts().empty());
    EXPECT_TRUE(scene.executor().submittedJobs().empty());

    // A text it takes: the first Enter commits it and runs nothing.
    runs.selectAll();
    QTest::keyClicks(&runs, QStringLiteral("3"));
    QTest::keyClick(&runs, Qt::Key_Return);
    EXPECT_EQ(runs.value(), 3);
    EXPECT_TRUE(showsTheSetupCard(dialog, false));
    EXPECT_TRUE(scene.executor().submittedJobs().empty());
    EXPECT_FALSE(scene.simulation->getLandingDispersionSettings().has_value());

    // The next one presses the default button: the analysis of 3 runs starts.
    QTest::keyClick(&runs, Qt::Key_Return);
    EXPECT_EQ(savedSettings(scene).getRunCount(), 3);
    EXPECT_EQ(scene.executor().submittedJobs().size(), 4U);
    EXPECT_TRUE(showsTheProgress(dialog, QStringLiteral("Completed trajectory 0 of 4"), 0));
    dialog.cancelButton().click();
    QCoreApplication::processEvents();
    EXPECT_FALSE(dialog.isVisible());
    deleteClosedDialogs();
}

TEST_F(LandingDispersionDialogTest, RunCommitsTheOpenSpreadEditorFirst)
{
    SetupScene scene;
    scene.executor().setMode(Executor::Mode::NEVER);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 2, 31);
    ASSERT_TRUE(typeIntoSpreadEditor(dialog, 1, QStringLiteral("2.5")));
    dialog.runButton().click();
    // The typed spread (in the row's unit, degrees) is the one saved and run, in SI units.
    EXPECT_EQ(dialog.parameterModel().row(1).spread, 2.5);
    EXPECT_EQ(savedSettings(scene).getUncertainty(MonteCarloParameter::WIND_DIRECTION).spread(),
              2.5 * dialog.parameterModel().row(1).internalUnitsPerDisplayUnit);
    EXPECT_EQ(scene.executor().submittedJobs().size(), 3U);
    dialog.cancelButton().click();
    QCoreApplication::processEvents();
    deleteClosedDialogs();
}

TEST_F(LandingDispersionDialogTest, CloseCommitsTheOpenSpreadEditorFirst)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    ASSERT_TRUE(typeIntoSpreadEditor(dialog, 2, QStringLiteral("7")));
    dialog.closeButton().click();
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(dialog.parameterModel().row(2).spread, 7.0);
    EXPECT_EQ(savedSettings(scene).getUncertainty(MonteCarloParameter::AIR_DENSITY).spread(),
              7.0 * dialog.parameterModel().row(2).internalUnitsPerDisplayUnit);
    deleteClosedDialogs();
}

TEST_F(LandingDispersionDialogTest, AClickOnADistributionOpensItsList)
{
    SetupScene                     scene;
    const LandingDispersionDialog& dialog = scene.open();
    {
        const Gui::Test::OffscreenPopupWarnings warnings;
        clickParameterCell(dialog.parameterTable(), 2, Model::kDistributionColumn);
        EXPECT_TRUE(showsTheDistributionList(dialog, 2));
    }
    // A choice is committed and closes the editor (DefaultCellEditor).
    ASSERT_TRUE(chooseInDistributionEditor(dialog, 2, MonteCarloDistribution::UNIFORM));
    EXPECT_EQ(dialog.parameterModel().row(2).distribution, MonteCarloDistribution::UNIFORM);
    EXPECT_EQ(openDistributionEditorOf(dialog, 2), nullptr);
    // Another column opens nothing at a click.
    clickParameterCell(dialog.parameterTable(), 3, Model::kParameterColumn);
    EXPECT_EQ(openDistributionEditorOf(dialog, 3), nullptr);
    EXPECT_EQ(dialog.parameterTable().indexWidget(
                  dialog.parameterModel().index(3, Model::kParameterColumn)),
              nullptr);
}

TEST_F(LandingDispersionDialogTest, ANullSimulationIsABug)
{
    const Gui::Test::TestGuiServices services;
    LandingDispersionAnalysisCache   cache;
    QWidget                          window;
    EXPECT_THROW(static_cast<void>(LandingDispersionDialog::showDialog(services.services(), nullptr,
                                                                       cache, {}, window)),
                 BugError);
}

// ------------------------------------------------------------------------ real threads

TEST_F(LandingDispersionDialogThreadsTest, AnAnalysisRunsOnTheApplicationsExecutor)
{
    SetupScene                     scene(Gui::Test::ExampleDesign::kSimpleModelRocket, 0, 2);
    const LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 3, 4321);
    dialog.runButton().click();
    ASSERT_TRUE(QTest::qWaitFor([&scene] { return scene.results() != nullptr; }, 300000));
    const std::shared_ptr<const MonteCarloResult> cached = scene.cache.get(*scene.simulation);
    ASSERT_NE(cached, nullptr);
    EXPECT_TRUE(hasTheStructureOf(*cached, savedSettings(scene)));
    EXPECT_TRUE(resultsShow(scene, cached.get()));
    EXPECT_TRUE(closeResults(scene));
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
    EXPECT_FALSE(scene.realExecutor->isPolling());
}

TEST_F(LandingDispersionDialogThreadsTest, CancelOnTheApplicationsExecutorEndsEveryJob)
{
    SetupScene               scene(Gui::Test::ExampleDesign::kSimpleModelRocket, 0, 2);
    LandingDispersionDialog& dialog = scene.open();
    setRunsAndSeed(dialog, 1000, 4321);
    dialog.runButton().click();
    EXPECT_EQ(dialog.jobsInFlight(), 16U);
    dialog.cancelButton().click();
    const QPointer<LandingDispersionDialog> watched(&dialog);
    ASSERT_TRUE(QTest::qWaitFor([&watched] { return isClosedOrGone(watched); }, 300000));
    EXPECT_EQ(scene.cache.get(*scene.simulation), nullptr);
    deleteClosedDialogs();
    EXPECT_TRUE(watched.isNull());
    EXPECT_EQ(scene.pauses, (std::vector<bool>{true, false}));
    EXPECT_FALSE(scene.realExecutor->isPolling());
}

}  // namespace

}  // namespace QtRocket::Gui
