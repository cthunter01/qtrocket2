// main() of QtRocket_gui_tests: GoogleTest with one QApplication for the whole process, set up so
// that no test can reach the user's desktop or depend on it. The QApplication is the
// application's own (QtRocket::Gui::Application), so that the tests run under its backstop for
// exceptions (notify()) and its event handling.
// - The platform is offscreen unless QT_QPA_PLATFORM names another: no window ever appears. ctest
//   sets the variable for the tests, but not for gtest_discover_tests' listing run
//   (--gtest_list_tests), which builds the QApplication too and has no display in CI.
// - No test reaches the desktop's display or its GPU (Milestone 6): DISPLAY and WAYLAND_DISPLAY
//   are unset, so that the offscreen platform has no X11 connection and so no OpenGL, as in CI,
//   whose containers and runners have no display. Only the gl suites (the suites named *OpenGl*,
//   which the ctest gui.opengl runs alone in a process of their own, with QTROCKET_TEST_OPENGL set)
//   make an OpenGL context: on Linux under xvfb-run, whose DISPLAY stays, while the variables of a
//   desktop session go (WAYLAND_DISPLAY, XDG_CURRENT_DESKTOP, DESKTOP_SESSION, KDE_FULL_SESSION,
//   GNOME_DESKTOP_SESSION_ID, XDG_SESSION_TYPE, DBUS_SESSION_BUS_ADDRESS), so that on the xcb
//   platform Qt loads no desktop's platform theme (its palette, fonts and keys) and no session bus,
//   as in CI's container; and Mesa keeps no shader cache on disk (MESA_SHADER_CACHE_DISABLE: its
//   cache would go into the user's ~/.cache, and a run would depend on what an earlier one left
//   there). QTROCKET_TEST_SOFTWARE_OPENGL (the gl suites on macOS) asks Qt for its
//   software OpenGL (Qt::AA_UseSoftwareOpenGL): on macOS the cocoa platform then asks for Apple's
//   software renderer (kCGLRendererGenericFloatID), on Windows Qt loads opengl32sw.dll as
//   QT_OPENGL=software does (the ctest sets that there), and Qt's documentation gives it no other
//   effect.
// - The default format of OpenGL's surfaces and contexts is QtRocket's
//   (util/DefaultSurfaceFormat: OpenGL 3.2, core profile), set before the QApplication as
//   gui/main.cpp sets it; no test changes it.
// - The variables that scale the screen or the fonts, pick a platform theme or a style are unset,
//   and the default locale is en_US (a German one would read "12,5" in a spin box). So the tests
//   see Qt's default key bindings only (offscreen: the Windows scheme), never those of the GNOME
//   or KDE themes, which differ (GNOME's standard Delete keys hold Ctrl+D).
// - Qt paints on the GUI thread only (QT_NO_GUI_THREADPOOL): Qt's raster engine shares a large
//   fill out to the threads of its own pool, whose locking ThreadSanitizer cannot see in an
//   uninstrumented Qt, so every painting test would report races under the tsan preset.
// - The offscreen platform has fonts on every system: on Windows it reads them from
//   QT_QPA_FONTDIR only, which is the system's font directory unless set. The font database is
//   read, and the application's font looked up, before the first test, so that the platform's
//   one-time messages about fonts are printed then instead of failing whichever test measures a
//   text first (on macOS the offscreen platform's font family "Sans Serif" does not exist, which
//   Qt warns of once).
// - QStandardPaths' test mode, and every QSettings made without a file name is an INI file in a
//   temporary directory of this process (the code under test takes its own INI file anyway). In
//   that mode the application's data (DataPaths::forApplication()) has no user's data directory
//   and no bundled component presets: no test reads the user's files or makes directories in the
//   user's home.
// - A Qt warning, critical or fatal message during a test fails it (ExpectedQtMessage).
// - So does a report of the error hook (Guard: a guarded slot or the notify() backstop caught an
//   exception, or the code reported an error condition) that the test does not expect: the
//   hook of the process fails the test, unless the test records the reports itself
//   (RecordingGuardHook) or starts the application (ApplicationSession, whose hook asks the
//   test's UserPrompts).
// - So does a question of rocketplot's own dialogs (rocketplot::setDialogs(): Export...,
//   Color...), which QtRocket's plots replace with questions through UserPrompts
//   (plot/PlotExport.h): a test that reached one would otherwise wait in a modal dialog for a
//   user who isn't there.
// - So does a link opened through QDesktopServices::openUrl() with the scheme http, https, file,
//   mailto, ftp or help or without a scheme (UrlHandlerBackstop, O-M5-3): it starts no browser or
//   program. The code under test opens links and starts programs through util/ExternalLauncher,
//   whose double in the test services (RecordingExternalLauncher) records them.

#include <cstdio>
#include <optional>
#include <print>
#include <string>

#include <QColor>
#include <QCoreApplication>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <Qt>
#include <QtEnvironmentVariables>

#include <gtest/gtest.h>
#include <rocketplot/Dialogs.h>

#include "ExpectedQtMessage.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/util/DefaultSurfaceFormat.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "UrlHandlerBackstop.h"

namespace
{

/// Before the QApplication: the display and the desktop session the platform plugin connects to
/// (see the top of the file).
void prepareDisplay()
{
    if (!qEnvironmentVariableIsSet("QTROCKET_TEST_OPENGL"))
    {
        qunsetenv("DISPLAY");
        qunsetenv("WAYLAND_DISPLAY");
        return;
    }
    for (const char* name :
         {"WAYLAND_DISPLAY", "XDG_CURRENT_DESKTOP", "DESKTOP_SESSION", "KDE_FULL_SESSION",
          "GNOME_DESKTOP_SESSION_ID", "XDG_SESSION_TYPE", "DBUS_SESSION_BUS_ADDRESS"})
    {
        qunsetenv(name);
    }
    qputenv("MESA_SHADER_CACHE_DISABLE", "true");
}

/// Before the QApplication: the platform plugin, the scale and the theme are read by its
/// constructor.
void prepareEnvironment()
{
    prepareDisplay();
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
    {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    for (const char* name :
         {"QT_SCALE_FACTOR", "QT_SCREEN_SCALE_FACTORS", "QT_ENABLE_HIGHDPI_SCALING", "QT_FONT_DPI",
          "QT_QPA_PLATFORMTHEME", "QT_STYLE_OVERRIDE"})
    {
        qunsetenv(name);
    }
    qputenv("QT_NO_GUI_THREADPOOL", "1");
#ifdef _WIN32
    if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR"))
    {
        const QString windows = qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows"));
        qputenv("QT_QPA_FONTDIR", (windows + QStringLiteral("/Fonts")).toLocal8Bit());
    }
#endif
}

/// After the QApplication, before the tests: reads the font database and resolves the
/// application's font, as the first text a test measures would.
void resolveTheApplicationFont()
{
    const QFontMetrics metrics(QGuiApplication::font());
    static_cast<void>(metrics.height());
    static_cast<void>(metrics.horizontalAdvance(QStringLiteral("QtRocket")));
}

/// The error hook of the test process: a report fails the test that runs (outside a test it is
/// only printed, as GoogleTest has no test to fail).
void failOnReport(const QtRocket::Gui::Guard::Failure& failure)
{
    const std::string text =
        QtRocket::Gui::QtStrings::toUtf8(QtRocket::Gui::Guard::describe(failure));
    if (::testing::UnitTest::GetInstance()->current_test_info() != nullptr)
    {
        ADD_FAILURE() << "unexpected report of the error hook: " << text;
    }
    else
    {
        std::println(stderr, "QtRocket_gui_tests: report of the error hook: {}", text);
    }
}

/// Fails the test that runs (or the test program, outside a test) for a question of rocketplot's
/// own dialogs: @p what was asked, @p text the dialog's title or message.
void failOnRocketplotQuestion(const char* what, const QString& text)
{
    ADD_FAILURE() << "rocketplot asked for " << what
                  << " through its own dialog: " << QtRocket::Gui::QtStrings::toUtf8(text);
}

/// Makes every question of rocketplot's own dialogs fail (failOnRocketplotQuestion()) and answer
/// as a user who cancels.
void failOnRocketplotDialogs()
{
    static_cast<void>(rocketplot::setDialogs({
        .saveFileName =
            [](const rocketplot::SaveFileRequest& request) {
                failOnRocketplotQuestion("a file name", request.title);
                return QString();
            },
        .color = [](const rocketplot::ColorRequest& request) -> std::optional<QColor> {
            failOnRocketplotQuestion("a colour", request.title);
            return std::nullopt;
        },
        .warning =
            [](const rocketplot::MessageRequest& request) {
                failOnRocketplotQuestion("a warning", request.text);
            },
    }));
}

int runTests(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    QtRocket::Gui::Test::ExpectedQtMessage::installHandler();
    // OpenGL's default format and the gl suites' software OpenGL, before the QApplication.
    QtRocket::Gui::DefaultSurfaceFormat::apply();
    if (qEnvironmentVariableIsSet("QTROCKET_TEST_SOFTWARE_OPENGL"))
    {
        QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);
    }
    const QtRocket::Gui::Application application(argc, argv);
    static_cast<void>(QtRocket::Gui::Guard::setHook(&failOnReport));
    failOnRocketplotDialogs();
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    QStandardPaths::setTestModeEnabled(true);
    resolveTheApplicationFont();
    const QtRocket::Gui::Test::UrlHandlerBackstop urlHandlers;

    const QTemporaryDir settingsDirectory;
    if (!settingsDirectory.isValid())
    {
        std::println(stderr, "QtRocket_gui_tests: cannot make a temporary directory: {}",
                     settingsDirectory.errorString().toStdString());
        return 1;
    }
    QSettings::setDefaultFormat(QSettings::IniFormat);
    for (const QSettings::Format format : {QSettings::NativeFormat, QSettings::IniFormat})
    {
        for (const QSettings::Scope scope : {QSettings::UserScope, QSettings::SystemScope})
        {
            QSettings::setPath(format, scope, settingsDirectory.path());
        }
    }
    return RUN_ALL_TESTS();
}

}  // namespace

int main(int argc, char** argv)
{
    try
    {
        prepareEnvironment();
        return runTests(argc, argv);
    }
    catch (...)
    {
        // GoogleTest catches what a test throws; this is for the set-up around the tests. Not
        // std::print: it can throw, and nothing may escape main.
        static_cast<void>(std::fputs("QtRocket_gui_tests: internal error\n", stderr));
        return 1;
    }
}
