#include "QtRocket/gui/util/LicenseTexts.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

#include <QByteArray>
#include <QByteArrayView>
#include <QChar>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QIODevice>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestPaths.h"

namespace QtRocket::Gui
{

namespace
{

using LicenseTextsTest = Test::GuiTest;
using Text             = LicenseTexts::Text;

/// The file of the repository that @p text is made from, relative to its top.
[[nodiscard]] std::string_view repositoryFileOf(Text text)
{
    switch (text)
    {
        case Text::QTROCKET_LICENSE:
            return "LICENSE";
        case Text::NOTICE:
            return "NOTICE";
        case Text::COMPONENT_DATABASE_LICENSE:
            return "data/components/database/LICENSE";
        case Text::DEJAVU_FONTS_LICENSE:
            return "data/fonts/dejavu/LICENSE";
        case Text::LGPL_3:
            return "packaging/licenses/LGPL-3.0.txt";
        case Text::QT_THIRD_PARTY_NOTICES:
            return "packaging/licenses/QT-THIRD-PARTY-NOTICES.txt";
    }
    return {};
}

/// The bytes of the repository's file @p relative (the top of the source tree is the parent of
/// data/), or an empty string after a failure.
[[nodiscard]] std::string repositoryFile(std::string_view relative)
{
    const std::filesystem::path path   = QtRocket::Test::dataDir().parent_path() / relative;
    const Result<std::string>   result = readTextFile(path);
    if (!result.has_value())
    {
        ADD_FAILURE() << pathToUtf8(path) << ": " << result.error().message;
        return {};
    }
    return *result;
}

/// The bytes of the resource of @p text, or an empty string after a failure.
[[nodiscard]] std::string resourceBytes(Text text)
{
    QFile file(LicenseTexts::resourcePath(text));
    if (!file.open(QIODevice::ReadOnly))
    {
        ADD_FAILURE() << LicenseTexts::resourcePath(text).toStdString() << " does not open";
        return {};
    }
    return file.readAll().toStdString();
}

/// Every file under :/licenses, sorted.
[[nodiscard]] QStringList licenseResources()
{
    QStringList  files;
    QDirIterator iterator(QStringLiteral(":/licenses"), QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext())
    {
        files.append(iterator.next());
    }
    files.sort();
    return files;
}

/// The resources of LicenseTexts' texts, sorted.
[[nodiscard]] QStringList namedLicenseResources()
{
    QStringList named;
    for (const Text text : LicenseTexts::kAllTexts)
    {
        named.append(LicenseTexts::resourcePath(text));
    }
    named.sort();
    return named;
}

/// Expects the resource of @p text to hold its repository file byte for byte.
void expectEmbeddedAsInTheRepository(Text text)
{
    const std::string_view relative = repositoryFileOf(text);
    const std::string      file     = repositoryFile(relative);
    const std::string      resource = resourceBytes(text);
    EXPECT_FALSE(file.empty()) << relative;
    EXPECT_EQ(resource.size(), file.size()) << relative;
    EXPECT_TRUE(resource == file) << relative;
    EXPECT_EQ(LicenseTexts::text(text), QString::fromStdString(file)) << relative;
}

TEST_F(LicenseTextsTest, EachEmbeddedTextIsItsFileByteForByte)
{
    expectEmbeddedAsInTheRepository(Text::QTROCKET_LICENSE);
    expectEmbeddedAsInTheRepository(Text::NOTICE);
    expectEmbeddedAsInTheRepository(Text::COMPONENT_DATABASE_LICENSE);
    expectEmbeddedAsInTheRepository(Text::DEJAVU_FONTS_LICENSE);
    expectEmbeddedAsInTheRepository(Text::LGPL_3);
    expectEmbeddedAsInTheRepository(Text::QT_THIRD_PARTY_NOTICES);
    EXPECT_EQ(LicenseTexts::kAllTexts.size(), 6U);
}

TEST_F(LicenseTextsTest, TheResourcesAreTheSixTextsInLowerCase)
{
    EXPECT_EQ(LicenseTexts::resourcePath(Text::QTROCKET_LICENSE),
              QStringLiteral(":/licenses/license.txt"));
    EXPECT_EQ(LicenseTexts::resourcePath(Text::NOTICE), QStringLiteral(":/licenses/notice.txt"));
    EXPECT_EQ(LicenseTexts::resourcePath(Text::COMPONENT_DATABASE_LICENSE),
              QStringLiteral(":/licenses/openrocket-database-license.txt"));
    EXPECT_EQ(LicenseTexts::resourcePath(Text::DEJAVU_FONTS_LICENSE),
              QStringLiteral(":/licenses/dejavu-fonts-license.txt"));
    EXPECT_EQ(LicenseTexts::resourcePath(Text::LGPL_3), QStringLiteral(":/licenses/lgpl-3.0.txt"));
    EXPECT_EQ(LicenseTexts::resourcePath(Text::QT_THIRD_PARTY_NOTICES),
              QStringLiteral(":/licenses/qt-third-party-notices.txt"));
    EXPECT_EQ(licenseResources(), namedLicenseResources());
}

TEST_F(LicenseTextsTest, TheTextsAreTheLicencesTheyName)
{
    // Their first lines, the spaces that centre them taken as one.
    EXPECT_TRUE(
        LicenseTexts::text(Text::QTROCKET_LICENSE)
            .simplified()
            .startsWith(QStringLiteral("GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007 ")));
    EXPECT_TRUE(
        LicenseTexts::text(Text::NOTICE)
            .simplified()
            .startsWith(QStringLiteral("QtRocket - model rocket design and flight simulation ")));
    EXPECT_TRUE(LicenseTexts::text(Text::COMPONENT_DATABASE_LICENSE)
                    .simplified()
                    .startsWith(QStringLiteral("Apache License Version 2.0, January 2004 ")));
    EXPECT_TRUE(LicenseTexts::text(Text::DEJAVU_FONTS_LICENSE)
                    .startsWith(QStringLiteral("Fonts are (c) Bitstream (see below).")));
    EXPECT_TRUE(LicenseTexts::text(Text::LGPL_3)
                    .simplified()
                    .startsWith(QStringLiteral(
                        "GNU LESSER GENERAL PUBLIC LICENSE Version 3, 29 June 2007 ")));
    EXPECT_TRUE(LicenseTexts::text(Text::QT_THIRD_PARTY_NOTICES)
                    .startsWith(QStringLiteral("Third-party notices of Qt ")));
}

TEST_F(LicenseTextsTest, TheNoticesOfQtsPartsAreAsTheirToolWroteThem)
{
    // tools/qt-notices ends the text with the SHA-256 of all the lines above its last one: a
    // change by hand, or a file cut short, is found here.
    const std::string file = repositoryFile(repositoryFileOf(Text::QT_THIRD_PARTY_NOTICES));
    ASSERT_TRUE(file.ends_with('\n'));
    const std::size_t      lastLine = file.rfind('\n', file.size() - 2) + 1;
    const std::string_view above    = std::string_view(file).substr(0, lastLine);
    EXPECT_EQ(QString::fromUtf8(file).sliced(QString::fromUtf8(above).size()),
              QStringLiteral("End of the third-party notices of Qt. SHA-256 of all the lines "
                             "above: %1\n")
                  .arg(QString::fromLatin1(
                      QCryptographicHash::hash(QByteArrayView(above), QCryptographicHash::Sha256)
                          .toHex())));
}

TEST_F(LicenseTextsTest, NoticeSaysWhatTheLicencesOfQtAndItsPartsAskFor)
{
    // The words FreeType and the Independent JPEG Group ask for, Qt's owner, and where the texts
    // and Qt's source are (LGPL-3.0, 4; O-M9-8): of the Qt whose parts the notices name.
    const QString notice  = LicenseTexts::text(Text::NOTICE).simplified();
    const QString version = LicenseTexts::text(Text::QT_THIRD_PARTY_NOTICES)
                                .section(QLatin1Char('\n'), 0, 0)
                                .section(QLatin1Char(' '), -1);
    EXPECT_EQ(version, QStringLiteral("6.12.1"));
    for (const QString& words :
         {QStringLiteral("Copyright (C) The Qt Company Ltd. and other contributors."),
          QStringLiteral("GNU Lesser General Public License version 3, whose text is the file "
                         "LGPL-3.0.txt"),
          QStringLiteral("QT-THIRD-PARTY-NOTICES.txt"),
          QStringLiteral("shared libraries and plugins of Qt %1,").arg(version),
          QStringLiteral("qtbase-everywhere-src-%1.tar.xz and qtsvg-everywhere-src-%1.tar.xz")
              .arg(version),
          BuildInfo::releasePageAddress(),
          QStringLiteral("Portions of this software are copyright (C) 2026 The FreeType Project "
                         "(www.freetype.org). All rights reserved."),
          QStringLiteral("this software is based in part on the work of the Independent JPEG "
                         "Group")})
    {
        EXPECT_TRUE(notice.contains(words)) << words.toStdString();
    }
}

TEST_F(LicenseTextsTest, NoticeGivesTheCopyrightsOfTheAboutDialog)
{
    // BuildInfo's copyright line with the sign that NOTICE writes as "(C)", and OpenRocket's
    // years of the credit line (U-M5-8).
    const QString notice    = LicenseTexts::text(Text::NOTICE).simplified();
    QString       copyright = BuildInfo::copyrightText();
    copyright.replace(QChar(0x00A9), QStringLiteral("(C)"));
    EXPECT_EQ(copyright, QStringLiteral("Copyright (C) 2026 Travis Hunter"));
    EXPECT_TRUE(notice.contains(copyright)) << copyright.toStdString();
    const QString openRocket =
        QStringLiteral(
            "OpenRocket (https://openrocket.info), Copyright (C) %1 Sampo Niskanen and "
            "others")
            .arg(BuildInfo::openRocketCopyrightYears());
    EXPECT_TRUE(notice.contains(openRocket)) << openRocket.toStdString();
}

}  // namespace

}  // namespace QtRocket::Gui
