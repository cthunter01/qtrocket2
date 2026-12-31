#include "QtRocket/gui/util/SystemInformation.h"

#include <chrono>
#include <cstddef>

#include <QGuiApplication>
#include <QList>
#include <QLocale>
#include <QScreen>
#include <QSize>
#include <QString>
#include <QtConfig>
#include <QtContainerFwd>
#include <QtVersion>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/StartupTimes.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "TestGuiServices.h"

// The facts of a bug report: every line from a value made by hand, and what is gathered here, from
// the tests' services. The application's own services, with the names of the real computer that
// must not get into a report: app/ApplicationContextTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using SystemInformationTest = Test::GuiTest;
using Place                 = SystemInformation::Place;
using std::chrono::milliseconds;

/// Facts that every line can be told from.
[[nodiscard]] SystemInformation wholeInformation()
{
    SystemInformation information;
    information.version              = QStringLiteral("0.9.0");
    information.build                = QStringLiteral("own build (GCC 16.2.1, Release)");
    information.operatingSystem      = QStringLiteral("Fedora Linux 44 (linux 7.2.11, x86_64)");
    information.qtVersion            = QStringLiteral("6.12.2");
    information.qtBuildVersion       = QStringLiteral("6.12.1");
    information.platform             = QStringLiteral("wayland");
    information.style                = QStringLiteral("breeze");
    information.dark                 = true;
    information.screens              = {{.size = QSize(2560, 1440), .scale = 1.5}};
    information.locale               = QStringLiteral("en_US");
    information.decimalPoint         = QStringLiteral(".");
    information.processorThreads     = 32;
    information.theme                = ThemeController::Theme::AUTO;
    information.uiScale              = 1.25;
    information.graphics             = QStringLiteral("Mesa / llvmpipe");
    information.motorDatabaseVersion = 20260418111610;
    information.userThrustCurves     = {.loaded = 2, .problems = 1};
    information.userComponentPresets = {.loaded = 0, .problems = 0};
    information.startupTimes         = {.application = milliseconds(90), .data = milliseconds(150)};
    return information;
}

TEST_F(SystemInformationTest, SaysEveryFactInALine)
{
    EXPECT_EQ(
        wholeInformation().lines(),
        QStringList({
            QStringLiteral("QtRocket version: 0.9.0"),
            QStringLiteral("QtRocket build: own build (GCC 16.2.1, Release)"),
            QStringLiteral("Operating system: Fedora Linux 44 (linux 7.2.11, x86_64)"),
            QStringLiteral("Qt: 6.12.2 (built with 6.12.1)"),
            QStringLiteral("Platform: wayland; style: breeze; theme: Auto (dark); UI scale: 1.25"),
            QStringLiteral("Screen: 2560 x 1440 at scale 1.5"),
            QStringLiteral("Locale: en_US, decimal point '.'"),
            QStringLiteral("Processor threads: 32"),
            QStringLiteral("3D graphics: Mesa / llvmpipe"),
            QStringLiteral("Motor database version: 20260418111610"),
            QStringLiteral("User's thrust curves: 2 (files with problems: 1)"),
            QStringLiteral("User's component presets: 0 (files with problems: 0)"),
            QStringLiteral("Start: application 90 ms, data 150 ms"),
        }));
}

TEST_F(SystemInformationTest, WhatIsNotKnownHasNoLine)
{
    // Without the services: an error of the start.
    SystemInformation information = wholeInformation();
    information.theme.reset();
    information.uiScale.reset();
    information.graphics.clear();
    information.motorDatabaseVersion.reset();
    information.userThrustCurves.reset();
    information.userComponentPresets.reset();
    information.startupTimes = {};
    information.dark         = false;
    information.screens      = {{.size = QSize(1920, 1080), .scale = 1.0},
                                {.size = QSize(1280, 1024), .scale = 2.0}};
    EXPECT_EQ(information.lines().sliced(3),
              QStringList({
                  QStringLiteral("Qt: 6.12.2 (built with 6.12.1)"),
                  QStringLiteral("Platform: wayland; style: breeze; theme: light"),
                  QStringLiteral("Screens: 1920 x 1080 at scale 1, 1280 x 1024 at scale 2"),
                  QStringLiteral("Locale: en_US, decimal point '.'"),
                  QStringLiteral("Processor threads: 32"),
              }));
}

TEST_F(SystemInformationTest, SaysWhereTheProgramRunsOnlyWhereThatMatters)
{
    SystemInformation information = wholeInformation();
    information.place             = Place::MACOS_TRANSLOCATED;
    EXPECT_EQ(
        information.lines().at(2),
        QStringLiteral("Program: started from a temporary place (macOS: the app was never moved)"));
    information.place = Place::APPIMAGE;
    EXPECT_EQ(information.lines().at(2), QStringLiteral("Program: running as an AppImage"));
}

TEST_F(SystemInformationTest, ThePathShowsWhereTheProgramRuns)
{
    EXPECT_EQ(SystemInformation::placeOf(
                  QStringLiteral("/private/var/folders/x1/y2/X/AppTranslocation/"
                                 "0A1B2C3D-0000-0000-0000-000000000000/d/QtRocket.app/Contents/"
                                 "MacOS/QtRocket")),
              Place::MACOS_TRANSLOCATED);
    EXPECT_EQ(SystemInformation::placeOf(
                  QStringLiteral("/Applications/QtRocket.app/Contents/MacOS/QtRocket")),
              Place::ORDINARY);
    // As the runtime of our AppImage (type2-runtime 20251108) mounts and unpacks it.
    EXPECT_EQ(
        SystemInformation::placeOf(QStringLiteral("/tmp/.mount_QtRockIofJBj/usr/bin/QtRocket")),
        Place::APPIMAGE);
    EXPECT_EQ(SystemInformation::placeOf(QStringLiteral(
                  "/tmp/appimage_extracted_0c4823bb1925aaf51e3960b3c7d45ea4/usr/bin/QtRocket")),
              Place::APPIMAGE);
    // --appimage-extract: a program like any other.
    EXPECT_EQ(
        SystemInformation::placeOf(QStringLiteral("/home/ann/squashfs-root/usr/bin/QtRocket")),
        Place::ORDINARY);
    EXPECT_EQ(SystemInformation::placeOf(QStringLiteral("C:/QtRocket/bin/QtRocket.exe")),
              Place::ORDINARY);
}

TEST_F(SystemInformationTest, GathersWhatQtAndTheBuildKnow)
{
    const SystemInformation information = SystemInformation::gather();
    EXPECT_EQ(information.version, BuildInfo::applicationVersion());
    EXPECT_EQ(information.build, BuildInfo::buildText());
    EXPECT_EQ(information.place, Place::ORDINARY);
    EXPECT_FALSE(information.operatingSystem.isEmpty());
    EXPECT_EQ(information.qtVersion, QString::fromLatin1(qVersion()));
    EXPECT_EQ(information.qtBuildVersion, QStringLiteral(QT_VERSION_STR));
    EXPECT_EQ(information.platform, QGuiApplication::platformName());
    EXPECT_FALSE(information.style.isEmpty());
    const QList<QScreen*> screens = QGuiApplication::screens();
    ASSERT_EQ(information.screens.size(), static_cast<std::size_t>(screens.size()));
    EXPECT_EQ(information.screens.front().size, QGuiApplication::primaryScreen()->size());
    EXPECT_EQ(information.locale, QLocale().name());
    EXPECT_EQ(information.decimalPoint, QLocale().decimalPoint());
    EXPECT_GE(information.processorThreads, 1);
    EXPECT_FALSE(information.theme.has_value());
    EXPECT_TRUE(information.graphics.isEmpty());
}

TEST_F(SystemInformationTest, GathersWhatTheServicesKnow)
{
    Gui::Test::TestGuiServices services;
    services.themeController().applyTheme(ThemeController::Theme::DARK);
    services.startupData().motorDatabaseVersion = 20260418111610;
    services.startupData().uiScale              = 1.5;
    services.startupData().userThrustCurves     = {.loaded = 7, .problems = 2};
    services.startupData().userComponentPresets = {.loaded = 3, .problems = 0};
    services.startupData().startupTimes         = {.firstWindow = milliseconds(80)};
    const SystemInformation information         = SystemInformation::gather(services.services());
    EXPECT_EQ(information.version, BuildInfo::applicationVersion());
    EXPECT_EQ(information.theme, ThemeController::Theme::DARK);
    EXPECT_EQ(information.uiScale, 1.5);
    EXPECT_EQ(information.motorDatabaseVersion, 20260418111610);
    EXPECT_EQ(information.userThrustCurves,
              (SystemInformation::UserData{.loaded = 7, .problems = 2}));
    EXPECT_EQ(information.userComponentPresets,
              (SystemInformation::UserData{.loaded = 3, .problems = 0}));
    EXPECT_EQ(information.startupTimes, StartupTimes{.firstWindow = milliseconds(80)});
    // The services' backend was not asked for a 3D view, and gathering does not ask it.
    EXPECT_EQ(information.graphics, View3DBackend::graphicsNotInitialized());
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 0);
}

}  // namespace

}  // namespace QtRocket::Gui
