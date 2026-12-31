#include "QtRocket/gui/app/ApplicationSession.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QList>
#include <QMenu>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <QWindow>
#include <Qt>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "HookedUserPrompts.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/app/SplashWindow.h"
#include "QtRocket/gui/app/StartupSplash.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/ExampleDesignsMenu.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RecentFiles.h"
#include "QtRocket/gui/main/RecentFilesMenu.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "app/ManualStartupClock.h"
#include "unit/DefaultUnitsGuard.h"

// The start of the application as main() makes it (gui/main.cpp): an ApplicationContext over a
// preferences file of the test's own and the data of the build tree (in QStandardPaths' test mode
// without the bundled presets and the user's data: DataPaths::forApplication()), then the
// ApplicationSession, on the tests' Application, without the event loop (or with it, for a
// moment).

namespace QtRocket::Gui
{

namespace
{

using Behaviour  = WindowManager::LastWindowBehaviour;
using PromptKind = Gui::Test::ScriptedUserPrompts::Kind;

class ApplicationSessionTest : public Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The windows, the documents and the services (the questions among them) go first.
        stop();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] static Application& application()
    {
        Application* const current = Application::current();
        QTROCKET_ASSERT(current != nullptr);
        return *current;
    }

    /// The options of a start with @p behaviour (the platform's would differ on macOS).
    [[nodiscard]] static ApplicationSession::Options options(Behaviour behaviour = Behaviour::EXIT)
    {
        ApplicationSession::Options options;
        options.lastWindowBehaviour = behaviour;
        return options;
    }

    /// The preferences file of the test.
    [[nodiscard]] QString preferencesFile() const
    {
        return QtStrings::fromPath(m_directory.resolve("QtRocket.ini"));
    }

    /// The services as main() makes them, with the test's questions and @p dataPaths.
    [[nodiscard]] std::unique_ptr<ApplicationContext> makeContext(
        const DataPaths& dataPaths = DataPaths::forApplication())
    {
        auto prompts = std::make_unique<Gui::Test::ScriptedUserPrompts>();
        Gui::Test::ScriptedUserPrompts& scripted = *prompts;
        return makeContext(std::move(prompts), scripted, dataPaths);
    }

    /// The services as main() makes them, with the questions of @p prompts, which answers them
    /// with @p scripted (prompts() then), and @p dataPaths.
    [[nodiscard]] std::unique_ptr<ApplicationContext> makeContext(
        std::unique_ptr<UserPrompts> prompts, Gui::Test::ScriptedUserPrompts& scripted,
        const DataPaths& dataPaths = DataPaths::forApplication())
    {
        m_prompts        = &scripted;
        auto preferences = std::make_unique<SettingsPreferences>(preferencesFile());
        // No window runs a simulation on its own (GuiTestSupport.h).
        preferences->putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        return std::make_unique<ApplicationContext>(std::move(preferences), dataPaths,
                                                    std::move(prompts));
    }

    /// Writes the preference "Open last design file on startup" as @p autoOpenLastDesign and
    /// the recent files @p recentFiles (MRUFileList0, ...) into the preferences file, for the
    /// next start.
    void storeStartPreferences(bool autoOpenLastDesign, const QStringList& recentFiles) const
    {
        SettingsPreferences stored(preferencesFile());
        stored.setAutoOpenLastDesignOnStartup(autoOpenLastDesign);
        RecentFiles recent(stored);
        recent.setFiles(recentFiles);
        ASSERT_TRUE(stored.sync().has_value());
    }

    /// Starts the application on @p context.
    ApplicationSession& start(std::unique_ptr<ApplicationContext> context,
                              const ApplicationSession::Options&  startOptions = options())
    {
        m_session =
            std::make_unique<ApplicationSession>(application(), std::move(context), startOptions);
        return *m_session;
    }

    /// Starts the application as main() does.
    ApplicationSession& start(const ApplicationSession::Options& startOptions = options())
    {
        return start(makeContext(), startOptions);
    }

    /// Ends the application: its windows, documents and services.
    void stop()
    {
        m_session.reset();
        m_prompts = nullptr;
    }

    /// The questions of the running application.
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() const
    {
        QTROCKET_ASSERT(m_prompts != nullptr);
        return *m_prompts;
    }

    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

    /// Writes a design whose rocket is named @p rocketName to @p name in the directory.
    [[nodiscard]] std::filesystem::path writeDesign(const std::filesystem::path& name,
                                                    std::string_view             rocketName) const
    {
        const std::filesystem::path         file     = m_directory.resolve(name);
        std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
        document->getRocket().setName(rocketName);
        const InMemoryPreferences preferences;
        GeneralRocketSaver        saver(preferences);
        EXPECT_TRUE(saver.save(file, *document).has_value());
        return file;
    }

private:
    QtRocket::Test::TempDir             m_directory;
    Gui::Test::ScriptedUserPrompts*     m_prompts{nullptr};
    std::unique_ptr<ApplicationSession> m_session;
};

void throwBug()
{
    bug("the slot broke");
}

/// An object whose event handler throws a BugError for QEvent::User.
class BrokenObject : public QObject
{
public:
    bool event(QEvent* event) override
    {
        if (event->type() == QEvent::User)
        {
            bug("the event handler broke");
        }
        return QObject::event(event);
    }
};

/// The name of the material of a new @p Component, which the start made the default one.
template <class Component>
[[nodiscard]] std::string startMaterial(const ApplicationSession& session)
{
    Component component;
    component.applyDefaultMaterial(session.context().services().preferences(),
                                   session.context().services().materials());
    return component.getMaterial().getName();
}

/// The first window of @p session.
[[nodiscard]] MainWindow& firstWindow(const ApplicationSession& session)
{
    QTROCKET_ASSERT(session.windows().windowCount() > 0);
    return *session.windows().windows().front();
}

/// Sends a QEvent::Quit to the application (the macOS Dock's Quit); whether it was accepted.
[[nodiscard]] bool sendQuit()
{
    QEvent quit(QEvent::Quit);
    quit.ignore();
    QCoreApplication::sendEvent(Application::current(), &quit);
    return quit.isAccepted();
}

TEST_F(ApplicationSessionTest, StartsWithOneWindowOfANewDesign)
{
    const ApplicationSession& session = start();
    ASSERT_EQ(session.windows().windowCount(), 1U);
    const MainWindow& window = firstWindow(session);
    EXPECT_TRUE(window.isVisible());
    EXPECT_EQ(window.windowTitle(), QStringLiteral("[*]Rocket"));
    EXPECT_FALSE(window.isWindowModified());
    ASSERT_NE(window.windowHandle(), nullptr);
    EXPECT_EQ(window.windowHandle()->title(), QStringLiteral("Rocket"));
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_TRUE(session.windows().isReplaceable(window));
    EXPECT_EQ(&window.services().preferences(), &session.context().preferences());
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ApplicationSessionTest, TheServicesAreReadyBeforeTheFirstWindow)
{
    // SwingStartup.runInEDT(): the default units, then the materials and the default component
    // materials, then the motors, all before a window opens.
    const QtRocket::Test::DefaultUnitsGuard units;
    {
        SettingsPreferences stored(preferencesFile());
        ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("in"));
        stored.storeDefaultUnits();
        ASSERT_TRUE(stored.sync().has_value());
    }
    UnitGroup::resetDefaultUnits();

    std::unique_ptr<ApplicationContext> context = makeContext();
    EXPECT_EQ(unitGroup(UnitGroupId::LENGTH).getDefaultUnit().getUnit(), "in");
    EXPECT_FALSE(context->motors().getMotorSets().empty());
    EXPECT_TRUE(QApplication::topLevelWidgets().isEmpty());

    const ApplicationSession& session = start(std::move(context));
    EXPECT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(startMaterial<NoseCone>(session), "Polystyrene");
    EXPECT_EQ(startMaterial<TrapezoidFinSet>(session), "Balsa");
}

TEST_F(ApplicationSessionTest, AMissingFileOfTheCommandLineIsNotFoundAndANewDesignOpens)
{
    // SwingStartup.handleCommandLine() opened nothing: BasicFrame.reopen().
    ApplicationSession::Options startOptions = options();
    startOptions.files                       = {directory().resolve("designs") / "rocket.ork"};
    const ApplicationSession& session        = start(startOptions);

    ASSERT_EQ(prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = prompts().prompts().front();
    EXPECT_EQ(message.kind, PromptKind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Error opening file"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("ERROR"), QStringLiteral("File not found: rocket.ork")}));
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(session.windows().isReplaceable(firstWindow(session)));
}

TEST_F(ApplicationSessionTest, TheFilesOfTheCommandLineOpenInWindowsOfTheirOwn)
{
    const std::filesystem::path first        = writeDesign("first.ork", "First");
    const std::filesystem::path second       = writeDesign("second.ork", "Second");
    ApplicationSession::Options startOptions = options();
    startOptions.files                       = {first, second};
    const ApplicationSession& session        = start(startOptions);
    EXPECT_TRUE(prompts().prompts().empty());
    ASSERT_EQ(session.windows().windowCount(), 2U);
    const MainWindow& window = firstWindow(session);
    EXPECT_EQ(window.document().getRocket().getName(), "First");
    EXPECT_EQ(window.document().getFile(), std::optional(first));
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_FALSE(session.windows().isReplaceable(window));
    EXPECT_EQ(&session.fileOperations().findWindowOfFile(second)->document().getRocket(),
              &session.windows().windows().back()->document().getRocket());
}

TEST_F(ApplicationSessionTest, AGuardedSlotThatThrowsShowsTheInternalErrorAndTheApplicationGoesOn)
{
    const ApplicationSession& session = start();
    const QSignalSpy          exits(&session, &ApplicationSession::exitRequested);
    QObject                   sender;
    QObject::connect(&sender, &QObject::objectNameChanged, &sender,
                     guarded(&throwBug, QStringLiteral("Rename")));

    prompts().answerInternalError(UserPrompts::InternalErrorAnswer::CONTINUE);
    sender.setObjectName(QStringLiteral("renamed"));
    ASSERT_EQ(prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& error = prompts().prompts().front();
    EXPECT_EQ(error.kind, PromptKind::INTERNAL_ERROR);
    ASSERT_EQ(error.texts.size(), 3);
    EXPECT_EQ(error.texts.at(0), QStringLiteral("BUG"));
    EXPECT_TRUE(error.texts.at(1).contains(QStringLiteral("the slot broke")));
    EXPECT_EQ(error.texts.at(2), QStringLiteral("Rename"));
    EXPECT_EQ(exits.count(), 0);
    EXPECT_EQ(session.windows().windowCount(), 1U);

    // Quit in the dialog ends the event loop at once, with the internal error's exit code.
    prompts().answerInternalError(UserPrompts::InternalErrorAnswer::QUIT);
    sender.setObjectName(QStringLiteral("again"));
    ASSERT_EQ(exits.count(), 1);
    EXPECT_EQ(exits.at(0).at(0).toInt(), ApplicationSession::kInternalErrorExitCode);
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

/// Reports an error condition, from the thread it runs on.
void reportFromAWorker()
{
    Guard::reportErrorCondition(QStringLiteral("from a worker"), QStringLiteral("Worker"));
}

TEST_F(ApplicationSessionTest, AReportFromAnotherThreadIsShownOnTheGuiThread)
{
    const ApplicationSession& session = start();
    prompts().answerInternalError(UserPrompts::InternalErrorAnswer::CONTINUE);
    std::thread worker(&reportFromAWorker);
    worker.join();
    // Not asked on the worker: the GUI thread's event loop asks.
    EXPECT_TRUE(prompts().prompts().empty());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, PromptKind::INTERNAL_ERROR);
    EXPECT_EQ(prompts().prompts().front().texts,
              (QStringList{QStringLiteral("ERROR_CONDITION"), QStringLiteral("from a worker"),
                           QStringLiteral("Worker")}));
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

TEST_F(ApplicationSessionTest, TheBackstopShowsTheInternalErrorToo)
{
    // On macOS an exception thrown in an event handler cannot unwind through Qt's own frames:
    // the program terminates before notify() can catch it (seen in CI with Qt 6.8.3). Only the
    // guarded connections (Guard) protect there (Application.h).
#ifdef __APPLE__
    GTEST_SKIP() << "macOS: an exception cannot cross Qt's frames to reach notify()";
#endif
    const ApplicationSession& session = start();
    prompts().answerInternalError(UserPrompts::InternalErrorAnswer::CONTINUE);
    BrokenObject object;
    QEvent       event(QEvent::User);
    EXPECT_FALSE(QCoreApplication::sendEvent(&object, &event));
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, PromptKind::INTERNAL_ERROR);
    EXPECT_EQ(prompts().prompts().front().texts.value(2),
              QStringLiteral("the User event of QObject"));
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

TEST_F(ApplicationSessionTest, QuitAfterStartQuitsAsFileQuitDoesOnceTheEventLoopRuns)
{
    ApplicationSession::Options startOptions = options();
    startOptions.quitAfterStart              = true;
    const ApplicationSession& session        = start(startOptions);
    QSignalSpy                exits(&session, &ApplicationSession::exitRequested);
    EXPECT_EQ(session.windows().windowCount(), 1U);

    ASSERT_TRUE(exits.wait());
    EXPECT_EQ(exits.at(0).at(0).toInt(), 0);
    EXPECT_EQ(session.windows().windowCount(), 0U);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ApplicationSessionTest, ClosingTheLastWindowEndsTheApplication)
{
    const ApplicationSession& session = start();
    const QSignalSpy          exits(&session, &ApplicationSession::exitRequested);
    EXPECT_TRUE(session.windows().close(firstWindow(session)));
    ASSERT_EQ(exits.count(), 1);
    EXPECT_EQ(exits.at(0).at(0).toInt(), 0);
}

TEST_F(ApplicationSessionTest, AQuitEventClosesTheWindowsAsFileQuitDoes)
{
    const ApplicationSession& session = start();
    const QSignalSpy          exits(&session, &ApplicationSession::exitRequested);

    // A design not saved is asked about; Cancel keeps it and refuses the quit.
    firstWindow(session).document().getRocket().setName("Mars");
    prompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::CANCEL);
    EXPECT_FALSE(sendQuit());
    EXPECT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(exits.count(), 0);

    prompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::DISCARD);
    EXPECT_TRUE(sendQuit());
    EXPECT_EQ(session.windows().windowCount(), 0U);
    ASSERT_EQ(exits.count(), 1);
    EXPECT_EQ(exits.at(0).at(0).toInt(), 0);
}

/// The system asks the application to quit, and it does.
void quitAsTheSystemAsks()
{
    EXPECT_TRUE(sendQuit());
}

/// An error condition, as a missing resource is one.
void reportAnErrorCondition()
{
    Guard::reportErrorCondition(QStringLiteral("a broken icon"));
}

TEST_F(ApplicationSessionTest, AQuitDuringAMessageOfTheStartEndsTheApplicationOnceItsEventLoopRuns)
{
    // Nobody hears exitRequested() while the constructor runs, and the start would go on: without a
    // window, or with a New design nobody asked for.
    auto                            hooked   = std::make_unique<Gui::Test::HookedUserPrompts>();
    Gui::Test::ScriptedUserPrompts& scripted = hooked->scripted();
    hooked->beforeNextMessage(&quitAsTheSystemAsks);
    ApplicationSession::Options startOptions = options();
    startOptions.files                       = {directory().resolve("missing.ork")};
    const ApplicationSession& session =
        start(makeContext(std::move(hooked), scripted), startOptions);
    QSignalSpy exits(&session, &ApplicationSession::exitRequested);
    EXPECT_EQ(session.windows().windowCount(), 0U);
    ASSERT_EQ(scripted.prompts().size(), 1U);
    EXPECT_EQ(scripted.prompts().front().texts.value(1),
              QStringLiteral("File not found: missing.ork"));

    ASSERT_TRUE(exits.wait());
    EXPECT_EQ(exits.count(), 1);
    EXPECT_EQ(exits.at(0).at(0).toInt(), 0);
}

TEST_F(ApplicationSessionTest, QuitInAnErrorDialogOfTheStartEndsTheApplicationWithItsExitCode)
{
    auto                            hooked   = std::make_unique<Gui::Test::HookedUserPrompts>();
    Gui::Test::ScriptedUserPrompts& scripted = hooked->scripted();
    hooked->beforeNextMessage(&reportAnErrorCondition);
    scripted.answerInternalError(UserPrompts::InternalErrorAnswer::QUIT);
    ApplicationSession::Options startOptions = options();
    startOptions.files                       = {directory().resolve("missing.ork")};
    const ApplicationSession& session =
        start(makeContext(std::move(hooked), scripted), startOptions);
    QSignalSpy exits(&session, &ApplicationSession::exitRequested);
    EXPECT_EQ(scripted.prompts().size(), 2U);

    ASSERT_TRUE(exits.wait());
    EXPECT_EQ(exits.count(), 1);
    EXPECT_EQ(exits.at(0).at(0).toInt(), ApplicationSession::kInternalErrorExitCode);
}

TEST_F(ApplicationSessionTest, AFileTheSystemAsksToOpenTakesThePlaceOfTheNewDesign)
{
    // OSXSetup's open-file handler: BasicFrame.open(file, lastFrameInstance).
    const std::filesystem::path file    = writeDesign("rocket.ork", "Mars");
    const ApplicationSession&   session = start();
    QFileOpenEvent              event(QtStrings::fromPath(file));
    QCoreApplication::sendEvent(&application(), &event);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(prompts().prompts().empty());
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Mars");

    // One that cannot be opened is not found, and the window stays.
    QFileOpenEvent missing(QtStrings::fromPath(directory().resolve("missing.ork")));
    QCoreApplication::sendEvent(&application(), &missing);
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().texts.value(1),
              QStringLiteral("File not found: missing.ork"));
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

TEST_F(ApplicationSessionTest, AFileTheSystemAskedToOpenBeforeTheStartOpensAsTheFirstWindow)
{
    // macOS starts the application to open a design file: its QFileOpenEvent comes before the
    // session, the Application holds it, and the session's open-file handler opens it as the
    // first window, with no New design beside it.
    const std::filesystem::path file = writeDesign("rocket.ork", "Mars");
    QFileOpenEvent              event(QtStrings::fromPath(file));
    QCoreApplication::sendEvent(&application(), &event);
    EXPECT_EQ(application().pendingFiles().size(), 1U);
    const ApplicationSession& session = start(options(Behaviour::KEEP_RUNNING));
    EXPECT_TRUE(application().pendingFiles().empty());
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Mars");
    EXPECT_FALSE(session.windows().isReplaceable(firstWindow(session)));
    EXPECT_TRUE(prompts().prompts().empty());
    EXPECT_EQ(session.recentFiles().files(), QStringList{QtStrings::fromPath(file)});
}

TEST_F(ApplicationSessionTest, SaveInTheQuestionOfAClosingWindowSavesTheDesign)
{
    // The windows' save hook is the file operations' Save (BasicFrame.closeAction()).
    const ApplicationSession& session = start();
    session.context().preferences().setShowSaveRocketInfo(false);
    MainWindow& window = firstWindow(session);
    window.document().getRocket().setName("Mars");
    const std::filesystem::path file = directory().resolve("mars.ork");
    prompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::SAVE);
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = file, .directory = directory().path(), .saveSimulationData = std::nullopt});
    EXPECT_TRUE(session.windows().close(window));
    EXPECT_EQ(session.windows().windowCount(), 0U);
    EXPECT_TRUE(std::filesystem::exists(file));
}

TEST_F(ApplicationSessionTest, WithoutAWindowTheApplicationReopensANewDesign)
{
    // macOS: the application runs on without a window, and opens one when it is reopened.
    ApplicationSession& session = start(options(Behaviour::KEEP_RUNNING));
    const QSignalSpy    exits(&session, &ApplicationSession::exitRequested);
    EXPECT_TRUE(session.windows().close(firstWindow(session)));
    EXPECT_EQ(session.windows().windowCount(), 0U);
    EXPECT_EQ(exits.count(), 0);

    // Qt reports the Dock's reopen as the application becoming active.
    Q_EMIT application().applicationStateChanged(Qt::ApplicationActive);
    EXPECT_EQ(session.windows().windowCount(), 1U);
    session.reopenIfNoWindow();
    EXPECT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(session.windows().isReplaceable(firstWindow(session)));
}

TEST_F(ApplicationSessionTest, AMissingMotorDatabaseIsShownOverTheFirstWindow)
{
    const DataPaths           nowhere(directory().resolve("no data"));
    const ApplicationSession& session = start(makeContext(nowhere));
    EXPECT_EQ(session.windows().windowCount(), 1U);
    ASSERT_EQ(prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = prompts().prompts().front();
    EXPECT_EQ(message.kind, PromptKind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Motor database"));
    // The severity, the line about the motors, then each problem (the motor directory cannot be
    // listed, no database found in it).
    ASSERT_EQ(message.texts.size(), 4);
    EXPECT_EQ(message.texts.at(0), QStringLiteral("WARNING"));
    EXPECT_EQ(message.texts.at(1),
              QStringLiteral("Not every motor of the motor database could be loaded: a design "
                             "that uses a missing motor opens without it."));
    EXPECT_TRUE(message.texts.at(3).startsWith(QtStrings::fromPath(nowhere.motorDirectory()) +
                                               QStringLiteral(": No SQLite motor database")));
}

/// Records in @p windowOpen whether a design window is open (HookedUserPrompts' hook).
struct RecordWhetherAWindowIsOpen
{
    bool* windowOpen;

    void operator()() const
    {
        *windowOpen =
            std::ranges::any_of(QApplication::topLevelWidgets(), [](const QWidget* widget) {
                return qobject_cast<const MainWindow*>(widget) != nullptr;
            });
    }
};

TEST_F(ApplicationSessionTest, TheUsersFilesThatCannotBeLoadedAreShownOnceOverTheFirstWindow)
{
    // MotorDatabaseLoader's and ComponentPresetDatabaseLoader's warnings, in one message once
    // the first window is open.
    const std::filesystem::path brokenMotor =
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "broken.eng", "junk\n");
    const std::filesystem::path brokenPreset =
        directory().write(std::filesystem::path("user") / "Components" / "broken.orc", "<not xml");
    auto                            hooked     = std::make_unique<Gui::Test::HookedUserPrompts>();
    Gui::Test::ScriptedUserPrompts& scripted   = hooked->scripted();
    bool                            windowOpen = false;
    hooked->beforeNextMessage(RecordWhetherAWindowIsOpen{.windowOpen = &windowOpen});
    ApplicationSession& session = start(
        makeContext(std::move(hooked), scripted,
                    DataPaths::forApplication().withUserDataDirectory(directory().resolve("user"))),
        options(Behaviour::KEEP_RUNNING));
    EXPECT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(windowOpen);
    ASSERT_EQ(scripted.prompts().size(), 1U);
    EXPECT_EQ(scripted.prompts().front().kind, PromptKind::DATABASE_PROBLEMS);
    ASSERT_EQ(scripted.databaseProblems().size(), 2U);
    EXPECT_EQ(scripted.databaseProblems().front().database,
              UserPrompts::DatabaseKind::THRUST_CURVES);
    EXPECT_EQ(scripted.databaseProblems().front().file, brokenMotor);
    EXPECT_EQ(scripted.databaseProblems().back().database,
              UserPrompts::DatabaseKind::COMPONENT_PRESETS);
    EXPECT_EQ(scripted.databaseProblems().back().file, brokenPreset);

    // Once: the window of a reopen shows nothing more.
    EXPECT_TRUE(session.windows().close(firstWindow(session)));
    session.reopenIfNoWindow();
    EXPECT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(scripted.prompts().size(), 1U);
}

TEST_F(ApplicationSessionTest, TheBundledMotorDatabasesProblemsComeFirst)
{
    // A bundled database that cannot be read stops the motors' load (MotorDatabaseLoader.
    // loadDatabase(): the user's thrust curves are not read), not the presets': the message of the
    // motor database, then the user's preset file.
    static_cast<void>(directory().write(
        std::filesystem::path("data") / "motors" / "initial_motors.db", "not a database"));
    static_cast<void>(
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "broken.eng", "junk\n"));
    const std::filesystem::path brokenPreset =
        directory().write(std::filesystem::path("user") / "Components" / "broken.orc", "<not xml");
    const DataPaths           broken  = DataPaths(directory().resolve("data"))
                                            .withComponentDirectory(std::nullopt)
                                            .withUserDataDirectory(directory().resolve("user"));
    const ApplicationSession& session = start(makeContext(broken));
    EXPECT_TRUE(session.context().userThrustCurveProblems().empty());
    ASSERT_EQ(prompts().prompts().size(), 2U);
    EXPECT_EQ(prompts().prompts().front().kind, PromptKind::MESSAGE);
    EXPECT_EQ(prompts().prompts().front().title, QStringLiteral("Motor database"));
    EXPECT_EQ(prompts().prompts().back().kind, PromptKind::DATABASE_PROBLEMS);
    ASSERT_EQ(prompts().databaseProblems().size(), 1U);
    EXPECT_EQ(prompts().databaseProblems().front().file, brokenPreset);
}

TEST_F(ApplicationSessionTest, AMissingBundledMotorDatabaseStillReadsTheUsersThrustCurves)
{
    // No bundled database is a problem, not a failure: the user's files are read.
    const std::filesystem::path brokenMotor =
        directory().write(std::filesystem::path("user") / "ThrustCurves" / "broken.eng", "junk\n");
    const DataPaths nowhere = DataPaths(directory().resolve("no data"))
                                  .withComponentDirectory(std::nullopt)
                                  .withUserDataDirectory(directory().resolve("user"));
    start(makeContext(nowhere));
    ASSERT_EQ(prompts().prompts().size(), 2U);
    EXPECT_EQ(prompts().prompts().front().title, QStringLiteral("Motor database"));
    ASSERT_EQ(prompts().databaseProblems().size(), 1U);
    EXPECT_EQ(prompts().databaseProblems().front().file, brokenMotor);
}

TEST_F(ApplicationSessionTest, PutsTheHooksItReplacedBack)
{
    const Gui::Test::RecordingGuardHook before;
    start();
    prompts().answerInternalError(UserPrompts::InternalErrorAnswer::CONTINUE);
    Guard::reportErrorCondition(QStringLiteral("while running"));
    EXPECT_EQ(prompts().prompts().size(), 1U);
    EXPECT_TRUE(before.failures().empty());

    stop();
    Guard::reportErrorCondition(QStringLiteral("after"));
    ASSERT_EQ(before.failures().size(), 1U);
    EXPECT_EQ(before.failures().front().message, QStringLiteral("after"));
    EXPECT_FALSE(application().setQuitHook({}));
    EXPECT_FALSE(application().setOpenFilesHook({}));
}

/// The texts of the items of @p menu, "----" for a separator.
[[nodiscard]] QStringList itemTexts(const QMenu& menu)
{
    QStringList texts;
    for (const QAction* const item : menu.actions())
    {
        texts.append(item->isSeparator() ? QStringLiteral("----") : item->text());
    }
    return texts;
}

/// The item of @p menu whose text is @p text, or null.
[[nodiscard]] QAction* itemOf(const QMenu& menu, const QString& text)
{
    const QList<QAction*> items = menu.actions();
    for (QAction* const item : items)
    {
        if (item->text() == text)
        {
            return item;
        }
    }
    return nullptr;
}

/// Expects the Open recent menu of @p menus to list @p recentFiles, enabled and filled by its
/// RecentFilesMenu.
void expectRecentMenu(const MainMenus& menus, const QStringList& recentFiles)
{
    EXPECT_TRUE(menus.openRecentMenu()->menuAction()->isEnabled());
    EXPECT_NE(
        menus.openRecentMenu()->findChild<RecentFilesMenu*>(QStringLiteral("recentFilesMenu")),
        nullptr);
    EXPECT_EQ(itemTexts(*menus.openRecentMenu()), recentFiles);
}

/// Expects the Open example menu of @p menus to list the 16 examples of the data directory
/// between their two separators, enabled and filled by its ExampleDesignsMenu.
void expectExampleMenu(const MainMenus& menus)
{
    EXPECT_TRUE(menus.openExampleMenu()->menuAction()->isEnabled());
    EXPECT_NE(menus.openExampleMenu()->findChild<ExampleDesignsMenu*>(
                  QStringLiteral("exampleDesignsMenu")),
              nullptr);
    const QStringList examples = itemTexts(*menus.openExampleMenu());
    EXPECT_EQ(examples.size(), 18);
    EXPECT_EQ(examples.count(QStringLiteral("----")), 2);
    EXPECT_EQ(examples.value(0), QStringLiteral("A simple model rocket"));
}

TEST_F(ApplicationSessionTest, EveryWindowHasTheRecentFilesAndTheExamples)
{
    // BasicFrame.addFileCreateAndOpenMenuItems(): MRUDesignFileAction and
    // ExampleDesignFileAction in every window's File menu; the command line's files are recent.
    const QString               first  = QtStrings::fromPath(writeDesign("first.ork", "First"));
    const QString               second = QtStrings::fromPath(writeDesign("second.ork", "Second"));
    ApplicationSession::Options startOptions = options();
    startOptions.files                = {QtStrings::toPath(first), QtStrings::toPath(second)};
    const ApplicationSession& session = start(startOptions);
    ASSERT_EQ(session.windows().windowCount(), 2U);
    EXPECT_EQ(session.recentFiles().files(), (QStringList{second, first}));
    EXPECT_EQ(session.context().preferences().get("MRUFileList0"),
              std::optional(QtStrings::toUtf8(second)));
    expectRecentMenu(firstWindow(session).menus(), {second, first});
    expectExampleMenu(firstWindow(session).menus());
    expectRecentMenu(session.windows().windows().back()->menus(), {second, first});
    expectExampleMenu(session.windows().windows().back()->menus());
}

/// Whether the Tools items of @p window are enabled: Component analysis, Rocket optimization and
/// Custom expressions, in the menu's order.
[[nodiscard]] std::array<bool, 3> toolsItemsEnabled(const MainWindow& window)
{
    const MainMenus& menus = window.menus();
    return {menus.componentAnalysisAction()->isEnabled(), menus.optimizationAction()->isEnabled(),
            menus.customExpressionsAction()->isEnabled()};
}

TEST_F(ApplicationSessionTest, TheToolsMenusRequestFilesKeepItsItemsDisabledUntilTheyServeThem)
{
    // BasicFrame's Tools menu: each item answered by its own request file, which the session
    // makes and owns (the component analysis' holds the application's one dialog), in the first
    // window and in one opened later. Component analysis is served (run 2's G5:
    // main/ComponentAnalysisRequests enables it; this test asserted every item disabled before),
    // and so are Custom expressions (run 3's E3: main/CustomExpressionRequests) and Rocket
    // optimization (run 3's P4: main/OptimizationRequests); each item was false here before.
    constexpr std::array      kServed{true, true, true};
    const ApplicationSession& session = start();
    EXPECT_EQ(toolsItemsEnabled(firstWindow(session)), kServed);
    const MainWindow& second = session.windows().newDesign();
    EXPECT_EQ(toolsItemsEnabled(second), kServed);
    ASSERT_NE(firstWindow(session).menus().toolsMenu(), nullptr);
    EXPECT_TRUE(firstWindow(session).menus().toolsMenu()->menuAction()->isEnabled());
}

/// Whether the File items of Milestone 8 of @p window are enabled: Import > RockSim, Export as >
/// RockSim, Export as > SVG and Print design info, in the menu's order.
[[nodiscard]] std::array<bool, 4> interchangeItemsEnabled(const MainWindow& window)
{
    const MainMenus& menus = window.menus();
    return {menus.importRockSimAction()->isEnabled(), menus.exportRockSimAction()->isEnabled(),
            menus.exportSvgAction()->isEnabled(), menus.printAction()->isEnabled()};
}

TEST_F(ApplicationSessionTest, TheFileMenusInterchangeAndPrintItemsAreAllServed)
{
    // BasicFrame's File > Import, Export as and Print design info: Import > RockSim is served by
    // the file operations, as Open; each of the other three is answered by its own request file,
    // which the session makes and owns, in the first window and in one opened later
    // (main/RockSimExportRequests, SvgExportRequests and PrintRequests; without them the items stay
    // disabled).
    constexpr std::array      kServed{true, true, true, true};
    const ApplicationSession& session = start();
    EXPECT_EQ(interchangeItemsEnabled(firstWindow(session)), kServed);
    const MainWindow& second = session.windows().newDesign();
    EXPECT_EQ(interchangeItemsEnabled(second), kServed);
    // The submenus open, whatever their items.
    const MainMenus& menus = firstWindow(session).menus();
    EXPECT_TRUE(menus.importMenu()->menuAction()->isEnabled());
    EXPECT_TRUE(menus.exportAsMenu()->menuAction()->isEnabled());
}

TEST_F(ApplicationSessionTest, FilesOpenedAndSavedAsGoToTheTopOfTheRecentFiles)
{
    // BasicFrame: MRUDesignFile.addFile() after an open and after a Save as.
    const std::filesystem::path design  = writeDesign("rocket.ork", "Mars");
    const ApplicationSession&   session = start();
    session.context().preferences().setShowSaveRocketInfo(false);
    EXPECT_TRUE(session.recentFiles().files().isEmpty());

    MainWindow* const window = session.fileOperations().open(design, nullptr);
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(session.recentFiles().files(), QStringList{QtStrings::fromPath(design)});

    const std::filesystem::path saved = directory().resolve("saved.ork");
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = saved, .directory = directory().path(), .saveSimulationData = std::nullopt});
    EXPECT_TRUE(session.fileOperations().saveAs(*window));
    EXPECT_EQ(session.recentFiles().files(),
              (QStringList{QtStrings::fromPath(saved), QtStrings::fromPath(design)}));
    // Save does not add (BasicFrame.saveAction()).
    session.recentFiles().removeFile(QtStrings::fromPath(saved));
    EXPECT_TRUE(session.fileOperations().save(*window));
    EXPECT_EQ(session.recentFiles().files(), QStringList{QtStrings::fromPath(design)});
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_F(ApplicationSessionTest, ARockSimExportIsNoRecentFile)
{
    // BasicFrame.exportRockSimAction() adds nothing to MRUDesignFile, and the design keeps its
    // file ("Do not update the save state of the document.").
    const std::filesystem::path design  = writeDesign("rocket.ork", "Mars");
    const ApplicationSession&   session = start();
    const MainWindow* const     window  = session.fileOperations().open(design, nullptr);
    ASSERT_NE(window, nullptr);
    const std::filesystem::path exported = directory().resolve("exported.rkt");
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = exported, .directory = directory().path(), .saveSimulationData = std::nullopt});
    prompts().answerRockSimExport(true, true);
    window->menus().exportRockSimAction()->trigger();
    QCoreApplication::processEvents();
    EXPECT_TRUE(std::filesystem::exists(exported));
    EXPECT_EQ(session.recentFiles().files(), QStringList{QtStrings::fromPath(design)});
    EXPECT_EQ(window->document().getFile(), std::optional(design));
    // "Do not show this dialog again", stored in the application's preferences.
    EXPECT_FALSE(session.context().preferences().getShowRocksimFormatWarning());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_F(ApplicationSessionTest, OpenRecentOpensAFileAndPutsItOnTop)
{
    const QString first  = QtStrings::fromPath(writeDesign("first.ork", "First"));
    const QString second = QtStrings::fromPath(writeDesign("second.ork", "Second"));
    storeStartPreferences(false, {first, second});
    const ApplicationSession& session = start();
    EXPECT_EQ(session.recentFiles().files(), (QStringList{first, second}));
    const QMenu* const menu = firstWindow(session).menus().openRecentMenu();
    QAction* const     item = itemOf(*menu, second);
    ASSERT_NE(item, nullptr);
    // The New design of the start takes its place.
    item->trigger();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Second");
    EXPECT_EQ(session.recentFiles().files(), (QStringList{second, first}));
    EXPECT_EQ(itemTexts(*firstWindow(session).menus().openRecentMenu()),
              (QStringList{second, first}));
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ApplicationSessionTest, AtTheStartTheLastDesignOpensWhenThePreferenceAsks)
{
    // BasicFrame.reopen() with AutoOpenLastDesign: MRU[0], which goes to the top again.
    const QString last  = QtStrings::fromPath(writeDesign("last.ork", "Last"));
    const QString older = QtStrings::fromPath(writeDesign("older.ork", "Older"));
    storeStartPreferences(true, {last, older});
    const ApplicationSession& session = start();
    EXPECT_TRUE(prompts().prompts().empty());
    ASSERT_EQ(session.windows().windowCount(), 1U);
    const MainWindow& window = firstWindow(session);
    EXPECT_EQ(window.document().getRocket().getName(), "Last");
    EXPECT_EQ(window.document().getFile(), std::optional(QtStrings::toPath(last)));
    EXPECT_FALSE(session.windows().isReplaceable(window));
    EXPECT_EQ(session.recentFiles().files(), (QStringList{last, older}));
}

TEST_F(ApplicationSessionTest, ALastDesignThatCannotBeOpenedIsForgottenAndANewDesignOpens)
{
    // BasicFrame.reopen(): open() failed: removeFile(lastFile), newAction().
    const QString missing = QtStrings::fromPath(directory().resolve("missing.ork"));
    const QString older   = QtStrings::fromPath(writeDesign("older.ork", "Older"));
    storeStartPreferences(true, {missing, older});
    const ApplicationSession& session = start();
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(
        prompts().prompts().front().texts,
        (QStringList{QStringLiteral("ERROR"), QStringLiteral("File not found: missing.ork")}));
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(session.windows().isReplaceable(firstWindow(session)));
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Rocket");
    EXPECT_EQ(session.recentFiles().files(), QStringList{older});
    EXPECT_EQ(session.context().preferences().get("MRUFileList0"),
              std::optional(QtStrings::toUtf8(older)));
    EXPECT_EQ(session.context().preferences().get("MRUFileList1"), std::nullopt);
}

TEST_F(ApplicationSessionTest, WithoutThePreferenceOrARecentFileTheStartOpensANewDesign)
{
    // BasicFrame.reopen(): newAction() unless the preference asks and MRU[0] exists.
    const QString last = QtStrings::fromPath(writeDesign("last.ork", "Last"));
    storeStartPreferences(false, {last});
    {
        const ApplicationSession& session = start();
        ASSERT_EQ(session.windows().windowCount(), 1U);
        EXPECT_TRUE(session.windows().isReplaceable(firstWindow(session)));
        EXPECT_EQ(session.recentFiles().files(), QStringList{last});
        stop();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    storeStartPreferences(true, {});
    const ApplicationSession& session = start();
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(session.windows().isReplaceable(firstWindow(session)));
    EXPECT_TRUE(session.recentFiles().files().isEmpty());
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ApplicationSessionTest, TheMenusOfNoWindowOpenRecentFilesAndExamples)
{
    // macOS without a window: DummyFrameMenuOSX's Open recent and Open example.
    const QString design = QtStrings::fromPath(writeDesign("rocket.ork", "Mars"));
    storeStartPreferences(false, {design});
    const ApplicationSession& session = start(options(Behaviour::KEEP_RUNNING));
    EXPECT_TRUE(session.windows().close(firstWindow(session)));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const MainMenus* const menus = session.windows().noWindowMenus();
    ASSERT_NE(menus, nullptr);
    EXPECT_EQ(itemTexts(*menus->openRecentMenu()), QStringList{design});

    QAction* const recent = itemOf(*menus->openRecentMenu(), design);
    ASSERT_NE(recent, nullptr);
    recent->trigger();
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Mars");

    QAction* const example = itemOf(*menus->openExampleMenu(), QStringLiteral("Tube fin rocket"));
    ASSERT_NE(example, nullptr);
    example->trigger();
    ASSERT_EQ(session.windows().windowCount(), 2U);
    EXPECT_EQ(session.windows().windows().back()->document().getFile(), std::nullopt);
    EXPECT_EQ(session.recentFiles().files(), QStringList{design});
    EXPECT_TRUE(prompts().prompts().empty());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_F(ApplicationSessionTest, AReopenWhileTheStartReopensIsRefused)
{
    // BasicFrame.reopenInProgress: on macOS the application becomes active while the message of
    // the last design that cannot be opened is shown, without a window: that reopen does
    // nothing, and the start opens one New design.
    const QString missing = QtStrings::fromPath(directory().resolve("missing.ork"));
    storeStartPreferences(true, {missing});
    auto                            hooked   = std::make_unique<Gui::Test::HookedUserPrompts>();
    Gui::Test::ScriptedUserPrompts& scripted = hooked->scripted();
    hooked->beforeNextMessage(
        [] { Q_EMIT application().applicationStateChanged(Qt::ApplicationActive); });
    const ApplicationSession& session =
        start(makeContext(std::move(hooked), scripted), options(Behaviour::KEEP_RUNNING));
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(session.windows().isReplaceable(firstWindow(session)));
    ASSERT_EQ(scripted.prompts().size(), 1U);
    EXPECT_EQ(scripted.prompts().front().texts.value(1),
              QStringLiteral("File not found: missing.ork"));
    EXPECT_TRUE(session.recentFiles().files().isEmpty());
}

/// A design file with a component the loader does not know: its open shows one warning.
constexpr std::string_view kWarnedDesign = R"(<?xml version='1.0' encoding='utf-8'?>
<openrocket version="1.9" creator="QtRocket test">
  <rocket>
    <name>Warned</name>
    <subcomponents>
      <stage>
        <name>Sustainer</name>
        <subcomponents>
          <unknowncomponent/>
        </subcomponents>
      </stage>
    </subcomponents>
  </rocket>
</openrocket>
)";

/// The application becoming active (Qt's report of the macOS Dock's reopen too).
void becomeActive()
{
    Application* const application = Application::current();
    QTROCKET_ASSERT(application != nullptr);
    Q_EMIT application->applicationStateChanged(Qt::ApplicationActive);
}

TEST_F(ApplicationSessionTest, ADesignOfTheCommandLineOpensAloneWhenTheApplicationBecomesActive)
{
    // macOS: the application becomes active while the warnings of a design of the command line
    // are shown, before its window opens. That is no reopen (OpenRocket reopens only for the
    // Dock's reopen): the design's window is the only one.
    const std::filesystem::path     file     = directory().write("warned.ork", kWarnedDesign);
    auto                            hooked   = std::make_unique<Gui::Test::HookedUserPrompts>();
    Gui::Test::ScriptedUserPrompts& scripted = hooked->scripted();
    hooked->beforeNextMessage(becomeActive);
    ApplicationSession::Options startOptions = options(Behaviour::KEEP_RUNNING);
    startOptions.files                       = {file};
    const ApplicationSession& session =
        start(makeContext(std::move(hooked), scripted), startOptions);
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Warned");
    EXPECT_FALSE(session.windows().isReplaceable(firstWindow(session)));
    ASSERT_EQ(scripted.prompts().size(), 1U);
    EXPECT_EQ(scripted.prompts().front().kind, PromptKind::WARNINGS);

    // Once the files are open, the application becoming active without a window reopens again.
    EXPECT_TRUE(session.windows().close(firstWindow(session)));
    Q_EMIT application().applicationStateChanged(Qt::ApplicationActive);
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

/// The splash of a start (gui/main.cpp), painted, as its services are made.
[[nodiscard]] std::unique_ptr<StartupSplash> openSplash(Gui::Test::ManualStartupClock& clock)
{
    clock.run();
    auto splash =
        std::make_unique<StartupSplash>(*Application::current(), StartupSplash::kLeastTime, clock);
    splash->open();
    return splash;
}

TEST_F(ApplicationSessionTest, TheFirstWindowTakesThePlaceOfTheSplash)
{
    // The program is never without a window: the desktop would give the focus to another one.
    Gui::Test::ManualStartupClock        clock;
    const std::unique_ptr<StartupSplash> splash = openSplash(clock);
    EXPECT_EQ(splash->wait(), std::nullopt);
    const ApplicationSession& session = start();
    EXPECT_NE(splash->window(), nullptr);
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_TRUE(firstWindow(session).isVisible());
    EXPECT_TRUE(QTest::qWaitFor([&] { return splash->window() == nullptr; }));
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

TEST_F(ApplicationSessionTest, ClosingTheSplashBesideTheFirstWindowQuits)
{
    Gui::Test::ManualStartupClock        clock;
    const std::unique_ptr<StartupSplash> splash = openSplash(clock);
    EXPECT_EQ(splash->wait(), std::nullopt);
    const ApplicationSession& session = start();
    const QSignalSpy          exits(&session, &ApplicationSession::exitRequested);
    ASSERT_NE(splash->window(), nullptr);
    EXPECT_TRUE(splash->window()->close());
    ASSERT_TRUE(QTest::qWaitFor([&] { return exits.count() == 1; }));
    EXPECT_EQ(exits.at(0).at(0).toInt(), 0);
    EXPECT_EQ(session.windows().windowCount(), 0U);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ApplicationSessionTest, TheQuitKeyOnTheSplashBesideTheFirstWindowAsksAboutAnUnsavedDesign)
{
    // As File > Quit: Cancel keeps the design, and the splash goes as it would have.
    Gui::Test::ManualStartupClock        clock;
    const std::unique_ptr<StartupSplash> splash = openSplash(clock);
    EXPECT_EQ(splash->wait(), std::nullopt);
    const ApplicationSession& session = start();
    const QSignalSpy          exits(&session, &ApplicationSession::exitRequested);
    firstWindow(session).document().getRocket().setName("Mars");
    prompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::CANCEL);
    ASSERT_NE(splash->window(), nullptr);
    QTest::keyClick(splash->window(), Qt::Key_Q, Qt::ControlModifier);
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return splash->window() == nullptr && !prompts().prompts().empty(); }));
    EXPECT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(exits.count(), 0);
    EXPECT_EQ(session.windows().windowCount(), 1U);
}

TEST_F(ApplicationSessionTest, AFileTheSystemAsksForBesideTheSplashOpensAsTheFirstWindow)
{
    // macOS: the QFileOpenEvent of the design that starts the application comes in the first turns
    // of the event loop, the splash's.
    const std::filesystem::path          file = writeDesign("rocket.ork", "Mars");
    Gui::Test::ManualStartupClock        clock;
    const std::unique_ptr<StartupSplash> splash = openSplash(clock);
    const QObject                        context;
    clock.callAfter(StartupSplash::kLeastTime / 2, context, [&] {
        QFileOpenEvent event(QtStrings::fromPath(file));
        QCoreApplication::sendEvent(&application(), &event);
    });
    EXPECT_EQ(splash->wait(), std::nullopt);
    const ApplicationSession& session = start(options(Behaviour::KEEP_RUNNING));
    ASSERT_EQ(session.windows().windowCount(), 1U);
    EXPECT_EQ(firstWindow(session).document().getRocket().getName(), "Mars");
    EXPECT_TRUE(prompts().prompts().empty());
}

/// Keeps the parents of the internal errors shown.
class ErrorParentPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    ErrorParentPrompts(UserPrompts& delegate, std::vector<QWidget*>& parents) noexcept
      : ForwardingUserPrompts(delegate), m_parents(&parents)
    {
    }

    [[nodiscard]] InternalErrorAnswer showInternalError(QWidget*              parent,
                                                        const Guard::Failure& failure) override
    {
        m_parents->push_back(parent);
        return ForwardingUserPrompts::showInternalError(parent, failure);
    }

private:
    std::vector<QWidget*>* m_parents;
};

TEST_F(ApplicationSessionTest, AnInternalErrorIsNoChildOfTheSplash)
{
    // The splash goes when the dialog is painted: the dialog would go with it.
    Gui::Test::ScriptedUserPrompts scripted;
    std::vector<QWidget*>          parents;
    const ApplicationSession&      session =
        start(makeContext(std::make_unique<ErrorParentPrompts>(scripted, parents), scripted));
    MainWindow&                          window = firstWindow(session);
    Gui::Test::ManualStartupClock        clock;
    const std::unique_ptr<StartupSplash> splash = openSplash(clock);
    splash->window()->activateWindow();
    ASSERT_TRUE(QTest::qWaitFor([&] { return QApplication::activeWindow() == splash->window(); }));
    scripted.answerInternalError(UserPrompts::InternalErrorAnswer::CONTINUE);
    Guard::reportErrorCondition(QStringLiteral("while the splash is there"));
    window.activateWindow();
    ASSERT_TRUE(QTest::qWaitFor([&] { return QApplication::activeWindow() == &window; }));
    scripted.answerInternalError(UserPrompts::InternalErrorAnswer::CONTINUE);
    Guard::reportErrorCondition(QStringLiteral("later"));
    EXPECT_EQ(parents, (std::vector<QWidget*>{nullptr, &window}));
    stop();
}

TEST_F(ApplicationSessionTest, TellsWhenTheFirstWindowIsShownBeforeTheMessagesOfTheStart)
{
    // gui/main.cpp takes the time of the start there (StartupTimes).
    static_cast<void>(directory().write("user/ThrustCurves/broken.eng", "junk\n"));
    auto                            hooked   = std::make_unique<Gui::Test::HookedUserPrompts>();
    Gui::Test::ScriptedUserPrompts& scripted = hooked->scripted();
    std::vector<std::string>        order;
    hooked->beforeNextMessage([&] { order.emplace_back("message"); });
    ApplicationSession::Options startOptions = options();
    startOptions.firstWindowShown            = [&] {
        const QWidgetList windows = QApplication::topLevelWidgets();
        const bool        isShown = std::ranges::any_of(windows, [](const QWidget* widget) {
            return widget->isVisible() && qobject_cast<const MainWindow*>(widget) != nullptr;
        });
        order.emplace_back(isShown ? "window" : "no window");
    };
    start(
        makeContext(std::move(hooked), scripted,
                    DataPaths::forApplication().withUserDataDirectory(directory().resolve("user"))),
        startOptions);
    EXPECT_EQ(order, (std::vector<std::string>{"window", "message"}));
    EXPECT_EQ(scripted.prompts().size(), 1U);
}

TEST_F(ApplicationSessionTest, TellsWhenTheFirstWindowIsShownBeforeTheOtherFilesAreOpened)
{
    ApplicationSession::Options startOptions = options();
    startOptions.files = {writeDesign("first.ork", "Mars"), writeDesign("second.ork", "Venus")};
    std::vector<std::ptrdiff_t> windowsShown;
    startOptions.firstWindowShown = [&] {
        const QWidgetList windows = QApplication::topLevelWidgets();
        windowsShown.push_back(std::ranges::count_if(windows, [](const QWidget* widget) {
            return widget->isVisible() && qobject_cast<const MainWindow*>(widget) != nullptr;
        }));
    };
    const ApplicationSession& session = start(startOptions);
    EXPECT_EQ(session.windows().windowCount(), 2U);
    EXPECT_EQ(windowsShown, std::vector<std::ptrdiff_t>{1});
}

}  // namespace

}  // namespace QtRocket::Gui
