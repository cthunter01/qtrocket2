#include "QtRocket/gui/app/DesktopExternalLauncher.h"

#include <QDesktopServices>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

namespace QtRocket::Gui
{

bool DesktopExternalLauncher::openUrl(const QUrl& url)
{
    return QDesktopServices::openUrl(url);
}

bool DesktopExternalLauncher::startDetached(const QString& program, const QStringList& arguments)
{
    return QProcess::startDetached(program, arguments);
}

}  // namespace QtRocket::Gui
