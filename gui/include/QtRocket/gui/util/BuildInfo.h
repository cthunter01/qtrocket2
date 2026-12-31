#pragma once

#include <QString>

/// The application's names and version, as Qt is told them (QCoreApplication's application name,
/// organisation name and version, which QSettings and QCommandLineParser use) and as QtRocket
/// --version prints them, the copyright texts of the About dialog, the addresses of QtRocket's
/// pages, and how the program was built and packaged, for the bug report (util/BugReportText). The
/// version is the project's (project(VERSION) in the top-level CMakeLists.txt, through the core's
/// version()).
namespace QtRocket::Gui::BuildInfo
{

/// "QtRocket": the application's name and the window title of an empty main window.
[[nodiscard]] QString applicationName();

/// "QtRocket": the organisation whose settings the application keeps.
[[nodiscard]] QString organizationName();

/// The version, e.g. "0.2.0".
[[nodiscard]] QString applicationVersion();

/// The line QtRocket --version prints: "QtRocket 0.2.0", the core's creatorString(), which saved
/// files carry too.
[[nodiscard]] QString versionText();

/// QtRocket's copyright line of the About dialog: "Copyright (c) 2026 Travis Hunter" with the
/// copyright sign U+00A9 for the "(c)" (NOTICE writes "(C)"). Not translated, as OpenRocket's own
/// copyright line.
[[nodiscard]] QString copyrightText();

/// The years of OpenRocket's copyright: "2007-2026", AboutDialog.java's "2007-" and the
/// build.copyright of the OpenRocket commit QtRocket ports (core/src/main/resources/
/// build.properties), as NOTICE gives them.
[[nodiscard]] QString openRocketCopyrightYears();

/// The About dialog's credit to OpenRocket: "QtRocket is a C++ re-implementation of OpenRocket,
/// Copyright 2007-2026 Sampo Niskanen and others" (OpenRocket's developer list follows it there).
/// Not translated.
[[nodiscard]] QString openRocketCredit();

/// The About dialog's credit to Qt with the version of the Qt the program runs with (qVersion()):
/// "Qt 6.12.1 (https://www.qt.io), Copyright (C) The Qt Company Ltd. and other contributors, used
/// under the GNU LGPL version 3; see Help > License" (where the licence's text is: a program that
/// shows copyrights names Qt's among them and says where the licence is, LGPL-3.0, 4 c). Not
/// translated, as the other credits.
[[nodiscard]] QString qtCredit();

/// The address of the page QtRocket's releases are on, which is where to get QtRocket:
/// "https://github.com/cthunter01/qtrocket2/releases". Shown as text, never as a link.
[[nodiscard]] QString releasePageAddress();

/// The address of the page where bugs are reported:
/// "https://github.com/cthunter01/qtrocket2/issues". Shown as text, never as a link.
[[nodiscard]] QString issuesPageAddress();

/// The compiler that built the program, with its version: "GCC 16.2.1", "Clang 22.1.8",
/// "Apple Clang 17.0.0", "MSVC 19.44".
[[nodiscard]] QString compiler();

/// CMake's build type of the program: "Release", "Debug", "RelWithDebInfo", ...; empty when it was
/// built without one.
[[nodiscard]] QString buildType();

/// How this program came to the user and was built, buildText() of its own facts: how it is
/// packaged is CMake's QTROCKET_PACKAGED_AS, which the presets of the packages set ("zip", "disk
/// image", "AppImage") and which is empty in a build of one's own. OpenRocket's report has its
/// build.source there ("default", "launch4j", ...).
[[nodiscard]] QString buildText();

/// The text for a program packaged as @p packagedAs for @p system: "Windows zip, not code-signed
/// (MSVC 19.44, Release)"; for an empty @p packagedAs "own build (MSVC 19.44, Release)", whatever
/// @p system is. An empty @p buildType is left out. No package carries a developer's certificate;
/// on macOS the app has the ad-hoc signature that Apple's processors ask for, which names nobody.
/// English, never translated: the developers read it.
[[nodiscard]] QString buildText(const QString& packagedAs, const QString& system,
                                const QString& compiler, const QString& buildType);

}  // namespace QtRocket::Gui::BuildInfo
