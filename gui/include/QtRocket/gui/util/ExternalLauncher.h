#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

namespace QtRocket::Gui
{

/// The one way out of QtRocket to another program (O-M5-3): a link opened in the desktop's
/// program for it (a browser, the mail program, a file's default program: OpenRocket's
/// URLUtil.openWebpage() and Desktop.open()/edit()) and a program started on its own (the decal
/// editor's command line: EditDecalHelper's ProcessBuilder.start()). No other code of the GUI uses
/// QDesktopServices or QProcess. The application's (app/DesktopExternalLauncher, the services'
/// externalLauncher()) does what it is asked; the tests' (tests/gui/RecordingExternalLauncher.h,
/// in TestGuiServices) only records it, so that no test starts a program or a browser.
///
/// Both run on the GUI thread and return at once: a program started is never waited for (unlike
/// EditDecalHelper's two-second wait for the command, OpenRocket bug 63).
class ExternalLauncher
{
public:
    ExternalLauncher()                                   = default;
    virtual ~ExternalLauncher()                          = default;
    ExternalLauncher(const ExternalLauncher&)            = delete;
    ExternalLauncher& operator=(const ExternalLauncher&) = delete;
    ExternalLauncher(ExternalLauncher&&)                 = delete;
    ExternalLauncher& operator=(ExternalLauncher&&)      = delete;

    /// Opens @p url with the desktop's program for its scheme (QDesktopServices::openUrl(): a
    /// file: URL with the file's default program): whether it was started. On Linux that is the
    /// desktop's opener (xdg-open): that it finds no program for the file is not seen here.
    [[nodiscard]] virtual bool openUrl(const QUrl& url) = 0;

    /// Starts @p program with @p arguments (each one argument, unquoted), detached from QtRocket
    /// (QProcess::startDetached(): it goes on after QtRocket ends): whether it was started.
    [[nodiscard]] virtual bool startDetached(const QString&     program,
                                             const QStringList& arguments) = 0;
};

}  // namespace QtRocket::Gui
