// QtRocket: the graphical application (OpenRocket's OpenRocket.main() and SwingStartup.main()).
// It reads the command line (--help, --version, design files to open), shows the splash
// (StartupSplash) and behind it makes the services (ApplicationContext: the user's preferences,
// the materials, the motor database and the component presets, the bundled ones and the user's),
// lets the splash stay for its three seconds unless the user ends them, and starts the
// application (ApplicationSession: the error hook, the windows, the first window, which takes the
// splash's place), then runs the event loop until the last window is closed or the user quits. A
// failure of the start is shown in the internal error dialog (StartupGuard). How long its parts
// took (StartupTimes) goes to the ApplicationContext, for the bug report.
//
// --help and --version are answered before the QApplication is made, so that they work without
// a display too (the QApplication's platform would end the program first); a command line that
// holds Qt's own options (-platform, -style, ...) is read once more after the QApplication, which
// takes those out. Before the QApplication too, the UI scale of the user's preferences (the UI
// page's "UI Scale", UiPreferences::uiScale()) becomes QT_SCALE_FACTOR, which Qt reads once, when
// the QApplication makes the screens: multiplied by the factor the environment asks for already,
// and left alone at the scale 1. Right after the QApplication the variable is put back as the
// environment had it (ScaleFactorEnvironment::restore()), so that no program QtRocket starts (a
// decal editor, xdg-open and what it opens) inherits the scale. Before the QApplication too, the
// default format of OpenGL's surfaces and contexts becomes OpenGL 3.2 with the core profile
// (DefaultSurfaceFormat::apply(), the 3D view's, Milestone 6), which macOS needs then; it makes no
// context (whether 3D can be shown is decided when a window asks, util/View3DBackend). On Windows
// the program has no console (WIN32_EXECUTABLE): what --help and --version print shows only where
// the output goes to a file or a pipe (QtRocket.exe --version | more).
//
// Four environment variables are test hooks of the program (the gui.start tests of
// tests/gui/CMakeLists.txt and the proofs of the packages, packaging/ProvePackage.cmake); nothing
// else sets them:
// - QTROCKET_TEST_SETTINGS_DIRECTORY: the directory the preferences file goes into
//   (<directory>/QtRocket/QtRocket.ini) instead of the user's, so that a test of the program
//   leaves the user's preferences alone (the UI scale is read from there too);
// - QTROCKET_TEST_USER_DATA_DIRECTORY: the user's data directory (DataPaths::userDataDirectory(),
//   where the start makes the default directories of the user's thrust curves and component
//   presets and reads them) instead of the platform's, so that a test of the program makes no
//   directory in the user's home;
// - QTROCKET_TEST_QUIT_AFTER_START (any value but empty): the application quits as File > Quit
//   does as soon as its event loop runs, and starts without the splash;
// - QTROCKET_TEST_SPLASH: the splash all the same, also on the platforms without a screen
//   (offscreen, minimal): for so many milliseconds when it is a number, for the user's three
//   seconds with any other value but empty (StartupSplash::timeOf()).

#include <chrono>
#include <cstdio>
#include <exception>
#include <memory>
#include <optional>
#include <print>
#include <utility>

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QObject>
#include <QSettings>
#include <QString>
#include <Qt>
#include <QtEnvironmentVariables>

#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/app/ScaleFactorEnvironment.h"
#include "QtRocket/gui/app/StartupClock.h"
#include "QtRocket/gui/app/StartupGuard.h"
#include "QtRocket/gui/app/StartupSplash.h"
#include "QtRocket/gui/app/StartupWorkTimer.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/DefaultSurfaceFormat.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/StartupTimes.h"

namespace
{

using QtRocket::Gui::ApplicationSession;

/// What the command line asks for.
struct CommandLine
{
    /// The exit code when the program is done after the command line (--help, --version, an
    /// error), or -1 to start the application.
    int                         exitCode = -1;
    ApplicationSession::Options options;
};

/// Reads the command line of the QCoreApplication. With @p reportErrors false, a command line
/// that cannot be read starts the application (exitCode -1) without a message.
CommandLine readCommandLine(bool reportErrors)
{
    // parse() rather than process(): process() answers --help and --version itself, in a message
    // box on Windows when the program has no console, and leaves through exit().
    QCommandLineParser       parser;
    const QCommandLineOption helpOption    = parser.addHelpOption();
    const QCommandLineOption versionOption = parser.addVersionOption();
    // QtRocket's own text.
    parser.addPositionalArgument(QStringLiteral("file"),
                                 QCoreApplication::translate("main", "Design files to open."),
                                 QStringLiteral("[file...]"));
    CommandLine commandLine;
    if (!parser.parse(QCoreApplication::arguments()))
    {
        if (reportErrors)
        {
            std::println(stderr, "QtRocket: {}",
                         QtRocket::Gui::QtStrings::toUtf8(parser.errorText()));
            commandLine.exitCode = 1;
        }
        return commandLine;
    }
    if (parser.isSet(versionOption))
    {
        std::println("{}",
                     QtRocket::Gui::QtStrings::toUtf8(QtRocket::Gui::BuildInfo::versionText()));
        commandLine.exitCode = 0;
        return commandLine;
    }
    // --help-all (which addHelpOption() adds too) prints the same help: QCommandLineParser has
    // no public text of Qt's own options, which QApplication has read already.
    if (parser.isSet(helpOption) || parser.isSet(QStringLiteral("help-all")))
    {
        std::print("{}", QtRocket::Gui::QtStrings::toUtf8(parser.helpText()));
        commandLine.exitCode = 0;
        return commandLine;
    }
    for (const QString& file : parser.positionalArguments())
    {
        commandLine.options.files.push_back(QtRocket::Gui::QtStrings::toPath(file));
    }
    commandLine.options.quitAfterStart =
        !qEnvironmentVariableIsEmpty("QTROCKET_TEST_QUIT_AFTER_START");
    return commandLine;
}

/// The test hook QTROCKET_TEST_SETTINGS_DIRECTORY: the user's preferences file in that directory.
void useTestSettingsDirectory()
{
    if (const QString directory = qEnvironmentVariable("QTROCKET_TEST_SETTINGS_DIRECTORY");
        !directory.isEmpty())
    {
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory);
    }
}

/// What the program learns before the QApplication exists.
struct BeforeTheApplication
{
    /// The exit code of --help, --version or an option QtRocket does not know; empty to start the
    /// application.
    std::optional<int> exitCode;
    /// The UI scale of the user's preferences (UiPreferences::uiScale()), for QT_SCALE_FACTOR
    /// (ScaleFactorEnvironment).
    double uiScale = 1.0;
};

/// Answers --help, --version or an option QtRocket does not know when the command line asks for
/// one of them without Qt's own options, before the QApplication exists (with a QCoreApplication
/// of its own, which loads no platform); otherwise reads the UI scale of the user's preferences
/// (OpenRocket's flatlaf.uiScale, set with its theme), whose file is only read.
BeforeTheApplication answerBeforeTheApplication(int& argc, char** argv)
{
    const QCoreApplication commandLineApplication(argc, argv);
    QCoreApplication::setApplicationName(QtRocket::Gui::BuildInfo::applicationName());
    QCoreApplication::setApplicationVersion(QtRocket::Gui::BuildInfo::applicationVersion());
    const CommandLine    commandLine = readCommandLine(false);
    BeforeTheApplication before;
    if (commandLine.exitCode >= 0)
    {
        before.exitCode = commandLine.exitCode;
        return before;
    }
    useTestSettingsDirectory();
    before.uiScale =
        QtRocket::Gui::UiPreferences::uiScale(*QtRocket::Gui::SettingsPreferences::openDefault());
    return before;
}

/// Makes the services, behind the splash.
std::unique_ptr<QtRocket::Gui::ApplicationContext> makeContext()
{
    useTestSettingsDirectory();
    QtRocket::Gui::DataPaths dataPaths = QtRocket::Gui::DataPaths::forApplication();
    if (const QString directory = qEnvironmentVariable("QTROCKET_TEST_USER_DATA_DIRECTORY");
        !directory.isEmpty())
    {
        dataPaths = dataPaths.withUserDataDirectory(QtRocket::Gui::QtStrings::toPath(directory));
    }
    return std::make_unique<QtRocket::Gui::ApplicationContext>(
        QtRocket::Gui::SettingsPreferences::openDefault(), std::move(dataPaths),
        std::make_unique<QtRocket::Gui::WidgetUserPrompts>());
}

/// Shows the splash, makes the services, starts the application and runs its event loop. @p times
/// holds what the start took until now.
int startApplication(QtRocket::Gui::Application& application, ApplicationSession::Options options,
                     const QtRocket::Gui::StartupClock& clock, QtRocket::Gui::StartupSplash& splash,
                     QtRocket::Gui::StartupTimes times)
{
    splash.open();
    // Each timer goes when its part is over: it sees every event of the program.
    auto work = std::make_unique<QtRocket::Gui::StartupWorkTimer>(clock);
    std::unique_ptr<QtRocket::Gui::ApplicationContext> services = makeContext();
    QtRocket::Gui::ApplicationContext&                 context  = *services;
    times.data                                                  = work->elapsed();
    work.reset();
    context.setStartupTimes(times);
    if (const std::optional<int> exitCode = splash.wait(); exitCode.has_value())
    {
        return *exitCode;
    }
    work                     = std::make_unique<QtRocket::Gui::StartupWorkTimer>(clock);
    options.firstWindowShown = [&] {
        times.firstWindow = work->elapsed();
        work.reset();
        context.setStartupTimes(times);
    };
    const ApplicationSession session(application, std::move(services), options);
    // Queued: the slot that asked to exit returns first, and an exit asked before the event
    // loop runs ends it as soon as it does.
    QObject::connect(&session, &ApplicationSession::exitRequested, &application,
                     &QCoreApplication::exit, Qt::QueuedConnection);
    return QApplication::exec();
}

/// The program, @p beginning being when it began.
int run(int argc, char** argv, std::chrono::steady_clock::time_point beginning)
{
    const BeforeTheApplication before = answerBeforeTheApplication(argc, argv);
    if (before.exitCode.has_value())
    {
        return *before.exitCode;
    }
    // QT_SCALE_FACTOR for the UI scale while the QApplication makes its screens, then the
    // environment's own value again: Qt has read the factor, and the programs QtRocket starts
    // inherit the environment QtRocket was started with.
    QtRocket::Gui::ScaleFactorEnvironment scaleFactor(before.uiScale);
    // The default format of the OpenGL surfaces and contexts, before the QApplication (process-wide
    // state, util/DefaultSurfaceFormat).
    QtRocket::Gui::DefaultSurfaceFormat::apply();
    QtRocket::Gui::Application application(argc, argv);
    scaleFactor.restore();
    QtRocket::Gui::StartupClock clock;
    QtRocket::Gui::StartupTimes times;
    times.application =
        std::chrono::duration_cast<std::chrono::milliseconds>(clock.now() - beginning);
    const CommandLine commandLine = readCommandLine(true);
    if (commandLine.exitCode >= 0)
    {
        return commandLine.exitCode;
    }
    QtRocket::Gui::StartupSplash splash(
        application,
        QtRocket::Gui::StartupSplash::timeOf(QGuiApplication::platformName(),
                                             commandLine.options.quitAfterStart,
                                             qEnvironmentVariable("QTROCKET_TEST_SPLASH")),
        clock);
    // The internal error dialog of a start that fails before the session's own hook exists; it
    // takes the splash's place, as the first window does.
    QtRocket::Gui::WidgetUserPrompts startupPrompts;
    return QtRocket::Gui::StartupGuard::run(
        startupPrompts,
        [&] { return startApplication(application, commandLine.options, clock, splash, times); },
        [&] { splash.quit(ApplicationSession::kInternalErrorExitCode); });
}

}  // namespace

int main(int argc, char** argv)
{
    try
    {
        return run(argc, argv, std::chrono::steady_clock::now());
    }
    // What escapes before the QApplication exists or StartupGuard runs (a std::bad_alloc); the
    // start's failures go to StartupGuard's dialog, and in the event loop the error hook and
    // Application::notify() catch everything. Not std::print: it can throw, and nothing may
    // escape main.
    catch (const std::exception& error)
    {
        static_cast<void>(std::fputs("QtRocket: internal error: ", stderr));
        static_cast<void>(std::fputs(error.what(), stderr));
        static_cast<void>(std::fputs("\n", stderr));
        return 1;
    }
    catch (...)
    {
        static_cast<void>(std::fputs("QtRocket: internal error\n", stderr));
        return 1;
    }
}
