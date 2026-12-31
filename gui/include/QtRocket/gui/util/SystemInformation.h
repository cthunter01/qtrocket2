#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <QSize>
#include <QString>
#include <QStringList>

#include "QtRocket/gui/util/StartupTimes.h"
#include "QtRocket/gui/util/ThemeController.h"

namespace QtRocket::Gui
{

class GuiServices;

/// What a developer needs to know about the program and the computer to understand a bug: the
/// "System information" of the bug report (util/BugReportText; OpenRocket's BugReportDialog.
/// addSystemInformation()). A value, gathered at the moment a report is asked for.
///
/// Never asked for, as a report is likely to be made public, so that no fact gives it: the login
/// name, the computer's name and its machine id, the environment's variables, the command line,
/// where the program lies (of its path only whether it is a temporary place), the preferences, the
/// recent files, the names and paths of designs, thrust curves and component presets, the screens'
/// names and serial numbers, and anything of the open designs. OpenRocket's report gives the paths
/// of the program and of the user's files (OpenRocket bug 266). That holds for the facts alone: an
/// error message in the report, or a graphics driver's in "3D graphics", is free text and may
/// still name a file or a directory (util/BugReportText).
///
/// Who asks: gather(services) wherever the services are (Help > Bug report); the internal error
/// dialog, which has none, through UserPrompts::systemInformation(). Gathering changes nothing,
/// reads no file of the user's and never starts OpenGL. For the GUI thread, once the QApplication
/// is made.
struct SystemInformation
{
    /// How the program runs, where its path shows something worth knowing.
    enum class Place
    {
        /// Nothing to say.
        ORDINARY,
        /// macOS runs a downloaded app that was never moved from a hidden, random and read-only
        /// place (App Translocation).
        MACOS_TRANSLOCATED,
        /// The AppImage's own runtime started it (not the program of an AppImage that was
        /// unpacked).
        APPIMAGE,
    };

    /// A screen: its size in device-independent pixels and their size in its own (on Wayland the
    /// scale Qt draws with, a whole number, not the desktop's).
    struct Screen
    {
        QSize  size;
        double scale = 1.0;

        friend bool operator==(const Screen&, const Screen&) = default;
    };

    /// How much of the user's own thrust curves or component presets the start loaded, never which.
    struct UserData
    {
        /// The curves or presets read.
        std::size_t loaded;
        /// The files and directories that could not be read, wholly or in part.
        std::size_t problems;

        friend bool operator==(const UserData&, const UserData&) = default;
    };

    /// BuildInfo::applicationVersion() and buildText().
    QString version;
    QString build;
    Place   place = Place::ORDINARY;
    /// The system's name and version, its kernel's and the processor's: "Fedora Linux 44 (linux
    /// 7.2.11, x86_64)".
    QString operatingSystem;
    /// The version of the Qt the program runs with, and of the one it was built with.
    QString qtVersion;
    QString qtBuildVersion;
    /// Qt's platform plugin ("wayland", "windows") and widget style ("fusion").
    QString platform;
    QString style;
    /// Whether the program looks dark (ThemeColors::currentTheme()).
    bool dark = false;
    /// The primary screen first.
    std::vector<Screen> screens;
    /// The locale's name and its decimal point.
    QString locale;
    QString decimalPoint;
    int     processorThreads = 0;
    // What only the services know (util/GuiServices), empty or nullopt without them: an error of
    // the start.
    /// The UI theme chosen (the UI page's).
    std::optional<ThemeController::Theme> theme;
    /// The UI scale the program was started with.
    std::optional<double> uiScale;
    /// View3DBackend::graphicsDescription().
    QString graphics;
    /// The bundled motor database's version.
    std::optional<std::int64_t> motorDatabaseVersion;
    std::optional<UserData>     userThrustCurves;
    std::optional<UserData>     userComponentPresets;
    StartupTimes                startupTimes;

    /// The facts Qt and the build know, without the services'.
    [[nodiscard]] static SystemInformation gather();
    /// All the facts, those of @p services too.
    [[nodiscard]] static SystemInformation gather(const GuiServices& services);

    /// The Place that the program's path @p programPath shows, on whatever system: a directory
    /// AppTranslocation of macOS's, or the one the AppImage runtime mounts (".mount_...") or
    /// unpacks for one run ("appimage_extracted_...") its content in.
    [[nodiscard]] static Place placeOf(const QString& programPath);

    /// The facts, a line for each, in English whatever the language: the developers read them. What
    /// is not known has no line.
    [[nodiscard]] QStringList lines() const;
};

}  // namespace QtRocket::Gui
