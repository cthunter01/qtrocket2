#include "QtRocket/gui/util/SystemInformation.h"

#include <vector>

#include <QApplication>
#include <QChar>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QList>
#include <QLocale>
#include <QScreen>
#include <QString>
#include <QStyle>
#include <QSysInfo>
#include <QThread>
#include <QtConfig>
#include <QtContainerFwd>
#include <QtVersion>

#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

[[nodiscard]] QString operatingSystemText()
{
    const QString processor = QSysInfo::currentCpuArchitecture();
    const QString program   = QSysInfo::buildCpuArchitecture();
    // Under Rosetta, and on Windows on Arm, a program of another processor runs.
    return QStringLiteral("%1 (%2 %3, %4)")
        .arg(QSysInfo::prettyProductName(), QSysInfo::kernelType(), QSysInfo::kernelVersion(),
             processor == program
                 ? processor
                 : QStringLiteral("%1 running a program for %2").arg(processor, program));
}

[[nodiscard]] QString themeText(ThemeController::Theme theme)
{
    switch (theme)
    {
        case ThemeController::Theme::AUTO:
            return QStringLiteral("Auto");
        case ThemeController::Theme::LIGHT:
            return QStringLiteral("Light");
        case ThemeController::Theme::DARK:
            return QStringLiteral("Dark");
    }
    QTROCKET_UNREACHABLE();
}

/// "Platform: wayland; style: breeze; theme: Auto (dark); UI scale: 1".
[[nodiscard]] QString lookLine(const SystemInformation& information)
{
    const QString look = information.dark ? QStringLiteral("dark") : QStringLiteral("light");
    QString line = QStringLiteral("Platform: %1; style: %2; theme: %3")
                       .arg(information.platform, information.style,
                            information.theme.has_value()
                                ? QStringLiteral("%1 (%2)").arg(themeText(*information.theme), look)
                                : look);
    if (information.uiScale.has_value())
    {
        line += QStringLiteral("; UI scale: %1").arg(*information.uiScale);
    }
    return line;
}

/// "Screens: 2560 x 1440 at scale 1.5, 1920 x 1080 at scale 1".
[[nodiscard]] QString screensLine(const std::vector<SystemInformation::Screen>& screens)
{
    QStringList texts;
    for (const SystemInformation::Screen& screen : screens)
    {
        texts.append(QStringLiteral("%1 x %2 at scale %3")
                         .arg(screen.size.width())
                         .arg(screen.size.height())
                         .arg(screen.scale));
    }
    return (screens.size() == 1 ? QStringLiteral("Screen: ") : QStringLiteral("Screens: ")) +
           texts.join(QStringLiteral(", "));
}

/// "2 (files with problems: 0)".
[[nodiscard]] QString userDataText(const SystemInformation::UserData& data)
{
    return QStringLiteral("%1 (files with problems: %2)").arg(data.loaded).arg(data.problems);
}

/// The lines of what only the services know, as far as it is known.
void addLinesOfTheServices(QStringList& lines, const SystemInformation& information)
{
    if (!information.graphics.isEmpty())
    {
        lines.append(QStringLiteral("3D graphics: ") + information.graphics);
    }
    if (information.motorDatabaseVersion.has_value())
    {
        lines.append(
            QStringLiteral("Motor database version: %1").arg(*information.motorDatabaseVersion));
    }
    if (information.userThrustCurves.has_value())
    {
        lines.append(QStringLiteral("User's thrust curves: ") +
                     userDataText(*information.userThrustCurves));
    }
    if (information.userComponentPresets.has_value())
    {
        lines.append(QStringLiteral("User's component presets: ") +
                     userDataText(*information.userComponentPresets));
    }
    if (const QString times = information.startupTimes.text(); !times.isEmpty())
    {
        lines.append(QStringLiteral("Start: ") + times);
    }
}

}  // namespace

SystemInformation SystemInformation::gather()
{
    SystemInformation information;
    information.version         = BuildInfo::applicationVersion();
    information.build           = BuildInfo::buildText();
    information.place           = placeOf(QCoreApplication::applicationFilePath());
    information.operatingSystem = operatingSystemText();
    information.qtVersion       = QString::fromLatin1(qVersion());
    information.qtBuildVersion  = QStringLiteral(QT_VERSION_STR);
    information.platform        = QGuiApplication::platformName();
    information.style           = QApplication::style()->name();
    information.dark            = ThemeColors::currentTheme() == ThemeColors::Theme::DARK;
    // The primary screen first, as Qt lists them.
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (const QScreen* const screen : screens)
    {
        information.screens.push_back(
            {.size = screen->size(), .scale = screen->devicePixelRatio()});
    }
    const QLocale locale;
    information.locale           = locale.name();
    information.decimalPoint     = locale.decimalPoint();
    information.processorThreads = QThread::idealThreadCount();
    return information;
}

SystemInformation SystemInformation::gather(const GuiServices& services)
{
    SystemInformation information = gather();
    if (const ThemeController* const theme = services.themeController(); theme != nullptr)
    {
        information.theme = theme->currentTheme();
    }
    information.graphics = View3DBackend::graphicsDescriptionOf(services.view3DBackend());
    const GuiServices::StartupData& start = services.startupData();
    information.uiScale                   = start.uiScale;
    information.motorDatabaseVersion      = start.motorDatabaseVersion;
    information.userThrustCurves          = start.userThrustCurves;
    information.userComponentPresets      = start.userComponentPresets;
    information.startupTimes              = start.startupTimes;
    return information;
}

SystemInformation::Place SystemInformation::placeOf(const QString& programPath)
{
    if (programPath.contains(QStringLiteral("/AppTranslocation/")))
    {
        return Place::MACOS_TRANSLOCATED;
    }
    // The type 2 runtime: "<TMPDIR or /tmp>/.mount_<name><6 characters>/" and, without FUSE and
    // where APPIMAGE_EXTRACT_AND_RUN asks for it, "<the same>/appimage_extracted_<digest>/". By the
    // path and not by the variable APPIMAGE, which every program that an AppImage starts inherits.
    if (programPath.contains(QStringLiteral("/.mount_")) ||
        programPath.contains(QStringLiteral("/appimage_extracted_")))
    {
        return Place::APPIMAGE;
    }
    return Place::ORDINARY;
}

QStringList SystemInformation::lines() const
{
    QStringList lines{QStringLiteral("QtRocket version: ") + version,
                      QStringLiteral("QtRocket build: ") + build};
    if (place == Place::MACOS_TRANSLOCATED)
    {
        lines.append(QStringLiteral(
            "Program: started from a temporary place (macOS: the app was never moved)"));
    }
    else if (place == Place::APPIMAGE)
    {
        lines.append(QStringLiteral("Program: running as an AppImage"));
    }
    lines.append(QStringLiteral("Operating system: ") + operatingSystem);
    lines.append(QStringLiteral("Qt: %1 (built with %2)").arg(qtVersion, qtBuildVersion));
    lines.append(lookLine(*this));
    if (!screens.empty())
    {
        lines.append(screensLine(screens));
    }
    lines.append(QStringLiteral("Locale: %1, decimal point '%2'").arg(locale, decimalPoint));
    lines.append(QStringLiteral("Processor threads: %1").arg(processorThreads));
    addLinesOfTheServices(lines, *this);
    return lines;
}

}  // namespace QtRocket::Gui
