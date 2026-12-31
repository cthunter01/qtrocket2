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

}  // namespace

}  // namespace QtRocket::Gui
