#include "QtRocket/gui/util/BuildInfo.h"

#include <string>

#include <QChar>
#include <QString>
#include <QtVersion>

#include <gtest/gtest.h>

#include "QtRocket/util/Version.h"

namespace QtRocket::Gui
{

namespace
{

TEST(BuildInfo, NamesTheApplicationAndItsOrganisationQtRocket)
{
    EXPECT_EQ(BuildInfo::applicationName(), QStringLiteral("QtRocket"));
    EXPECT_EQ(BuildInfo::organizationName(), QStringLiteral("QtRocket"));
}

TEST(BuildInfo, HasTheProjectVersion)
{
    EXPECT_EQ(BuildInfo::applicationVersion().toStdString(), std::string(version()));
    EXPECT_FALSE(BuildInfo::applicationVersion().isEmpty());
}

TEST(BuildInfo, VersionTextIsTheCreatorStringOfSavedFiles)
{
    EXPECT_EQ(BuildInfo::versionText().toStdString(), std::string(creatorString()));
    EXPECT_EQ(BuildInfo::versionText(),
              QStringLiteral("QtRocket ") + BuildInfo::applicationVersion());
}

TEST(BuildInfo, HasTheCopyrightTextsOfTheAboutDialog)
{
    // U-M5-8: "Copyright (c) 2026 Travis Hunter" with the copyright sign, U+00A9 (AboutDialog.java
    // writes Chars.COPY), and the credit to OpenRocket with its years 2007 to build.copyright.
    EXPECT_EQ(BuildInfo::copyrightText(),
              QStringLiteral("Copyright ") + QChar(0x00A9) + QStringLiteral(" 2026 Travis Hunter"));
    EXPECT_EQ(BuildInfo::openRocketCopyrightYears(), QStringLiteral("2007-2026"));
    EXPECT_EQ(BuildInfo::openRocketCredit(),
              QStringLiteral("QtRocket is a C++ re-implementation of OpenRocket, Copyright "
                             "2007-2026 Sampo Niskanen and others"));
}

TEST(BuildInfo, CreditsQtWithTheRunningVersionAndItsLicence)
{
    // LGPL-3.0, 4 c: Qt's copyright among those the program shows, and where the licence is.
    EXPECT_EQ(BuildInfo::qtCredit(),
              QStringLiteral("Qt ") + QString::fromLatin1(qVersion()) +
                  QStringLiteral(" (https://www.qt.io), Copyright (C) The Qt Company Ltd. and "
                                 "other contributors, used under the GNU LGPL version 3; see "
                                 "Help > License"));
}

TEST(BuildInfo, HasTheAddressOfTheReleasePage)
{
    EXPECT_EQ(BuildInfo::releasePageAddress(),
              QStringLiteral("https://github.com/cthunter01/qtrocket2/releases"));
}

TEST(BuildInfo, HasTheAddressOfTheIssuesPage)
{
    EXPECT_EQ(BuildInfo::issuesPageAddress(),
              QStringLiteral("https://github.com/cthunter01/qtrocket2/issues"));
}

TEST(BuildInfo, TellsHowAPackageWasMade)
{
    // The three packages of CMakePresets.json (QTROCKET_PACKAGED_AS).
    EXPECT_EQ(BuildInfo::buildText(QStringLiteral("zip"), QStringLiteral("Windows"),
                                   QStringLiteral("MSVC 19.44"), QStringLiteral("Release")),
              QStringLiteral("Windows zip, not code-signed (MSVC 19.44, Release)"));
    EXPECT_EQ(BuildInfo::buildText(QStringLiteral("disk image"), QStringLiteral("macOS"),
                                   QStringLiteral("Apple Clang 17.0.0"), QStringLiteral("Release")),
              QStringLiteral("macOS disk image, not code-signed (Apple Clang 17.0.0, Release)"));
    EXPECT_EQ(BuildInfo::buildText(QStringLiteral("AppImage"), QStringLiteral("Linux"),
                                   QStringLiteral("GCC 16.2.1"), QStringLiteral("Release")),
              QStringLiteral("Linux AppImage, not code-signed (GCC 16.2.1, Release)"));
}

TEST(BuildInfo, WithoutAPackageItIsAnOwnBuild)
{
    EXPECT_EQ(BuildInfo::buildText(QString(), QStringLiteral("Linux"),
                                   QStringLiteral("Clang 22.1.8"), QStringLiteral("Debug")),
              QStringLiteral("own build (Clang 22.1.8, Debug)"));
    EXPECT_EQ(BuildInfo::buildText(QString(), QStringLiteral("Linux"),
                                   QStringLiteral("Clang 22.1.8"), QString()),
              QStringLiteral("own build (Clang 22.1.8)"));
}

TEST(BuildInfo, KnowsTheCompilerAndTheBuildTypeOfThisProgram)
{
    // Whatever built the tests, which may be a package's preset. The library and its tests are
    // built by one compiler.
#ifdef __apple_build_version__
    const QString compiler = QStringLiteral("Apple Clang %1.").arg(__clang_major__);
#endif
#if defined(__clang__) && !defined(__apple_build_version__)
    const QString compiler = QStringLiteral("Clang %1.").arg(__clang_major__);
#endif
#if defined(_MSC_VER) && !defined(__clang__)
    const QString compiler = QStringLiteral("MSVC %1.").arg(_MSC_VER / 100);
#endif
#if defined(__GNUC__) && !defined(__clang__)
    const QString compiler = QStringLiteral("GCC %1.").arg(__GNUC__);
#endif
    EXPECT_TRUE(BuildInfo::compiler().startsWith(compiler)) << BuildInfo::compiler().toStdString();
    EXPECT_FALSE(BuildInfo::buildType().contains(QStringLiteral("$<")))
        << BuildInfo::buildType().toStdString();
    const QString text = BuildInfo::buildText();
    EXPECT_TRUE(text.startsWith(QStringLiteral("own build (")) ||
                text.contains(QStringLiteral(", not code-signed (")))
        << text.toStdString();
    EXPECT_TRUE(text.contains(BuildInfo::compiler())) << text.toStdString();
#ifdef NDEBUG
    EXPECT_NE(BuildInfo::buildType(), QStringLiteral("Debug"));
#else
    EXPECT_NE(BuildInfo::buildType(), QStringLiteral("Release"));
#endif
}

}  // namespace

}  // namespace QtRocket::Gui
