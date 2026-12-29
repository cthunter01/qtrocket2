// The PDF of the printed pages (print/PdfDocument): its pages' size, its metadata, viewer
// preferences and fonts, read back from the bytes (PdfReadback), what a page starts from, what is
// refused, and the file, which a failure leaves as it was (OpenRocket bug 250). OpenRocket has no
// test of PrintController. Qt's bytes hold the time and a random id, so nothing compares them.

#include "QtRocket/gui/print/PdfDocument.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QBrush>
#include <QByteArray>
#include <QColor>
#include <QFont>
#include <QImage>
#include <QPaintDevice>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QTransform>
#include <Qt>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PdfText.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "TestTempDir.h"
#include "print/HandMadePdf.h"
#include "print/PdfReadback.h"

namespace QtRocket::Gui
{

namespace
{

using PdfDocumentTest = Gui::Test::GuiTest;
using Gui::Test::HandMadePdf;
using Gui::Test::PdfReadback;

constexpr PageSize kLetter{.width = 612.0F, .height = 792.0F, .rotation = 0};

/// What a reader is to do with the page, as OpenRocket's PDF has it.
[[nodiscard]] const std::map<std::string, std::string>& viewerPreferences()
{
    static const std::map<std::string, std::string> kPreferences{{"PickTrayByPDFSize", "true"},
                                                                 {"PrintScaling", "None"}};
    return kPreferences;
}

/// A document of pages of @p size, or null after a failure.
[[nodiscard]] std::unique_ptr<PdfDocument> documentOf(const PageSize& size,
                                                      const QString&  title = {})
{
    Result<std::unique_ptr<PdfDocument>> document = PdfDocument::create(size, title);
    if (!document.has_value())
    {
        ADD_FAILURE() << document.error().toString();
        return nullptr;
    }
    return std::move(*document);
}

/// Begins @p count pages of @p document.
void beginPages(PdfDocument& document, int count)
{
    for (int page = 0; page < count; ++page)
    {
        const Result<void> begun = document.beginPage();
        EXPECT_TRUE(begun.has_value());
    }
}

/// The bytes of @p document, finished; none after a failure.
[[nodiscard]] std::vector<std::byte> finished(PdfDocument& document)
{
    Result<std::vector<std::byte>> bytes = document.finish();
    if (!bytes.has_value())
    {
        ADD_FAILURE() << bytes.error().toString();
        return {};
    }
    return std::move(*bytes);
}

/// The PDF @p pdf read back, or an empty one after a failure.
[[nodiscard]] PdfReadback readBack(std::span<const std::byte> pdf)
{
    Result<PdfReadback> read = PdfReadback::read(pdf);
    if (!read.has_value())
    {
        ADD_FAILURE() << read.error().toString();
        return {};
    }
    return std::move(*read);
}

/// readBack() of the text @p pdf.
[[nodiscard]] PdfReadback readBack(const QByteArray& pdf)
{
    return readBack(std::as_bytes(std::span<const char>(pdf)));
}

/// The fonts, or null after a failure.
[[nodiscard]] const PdfFonts* pdfFonts()
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return nullptr;
    }
    return &*fonts;
}

/// Draws a text of each face on the page of @p document.
void drawATextOfEachFace(PdfDocument& document)
{
    const PdfFonts* const fonts = pdfFonts();
    if (fonts == nullptr)
    {
        return;
    }
    const PdfText text(*fonts);
    text.draw(document.painter(), QPointF(72, 72), 0.0, QStringLiteral("Altitude"),
              {.face = PdfFonts::Face::SANS});
    text.draw(document.painter(), QPointF(72, 100), 0.0, QStringLiteral("Altitude"),
              {.face = PdfFonts::Face::SERIF});
}

/// The families of the PostScript names @p names, in lower case: without the style a platform
/// appends ("DejaVuSans-Book", "DejaVuSans,Bold").
[[nodiscard]] std::set<std::string> familiesOf(const std::set<std::string>& names)
{
    std::set<std::string> families;
    for (const std::string& name : names)
    {
        families.insert(Strings::toLower(name.substr(0, name.find_first_of("-,"))));
    }
    return families;
}

/// A PDF as QPdfWriter alone writes it: a finished document without the update that adds the
/// viewer preferences.
[[nodiscard]] QByteArray pdfOfQt()
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    if (document == nullptr)
    {
        return {};
    }
    beginPages(*document, 2);
    const std::string file = bytesToString(finished(*document));
    // The first end of the file is Qt's, the last the update's.
    constexpr std::string_view kEnd = "%%EOF\n";
    const std::size_t          end  = file.find(kEnd);
    EXPECT_NE(end, file.rfind(kEnd));
    return QByteArray::fromStdString(file.substr(0, end + kEnd.size()));
}

/// @p pdf with the viewer preferences, or nothing after a failure.
[[nodiscard]] QByteArray updated(std::string_view pdf)
{
    const Result<QByteArray> result =
        PdfDocument::withViewerPreferences(QByteArray::fromStdString(std::string(pdf)));
    if (!result.has_value())
    {
        ADD_FAILURE() << result.error().toString();
        return {};
    }
    return *result;
}

/// Expects @p pdf to be refused by withViewerPreferences() with a message that holds @p reason.
void expectRefused(std::string_view pdf, std::string_view reason)
{
    const Result<QByteArray> result =
        PdfDocument::withViewerPreferences(QByteArray::fromStdString(std::string(pdf)));
    ASSERT_FALSE(result.has_value()) << reason;
    EXPECT_EQ(result.error().code, ErrorCode::PARSE);
    EXPECT_NE(result.error().message.find(std::format("The PDF cannot be added to: {}", reason)),
              std::string::npos)
        << result.error().message << ", not " << reason;
}

/// @p text with its first @p before replaced by @p after.
[[nodiscard]] std::string replaced(std::string text, std::string_view before,
                                   std::string_view after)
{
    const std::size_t place = text.find(before);
    if (place == std::string::npos)
    {
        ADD_FAILURE() << before << " is not there";
        return text;
    }
    return text.replace(place, before.size(), after);
}

/// The names in the directory @p directory.
[[nodiscard]] std::set<std::string> namesIn(const std::filesystem::path& directory)
{
    std::set<std::string> names;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory))
    {
        names.insert(pathToUtf8(entry.path().filename()));
    }
    return names;
}

/// The file @p path as text, or a note that it cannot be read.
[[nodiscard]] std::string contentOf(const std::filesystem::path& path)
{
    return readTextFile(path).value_or("(cannot be read)");
}

/// Expects a document of two pages of @p size to have their MediaBox exactly.
void expectTheSizeExactly(const PageSize& size, const std::string& name)
{
    const std::unique_ptr<PdfDocument> document = documentOf(size);
    ASSERT_NE(document, nullptr) << name;
    beginPages(*document, 2);
    const PdfReadback pdf = readBack(finished(*document));
    ASSERT_EQ(pdf.pageCount(), 2) << name;
    const PdfReadback::Box box{0.0, 0.0, static_cast<double>(size.width),
                               static_cast<double>(size.height)};
    EXPECT_EQ(pdf.mediaBox(0), box) << name;
    EXPECT_EQ(pdf.mediaBox(1), box) << name;
    EXPECT_FALSE(pdf.rotate(0).has_value() || pdf.rotate(1).has_value()) << name;
    EXPECT_FALSE(pdf.cropBox(0).has_value() || pdf.cropBox(1).has_value()) << name;
}

TEST_F(PdfDocumentTest, APageIsExactlyThePaper)
{
    for (const PaperSize paper : kAllPaperSizes)
    {
        for (const PaperOrientation orientation : kAllPaperOrientations)
        {
            expectTheSizeExactly(
                orient(orientation, paperPageSize(paper)),
                std::format("{} {}", paperSizeName(paper), paperOrientationName(orientation)));
        }
    }
}

TEST_F(PdfDocumentTest, ThePagesAreTheOnesBegun)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    EXPECT_EQ(document->pageCount(), 0);
    beginPages(*document, 3);
    EXPECT_EQ(document->pageCount(), 3);
    EXPECT_EQ(readBack(finished(*document)).pageCount(), 3);
    EXPECT_EQ(document->pageCount(), 3);
}

TEST_F(PdfDocumentTest, ADocumentWithoutAPageHasABlankOne)
{
    // PrintController.java:163-166.
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    const PdfReadback pdf = readBack(finished(*document));
    ASSERT_EQ(pdf.pageCount(), 1);
    EXPECT_EQ(pdf.mediaBox(0), (PdfReadback::Box{0, 0, 612, 792}));
    EXPECT_TRUE(pdf.fontNames().empty());
    EXPECT_EQ(pdf.viewerPreferences(), viewerPreferences());
}

TEST_F(PdfDocumentTest, TheInformationNamesTheDesignAndQtRocket)
{
    const QString title = QStringLiteral("Fus\u00e9e (\u4e2d\u6587 \\ \U0001F680) 1/2");
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter, title);
    ASSERT_NE(document, nullptr);
    const PdfReadback pdf = readBack(finished(*document));
    EXPECT_EQ(pdf.title(), title);
    EXPECT_EQ(pdf.creator(), BuildInfo::versionText());
    EXPECT_TRUE(pdf.producer().startsWith(QStringLiteral("Qt"))) << pdf.producer().toStdString();
}

TEST_F(PdfDocumentTest, AReaderPrintsThePagesWithoutScaling)
{
    // PrintController.java:84-85. This Qt's file takes the preferences, in a section of its own.
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    beginPages(*document, 1);
    const PdfReadback pdf = readBack(finished(*document));
    EXPECT_EQ(pdf.viewerPreferences(), viewerPreferences());
    EXPECT_EQ(pdf.sectionCount(), 2);
}

TEST_F(PdfDocumentTest, TheTextsAreInTheBundledFontsAlone)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    beginPages(*document, 1);
    drawATextOfEachFace(*document);
    EXPECT_EQ(familiesOf(readBack(finished(*document)).fontNames()),
              (std::set<std::string>{"dejavusans", "dejavuserif"}));
}

TEST_F(PdfDocumentTest, PathsAndTextsAreNoPictures)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    beginPages(*document, 1);
    QPainter& painter = document->painter();
    painter.fillRect(QRectF(72, 72, 100, 50), QColor(0, 128, 255, 128));
    painter.drawEllipse(QRectF(72, 200, 100, 50));
    drawATextOfEachFace(*document);
    EXPECT_EQ(readBack(finished(*document)).imageCount(), 0);
}

TEST_F(PdfDocumentTest, APictureWithItsMaskIsOnePicture)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    beginPages(*document, 1);
    QImage picture(8, 8, QImage::Format_ARGB32);
    picture.fill(QColor(255, 0, 0, 128));
    document->painter().drawImage(QRectF(72, 72, 100, 100), picture);
    EXPECT_EQ(readBack(finished(*document)).imageCount(), 1);
}

TEST_F(PdfDocumentTest, EveryPageStartsFromThePointsOfItsTopLeft)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    beginPages(*document, 1);
    QPainter&    painter = document->painter();
    const QPen   pen     = painter.pen();
    const QFont  font    = painter.font();
    const double opacity = painter.opacity();
    painter.setClipRect(QRectF(10, 10, 20, 20));
    painter.translate(50, 70);
    painter.rotate(30);
    painter.setPen(QPen(Qt::red, 7));
    painter.setBrush(Qt::green);
    painter.setFont(QFont(QStringLiteral("Some Family"), 40));
    painter.setOpacity(0.5);

    beginPages(*document, 1);
    ASSERT_EQ(&document->painter(), &painter);
    // 72 points are an inch, 1200 units of the device; y points down.
    const QPointF inch = painter.deviceTransform().map(QPointF(72, 144));
    EXPECT_NEAR(inch.x(), 1200, 1e-9);
    EXPECT_NEAR(inch.y(), 2400, 1e-9);
    EXPECT_EQ(painter.deviceTransform().map(QPointF(0, 0)), QPointF(0, 0));
    // The device is the whole sheet, without a margin that would move the origin.
    EXPECT_EQ(painter.device()->width(), 10200);
    EXPECT_EQ(painter.device()->height(), 13200);
    EXPECT_FALSE(painter.hasClipping());
    EXPECT_EQ(painter.pen(), pen);
    EXPECT_EQ(painter.brush(), QBrush());
    EXPECT_EQ(painter.font(), font);
    EXPECT_EQ(painter.opacity(), opacity);
    EXPECT_EQ(readBack(finished(*document)).pageCount(), 2);
}

TEST_F(PdfDocumentTest, ASizeQtWouldRoundIsRefused)
{
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    for (const float side : {0.0F, -1.0F, 0.5F, 595.276F, 14401.0F, kNaN})
    {
        const Result<std::unique_ptr<PdfDocument>> wide =
            PdfDocument::create({.width = side, .height = 792.0F}, {});
        ASSERT_FALSE(wide.has_value()) << side;
        EXPECT_EQ(wide.error().code, ErrorCode::INVALID_ARGUMENT);
        EXPECT_EQ(wide.error().message,
                  std::format("A page of {} x 792 points cannot be printed: its sides must be "
                              "whole numbers from 1 to 14400",
                              side));
        EXPECT_FALSE(PdfDocument::create({.width = 612.0F, .height = side}, {}).has_value())
            << side;
    }
    expectTheSizeExactly({.width = 1.0F, .height = 14400.0F}, "1 x 14400");
}

TEST_F(PdfDocumentTest, APageAfterTheEndIsABug)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    EXPECT_THROW(static_cast<void>(document->painter()), BugError);
    beginPages(*document, 1);
    EXPECT_NO_THROW(static_cast<void>(document->painter()));
    EXPECT_FALSE(finished(*document).empty());
    EXPECT_THROW(static_cast<void>(document->painter()), BugError);
    EXPECT_THROW(beginPages(*document, 1), BugError);
    EXPECT_THROW(static_cast<void>(finished(*document)), BugError);
}

TEST_F(PdfDocumentTest, AnAbandonedDocumentGoesWithoutAWordOfQts)
{
    // The test run fails this test for a warning of Qt's (GuiTestMain.cpp).
    static_cast<void>(documentOf(kLetter));
    std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    beginPages(*document, 2);
    document->painter().translate(10, 10);
    drawATextOfEachFace(*document);
    document.reset();
}

TEST_F(PdfDocumentTest, TheViewerPreferencesAreAppended)
{
    // The catalog is the first object here, in one line and with a dictionary inside.
    const HandMadePdf file = HandMadePdf::withPages(
        2, "/PageMode /UseNone /MarkInfo << /Marked true >>", "/Title (Design) ");
    const QByteArray pdf = updated(file.text());
    // Not a byte of the file has changed.
    EXPECT_TRUE(pdf.startsWith(QByteArray::fromStdString(file.text())));
    EXPECT_TRUE(pdf.contains("/MarkInfo << /Marked true >>\n/ViewerPreferences"));
    const PdfReadback read = readBack(pdf);
    EXPECT_EQ(read.viewerPreferences(), viewerPreferences());
    EXPECT_EQ(read.sectionCount(), 2);
    EXPECT_EQ(read.pageCount(), 2);
    EXPECT_EQ(read.title(), QStringLiteral("Design"));
}

TEST_F(PdfDocumentTest, AFileMayEndAtItsEndMarker)
{
    const HandMadePdf file = HandMadePdf::withPages(1);
    const QByteArray pdf = updated(std::string_view(file.text()).substr(0, file.text().size() - 1));
    EXPECT_EQ(readBack(pdf).viewerPreferences(), viewerPreferences());
}

TEST_F(PdfDocumentTest, TheViewerPreferencesFollowAnEarlierUpdate)
{
    // One that replaced the catalog: its newest version is the one that goes on.
    HandMadePdf catalogs = HandMadePdf::withPages(1);
    catalogs.object(1, "<</Type/Catalog/Pages 2 0 R/PageLayout/OneColumn>>")
        .section(HandMadePdf::trailerOf(5));
    const QByteArray ofTheNewest = updated(catalogs.text());
    EXPECT_TRUE(ofTheNewest.contains("/PageLayout/OneColumn\n/ViewerPreferences"));
    EXPECT_EQ(readBack(ofTheNewest).viewerPreferences(), viewerPreferences());
    EXPECT_EQ(readBack(ofTheNewest).sectionCount(), 3);

    // One that replaced another object: the catalog is found in the first section.
    HandMadePdf titles = HandMadePdf::withPages(1);
    titles.object(3, "<< /Title (Later) >>").section(HandMadePdf::trailerOf(5));
    const PdfReadback read = readBack(updated(titles.text()));
    EXPECT_EQ(read.viewerPreferences(), viewerPreferences());
    EXPECT_EQ(read.sectionCount(), 3);
    EXPECT_EQ(read.title(), QStringLiteral("Later"));
}

TEST_F(PdfDocumentTest, ViewerPreferencesAreNotAddedTwice)
{
    // A dictionary may hold a key once.
    expectRefused(updated(HandMadePdf::withPages(1).text()).toStdString(),
                  "its catalog has viewer preferences already");
}

TEST_F(PdfDocumentTest, AFileThatIsCutOffIsRefused)
{
    const QByteArray qt = pdfOfQt();
    EXPECT_EQ(readBack(qt).sectionCount(), 1);
    EXPECT_EQ(readBack(updated(qt.toStdString())).viewerPreferences(), viewerPreferences());
    const std::string file = qt.toStdString();
    const std::size_t end  = file.rfind("%%EOF") + 5;
    for (std::size_t size = 0; size < end; size += 10)
    {
        expectRefused(std::string_view(file).substr(0, size), size < file.rfind("startxref") + 9
                                                                  ? "it has no startxref"
                                                                  : "its startxref is damaged");
    }
    expectRefused(std::string_view(file).substr(0, end - 1), "its startxref is damaged");
}

TEST_F(PdfDocumentTest, AFileWithoutItsEndIsRefused)
{
    const HandMadePdf  hand = HandMadePdf::withPages(1);
    const std::string& file = hand.text();
    expectRefused("", "it has no startxref");
    expectRefused(replaced(file, "startxref", "startxxxx"), "it has no startxref");
    expectRefused(file + "more", "something follows its end");
    expectRefused(replaced(file, "%%EOF", "9999\n%%EOF"), "its startxref is damaged");

    const std::string end = std::format("startxref\n{}", hand.sectionOffset());
    expectRefused(replaced(file, end, "startxref\n999999999"),
                  "there is no cross-reference table at 999999999");
    expectRefused(replaced(file, end, "startxref\n99999999999999999999"),
                  "its startxref is damaged");
    expectRefused(replaced(file, end, "startxref\n-1"), "its startxref is damaged");
    expectRefused(replaced(file, end, "startxref\n9"), "there is no cross-reference table at 9");
}

TEST_F(PdfDocumentTest, ACrossReferenceTableOfAnotherKindIsRefused)
{
    const std::string file = HandMadePdf::withPages(1).text();
    // A stream, as a PDF 1.5 may have.
    expectRefused(replaced(file, "xref\n0 5\n", "5 0 obj\n<< /Type /XRef >>"),
                  "there is no cross-reference table at");
    expectRefused(replaced(file, "xref\n0 5\n", "xref\n0 6\n"),
                  "a cross-reference table is damaged");
    expectRefused(replaced(file, "xref\n0 5\n", "xref\n0 4\n"),
                  "a cross-reference table is damaged");
    expectRefused(replaced(file, "xref\n0 5\n", "xref\n0 15\n"),
                  "a cross-reference table is cut off");
    expectRefused(replaced(file, "xref\n0 5\n", "xref\n0 9999999999\n"),
                  "a cross-reference table is damaged");
    expectRefused(replaced(file, "trailer", "trailed"), "a cross-reference table is damaged");
}

TEST_F(PdfDocumentTest, ACatalogThatIsNotInItsPlaceIsRefused)
{
    const HandMadePdf  hand = HandMadePdf::withPages(1);
    const std::string& file = hand.text();
    expectRefused(replaced(file, "/Root 1 0 R", "/Root 9 0 R"), "the object 9 has no place");
    const std::string entry = std::format("{:010} 00000 n", hand.offsetOf(1));
    expectRefused(replaced(file, entry, "0000000000 65535 f"), "the object 1 has no place");
    expectRefused(replaced(file, entry, std::format("{:010} 00001 n", hand.offsetOf(1))),
                  "the object 1 has no place");
    expectRefused(replaced(file, entry, "         9 00000 n"), "the object 1 has no place");
    expectRefused(replaced(file, entry, std::format("{:010} 00000 n", hand.offsetOf(1) + 1)),
                  "the object 1 is not in its place");
    expectRefused(replaced(file, entry, std::format("{:010} 00000 n", hand.offsetOf(2))),
                  "the object 1 is not in its place");
    expectRefused(replaced(file, entry, "9999999999 00000 n"), "the object 1 is not in its place");
    expectRefused(replaced(file, "<< /Type /Catalog", "[  /Type /Catalog"),
                  "the object 1 is no dictionary");
    // Every object's end: the first one found would be the next object's.
    std::string open = file;
    for (std::size_t place = open.find("endobj"); place != std::string::npos;
         place             = open.find("endobj"))
    {
        open.replace(place, 6, "endxxx");
    }
    expectRefused(open, "the object 1 has no end");
}

TEST_F(PdfDocumentTest, ATrailerThatIsNotQtsIsRefused)
{
    // An update must carry the trailer's keys on: one that is unknown is not dropped in silence.
    const HandMadePdf          hand     = HandMadePdf::withPages(1);
    const std::string&         file     = hand.text();
    constexpr std::string_view kForeign = "a trailer is not one of Qt's";
    expectRefused(replaced(file, "/Size 5", "/Size 5 /Encrypt 3 0 R"), kForeign);
    expectRefused(replaced(file, "/Size 5", "/Size 5 /Size 5"), kForeign);
    expectRefused(replaced(file, "/Size 5", "/Size five"), kForeign);
    expectRefused(replaced(file, "/Root 1 0 R", "/Root 1 2 R"), kForeign);
    expectRefused(replaced(file, "<0123> <0123>", "(ab) (cd)"), kForeign);
    expectRefused(replaced(file, "trailer\n<<", "trailer\n("), kForeign);
    constexpr std::string_view kIncomplete = "its trailer lacks a key";
    expectRefused(replaced(file, "/Size 5 ", ""), kIncomplete);
    expectRefused(replaced(file, "/Info 3 0 R ", ""), kIncomplete);
    expectRefused(replaced(file, "/Root 1 0 R ", ""), kIncomplete);
    expectRefused(replaced(file, "/ID [ <0123> <0123> ]", ""), kIncomplete);
    // A section that is its own older one would be read for ever.
    expectRefused(replaced(replaced(file, "/Root 1 0 R", "/Root 9 0 R"), "/Size 5",
                           std::format("/Size 5 /Prev {}", hand.sectionOffset())),
                  "an older cross-reference table does not lie before the newer one");
}

TEST_F(PdfDocumentTest, AFileIsReplacedInOneStep)
{
    const std::unique_ptr<PdfDocument> document = documentOf(kLetter);
    ASSERT_NE(document, nullptr);
    const std::vector<std::byte>  pdf = finished(*document);
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.write("design.pdf", "an older file");

    const Result<FileReplacement> written = PdfDocument::writeFile(file, pdf);
    ASSERT_TRUE(written.has_value()) << written.error().toString();
    EXPECT_FALSE(written->wasReadOnly);
    EXPECT_EQ(contentOf(file), bytesToString(pdf));
    // Into a new file as well, and nothing else is left in the directory.
    EXPECT_TRUE(PdfDocument::writeFile(directory.resolve("new.pdf"), pdf).has_value());
    EXPECT_EQ(namesIn(directory.path()), (std::set<std::string>{"design.pdf", "new.pdf"}));
}

TEST_F(PdfDocumentTest, AFailureLeavesTheFilesAsTheyWere)
{
    // OpenRocket bug 250: a print that fails leaves no empty file, and says so.
    const std::vector<std::byte>  pdf = stringToBytes("%PDF-1.4");
    const QtRocket::Test::TempDir directory;
    const Result<FileReplacement> missing =
        PdfDocument::writeFile(directory.resolve("missing") / "design.pdf", pdf);
    ASSERT_FALSE(missing.has_value());
    EXPECT_EQ(missing.error().code, ErrorCode::IO);
    EXPECT_FALSE(missing.error().message.empty());
    EXPECT_TRUE(namesIn(directory.path()).empty());

    // A directory takes no file's name; what is in it stays.
    const std::filesystem::path inside = directory.write("design.pdf/inside.txt", "old bytes");
    EXPECT_FALSE(PdfDocument::writeFile(directory.resolve("design.pdf"), pdf).has_value());
    EXPECT_EQ(contentOf(inside), "old bytes");
    EXPECT_EQ(namesIn(directory.path()), (std::set<std::string>{"design.pdf"}));
}

}  // namespace

}  // namespace QtRocket::Gui
