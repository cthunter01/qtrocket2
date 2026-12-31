#include "QtRocket/gui/util/LicenseTexts.h"

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QString>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

QString LicenseTexts::resourcePath(Text text)
{
    switch (text)
    {
        case Text::QTROCKET_LICENSE:
            return QStringLiteral(":/licenses/license.txt");
        case Text::NOTICE:
            return QStringLiteral(":/licenses/notice.txt");
        case Text::COMPONENT_DATABASE_LICENSE:
            return QStringLiteral(":/licenses/openrocket-database-license.txt");
        case Text::DEJAVU_FONTS_LICENSE:
            return QStringLiteral(":/licenses/dejavu-fonts-license.txt");
        case Text::LGPL_3:
            return QStringLiteral(":/licenses/lgpl-3.0.txt");
        case Text::QT_THIRD_PARTY_NOTICES:
            return QStringLiteral(":/licenses/qt-third-party-notices.txt");
    }
    QTROCKET_UNREACHABLE();
}

QString LicenseTexts::text(Text text)
{
    const QString path = resourcePath(text);
    QFile         file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        Guard::reportErrorCondition(
            QStringLiteral("Licence text %1 not found, ignoring.").arg(path));
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

}  // namespace QtRocket::Gui
