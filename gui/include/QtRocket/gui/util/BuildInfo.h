#pragma once

#include <QString>

/// The application's names and version, as Qt is told them (QCoreApplication's application name,
/// organisation name and version, which QSettings and QCommandLineParser use) and as QtRocket
/// --version prints them, and the copyright texts of the About dialog. The version is the
/// project's (project(VERSION) in the top-level CMakeLists.txt, through the core's version()).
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

}  // namespace QtRocket::Gui::BuildInfo
