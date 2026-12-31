#include "QtRocket/gui/util/BuildInfo.h"

#include <string_view>

#include <QByteArrayView>
#include <QChar>
#include <QString>
#include <QtSystemDetection>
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

/// The system the program was built for, as a package's text names it.
QString systemName()
{
    // A branch for each platform, each an #ifdef of its own (not #elif, for the compilers that do
    // not have C++23's #elifdef), as src/cli/DataDirectory.cpp.
#ifdef Q_OS_WIN
    return QStringLiteral("Windows");
#endif
#ifdef Q_OS_MACOS
    return QStringLiteral("macOS");
#endif
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    return QStringLiteral("Linux");
#endif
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

QString issuesPageAddress()
{
    return QStringLiteral("https://github.com/cthunter01/qtrocket2/issues");
}

QString compiler()
{
    // Clang defines GCC's macros too, and on Windows MSVC's.
#ifdef __clang__
#ifdef __apple_build_version__
    const QString name = QStringLiteral("Apple Clang");
#else
    const QString name = QStringLiteral("Clang");
#endif
    return QStringLiteral("%1 %2.%3.%4")
        .arg(name)
        .arg(__clang_major__)
        .arg(__clang_minor__)
        .arg(__clang_patchlevel__);
#endif
#if defined(_MSC_VER) && !defined(__clang__)
    // 1944 is 19.44.
    return QStringLiteral("MSVC %1.%2").arg(_MSC_VER / 100).arg(_MSC_VER % 100, 2, 10, QChar(u'0'));
#endif
#if defined(__GNUC__) && !defined(__clang__)
    return QStringLiteral("GCC %1.%2.%3")
        .arg(__GNUC__)
        .arg(__GNUC_MINOR__)
        .arg(__GNUC_PATCHLEVEL__);
#endif
}

QString buildType()
{
    return QStringLiteral(QTROCKET_BUILD_TYPE);
}

QString buildText()
{
    return buildText(QStringLiteral(QTROCKET_PACKAGED_AS), systemName(), compiler(), buildType());
}

QString buildText(const QString& packagedAs, const QString& system, const QString& compiler,
                  const QString& buildType)
{
    const QString source = packagedAs.isEmpty()
                               ? QStringLiteral("own build")
                               : QStringLiteral("%1 %2, not code-signed").arg(system, packagedAs);
    const QString build =
        buildType.isEmpty() ? compiler : QStringLiteral("%1, %2").arg(compiler, buildType);
    return QStringLiteral("%1 (%2)").arg(source, build);
}

}  // namespace QtRocket::Gui::BuildInfo
