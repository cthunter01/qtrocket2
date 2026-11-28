#pragma once

#include <array>

#include <QObject>
#include <QUrl>

namespace QtRocket::Gui::Test
{

/// The backstop that keeps the GUI's tests from starting a browser or another program (O-M5-3):
/// while it lives, QDesktopServices::openUrl() of a link of kSchemes reaches handleUrl() instead
/// of the desktop (QDesktopServices::setUrlHandler()), which fails the test that runs (outside a
/// test it only prints) and opens nothing. The code under test opens links through
/// util/ExternalLauncher, whose test double (RecordingExternalLauncher) records them; a link that
/// reaches QDesktopServices anyway (the application's DesktopExternalLauncher in a test that
/// starts the application, or a slip past the launcher) is caught here. GuiTestMain.cpp makes one
/// for the whole test run, after the QApplication.
class UrlHandlerBackstop final : public QObject
{
    Q_OBJECT

public:
    /// The schemes caught: the web's, a local file's and a mail's, Qt's help and FTP, and none
    /// (the empty scheme: a link made with QUrl(path) where QUrl::fromLocalFile() was meant, which
    /// the desktop would open as a relative file). A link of another scheme is not caught
    /// (offscreen, QDesktopServices then opens nothing and answers false).
    static constexpr std::array kSchemes{"http", "https", "file", "mailto", "ftp", "help", ""};

    /// Installs the handler for every scheme of kSchemes.
    UrlHandlerBackstop();
    /// Removes the handlers.
    ~UrlHandlerBackstop() override;
    UrlHandlerBackstop(const UrlHandlerBackstop&)            = delete;
    UrlHandlerBackstop& operator=(const UrlHandlerBackstop&) = delete;
    UrlHandlerBackstop(UrlHandlerBackstop&&)                 = delete;
    UrlHandlerBackstop& operator=(UrlHandlerBackstop&&)      = delete;

    /// What QDesktopServices::openUrl() calls for @p url (by its name, through the meta-object):
    /// fails the test that runs.
    Q_INVOKABLE void handleUrl(const QUrl& url) const;
};

}  // namespace QtRocket::Gui::Test
