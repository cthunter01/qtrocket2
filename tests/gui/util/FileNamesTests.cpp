// The file names of OpenRocket's file questions (FileHelper): the forced extension, Java's
// absolute path, the questions' name filters and whether a chosen file can be read.

#include "QtRocket/gui/util/FileNames.h"

#include <filesystem>
#include <fstream>
#include <ios>

#include <QChar>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/FileIo.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using FileNamesTest = Test::GuiTest;

/// FileHelper.forceExtension(@p file, "ork").
[[nodiscard]] std::filesystem::path forceOrk(const std::filesystem::path& file)
{
    return FileNames::forceExtension(file, QStringLiteral("ork"));
}

/// FileHelper.forceExtension(@p file, "csv").
[[nodiscard]] std::filesystem::path forceCsv(const std::filesystem::path& file)
{
    return FileNames::forceExtension(file, QStringLiteral("csv"));
}

/// The patterns of the image filter @p filter, "Image files (<patterns>)"; empty when it is
/// none.
[[nodiscard]] QStringList imageFilterPatterns(const QString& filter)
{
    const QString prefix = QStringLiteral("Image files (");
    if (!filter.startsWith(prefix) || !filter.endsWith(QChar(u')')))
    {
        ADD_FAILURE() << "not an image filter: " << filter.toStdString();
        return {};
    }
    return filter.mid(prefix.size(), filter.size() - prefix.size() - 1)
        .split(QChar(u' '), Qt::SkipEmptyParts);
}

/// The suffixes of OpenRocket's image filter (JDK 17's ImageIO readers) whose formats Qt reads,
/// as imageFilter() lists them, in Java's order.
[[nodiscard]] QStringList expectedDecalPatterns()
{
    const QStringList readable = imageFilterPatterns(FileNames::imageFilter());
    QStringList       expected;
    for (const char* const suffix : {"bmp", "gif", "jpeg", "jpg", "png", "tif", "tiff", "wbmp"})
    {
        const QString pattern = QStringLiteral("*.") + QString::fromLatin1(suffix);
        if (readable.contains(pattern))
        {
            expected.append(pattern);
        }
    }
    return expected;
}

}  // namespace

TEST_F(FileNamesTest, ForcesTheExtensionAsFileHelperDoes)
{
    // Moved here with the function from DocumentFileOperationsTests (the design files' "ork").
    // FileHelper.forceExtension(file, "ork"), the Java probe's FORCE lines (/d is the directory).
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path&  d = directory.path();
    EXPECT_EQ(forceOrk(d / "x"), d / "x.ork");
    EXPECT_EQ(forceOrk(d / "x.ork"), d / "x.ork");
    EXPECT_EQ(forceOrk(d / "x.ORK"), d / "x.ORK");
    EXPECT_EQ(forceOrk(d / "x.Ork"), d / "x.Ork");
    EXPECT_EQ(forceOrk(d / "x.ork.gz"), d / "x.ork.gz.ork");
    EXPECT_EQ(forceOrk(d / "x.ORK.GZ"), d / "x.ORK.GZ.ork");
    EXPECT_EQ(forceOrk(d / "x.v2"), d / "x.v2.ork");
    EXPECT_EQ(forceOrk(d / ".ork"), d / ".ork.ork");
    EXPECT_EQ(forceOrk(d / "x."), d / "x..ork");
    EXPECT_EQ(forceOrk(d / "x..ork"), d / "x..ork");
    EXPECT_EQ(forceOrk(d / ".hidden"), d / ".hidden.ork");
    EXPECT_EQ(forceOrk(d / "x.rkt"), d / "x.rkt.ork");
    EXPECT_EQ(forceOrk(d / "x.orkk"), d / "x.orkk.ork");
    EXPECT_EQ(forceOrk(d / "x .ork"), d / "x .ork");
    EXPECT_EQ(forceOrk(d / "a.b.c"), d / "a.b.c.ork");
    // Java lowercases the extension in Locale.ENGLISH: the Kelvin sign is a 'k'; the dotted
    // capital I is not an 'o'.
    const std::filesystem::path kelvin = d / QtStrings::toPath(QStringLiteral(u"x.or\u212A"));
    EXPECT_EQ(forceOrk(kelvin), kelvin);
    EXPECT_EQ(forceOrk(d / QtStrings::toPath(QStringLiteral(u"x.\u0130RK"))),
              d / QtStrings::toPath(QStringLiteral(u"x.\u0130RK.ork")));
    EXPECT_EQ(forceOrk(d / QtStrings::toPath(QStringLiteral(u"\u00E9t\u00E9.ork"))),
              d / QtStrings::toPath(QStringLiteral(u"\u00E9t\u00E9.ork")));
    // A dot in the directory is no extension; an extension given with its dot is added as it is.
    EXPECT_EQ(forceOrk(d / "d.dir" / "x"), d / "d.dir" / "x.ork");
    EXPECT_EQ(FileNames::forceExtension(d / "x", QStringLiteral(".ork")), d / "x.ork");
    // A relative file: unchanged with the extension, else made absolute as Java's
    // File.getAbsolutePath() makes it.
    EXPECT_EQ(forceOrk("x.ork"), std::filesystem::path("x.ork"));
    EXPECT_EQ(forceOrk("x"), std::filesystem::current_path() / "x.ork");
}

TEST_F(FileNamesTest, ForcesTheCsvExtension)
{
    // Moved here with the function from FreeformFinSetConfigTests (the fin points' export), in a
    // directory of an absolute path: FreeformFinSetConfig's own copy kept a relative path
    // relative, where Java's (and now this one) makes it absolute (the test above).
    // FileHelper.forceExtension(): unless the name ends with ".csv" (ignoring case).
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   dir = directory.path() / "dir";
    EXPECT_EQ(forceCsv(dir / "fin"), dir / "fin.csv");
    EXPECT_EQ(forceCsv(dir / "fin.CSV"), dir / "fin.CSV");
    EXPECT_EQ(forceCsv(dir / "a.b.csv"), dir / "a.b.csv");
    EXPECT_EQ(forceCsv(dir / "fin.txt"), dir / "fin.txt.csv");
    // A name that starts with its only dot has no extension.
    EXPECT_EQ(forceCsv(dir / ".csv"), dir / ".csv.csv");
    // The forced name of a relative file, made absolute.
    EXPECT_EQ(forceCsv(pathFromUtf8("dir/fin")),
              (std::filesystem::current_path() / pathFromUtf8("dir/fin.csv")).make_preferred());
    EXPECT_EQ(forceCsv(pathFromUtf8("dir/fin.csv")), pathFromUtf8("dir/fin.csv"));
}

TEST_F(FileNamesTest, MakesAFileAbsoluteAsJavasFileDoes)
{
    // File.getAbsolutePath(): resolved against the current directory, nothing of the name
    // changed (no dots or spaces dropped), with the platform's separators.
    EXPECT_EQ(FileNames::absoluteFile(pathFromUtf8("designs/x .ork.")),
              (std::filesystem::current_path() / pathFromUtf8("designs/x .ork.")).make_preferred());
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   absolute = directory.path() / "x.ork";
    EXPECT_EQ(FileNames::absoluteFile(absolute), std::filesystem::path(absolute).make_preferred());
}

TEST_F(FileNamesTest, AFileCanBeOpenedForReadingWhenItIsAFileThatOpens)
{
    // Java's FileInputStream (BasicFrame.open()'s "File not found"): File > Open's rule and the
    // custom expressions' Import's (OpenRocket bug 154, its GUI part).
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.path() / "design.ork";
    {
        std::ofstream stream(file, std::ios::binary);
        stream << "not a design";
    }
    EXPECT_TRUE(FileNames::canOpenForReading(file));
    EXPECT_FALSE(FileNames::canOpenForReading(directory.path() / "missing.ork"));
    EXPECT_FALSE(FileNames::canOpenForReading(directory.path()));
}

TEST_F(FileNamesTest, TheCsvQuestionsFiltersAreFileHelpersAndSwingsAcceptAllFilter)
{
    // FileHelper.CSV_FILTER and Swing's FileChooser.acceptAllFileFilterText, as Qt name filters.
    EXPECT_EQ(FileNames::csvFilter(), QStringLiteral("Comma Separated Files (*.csv)"));
    EXPECT_EQ(FileNames::allFilesFilter(), QStringLiteral("All Files (*)"));
}

TEST_F(FileNamesTest, TheDesignFiltersSpellOutTheirPatternsWithoutRasAeros)
{
    // FileHelper.ALL_DESIGNS_FILTER (".ork", ".ork.gz", ".rkt", ".rkt.gz", ".CDX1", ".CDX1.gz")
    // and ROCKSIM_DESIGN_FILTER (".rkt", ".rkt.gz") as Qt name filters: the texts of
    // messages.properties before their brackets, then every pattern the filter takes, without
    // RASAero's *.CDX1, which QtRocket does not read.
    EXPECT_EQ(FileNames::allDesignsFilter(),
              QStringLiteral("All rocket designs (*.ork *.ork.gz *.rkt *.rkt.gz)"));
    EXPECT_EQ(FileNames::rockSimDesignFilter(), QStringLiteral("RockSim designs (*.rkt *.rkt.gz)"));
}

TEST_F(FileNamesTest, TheSvgAndPdfFiltersAreFileHelpers)
{
    // FileHelper.SVG_FILTER and PDF_FILTER, as Qt name filters.
    EXPECT_EQ(FileNames::svgFilter(), QStringLiteral("SVG files (*.svg)"));
    EXPECT_EQ(FileNames::pdfFilter(), QStringLiteral("PDF files (*.pdf)"));
}

TEST_F(FileNamesTest, TheImageFilterListsTheFormatsQtReads)
{
    // Moved here with the function from CustomFinImporterTests (the fin import's image file).
    // FileHelper.getImageFileFilter(): "Image files" and the readers' suffixes, sorted.
    const QString filter = FileNames::imageFilter();
    ASSERT_TRUE(filter.startsWith(QStringLiteral("Image files ("))) << filter.toStdString();
    ASSERT_TRUE(filter.endsWith(QChar(u')')));
    const QStringList patterns =
        filter.mid(13, filter.size() - 14).split(QChar(u' '), Qt::SkipEmptyParts);
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.png")));
    // The decal fixtures' formats (tests/data/decals), which every platform's Qt reads.
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.jpg")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.jpeg")));
    EXPECT_TRUE(patterns.contains(QStringLiteral("*.gif")));
    QStringList sorted = patterns;
    sorted.sort();
    sorted.removeDuplicates();
    EXPECT_EQ(patterns, sorted);
    EXPECT_EQ(patterns.filter(QStringLiteral("*.")).size(), patterns.size());
    EXPECT_EQ(filter, filter.toLower().replace(0, 1, QChar(u'I')));
}

TEST_F(FileNamesTest, TheDecalFilterListsTheFormatsOpenRocketReadsToo)
{
    // DecalModel.java:115: FileHelper.getImageFileFilter(), whose suffixes are JDK 17's ImageIO
    // readers'; of them the formats Qt reads, so that a chosen decal is one OpenRocket shows.
    const QStringList patterns = imageFilterPatterns(FileNames::decalImageFilter());
    EXPECT_EQ(patterns, expectedDecalPatterns());
    // Every platform's Qt reads these (the decal fixtures' formats and BMP).
    EXPECT_EQ(patterns.mid(0, 5), QStringList({QStringLiteral("*.bmp"), QStringLiteral("*.gif"),
                                               QStringLiteral("*.jpeg"), QStringLiteral("*.jpg"),
                                               QStringLiteral("*.png")}));
    // No format only Qt's plugins read.
    EXPECT_FALSE(patterns.contains(QStringLiteral("*.svg")));
    EXPECT_FALSE(patterns.contains(QStringLiteral("*.webp")));
    EXPECT_FALSE(patterns.contains(QStringLiteral("*.ico")));
}

TEST_F(FileNamesTest, ThePngFilterIsFileHelpers)
{
    // FileHelper.PNG_FILTER: the plots' and, from Milestone 5, the design view's images.
    EXPECT_EQ(FileNames::pngFilter(), QStringLiteral("PNG image (*.png)"));
}

}  // namespace QtRocket::Gui
