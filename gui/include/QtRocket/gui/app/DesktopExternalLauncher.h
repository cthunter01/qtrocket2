#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

#include "QtRocket/gui/util/ExternalLauncher.h"

namespace QtRocket::Gui
{

/// The application's ExternalLauncher (O-M5-3), the only code that starts another program: a link
/// through QDesktopServices::openUrl(), a program through QProcess::startDetached() (its standard
/// channels are not QtRocket's, and it is never waited for). ApplicationContext owns one and hands
/// it out (GuiServices::externalLauncher()). Its own state is none.
class DesktopExternalLauncher final : public ExternalLauncher
{
public:
    DesktopExternalLauncher()                                          = default;
    ~DesktopExternalLauncher() override                                = default;
    DesktopExternalLauncher(const DesktopExternalLauncher&)            = delete;
    DesktopExternalLauncher& operator=(const DesktopExternalLauncher&) = delete;
    DesktopExternalLauncher(DesktopExternalLauncher&&)                 = delete;
    DesktopExternalLauncher& operator=(DesktopExternalLauncher&&)      = delete;

    [[nodiscard]] bool openUrl(const QUrl& url) override;
    [[nodiscard]] bool startDetached(const QString& program, const QStringList& arguments) override;
};

}  // namespace QtRocket::Gui
