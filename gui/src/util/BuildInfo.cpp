#include "QtRocket/gui/util/BuildInfo.h"

#include <string_view>

#include <QByteArrayView>
#include <QString>
#include <QtVersion>

#include "QtRocket/util/Version.h"

namespace QtRocket::Gui::BuildInfo
{

namespace
{

QString fromUtf8(std::string_view text)
{
    return QString::fromUtf8(QByteArrayView(text));
}

}  // namespace

QString applicationName()
{
    return QStringLiteral("QtRocket");
}

QString organizationName()
{
    return QStringLiteral("QtRocket");
}

QString applicationVersion()
{
    return fromUtf8(version());
}

QString versionText()
{
    return fromUtf8(creatorString());
}

QString copyrightText()
{
    return QStringLiteral("Copyright \u00A9 2026 Travis Hunter");
}

QString openRocketCopyrightYears()
{
    return QStringLiteral("2007-2026");
}

QString openRocketCredit()
{
    return QStringLiteral(
               "QtRocket is a C++ re-implementation of OpenRocket, Copyright %1 Sampo Niskanen "
               "and others")
        .arg(openRocketCopyrightYears());
}

QString qtCredit()
{
    return QStringLiteral(
               "Qt %1 (https://www.qt.io), Copyright (C) The Qt Company Ltd. and other "
               "contributors, used under the GNU LGPL version 3; see Help > License")
        .arg(QString::fromLatin1(qVersion()));
}

QString releasePageAddress()
{
    return QStringLiteral("https://github.com/cthunter01/qtrocket2/releases");
}

}  // namespace QtRocket::Gui::BuildInfo
