#include "QtRocket/gui/app/ApplicationContext.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QApplication>
#include <QChar>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QSysInfo>
#include <QTest>
#include <QTextDocument>
#include <QThread>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>
#include <QtEnvironmentVariables>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/preset/ComponentPresetDatabaseLoader.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/dialogs/plot/SimulationPlotDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConditionsPanel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/plot/SimulationPlot.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MemoryPlotDefaults.h"
#include "QtRocket/gui/util/PersonalPaths.h"
#include "QtRocket/gui/util/PollingDecalFileWatcher.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/PreferencesOpener.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/StartupTimes.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialPreferences.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/ThrustCurveMotorSet.h"
#include "QtRocket/plot/PlotPreferences.h"
#include "QtRocket/plot/SimulationPlotConfiguration.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/preset/ComponentPresetDatabase.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/simulation/extension/example/CSVSave.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "RecordingPreferencesOpener.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "simulation/extension/CapturingExtensionOutput.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Gui
{

namespace
{

/// A context over a preferences file of the test's own and the data of the build tree (in
/// QStandardPaths' test mode without the bundled presets and the user's data:
/// DataPaths::forApplication()) or other data, as the application makes it.
class ApplicationContextTest : public Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_context.reset();
        GuiTest::TearDown();
    }

    /// The data of the build tree with the user's data directory @p userData, in the test's
    /// directory, without the bundled presets.
    [[nodiscard]] DataPaths withUserData(const std::filesystem::path& userData) const
    {
        return DataPaths::forApplication().withUserDataDirectory(m_directory.resolve(userData));
    }

    /// Stores @p text as the preference @p key in the preferences file, for the next start.
    void storePreference(std::string_view key, std::string_view text) const
    {
        SettingsPreferences stored(preferencesFile());
        stored.put(key, text);
        ASSERT_TRUE(stored.sync().has_value());
    }

    /// The preferences file.
    [[nodiscard]] QString preferencesFile() const
    {
        return QtStrings::fromPath(m_directory.resolve("QtRocket.ini"));
    }

    /// The context, made with @p dataPaths and the simulation extensions' @p extensionOutput
    /// (the program's by default).
    ApplicationContext& makeContext(
        const DataPaths&                 dataPaths       = DataPaths::forApplication(),
        const SimulationExtensionOutput& extensionOutput = SimulationExtensionOutput::standard())
    {
        auto prompts = std::make_unique<Gui::Test::ScriptedUserPrompts>();
        m_prompts    = prompts.get();
        m_context    = std::make_unique<ApplicationContext>(
            std::make_unique<SettingsPreferences>(preferencesFile()), dataPaths, std::move(prompts),
            extensionOutput);
        return *m_context;
    }

    [[nodiscard]] const QtRocket::Test::TempDir&  directory() const noexcept { return m_directory; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts* prompts() const noexcept { return m_prompts; }

private:
    QtRocket::Test::TempDir             m_directory;
    Gui::Test::ScriptedUserPrompts*     m_prompts{nullptr};
    std::unique_ptr<ApplicationContext> m_context;
};

/// The name of the material a new @p component gets from the application's preferences.
template <class Component>
[[nodiscard]] std::string newComponentMaterial(const ApplicationContext& context)
{
    Component component;
    component.applyDefaultMaterial(context.services().preferences(),
                                   context.services().materials());
    return component.getMaterial().getName();
}

/// Whether @p storage holds the user-defined material @p name of @p type.
[[nodiscard]] bool hasUserMaterial(const MaterialStorage& storage, Material::Type type,
                                   const std::string& name)
{
    const std::optional<Material> material = storage.findMaterial(type, name);
    return material.has_value() && material->isUserDefined();
}

/// The names of the user materials @p preferences stores.
[[nodiscard]] std::vector<std::string> storedUserMaterials(const Preferences&     preferences,
                                                           const MaterialStorage& storage)
{
    std::vector<std::string> names;
    for (const Material& material : getUserMaterials(preferences, storage))
    {
        names.push_back(material.getName());
    }
    return names;
}

TEST_F(ApplicationContextTest, TheServicesAreTheContextsObjects)
{
    ApplicationContext& context  = makeContext();
    const GuiServices&  services = context.services();
    EXPECT_EQ(&services.preferences(), &context.preferences());
    EXPECT_EQ(&services.materials(), &context.materials());
    EXPECT_EQ(&services.motors(), &context.motors());
    EXPECT_EQ(&services.presets(), &context.presets());
    EXPECT_EQ(&services.loadingContext(), &context.loadingContext());
    EXPECT_EQ(&services.prompts(), prompts());
    EXPECT_EQ(&context.prompts(), prompts());
    // QSettings gives its file with forward slashes on every platform.
    EXPECT_EQ(QDir::fromNativeSeparators(context.preferences().fileName()),
              QDir::fromNativeSeparators(preferencesFile()));
}

/// How long a test waits for a run of the application's executor: a safety net only a defect
/// reaches (the run of a design without a motor ends at once).
constexpr int kRunSafetyNetMilliseconds = 120000;

/// Waits in the event loop until @p flag is set, at most the safety net.
[[nodiscard]] bool waitUntilTrue(const bool& flag)
{
    return QTest::qWaitFor([&flag] { return flag; }, kRunSafetyNetMilliseconds);
}

/// Waits in the event loop until @p executor polls no more, at most the safety net.
[[nodiscard]] bool waitUntilIdle(const PollingSimulationExecutor& executor)
{
    return QTest::qWaitFor([&executor] { return !executor.isPolling(); },
                           kRunSafetyNetMilliseconds);
}

/// A job's finished() that notes that it came, and whether it came on the GUI thread.
struct NoteTheEnd
{
    bool* ended;
    bool* onTheGuiThread;

    void operator()(const std::exception_ptr& /*exception*/) const
    {
        *ended          = true;
        *onTheGuiThread = QThread::currentThread() == QCoreApplication::instance()->thread();
    }
};

/// A simulation of a new design, without a motor (a run of it ends at once, aborted), with its
/// own preference store.
struct MotorlessDesign
{
    InMemoryPreferences                 preferences;
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    Simulation                          simulation{document->getRocket(), preferences};
};

TEST_F(ApplicationContextTest, TheServicesHaveMilestoneFivesServices)
{
    // Step 11: the desktop's launcher, the context's opener (which forwards to the windows'
    // opener of a running application, app/WindowPreferencesOpener: none here, so it opens
    // nothing), the application's theme (which changes nothing until it is applied:
    // ApplicationThemeTests), the polling watcher, idle until a decal is edited, and the
    // temporary files, whose directory is made at the first file only.
    ApplicationContext& context  = makeContext();
    const GuiServices&  services = context.services();
    EXPECT_EQ(services.externalLauncher(), &context.externalLauncher());
    EXPECT_EQ(services.preferencesOpener(), &context.preferencesOpener());
    EXPECT_EQ(services.decalFileWatcher(), &context.decalFileWatcher());
    EXPECT_EQ(context.decalFileWatcher().interval(), PollingDecalFileWatcher::kPollInterval);
    EXPECT_FALSE(context.decalFileWatcher().isPolling());
    EXPECT_EQ(services.temporaryFiles(), &context.temporaryFiles());
    EXPECT_FALSE(context.temporaryFiles().directory().has_value());
    EXPECT_EQ(services.themeController(), &context.applicationTheme());
    EXPECT_EQ(context.applicationTheme().currentTheme(), ThemeController::Theme::AUTO);
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    context.preferencesOpener().showPreferences(*document, PreferencesTab::MATERIALS);
    EXPECT_TRUE(QApplication::topLevelWidgets().isEmpty());
}

TEST_F(ApplicationContextTest, TheServicesHaveTheDesktop3DBackend)
{
    // Step 12: the backend of the GUI area figure3d, made without a probe. A window offers the 3D
    // views by "Enable 3D Graphics" (on by default) without OpenGL; on the tests' offscreen
    // platform the switch to 3D is unavailable without a probe (an OpenGL context would warn here).
    ApplicationContext& context  = makeContext();
    const GuiServices&  services = context.services();
    EXPECT_EQ(services.view3DBackend(), &context.view3DBackend());
    EXPECT_TRUE(View3DBackend::viewsOfferedBy(services.view3DBackend()));
    const View3DAvailability availability = View3DBackend::availabilityOf(services.view3DBackend());
    EXPECT_FALSE(availability.available);
    EXPECT_TRUE(availability.renderer.isEmpty());
    EXPECT_EQ(availability.reason,
              DesktopView3DBackend::platformReason(QStringLiteral("offscreen")));
}

TEST_F(ApplicationContextTest, ThePreferencesOpenerForwardsToTheWindowsOpener)
{
    // The services' copies keep the context's opener; what it forwards to changes under them
    // (ApplicationSession sets its WindowPreferencesOpener, then takes it away).
    ApplicationContext&                       context = makeContext();
    const GuiServices                         copy    = context.services();
    Gui::Test::RecordingPreferencesOpener     windows;
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    context.setWindowPreferencesOpener(&windows);
    ASSERT_NE(copy.preferencesOpener(), nullptr);
    copy.preferencesOpener()->showPreferences(*document, PreferencesTab::MATERIALS);
    context.preferencesOpener().showPreferences(*document, PreferencesTab::UI);
    context.setWindowPreferencesOpener(nullptr);
    copy.preferencesOpener()->showPreferences(*document, PreferencesTab::GRAPHICS);
    EXPECT_EQ(windows.requests(),
              (std::vector<Gui::Test::RecordingPreferencesOpener::Request>{
                  {.document = document.get(), .tab = PreferencesTab::MATERIALS},
                  {.document = document.get(), .tab = PreferencesTab::UI}}));
    EXPECT_TRUE(QApplication::topLevelWidgets().isEmpty());
}

TEST_F(ApplicationContextTest, TheServicesHaveTheSimulationsServices)
{
    // The runs of the executor read the design's preference store: every run has ended before
    // the design goes (the waits below), though the context (the fixture's) goes after it.
    const MotorlessDesign design;
    ApplicationContext&   context  = makeContext();
    const GuiServices&    services = context.services();
    EXPECT_EQ(services.simulationExecutor(), &context.simulationExecutor());
    EXPECT_EQ(services.plotDefaults(), &context.plotDefaults());
    EXPECT_EQ(services.simulationDialogs(), &context.simulationDialogs());
    EXPECT_EQ(context.plotDefaults().lastPlotted(), nullptr);

    // The executor is the core runner's adapter: its threads, a poll of the GUI thread every
    // 20 ms while a job is pending, none while none is.
    SimulationExecutor& executor = context.simulationExecutor();
    const auto* const   polling  = dynamic_cast<const PollingSimulationExecutor*>(&executor);
    ASSERT_NE(polling, nullptr);
    EXPECT_EQ(polling->threadCount(), SimulationRunner::defaultThreadCount());
    EXPECT_EQ(polling->pollInterval(), PollingSimulationExecutor::kPollInterval);
    EXPECT_FALSE(polling->isPolling());

    // A job runs on a thread of the runner; its end comes on the GUI thread, at a poll, never
    // inside submit().
    const auto                      run   = std::make_shared<SimulationRun>(design.simulation);
    bool                            ended = false;
    bool                            onTheGuiThread = false;
    const SimulationExecutor::JobId job            = executor.submit(
        nullptr, run, nullptr, {}, std::stop_source{},
        {.progressed = {},
         .finished   = NoteTheEnd{.ended = &ended, .onTheGuiThread = &onTheGuiThread}});
    EXPECT_NE(job, SimulationExecutor::kNoJob);
    EXPECT_FALSE(ended);
    EXPECT_TRUE(executor.isPending(job));
    EXPECT_TRUE(polling->isPolling());
    EXPECT_TRUE(waitUntilTrue(ended));
    EXPECT_TRUE(onTheGuiThread);
    EXPECT_EQ(run->getOutcome(), SimulationRun::Outcome::SUCCEEDED);
    EXPECT_FALSE(executor.isPending(job));

    // An abandoned job ends without a callback, and the poll stops when no job is left.
    const QObject                   window;
    bool                            abandonedEnded = false;
    const SimulationExecutor::JobId abandoned      = executor.submit(
        &window, std::make_shared<SimulationRun>(design.simulation), nullptr, {},
        std::stop_source{},
        {.progressed = {},
         .finished   = NoteTheEnd{.ended = &abandonedEnded, .onTheGuiThread = &onTheGuiThread}});
    executor.abandonAll(&window);
    EXPECT_FALSE(executor.isPending(abandoned));
    EXPECT_TRUE(waitUntilIdle(*polling));
    EXPECT_FALSE(abandonedEnded);
}

TEST_F(ApplicationContextTest, TheSimulationDialogsOpenThePlotDialogOverTheContextsServices)
{
    const Gui::Test::ExampleDesign design(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const ApplicationContext&      context = makeContext();
    PlotPreferences::setShowEvents(context.preferences(), false);
    QWidget parent;
    parent.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&parent));
    SimulationPlotConfiguration preset =
        SimulationPlotConfiguration::defaultConfigurations().front();
    preset.resetUnits();

    // SimulationPlotDialog.getPlot(parent, simulation, configuration).setVisible(true): open and
    // back at once.
    context.simulationDialogs().plotSimulation(&parent, design.simulation(0), preset);
    auto* const dialog = parent.findChild<SimulationPlotDialog*>();
    ASSERT_NE(dialog, nullptr);
    const QPointer<SimulationPlotDialog> shown(dialog);
    dialog->plot().setReadoutHook([](const QPoint& /*position*/, const QString& /*text*/) { });
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(dialog->windowModality(), Qt::WindowModal);
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Simulation 1"));
    // The context's preferences.
    EXPECT_FALSE(dialog->showEventsBox().isChecked());

    // Closed, it goes.
    dialog->closeButton().click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(shown.isNull());
}

/// What the test saw of the settings dialog while it was open.
struct ShownSettingsDialog
{
    QString            title;
    Qt::WindowModality modality = Qt::NonModal;
    const QWidget*     parent   = nullptr;
};

TEST_F(ApplicationContextTest, TheSimulationDialogsEditInTheSettingsDialogModalToTheWindow)
{
    // The runs of the executor read the design's preference store: the run has ended before the
    // design goes (the run dialog waits for it), though the context goes after it.
    const Gui::Test::ExampleDesign design(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const ApplicationContext&      context = makeContext();
    QWidget                        window;
    QWidget                        panel(&window);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    const std::shared_ptr<Simulation> simulation = design.simulation(0);
    ASSERT_NE(simulation, nullptr);

    // SimulationConfigDialog(window, document, false, simulation).setVisible(true): modal, over
    // the window of the panel that asks; the user lengthens the launch rod and clicks OK, which
    // runs the outdated simulation on the context's executor (its threads) and closes the dialog.
    ShownSettingsDialog              shown;
    const Gui::Test::NextModalDialog answer([&shown](QWidget& modal) {
        auto* const dialog = qobject_cast<SimulationConfigDialog*>(&modal);
        ASSERT_NE(dialog, nullptr);
        shown = {.title    = dialog->windowTitle(),
                 .modality = dialog->windowModality(),
                 .parent   = dialog->parentWidget()};
        EXPECT_TRUE(Gui::Test::enterText(*dialog->conditionsPanel().rodLength().spinBox, "150"));
        dialog->okButton().click();
    });
    context.simulationDialogs().editSimulations(&panel, design.document(),
                                                {.simulations = {simulation},
                                                 .tab = SimulationDialogs::Tab::LAUNCH_CONDITIONS,
                                                 .newSimulation        = false,
                                                 .cancelBackgroundRuns = {},
                                                 .pauseBackgroundRuns  = {}});
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(shown.title, QStringLiteral("Edit simulation"));
    EXPECT_EQ(shown.modality, Qt::WindowModal);
    EXPECT_EQ(shown.parent, &window);
    // The run through the context's prompts (the test's scripted ones, which run it as the run
    // dialog does) and its executor.
    ASSERT_EQ(prompts()->runSimulationsQuestions().size(), 1U);
    EXPECT_EQ(prompts()->runSimulationsQuestions().front().executor, &context.simulationExecutor());
    EXPECT_EQ(simulation->getStatus(), Simulation::Status::UPTODATE);
    EXPECT_DOUBLE_EQ(simulation->getOptions().getLaunchRodLength(), 1.5);
    // Closed, it goes.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_EQ(window.findChild<SimulationConfigDialog*>(), nullptr);
}

TEST_F(ApplicationContextTest, DesignsLoadWithTheContextsObjects)
{
    // As the command-line tool's environment (CliEnvironment).
    const ApplicationContext&     context = makeContext();
    const DocumentLoadingContext& loading = context.loadingContext();
    EXPECT_NE(loading.getMotorFinder(), nullptr);
    EXPECT_EQ(loading.getApplicationMaterials(), &context.services().materials());
    EXPECT_EQ(loading.getPreferences(), &context.preferences());
    // The services' presets (none here: the test's data has no bundled presets).
    EXPECT_EQ(loading.getComponentPresetDatabase(), &context.services().presets());
    EXPECT_TRUE(context.presets().empty());
    EXPECT_NE(loading.getSimulationExtensionRegistry(), nullptr);
}

// Step 8: the bundled extensions that report write to the output the context is given (the
// program's: the standard output and the current directory). Given another output, the
// registry's Stop Simulation prints there and its CSV Save writes into the output's directory: a
// flight of "A simple model rocket" #1 stopped at its first step (Stop Time 0) prints Stop
// Simulation's last line there and writes simulation-001.csv there, and nothing goes to the
// standard output (structure only: no value of the fresh flight is pinned).
TEST_F(ApplicationContextTest, TheExtensionsReportToTheOutputTheContextIsGiven)
{
    const QtRocket::Test::TempDir                  csvDirectory;
    const QtRocket::Test::CapturingExtensionOutput captured(csvDirectory.path());
    const ApplicationContext& context = makeContext(DataPaths::forApplication(), captured.output());
    const SimulationExtensionRegistry* const registry =
        context.loadingContext().getSimulationExtensionRegistry();
    ASSERT_NE(registry, nullptr);
    EXPECT_EQ(registry->size(), 8U);
    const Gui::Test::ExampleDesign    design(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const std::shared_ptr<Simulation> simulation = design.simulation(0);
    ASSERT_NE(simulation, nullptr);
    const std::shared_ptr<SimulationExtension> stop = registry->create(StopSimulation::kId);
    auto* const stopSimulation                      = dynamic_cast<StopSimulation*>(stop.get());
    ASSERT_NE(stopSimulation, nullptr);
    stopSimulation->setStopTime(0);
    simulation->getSimulationExtensions().push_back(stop);
    simulation->getSimulationExtensions().push_back(registry->create(CSVSave::kId));

    testing::internal::CaptureStdout();
    const Result<void> flown = simulation->simulate();
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
    ASSERT_TRUE(flown.has_value()) << flown.error().message;
    const std::vector<std::string> lines = captured.lines();
    ASSERT_FALSE(lines.empty());
    EXPECT_TRUE(lines.back().starts_with("Stopping simulation, step=1 ")) << lines.back();
    EXPECT_TRUE(std::filesystem::exists(csvDirectory.resolve(CSVSave::fileName(1))));
}

TEST_F(ApplicationContextTest, LoadsTheBundledMotorDatabase)
{
    const ApplicationContext& context = makeContext();
    EXPECT_FALSE(context.motors().getMotorSets().empty());
    EXPECT_TRUE(context.motorDatabaseProblems().empty());
    EXPECT_EQ(context.dataPaths().dataDirectory(), DataPaths::forApplication().dataDirectory());

    // An example's motors are found: OpenRocket loads it without a warning.
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(context.loadingContext())
            .load(context.dataPaths().examplesDirectory() / "A simple model rocket.ork");
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->document->getRocket().getName(), "A simple model rocket");
    EXPECT_EQ(loaded->warnings.countCritical() + loaded->warnings.countNormal() +
                  loaded->warnings.countInformational(),
              0U);
}

TEST_F(ApplicationContextTest, AMissingMotorDatabaseIsAProblemToShow)
{
    const DataPaths nowhere =
        DataPaths(directory().resolve("no data")).withComponentDirectory(std::nullopt);
    const ApplicationContext& context = makeContext(nowhere);
    EXPECT_TRUE(context.motors().getMotorSets().empty());
    // The directory that cannot be listed, then that no database was found in it.
    ASSERT_EQ(context.motorDatabaseProblems().size(), 2U);
    EXPECT_EQ(context.motorDatabaseProblems().front().file, nowhere.motorDirectory());
    EXPECT_EQ(context.motorDatabaseProblems().front().error.code, ErrorCode::IO);
    EXPECT_EQ(context.motorDatabaseProblems().back().file, nowhere.motorDirectory());
    EXPECT_EQ(context.motorDatabaseProblems().back().error.code, ErrorCode::NOT_FOUND);
}

TEST_F(ApplicationContextTest, NewComponentsGetTheDefaultComponentMaterials)
{
    // SwingStartup.runInEDT(): loadDefaultComponentMaterials() at every start.
    const ApplicationContext& context = makeContext();
    EXPECT_EQ(newComponentMaterial<NoseCone>(context), "Polystyrene");
    EXPECT_EQ(newComponentMaterial<TrapezoidFinSet>(context), "Balsa");
    EXPECT_EQ(newComponentMaterial<BodyTube>(context), "Cardboard");
}

TEST_F(ApplicationContextTest, LoadsTheDefaultUnitsBeforeAnyWindow)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    {
        SettingsPreferences stored(preferencesFile());
        ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("in"));
        stored.storeDefaultUnits();
        ASSERT_TRUE(stored.sync().has_value());
    }
    UnitGroup::resetDefaultUnits();
    ASSERT_NE(unitGroup(UnitGroupId::LENGTH).getDefaultUnit().getUnit(), "in");

    static_cast<void>(makeContext());
    EXPECT_EQ(unitGroup(UnitGroupId::LENGTH).getDefaultUnit().getUnit(), "in");
    EXPECT_TRUE(QApplication::topLevelWidgets().isEmpty());
}

TEST_F(ApplicationContextTest, LoadsTheUsersMaterialsAndStoresTheirChanges)
{
    {
        SettingsPreferences stored(preferencesFile());
        stored.getNode(PreferenceKeys::kUserMaterialsNode)
            .put("material0", "BULK|Mine|2.0|0.0|Custom");
        ASSERT_TRUE(stored.sync().has_value());
    }
    ApplicationContext& context = makeContext();
    EXPECT_TRUE(hasUserMaterial(context.materials(), Material::Type::BULK, "Mine"));
    // Databases' listener stores what the user adds.
    context.materials().addMaterial(
        Material::newMaterial(Material::Type::LINE, "Cord", 0.01, true));
    EXPECT_EQ(storedUserMaterials(context.preferences(), context.materials()),
              (std::vector<std::string>{"Mine", "Cord"}));
}

/// A thrust curve of a RASP file: an Estes A8 (as MotorDatabaseLoaderTests' kA8), a motor the
/// bundled database does not hold under the manufacturer "QtRocket".
constexpr std::string_view kUserMotor = "A8 18 70 3 0.003 0.016 QtRocket\n0 0\n0.5 5\n1 0\n";

/// The motor sets of the bundled database, which a user's file adds one to.
[[nodiscard]] std::size_t bundledMotorSets()
{
    // OpenRocket 5f164fd0e's database (MotorDatabaseLoaderTests' kBundledSets).
    constexpr std::size_t kBundledSets = 1458;
    return kBundledSets;
}

/// Whether @p context's motors hold a set of the manufacturer "QtRocket" (kUserMotor).
[[nodiscard]] bool hasUserMotor(const ApplicationContext& context)
{
    return std::ranges::any_of(context.motors().getMotorSets(), [](const ThrustCurveMotorSet& set) {
        return set.getDesignation() == "A8" && set.getManufacturer() != nullptr &&
               set.getManufacturer()->getDisplayName() == "QtRocket";
    });
}

/// Whether @p path is a directory.
[[nodiscard]] bool isDirectory(const std::filesystem::path& path)
{
    std::error_code error;
    return std::filesystem::is_directory(path, error);
}

/// Whether @p path exists.
[[nodiscard]] bool pathExists(const std::filesystem::path& path)
{
    std::error_code error;
    return std::filesystem::exists(path, error);
}

TEST_F(ApplicationContextTest, LoadsTheBundledPresets)
{
    // ComponentPresetDatabaseLoader.loadPresetComponents(): data/components, as the command-line
    // tool reads it.
    const DataPaths           tests = DataPaths::forApplication();
    const ApplicationContext& context =
        makeContext(tests.withComponentDirectory(tests.bundledComponentDirectory()));
    EXPECT_EQ(context.presets().size(), 5228U);
    EXPECT_TRUE(context.componentPresetProblems().empty());
    EXPECT_TRUE(context.databaseProblems().empty());
    EXPECT_EQ(&context.services().presets(), &context.presets());

    // An example's presets are found: OpenRocket loads it without a warning (with no presets,
    // two "No matching ComponentPreset" warnings).
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(context.loadingContext())
            .load(context.dataPaths().examplesDirectory() / "Deployable payload.ork");
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->warnings.countCritical() + loaded->warnings.countNormal() +
                  loaded->warnings.countInformational(),
              0U);
}

TEST_F(ApplicationContextTest, TheTestsStartWithoutTheBundledPresets)
{
    // The test seam: QStandardPaths' test mode (DataPaths::forApplication()).
    const DataPaths tests = DataPaths::forApplication();
    EXPECT_EQ(tests.componentDirectory(), std::nullopt);
    EXPECT_EQ(tests.bundledComponentDirectory(), tests.dataDirectory() / "components");
    EXPECT_TRUE(isDirectory(tests.bundledComponentDirectory()));
    // The application's data of the same directory has them.
    EXPECT_EQ(DataPaths(tests.dataDirectory()).componentDirectory(),
              std::optional(tests.bundledComponentDirectory()));
}

TEST_F(ApplicationContextTest, LoadsTheUsersFilesFromTheDefaultDirectories)
{
    // The lists unset: the default directories <user data>/ThrustCurves and Components.
    static_cast<void>(
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "mine.eng", kUserMotor));
    static_cast<void>(
        directory().copy(QtRocket::Test::testDataDir() / "presets" / "every-kind.orc",
                         std::filesystem::path("user") / "Components" / "sub" / "every-kind.orc"));
    const ApplicationContext& context = makeContext(withUserData("user"));
    EXPECT_TRUE(hasUserMotor(context));
    EXPECT_EQ(context.motors().getMotorSets().size(), bundledMotorSets() + 1);
    // every-kind.orc: one preset of each of the eleven kinds.
    EXPECT_EQ(context.presets().size(), 11U);
    EXPECT_TRUE(context.motorDatabaseProblems().empty());
    EXPECT_TRUE(context.userThrustCurveProblems().empty());
    EXPECT_TRUE(context.componentPresetProblems().empty());
    EXPECT_TRUE(context.databaseProblems().empty());
}

TEST_F(ApplicationContextTest, LoadsTheUsersFilesTheirPreferencesName)
{
    // The stored lists (absolute paths joined by '|'): the default directories are not read.
    static_cast<void>(
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "mine.eng", kUserMotor));
    const std::filesystem::path motor =
        directory().write(std::filesystem::path("elsewhere") / "a8.eng", kUserMotor);
    const std::filesystem::path preset =
        directory().copy(QtRocket::Test::testDataDir() / "presets" / "legacy.orc",
                         std::filesystem::path("elsewhere") / "presets" / "legacy.orc");
    storePreference(PreferenceKeys::kUserThrustCurvesKey, pathToUtf8(motor));
    storePreference(PreferenceKeys::kUserComponentPresetsKey, pathToUtf8(preset.parent_path()));
    const ApplicationContext& context = makeContext(withUserData("user"));
    EXPECT_TRUE(hasUserMotor(context));
    EXPECT_EQ(context.motors().getMotorSets().size(), bundledMotorSets() + 1);
    // legacy.orc: a streamer and a bulkhead.
    EXPECT_EQ(context.presets().size(), 2U);
    EXPECT_TRUE(context.databaseProblems().empty());
    // Nothing is made for a list that is set.
    EXPECT_FALSE(pathExists(directory().resolve(std::filesystem::path("user") / "Components")));
}

TEST_F(ApplicationContextTest, MakesTheDefaultDirectoriesWhenTheirListIsUnset)
{
    // OpenRocket's getters mkdirs() them; here the start does.
    const std::filesystem::path userData =
        directory().resolve(std::filesystem::path("home") / "data" / "QtRocket");
    const ApplicationContext& context =
        makeContext(withUserData(std::filesystem::path("home") / "data" / "QtRocket"));
    EXPECT_TRUE(isDirectory(userData / "ThrustCurves"));
    EXPECT_TRUE(isDirectory(userData / "Components"));
    EXPECT_EQ(context.services().startupData().defaultUserThrustCurveDirectory,
              std::optional(userData / "ThrustCurves"));
    EXPECT_EQ(context.services().startupData().defaultUserComponentDirectory,
              std::optional(userData / "Components"));
    // An empty directory gives no file and no problem.
    EXPECT_TRUE(context.userThrustCurveProblems().empty());
    EXPECT_TRUE(context.componentPresetProblems().empty());
    // The preferences stay unset.
    EXPECT_FALSE(context.preferences().get(PreferenceKeys::kUserThrustCurvesKey).has_value());
    EXPECT_FALSE(context.preferences().get(PreferenceKeys::kUserComponentPresetsKey).has_value());
}

TEST_F(ApplicationContextTest, MakesNoDefaultDirectoryForAListThatIsSet)
{
    // An empty list is no file at all; a list of a file that is missing names it alone.
    storePreference(PreferenceKeys::kUserThrustCurvesKey, "");
    storePreference(PreferenceKeys::kUserComponentPresetsKey,
                    pathToUtf8(directory().resolve("missing.orc")));
    const ApplicationContext& context =
        makeContext(withUserData(std::filesystem::path("home") / "QtRocket"));
    EXPECT_FALSE(pathExists(directory().resolve("home")));
    EXPECT_TRUE(context.userThrustCurveProblems().empty());
    // OpenRocket logs "... is neither file nor directory": no warning for the user.
    ASSERT_EQ(context.componentPresetProblems().size(), 1U);
    EXPECT_EQ(context.componentPresetProblems().front().error.code, ErrorCode::NOT_FOUND);
    EXPECT_TRUE(context.databaseProblems().empty());
}

TEST_F(ApplicationContextTest, WithoutAUsersDataDirectoryNothingIsMadeOrRead)
{
    // The tests' data: QStandardPaths' test mode has no user's data directory.
    const ApplicationContext& context = makeContext();
    EXPECT_EQ(context.dataPaths().userDataDirectory(), std::nullopt);
    EXPECT_EQ(context.services().startupData().defaultUserThrustCurveDirectory, std::nullopt);
    EXPECT_EQ(context.services().startupData().defaultUserComponentDirectory, std::nullopt);
    EXPECT_TRUE(context.userThrustCurveProblems().empty());
    EXPECT_TRUE(context.componentPresetProblems().empty());
    EXPECT_EQ(context.motors().getMotorSets().size(), bundledMotorSets());
}

TEST_F(ApplicationContextTest, TheUsersFilesThatCannotBeLoadedAreDatabaseProblems)
{
    // MotorDbLoaderDlg for a thrust-curve file its loader refuses, ComponentDbLoaderDlg for a
    // preset file that cannot be read (what OpenRocket only logs is no such problem:
    // MakesNoDefaultDirectoryForAListThatIsSet).
    const std::filesystem::path brokenMotor =
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "broken.eng", "junk\n");
    static_cast<void>(
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "good.eng", kUserMotor));
    const std::filesystem::path brokenPreset =
        directory().write(std::filesystem::path("user") / "Components" / "broken.orc", "<not xml");
    const ApplicationContext& context = makeContext(withUserData("user"));
    EXPECT_TRUE(hasUserMotor(context));
    ASSERT_EQ(context.userThrustCurveProblems().size(), 1U);
    ASSERT_EQ(context.componentPresetProblems().size(), 1U);
    const std::vector<UserPrompts::DatabaseProblem>& problems = context.databaseProblems();
    ASSERT_EQ(problems.size(), 2U);
    EXPECT_EQ(problems[0].database, UserPrompts::DatabaseKind::THRUST_CURVES);
    EXPECT_EQ(problems[0].file, brokenMotor);
    EXPECT_EQ(problems[0].message,
              QtStrings::fromUtf8(context.userThrustCurveProblems().front().error.message));
    EXPECT_FALSE(problems[0].message.isEmpty());
    EXPECT_EQ(problems[1].database, UserPrompts::DatabaseKind::COMPONENT_PRESETS);
    EXPECT_EQ(problems[1].file, brokenPreset);
    EXPECT_TRUE(problems[1].message.startsWith(
        QStringLiteral("Unable to parse component preset file: broken.orc")));
}

/// The text that the rich text @p html shows.
[[nodiscard]] QString shownText(const QString& html)
{
    QTextDocument document;
    document.setHtml(html);
    return document.toPlainText();
}

TEST_F(ApplicationContextTest, ARaspFilesWarningShowsOpenRocketsLineBreak)
{
    // RASPMotorLoader's message for a header line without its 7 fields holds "<br>" and "&nbsp",
    // which MotorDatabaseLoader.loadFile() puts into its HTML as they are: a line break and a
    // space, not text.
    static_cast<void>(
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "broken.eng", "junk\n"));
    const ApplicationContext& context = makeContext(withUserData("user"));
    const QStringList lines = WidgetUserPrompts::databaseProblemLines(context.databaseProblems());
    ASSERT_EQ(lines.size(), 1);
    EXPECT_TRUE(lines.front().contains(QStringLiteral(
        "<i>Illegal file format. Motor header line must contain 7 fields:<br>&nbsp; designation "
        "diameter length delays propellantWeight totalWeight manufacturer</i>.")))
        << lines.front().toStdString();
    const QString shown = shownText(lines.front());
    EXPECT_FALSE(shown.contains(QStringLiteral("<br>"))) << shown.toStdString();
    EXPECT_FALSE(shown.contains(QStringLiteral("&nbsp"))) << shown.toStdString();
    EXPECT_TRUE(shown.contains(QStringLiteral("must contain 7 fields:\n"))) << shown.toStdString();
    EXPECT_TRUE(shown.contains(QStringLiteral(" designation diameter length")))
        << shown.toStdString();
}

TEST_F(ApplicationContextTest, ABrokenPresetFileIsLeftOutAloneAndShown)
{
    // Bug 18: OpenRocket's NullPointerException for a body tube without its <Length> ends the
    // whole preset load with an internal error. Here that file alone is left out, the one after
    // it loads, and the start's message names it, its '<' and '>' as text.
    const std::filesystem::path broken =
        directory().copy(QtRocket::Test::testDataDir() / "presets" / "broken.orc",
                         std::filesystem::path("user") / "Components" / "broken.orc");
    static_cast<void>(directory().copy(QtRocket::Test::testDataDir() / "presets" / "legacy.orc",
                                       std::filesystem::path("user") / "Components" / "later.orc"));
    const ApplicationContext& context = makeContext(withUserData("user"));
    // later.orc: a streamer and a bulkhead.
    EXPECT_EQ(context.presets().size(), 2U);
    const std::vector<UserPrompts::DatabaseProblem>& problems = context.databaseProblems();
    ASSERT_EQ(problems.size(), 1U);
    EXPECT_EQ(problems.front().database, UserPrompts::DatabaseKind::COMPONENT_PRESETS);
    EXPECT_EQ(problems.front().file, broken);
    EXPECT_EQ(problems.front().message,
              QStringLiteral("Unable to parse component preset file: broken.orc: the BodyTube "
                             "'BT-50' (component 2) has no <Length>"));
    const QStringList lines = WidgetUserPrompts::databaseProblemLines(problems);
    ASSERT_EQ(lines.size(), 1);
    EXPECT_TRUE(shownText(lines.front()).contains(QStringLiteral("has no <Length>.")))
        << lines.front().toStdString();
}

TEST_F(ApplicationContextTest, ReadsTheMotorDatabasesVersion)
{
    // data/motors/metadata.json, OpenRocket's: its database_version.
    const ApplicationContext& context = makeContext();
    EXPECT_EQ(context.motorDatabaseVersion(), std::optional<std::int64_t>(20260418111610));
    EXPECT_EQ(context.services().startupData().motorDatabaseVersion,
              context.motorDatabaseVersion());
}

TEST_F(ApplicationContextTest, AMissingMotorMetadataGivesNoVersion)
{
    const DataPaths nowhere =
        DataPaths(directory().resolve("no data")).withComponentDirectory(std::nullopt);
    const ApplicationContext& context = makeContext(nowhere);
    EXPECT_EQ(context.motorDatabaseVersion(), std::nullopt);
    EXPECT_EQ(context.services().startupData().motorDatabaseVersion, std::nullopt);
}

TEST_F(ApplicationContextTest, ABugReportGetsTheFactsOfTheStart)
{
    // One of the user's thrust curves and two presets, and a file of each kind that is broken.
    storePreference("UIScaling", "1.25");
    const std::filesystem::path user = "user";
    static_cast<void>(directory().write(user / "ThrustCurves" / "good.eng", kUserMotor));
    static_cast<void>(directory().write(user / "ThrustCurves" / "broken.eng", "junk\n"));
    static_cast<void>(directory().write(user / "Components" / "broken.orc", "<not xml"));
    static_cast<void>(directory().copy(QtRocket::Test::testDataDir() / "presets" / "legacy.orc",
                                       user / "Components" / "legacy.orc"));
    ApplicationContext& context = makeContext(withUserData(user));
    // The copy of a window that was opened before the times were known.
    const GuiServices  services = context.services();
    const StartupTimes times{.application = std::chrono::milliseconds(90),
                             .data        = std::chrono::milliseconds(150),
                             .firstWindow = std::chrono::milliseconds(80)};
    context.setStartupTimes(times);
    const SystemInformation facts = SystemInformation::gather(services);
    EXPECT_EQ(facts.userThrustCurves, (SystemInformation::UserData{.loaded = 1, .problems = 1}));
    EXPECT_EQ(facts.userComponentPresets,
              (SystemInformation::UserData{.loaded = 2, .problems = 1}));
    EXPECT_EQ(facts.motorDatabaseVersion, context.motorDatabaseVersion());
    EXPECT_EQ(facts.uiScale, 1.25);
    EXPECT_EQ(facts.theme, ThemeController::Theme::AUTO);
    EXPECT_EQ(facts.startupTimes, times);
    // The tests run offscreen.
    EXPECT_EQ(facts.graphics,
              QStringLiteral("not available: ") +
                  DesktopView3DBackend::platformReason(QStringLiteral("offscreen")));

    // The internal error dialog has no services: the context gives its prompts the same facts.
    EXPECT_EQ(prompts()->systemInformation().lines(), SystemInformation::gather(services).lines());
}

/// The names of the user's login (Linux and macOS, then Windows) and of the computer, but for one
/// that is a word of @p system, the operating system's own name, or too short to say anything.
[[nodiscard]] QStringList personalNames(const QString& system)
{
    const QString host = QSysInfo::machineHostName();
    QStringList   names{QFileInfo(QDir::homePath()).fileName(), qEnvironmentVariable("USER"),
                        qEnvironmentVariable("USERNAME"), host, host.section(QChar(u'.'), 0, 0)};
    names.removeIf([&system](const QString& name) {
        return name.size() < 3 || system.contains(name, Qt::CaseInsensitive);
    });
    names.removeDuplicates();
    return names;
}

/// Those of @p names that @p text holds as words.
[[nodiscard]] QStringList wordsIn(const QString& text, const QStringList& names)
{
    QStringList held;
    for (const QString& name : names)
    {
        const QRegularExpression word(
            QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(name)),
            QRegularExpression::CaseInsensitiveOption);
        if (word.match(text).hasMatch())
        {
            held.append(name);
        }
    }
    return held;
}

TEST_F(ApplicationContextTest, ABugReportHasNoNameOfTheUserOrTheComputer)
{
    // The real computer's: a start with a file of the user's own, and an error that names a file in
    // the home directory.
    const std::filesystem::path user = "user";
    static_cast<void>(directory().write(user / "ThrustCurves" / "secret.eng", kUserMotor));
    const ApplicationContext& context = makeContext(withUserData(user));
    const QString             home    = QDir::homePath();
    Guard::Failure            failure;
    failure.message =
        QStringLiteral("cannot open %1/a.ork, %2").arg(home, QDir::toNativeSeparators(home));
    const SystemInformation information = SystemInformation::gather(context.services());
    // The facts hold no path of the program or of the user's files, before the directories are
    // taken out of the report: PersonalPaths would hide that one was asked for.
    const QString facts = information.lines().join(QChar(u'\n'));
    EXPECT_EQ(wordsIn(facts, personalNames(information.operatingSystem)), QStringList())
        << facts.toStdString();
    EXPECT_FALSE(facts.contains(QtStrings::fromPath(directory().path()))) << facts.toStdString();
    EXPECT_FALSE(facts.contains(QCoreApplication::applicationDirPath())) << facts.toStdString();
    const QString text =
        BugReportText::compose(information, failure, {}, PersonalPaths::ofThisComputer()).text;

    EXPECT_EQ(wordsIn(text, personalNames(information.operatingSystem)), QStringList())
        << text.toStdString();
    EXPECT_TRUE(QDir(home).isRoot() ||
                text.contains(QStringLiteral("Message: cannot open ~/a.ork, ~\n")))
        << text.toStdString();
    EXPECT_FALSE(text.contains(QStringLiteral("secret"))) << text.toStdString();
}

}  // namespace

}  // namespace QtRocket::Gui
