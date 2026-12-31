#include "QtRocket/gui/util/PersonalPaths.h"

#include <filesystem>
#include <system_error>

#include <QChar>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QUrl>
#include <Qt>
#include <QtSystemDetection>

#include <gtest/gtest.h>

#include "QtRocket/gui/util/QtStrings.h"
#include "TestTempDir.h"

// The directories that name the user, taken out of a text. The directories are the tests' own: most
// exist nowhere, so that the rules are the same on every system.

namespace QtRocket::Gui
{

namespace
{

using Directories = PersonalPaths::Directories;

/// Ann's computer with Linux.
[[nodiscard]] PersonalPaths annsLinux()
{
    return PersonalPaths({.home = QStringLiteral("/home/ann"), .temporary = QStringLiteral("/tmp")},
                         Qt::CaseSensitive);
}

/// Ann Smith's computer with Windows, as Qt names its directories and as the environment does.
[[nodiscard]] PersonalPaths annsWindows()
{
    return PersonalPaths(
        {.home             = QStringLiteral("C:/Users/Ann Smith"),
         .temporary        = QStringLiteral("C:/Users/Ann Smith/AppData/Local/Temp"),
         .temporaryAsNamed = QStringLiteral(R"(C:\Users\ANNSMI~1\AppData\Local\Temp\)")},
        Qt::CaseInsensitive);
}

TEST(PersonalPaths, ReplacesTheHomeAndTheTemporaryDirectory)
{
    const PersonalPaths paths = annsLinux();
    EXPECT_EQ(paths.replaceIn(QStringLiteral("filesystem error: cannot rename: Permission denied "
                                             "[/home/ann/Rockets/a.ork] [/tmp/QtRocket-x/a.ork]")),
              QStringLiteral("filesystem error: cannot rename: Permission denied "
                             "[~/Rockets/a.ork] [<temporary directory>/QtRocket-x/a.ork]"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral("nothing of anybody")),
              QStringLiteral("nothing of anybody"));
    EXPECT_EQ(paths.replaceIn(QString()), QString());
}

TEST(PersonalPaths, ReplacesADirectoryWhereverItEnds)
{
    const PersonalPaths paths = annsLinux();
    for (const QString& after :
         {QString(), QStringLiteral("/"), QStringLiteral("\""), QStringLiteral("'"),
          QStringLiteral(")"), QStringLiteral("]"), QStringLiteral(","), QStringLiteral(": no"),
          QStringLiteral(" is full"), QStringLiteral("."), QStringLiteral(". Then"),
          QStringLiteral("\n")})
    {
        EXPECT_EQ(paths.replaceIn(QStringLiteral("In /home/ann") + after),
                  QStringLiteral("In ~") + after);
    }
}

TEST(PersonalPaths, ADirectoryThatOnlyBeginsLikeTheHomeDirectoryStaysWhole)
{
    const PersonalPaths paths = annsLinux();
    for (const QString& other :
         {QStringLiteral("/home/anna"), QStringLiteral("/home/anna/a.ork"),
          QStringLiteral("/home/ann2"), QStringLiteral("/home/ann_b"),
          QStringLiteral("/home/ann-b"), QStringLiteral("/home/ann.old/a.ork"),
          QStringLiteral("/home/ann~"), QStringLiteral("/home/ann\u00E9"),
          QStringLiteral("file:///home/ann%20smith/a.ork"), QStringLiteral("/home/ann%C3%A9"),
          QStringLiteral("/homes/ann"), QStringLiteral("/home2/ann"), QStringLiteral("/tmpfiles/a"),
          QStringLiteral("/home"), QStringLiteral("/var/tmp/a")})
    {
        EXPECT_EQ(paths.replaceIn(other), other);
    }
    // The one below its own name is replaced all the same.
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/home/anna/home/ann")),
              QStringLiteral("/home/anna~"));
}

TEST(PersonalPaths, TheHomeDirectoryIsFoundInsideALongerPath)
{
    EXPECT_EQ(annsLinux().replaceIn(QStringLiteral("/backup/home/ann/a.ork")),
              QStringLiteral("/backup~/a.ork"));
    EXPECT_EQ(annsWindows().replaceIn(QStringLiteral(R"(\\?\C:\Users\Ann Smith\a.ork)")),
              QStringLiteral(R"(\\?\~\a.ork)"));
}

TEST(PersonalPaths, TheLongestDirectoryIsReplacedFirst)
{
    // The temporary directory in the home directory, and the other way round.
    EXPECT_EQ(annsWindows().replaceIn(
                  QStringLiteral("C:/Users/Ann Smith/AppData/Local/Temp/a C:/Users/Ann Smith/b")),
              QStringLiteral("<temporary directory>/a ~/b"));
    const PersonalPaths inTemporary(
        {.home = QStringLiteral("/tmp/ann"), .temporary = QStringLiteral("/tmp")},
        Qt::CaseSensitive);
    EXPECT_EQ(inTemporary.replaceIn(QStringLiteral("/tmp/ann/a /tmp/b")),
              QStringLiteral("~/a <temporary directory>/b"));
}

TEST(PersonalPaths, EitherSeparatorIsFoundAlsoDoubled)
{
    const PersonalPaths paths = annsWindows();
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"("C:\Users\Ann Smith\a.ork")")),
              QStringLiteral(R"("~\a.ork")"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"("C:\\Users\\Ann Smith\\a.ork")")),
              QStringLiteral(R"("~\\a.ork")"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"("C:\\\\Users\\\\Ann Smith\\\\a.ork")")),
              QStringLiteral(R"("~\\\\a.ork")"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"(C:\Users/Ann Smith\AppData/Local\\Temp\a)")),
              QStringLiteral(R"(<temporary directory>\a)"));
    EXPECT_EQ(annsLinux().replaceIn(QStringLiteral("/home//ann//a")), QStringLiteral("~//a"));
}

TEST(PersonalPaths, PercentEncodedDirectoriesOfUrlsAreFound)
{
    const PersonalPaths paths = annsWindows();
    EXPECT_EQ(paths.replaceIn(QStringLiteral("file:///C:/Users/Ann%20Smith/a%20b.ork")),
              QStringLiteral("file:///~/a%20b.ork"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral("?path=C%3A%5cUsers%5CAnn%20Smith%5Ca.ork")),
              QStringLiteral("?path=~%5Ca.ork"));
    EXPECT_EQ(annsLinux().replaceIn(QStringLiteral("file:///home/ann/a.ork?x=%2Fhome%2Fann%2Fb")),
              QStringLiteral("file://~/a.ork?x=~%2Fb"));
}

TEST(PersonalPaths, AccentsAreFoundComposedDecomposedAndEncoded)
{
    const QString composed   = QStringLiteral("/Users/J\u00F6rg");
    const QString decomposed = QStringLiteral("/Users/Jo\u0308rg");
    for (const QString& home : {composed, decomposed})
    {
        const PersonalPaths paths({.home = home, .temporary = QString()}, Qt::CaseInsensitive);
        for (const QString& written : {composed, decomposed, composed.toUpper()})
        {
            EXPECT_EQ(paths.replaceIn(written + QStringLiteral("/a")), QStringLiteral("~/a"));
            EXPECT_EQ(paths.replaceIn(QUrl::fromLocalFile(written + QStringLiteral("/a"))
                                          .toString(QUrl::FullyEncoded)),
                      QStringLiteral("file://~/a"))
                << written.toStdString();
        }
    }
}

TEST(PersonalPaths, CapitalsAreToldApartOnlyWhereTheFileSystemDoes)
{
    EXPECT_EQ(annsWindows().replaceIn(QStringLiteral(R"(c:\users\ANN SMITH\a.ork)")),
              QStringLiteral(R"(~\a.ork)"));
    EXPECT_EQ(annsLinux().replaceIn(QStringLiteral("/home/Ann/a.ork")),
              QStringLiteral("/home/Ann/a.ork"));
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    EXPECT_EQ(PersonalPaths::kFileNames, Qt::CaseInsensitive);
#else
    EXPECT_EQ(PersonalPaths::kFileNames, Qt::CaseSensitive);
#endif
}

TEST(PersonalPaths, TheShortNameThatTheTemporaryDirectoryHasIsFound)
{
    const PersonalPaths paths = annsWindows();
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"(C:\Users\ANNSMI~1\AppData\Local\Temp\a)")),
              QStringLiteral(R"(<temporary directory>\a)"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"(C:\Users\ANNSMI~1\Rockets\a.ork)")),
              QStringLiteral(R"(~\Rockets\a.ork)"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral(R"(C:\Users\ANNSMI~10\a.ork)")),
              QStringLiteral(R"(C:\Users\ANNSMI~10\a.ork)"));
    // A temporary directory elsewhere says nothing of the home directory.
    const PersonalPaths elsewhere(
        {.home             = QStringLiteral("C:/Users/Ann Smith"),
         .temporary        = QStringLiteral("D:/Temporary/Of Ann/Files"),
         .temporaryAsNamed = QStringLiteral(R"(D:\TEMPOR~1\OFANN~1\Files)")},
        Qt::CaseInsensitive);
    EXPECT_EQ(elsewhere.replaceIn(QStringLiteral(R"(D:\TEMPOR~1\b D:\TEMPOR~1\OFANN~1\Files\a)")),
              QStringLiteral(R"(D:\TEMPOR~1\b <temporary directory>\a)"));
}

TEST(PersonalPaths, TheUsersRemovableMediaAreReplaced)
{
    const PersonalPaths paths = annsLinux();
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/run/media/ann/STICK/a.ork")),
              QStringLiteral("<removable media>/STICK/a.ork"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/media/ann/STICK/a.ork")),
              QStringLiteral("<removable media>/STICK/a.ork"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/media/cdrom/a.ork")),
              QStringLiteral("/media/cdrom/a.ork"));
}

/// Whether @p paths leave nothing of the name "ann" in @p text.
[[nodiscard]] bool hidesAnn(const PersonalPaths& paths, const QString& text)
{
    return !paths.replaceIn(text).contains(QStringLiteral("ann"), Qt::CaseInsensitive);
}

TEST(PersonalPaths, TheHomeDirectoryUnderAnotherRootIsReplaced)
{
    // /home can be a link to /var/home, and a message may name either.
    const PersonalPaths paths(
        {.home = QStringLiteral("/var/home/ann"), .temporary = QStringLiteral("/tmp")},
        Qt::CaseSensitive);
    EXPECT_EQ(
        paths.replaceIn(QStringLiteral("[/home/ann/Rockets/a.ork] [/var/home/ann/Rockets/b.ork]")),
        QStringLiteral("[~/Rockets/a.ork] [~/Rockets/b.ork]"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/home/anna/a.ork /home/bob")),
              QStringLiteral("/home/anna/a.ork /home/bob"));

    // A moved folder of Windows, a path without its drive, an administrator's share and the Linux
    // in Windows.
    const PersonalPaths windows = annsWindows();
    EXPECT_EQ(windows.replaceIn(QStringLiteral(R"(D:\Users\Ann Smith\Documents\a.ork)")),
              QStringLiteral(R"(D:~\Documents\a.ork)"));
    EXPECT_EQ(windows.replaceIn(QStringLiteral(R"("\Users\Ann Smith\a.ork")")),
              QStringLiteral(R"("~\a.ork")"));
    EXPECT_TRUE(hidesAnn(windows, QStringLiteral(R"(\\pc\C$\Users\Ann Smith\a.ork)")));
    EXPECT_TRUE(hidesAnn(windows, QStringLiteral("/mnt/c/Users/Ann Smith/a.ork")));
    EXPECT_TRUE(hidesAnn(windows, QStringLiteral(R"(D:\Users\ANNSMI~1\a.ork)")));

    // A home directory on a server, also by the server's longer name.
    const PersonalPaths server(
        {.home = QStringLiteral("//server/homes/ann"), .temporary = QString()},
        Qt::CaseInsensitive);
    EXPECT_EQ(server.replaceIn(QStringLiteral(R"(\\?\UNC\server\homes\ann\a.ork)")),
              QStringLiteral(R"(\\?\UNC\server~\a.ork)"));
    EXPECT_TRUE(hidesAnn(server, QStringLiteral(R"(\\SERVER.corp.local\homes\ann\a.ork)")));
}

TEST(PersonalPaths, TheUsersDirectoryAroundAHomeDirectoryIsReplaced)
{
    // The portable home directory of an AppImage, a file beside it.
    const PersonalPaths paths({.home = QStringLiteral("/var/home/ann/Apps/QtRocket.AppImage.home"),
                               .temporary = QStringLiteral("/tmp")},
                              Qt::CaseSensitive);
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/var/home/ann/Apps/QtRocket.AppImage.home/a.ork "
                                             "/home/ann/Documents/b.ork /var/home/ann/c.ork")),
              QStringLiteral("~/a.ork ~/Documents/b.ork ~/c.ork"));
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/run/media/ann/STICK/a.ork")),
              QStringLiteral("<removable media>/STICK/a.ork"));
    // Home directories one folder deeper than usual: the user's own is replaced all the same.
    const PersonalPaths deeper(
        {.home = QStringLiteral("/home/staff/ann"), .temporary = QStringLiteral("/tmp")},
        Qt::CaseSensitive);
    EXPECT_EQ(deeper.replaceIn(QStringLiteral("/home/staff/ann/a.ork /run/media/ann/b.ork")),
              QStringLiteral("~/a.ork <removable media>/b.ork"));
}

TEST(PersonalPaths, WhatTheClassSaysIsNotReplacedStays)
{
    const PersonalPaths paths = annsLinux();
    for (const QString& text :
         {QStringLiteral("user ann"), QStringLiteral("ann/Rockets/a.ork"),
          QStringLiteral("/data/ann/a.ork"),
          QStringLiteral("/run/user/1000/gvfs/smb-share:server=nas,user=ann/a.ork"),
          QStringLiteral("/home/./ann/a.ork"), QStringLiteral("/home/bob/../ann/a.ork"),
          QStringLiteral("/home/bob/a.ork"), QStringLiteral("/home/ann\u6587\u4EF6"),
          QStringLiteral("%252Fhome%252Fann")})
    {
        EXPECT_EQ(paths.replaceIn(text), text);
    }
    EXPECT_EQ(annsWindows().replaceIn(QStringLiteral(R"(C:\Users\Ann Smith.CORP\a.ork)")),
              QStringLiteral(R"(C:\Users\Ann Smith.CORP\a.ork)"));
}

TEST(PersonalPaths, ALongNameRaisesNoError)
{
    // The internal error dialog needs this class.
    const QString       longName = QStringLiteral("C:/Users/") + QString(400, QChar(0x6587));
    const PersonalPaths paths({.home = longName, .temporary = QStringLiteral("C:/Temp")},
                              Qt::CaseInsensitive);
    EXPECT_EQ(paths.replaceIn(longName + QStringLiteral("/a.ork C:/Temp/b")),
              QStringLiteral("~/a.ork <temporary directory>/b"));
    // Longer than a file system has it, and than a regular expression can be: nothing is replaced.
    const PersonalPaths tooLong({.home = QStringLiteral("C:/Users/") + QString(4000, QChar(0x6587)),
                                 .temporary = QStringLiteral("C:/Temp")},
                                Qt::CaseInsensitive);
    EXPECT_EQ(tooLong.replaceIn(QStringLiteral("C:/Temp/b")), QStringLiteral("C:/Temp/b"));
}

TEST(PersonalPaths, AnEmptyARootAndARelativeDirectoryReplaceNothing)
{
    const QString text = QStringLiteral(R"(/ C:/ C:\a /a/b home/ann //)");
    for (const QString& directory :
         {QString(), QStringLiteral("/"), QStringLiteral("//"), QStringLiteral("C:/"),
          QStringLiteral("C:"), QStringLiteral(R"(C:\)"), QStringLiteral("home/ann"),
          QStringLiteral(".")})
    {
        const PersonalPaths paths({.home = directory, .temporary = directory});
        EXPECT_EQ(paths.replaceIn(text), text) << directory.toStdString();
    }
}

TEST(PersonalPaths, ASeparatorAtTheEndOfADirectoryChangesNothing)
{
    const PersonalPaths paths(
        {.home = QStringLiteral("/home/ann/"), .temporary = QStringLiteral("/tmp//")},
        Qt::CaseSensitive);
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/home/ann/a /tmp/b")),
              QStringLiteral("~/a <temporary directory>/b"));
}

TEST(PersonalPaths, ANameWithMarksOfARegularExpressionIsTakenAsItIs)
{
    const PersonalPaths paths({.home = QStringLiteral("/home/a.n+n(1)"), .temporary = QString()},
                              Qt::CaseSensitive);
    EXPECT_EQ(paths.replaceIn(QStringLiteral("/home/a.n+n(1)/x /home/abn+n(1)/x")),
              QStringLiteral("~/x /home/abn+n(1)/x"));
}

TEST(PersonalPaths, ATextThatIsNoUtf16IsSearchedAllTheSame)
{
    // A lone surrogate, which a regular expression refuses (Qt 6.12.1's toUtf8() leaves it out).
    const QString text = annsLinux().replaceIn(QChar(0xD800) + QStringLiteral("/home/ann/a"));
    EXPECT_TRUE(text.endsWith(QStringLiteral("~/a"))) << text.toStdString();
    EXPECT_FALSE(text.contains(QStringLiteral("ann")));
}

TEST(PersonalPaths, TheCanonicalSpellingIsReplacedToo)
{
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   real = directory.resolve("real");
    const std::filesystem::path   link = directory.resolve("link");
    std::filesystem::create_directories(real);
    std::error_code error;
    std::filesystem::create_directory_symlink(real, link, error);
    if (error)
    {
        GTEST_SKIP() << "no symbolic links here: " << error.message();
    }
    // On Windows the temporary directory may have a short name (CI's, C:\Users\RUNNER~1), which
    // QFileInfo keeps and the file system does not.
    const PersonalPaths paths({.home = QtStrings::fromPath(link), .temporary = QString()});
    const QString       canonical = QtStrings::fromPath(std::filesystem::canonical(real));
    EXPECT_EQ(paths.replaceIn(QtStrings::fromPath(link)), QStringLiteral("~"));
    EXPECT_EQ(paths.replaceIn(canonical), QStringLiteral("~"));
    EXPECT_EQ(paths.replaceIn(QDir::fromNativeSeparators(canonical)), QStringLiteral("~"));
}

TEST(PersonalPaths, TheCanonicalSpellingOfTheTemporaryDirectoryIsReplacedToo)
{
    const QtRocket::Test::TempDir directory;
    const QString                 named = QtStrings::fromPath(directory.path());
    const PersonalPaths           paths({.home = QString(), .temporary = named});
    const QString                 replaced = paths.replaceIn(named);
    EXPECT_NE(replaced, named);
    const QFileInfo info(named);
    for (const QString& spelling :
         {info.canonicalFilePath(),
          QtStrings::fromPath(std::filesystem::canonical(directory.path()))})
    {
        EXPECT_EQ(paths.replaceIn(spelling), replaced) << spelling.toStdString();
    }
}

TEST(PersonalPaths, ThisComputersHomeDirectoryIsReplaced)
{
    const PersonalPaths paths = PersonalPaths::ofThisComputer();
    const QString       home  = QDir::homePath();
    // A root home directory names nobody.
    const QString replaced = QDir(home).isRoot() ? home : QStringLiteral("~");
    EXPECT_EQ(paths.replaceIn(home), replaced);
    EXPECT_EQ(paths.replaceIn(QDir::toNativeSeparators(home)), QDir::toNativeSeparators(replaced));
}

TEST(PersonalPaths, ThisComputersTemporaryDirectoryIsReplaced)
{
    const PersonalPaths paths = PersonalPaths::ofThisComputer();
    // As Qt names it and as the environment does, which on Windows may be a short name.
    const QString temporary = paths.replaceIn(QDir::tempPath());
    EXPECT_FALSE(temporary.contains(QChar(u'/'))) << temporary.toStdString();
    std::error_code             error;
    const std::filesystem::path named = std::filesystem::temp_directory_path(error);
    ASSERT_FALSE(error) << error.message();
    EXPECT_FALSE(paths.replaceIn(QtStrings::fromPath(named)).contains(QStringLiteral("~1")));
}

}  // namespace

}  // namespace QtRocket::Gui
