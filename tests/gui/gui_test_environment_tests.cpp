// What GuiTestMain.cpp sets up for every GUI test: the platform, the environment, the display,
// OpenGL's default format, the locale, where QSettings writes and the backstop of the links. (What
// it sets up for the gl suites alone: figure3d/OpenGlEnvironmentTests.cpp, in gui.opengl.)

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QSurfaceFormat>
#include <QUrl>
#include <Qt>
#include <QtEnvironmentVariables>

#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include "QtRocket/gui/util/DefaultSurfaceFormat.h"

namespace
{

TEST(GuiTestEnvironment, RunsOnThePlatformOfTheEnvironment)
{
    // main() sets QT_QPA_PLATFORM to offscreen when it is unset (ctest sets it too).
    EXPECT_FALSE(QGuiApplication::platformName().isEmpty());
    EXPECT_EQ(QGuiApplication::platformName(), qEnvironmentVariable("QT_QPA_PLATFORM"));
}

TEST(GuiTestEnvironment, LeavesNoScaleThemeOrStyleVariable)
{
    for (const char* name :
         {"QT_SCALE_FACTOR", "QT_SCREEN_SCALE_FACTORS", "QT_ENABLE_HIGHDPI_SCALING", "QT_FONT_DPI",
          "QT_QPA_PLATFORMTHEME", "QT_STYLE_OVERRIDE"})
    {
        EXPECT_FALSE(qEnvironmentVariableIsSet(name)) << name;
    }
}

TEST(GuiTestEnvironment, NoTestReachesTheDesktopsDisplay)
{
    // Only the gl suites, alone in the process of gui.opengl (QTROCKET_TEST_OPENGL), keep a display
    // (Xvfb's): no other test reaches the desktop or its GPU.
    if (qEnvironmentVariableIsSet("QTROCKET_TEST_OPENGL"))
    {
        GTEST_SKIP() << "the process of the gl suites keeps its display";
    }
    EXPECT_FALSE(qEnvironmentVariableIsSet("DISPLAY"));
    EXPECT_FALSE(qEnvironmentVariableIsSet("WAYLAND_DISPLAY"));
}

TEST(GuiTestEnvironment, TheDefaultSurfaceFormatIsQtRockets)
{
    // Set before the QApplication, as gui/main.cpp sets it (util/DefaultSurfaceFormat).
    EXPECT_TRUE(QSurfaceFormat::defaultFormat() == QtRocket::Gui::DefaultSurfaceFormat::format());
    EXPECT_EQ(QSurfaceFormat::defaultFormat().profile(), QSurfaceFormat::CoreProfile);
}

TEST(GuiTestEnvironment, SoftwareGlOnlyWhenTheVariableAsksForIt)
{
    // QTROCKET_TEST_SOFTWARE_OPENGL: the gl suites on macOS (Apple's software renderer).
    EXPECT_EQ(QCoreApplication::testAttribute(Qt::AA_UseSoftwareOpenGL),
              qEnvironmentVariableIsSet("QTROCKET_TEST_SOFTWARE_OPENGL"));
}

TEST(GuiTestEnvironment, ALinkOpenedThroughTheDesktopFailsTheTestAndOpensNothing)
{
    // UrlHandlerBackstop (O-M5-3): links go through util/ExternalLauncher, whose double records
    // them; one that reaches QDesktopServices starts no browser or program.
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("https://example.invalid/qtrocket")))),
                            "the test opened https://example.invalid/qtrocket through "
                            "QDesktopServices::openUrl()");
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("http://example.invalid/qtrocket")))),
                            "the test opened http://example.invalid/qtrocket");
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("mailto:nobody@example.invalid")))),
                            "the test opened mailto:nobody@example.invalid");
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("file:///qtrocket-test/decal.png")))),
                            "the test opened file:///qtrocket-test/decal.png");
}

TEST(GuiTestEnvironment, ALinkOfFtpHelpOrNoSchemeFailsTheTestToo)
{
    // A decal's file given as QUrl(path) instead of QUrl::fromLocalFile(path) has no scheme (or
    // the drive's letter as its scheme on Windows: the path here has none).
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("qtrocket-test/decal.png")))),
                            "the test opened qtrocket-test/decal.png");
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("/qtrocket-test/decal.png")))),
                            "the test opened /qtrocket-test/decal.png");
    EXPECT_NONFATAL_FAILURE(static_cast<void>(QDesktopServices::openUrl(
                                QUrl(QStringLiteral("ftp://example.invalid/qtrocket")))),
                            "the test opened ftp://example.invalid/qtrocket");
    EXPECT_NONFATAL_FAILURE(
        static_cast<void>(QDesktopServices::openUrl(QUrl(QStringLiteral("help:index")))),
        "the test opened help:index");
}

TEST(GuiTestEnvironment, QtPaintsOnTheGuiThreadOnly)
{
    // Qt's thread pool of the raster engine is off: its threads' locking is invisible to
    // ThreadSanitizer in an uninstrumented Qt.
    EXPECT_TRUE(qEnvironmentVariableIsSet("QT_NO_GUI_THREADPOOL"));
}

TEST(GuiTestEnvironment, ThePlatformHasFonts)
{
    // Without the system's fonts (the offscreen platform on Windows without QT_QPA_FONTDIR) Qt
    // warns in whichever test first measures a text, and every text is drawn in boxes.
    EXPECT_FALSE(QFontDatabase::families().isEmpty());
#ifdef _WIN32
    EXPECT_FALSE(qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR"));
#endif
}

TEST(GuiTestEnvironment, TheDefaultLocaleIsAmericanEnglish)
{
    EXPECT_EQ(QLocale().name(), QStringLiteral("en_US"));
    EXPECT_EQ(QLocale().toString(12.5), QStringLiteral("12.5"));
}

TEST(GuiTestEnvironment, StandardPathsAreInTestMode)
{
    EXPECT_TRUE(QStandardPaths::isTestModeEnabled());
}

TEST(GuiTestEnvironment, SettingsWithoutAFileAreIniFilesInATemporaryDirectory)
{
    const QSettings settings;
    EXPECT_EQ(settings.format(), QSettings::IniFormat);
    EXPECT_TRUE(settings.fileName().startsWith(QDir::tempPath()))
        << settings.fileName().toStdString();
    const QSettings system(QSettings::IniFormat, QSettings::SystemScope, QStringLiteral("QtRocket"),
                           QStringLiteral("QtRocket"));
    EXPECT_TRUE(system.fileName().startsWith(QDir::tempPath())) << system.fileName().toStdString();
}

}  // namespace
