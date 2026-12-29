// The tests' reader of PDF files (print/PdfReadback) on files written by hand: each question it
// answers, and each damage it must notice, so that a test of a printed file cannot pass over one.

#include "print/PdfReadback.h"

#include <cstddef>
#include <format>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "print/HandMadePdf.h"

namespace QtRocket::Gui
{

namespace
{

using PdfReadbackTest = Gui::Test::GuiTest;
using Gui::Test::HandMadePdf;
using Gui::Test::PdfReadback;

[[nodiscard]] Result<PdfReadback> read(std::string_view pdf)
{
    return PdfReadback::read(std::as_bytes(std::span<const char>(pdf)));
}

/// The PDF @p pdf read back, or an empty one after a failure.
[[nodiscard]] PdfReadback readBack(std::string_view pdf)
{
    Result<PdfReadback> result = read(pdf);
    if (!result.has_value())
    {
        ADD_FAILURE() << result.error().toString();
        return {};
    }
    return std::move(*result);
}

/// Expects @p pdf to be refused with a message that holds @p reason.
void expectRefused(std::string_view pdf, std::string_view reason)
{
    const Result<PdfReadback> result = read(pdf);
    ASSERT_FALSE(result.has_value()) << reason;
    EXPECT_NE(result.error().message.find(reason), std::string::npos) << result.error().message;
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

/// The title of a file whose information has the string @p string.
[[nodiscard]] QString titleOf(std::string_view string)
{
    return readBack(HandMadePdf::withPages(1, {}, std::format("/Title {} ", string)).text())
        .title();
}

/// A file of one page with the objects @p values after the page, from the object 5 on.
[[nodiscard]] std::string withObjects(std::initializer_list<std::string_view> values)
{
    constexpr std::size_t kFirst = 5;
    HandMadePdf           pdf    = HandMadePdf::withPages(1);
    std::size_t           number = kFirst;
    for (const std::string_view value : values)
    {
        pdf.object(number, value);
        ++number;
    }
    return pdf.section(HandMadePdf::trailerOf(number)).text();
}

TEST_F(PdfReadbackTest, ThePagesHaveTheirBoxes)
{
    HandMadePdf file = HandMadePdf::withPages(2);
    EXPECT_EQ(readBack(file.text()).pageCount(), 2);
    file.object(5,
                "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595.5 842] /CropBox [ 1 2 3.25 4 ] "
                "/Rotate 90 >>")
        .section(HandMadePdf::trailerOf(6));
    const PdfReadback pdf = readBack(file.text());
    ASSERT_EQ(pdf.pageCount(), 2);
    EXPECT_EQ(pdf.mediaBox(0), (PdfReadback::Box{0, 0, 612, 792}));
    EXPECT_EQ(pdf.cropBox(0), std::nullopt);
    EXPECT_EQ(pdf.rotate(0), std::nullopt);
    EXPECT_EQ(pdf.mediaBox(1), (PdfReadback::Box{0, 0, 595.5, 842}));
    EXPECT_EQ(pdf.cropBox(1), (PdfReadback::Box{1, 2, 3.25, 4}));
    EXPECT_EQ(pdf.rotate(1), 90.0);
    EXPECT_THROW(static_cast<void>(pdf.mediaBox(2)), BugError);
    EXPECT_THROW(static_cast<void>(pdf.rotate(-1)), BugError);
}

TEST_F(PdfReadbackTest, TheInformationIsRead)
{
    const PdfReadback pdf = readBack(
        HandMadePdf::withPages(1, {}, "/Title (A) /Creator (QtRocket) /Producer <5174> ").text());
    EXPECT_EQ(pdf.title(), QStringLiteral("A"));
    EXPECT_EQ(pdf.creator(), QStringLiteral("QtRocket"));
    EXPECT_EQ(pdf.producer(), QStringLiteral("Qt"));
    const PdfReadback none = readBack(HandMadePdf::withPages(1).text());
    EXPECT_TRUE(none.title().isEmpty() && none.creator().isEmpty() && none.producer().isEmpty());
}

TEST_F(PdfReadbackTest, AStringIsWrittenInManyWays)
{
    // ISO 32000-1, 7.3.4.
    EXPECT_EQ(titleOf("()"), QString());
    EXPECT_EQ(titleOf("(a (b) c)"), QStringLiteral("a (b) c"));
    EXPECT_EQ(titleOf(R"((\(\)\\\n\r\t\b\f\q))"), QStringLiteral("()\\\n\r\t\b\fq"));
    EXPECT_EQ(titleOf(R"((\101\0502\7x))"), QStringLiteral("A(2\ax"));
    EXPECT_EQ(titleOf("(one \\\nline \\\r\nof three)"), QStringLiteral("one line of three"));
    EXPECT_EQ(titleOf("(a\r\nb\rc\nd)"), QStringLiteral("a\nb\nc\nd"));
    EXPECT_EQ(titleOf("(\xE9)"), QStringLiteral("\u00e9"));
    EXPECT_EQ(titleOf("<48 65\n6C6c 7>"), QStringLiteral("Hellp"));
    EXPECT_EQ(titleOf("<FEFF4E2D>"), QStringLiteral("\u4e2d"));
    EXPECT_EQ(titleOf(R"((\376\377N-))"), QStringLiteral("\u4e2d"));
}

TEST_F(PdfReadbackTest, TheFontsAreNamedWithoutTheirSubsets)
{
    const PdfReadback pdf = readBack(withObjects({"<< /Type /Font /BaseFont /ABCDEF+DejaVuSans >>",
                                                  "<< /Type /Font /BaseFont /DejaVuSans >>",
                                                  "<< /Type /Font /BaseFont /DejaVu#20Serif >>",
                                                  "<< /Type /Font /BaseFont /ABC+Short >>"}));
    EXPECT_EQ(pdf.fontNames(), (std::set<std::string>{"ABC+Short", "DejaVu Serif", "DejaVuSans"}));
    EXPECT_TRUE(readBack(HandMadePdf::withPages(1).text()).fontNames().empty());
}

TEST_F(PdfReadbackTest, APictureIsCountedWithoutItsMasks)
{
    constexpr std::string_view kStream = "\nstream\n\xFF)>>\nendstream";
    const PdfReadback          pdf =
        readBack(withObjects({std::format("<< /Subtype /Image /SMask 6 0 R >>{}", kStream),
                              std::format("<< /Subtype /Image >>{}", kStream),
                              std::format("<< /Subtype /Image /Mask 8 0 R >>{}", kStream),
                              std::format("<< /Subtype /Image /ImageMask true >>{}", kStream),
                              "<< /Type /ExtGState /SMask /None >>"}));
    EXPECT_EQ(pdf.imageCount(), 2);
    EXPECT_EQ(readBack(HandMadePdf::withPages(1).text()).imageCount(), 0);
}

TEST_F(PdfReadbackTest, TheViewerPreferencesAreTheCatalogs)
{
    const std::map<std::string, std::string> preferences{
        {"HideToolbar", "true"}, {"NumCopies", "2"}, {"PrintScaling", "None"}};
    constexpr std::string_view kEntries =
        "<< /PrintScaling /None /HideToolbar true % a comment\n /NumCopies 2 >>";
    EXPECT_EQ(
        readBack(HandMadePdf::withPages(1, std::format("/ViewerPreferences {} ", kEntries)).text())
            .viewerPreferences(),
        preferences);
    // An object of their own.
    HandMadePdf file = HandMadePdf::withPages(1, "/ViewerPreferences 5 0 R ");
    EXPECT_TRUE(readBack(file.text()).viewerPreferences().empty());
    file.object(5, kEntries).section(HandMadePdf::trailerOf(6));
    EXPECT_EQ(readBack(file.text()).viewerPreferences(), preferences);
}

TEST_F(PdfReadbackTest, TheNewestVersionOfAnObjectCounts)
{
    HandMadePdf file = HandMadePdf::withPages(1, {}, "/Title (First) ");
    EXPECT_EQ(readBack(file.text()).sectionCount(), 1);
    file.object(3, "<< /Title (Second) >>").section(HandMadePdf::trailerOf(5));
    EXPECT_EQ(readBack(file.text()).title(), QStringLiteral("Second"));
    file.object(3, "<< /Title (Third) >>").section(HandMadePdf::trailerOf(5));
    const PdfReadback pdf = readBack(file.text());
    EXPECT_EQ(pdf.title(), QStringLiteral("Third"));
    EXPECT_EQ(pdf.sectionCount(), 3);
    EXPECT_EQ(pdf.pageCount(), 1);
}

TEST_F(PdfReadbackTest, AFileWithoutItsEndIsRefused)
{
    const HandMadePdf  hand = HandMadePdf::withPages(1);
    const std::string& file = hand.text();
    expectRefused("", "no startxref");
    expectRefused(std::string_view(file).substr(0, file.rfind("startxref")), "no startxref");
    expectRefused(std::string_view(file).substr(0, file.rfind("%%EOF")), "end is missing");
    const std::string end = std::format("startxref\n{}", hand.sectionOffset());
    expectRefused(replaced(file, end, "startxref\nx"), "no offset");
    expectRefused(replaced(file, end, "startxref\n9999999"),
                  "no cross-reference section at 9999999");
    // One byte beside it, before and after.
    expectRefused(replaced(file, end, std::format("startxref\n{}", hand.sectionOffset() - 1)),
                  "no cross-reference section");
    expectRefused(replaced(file, end, std::format("startxref\n{}", hand.sectionOffset() + 1)),
                  "no cross-reference section");
}

TEST_F(PdfReadbackTest, ADamagedCrossReferenceSectionIsRefused)
{
    const HandMadePdf  hand  = HandMadePdf::withPages(1);
    const std::string& file  = hand.text();
    const std::string  entry = std::format("{:010} 00000 n \n", hand.offsetOf(4));
    expectRefused(replaced(file, "xref\n0 5", "xref\n0 6"),
                  "cross-reference entry of the object 5");
    expectRefused(replaced(file, "xref\n0 5", "xref\n0 4"), "cross-reference section");
    expectRefused(replaced(file, entry, std::format("{:010} 00000 x \n", hand.offsetOf(4))),
                  "cross-reference entry of the object 4");
    expectRefused(replaced(file, entry, std::format("{:010} 00000 n\n\n", hand.offsetOf(4))),
                  "cross-reference entry of the object 4");
    // An offset that is one off, or leads to another object, or beyond the end.
    expectRefused(replaced(file, entry, std::format("{:010} 00000 n \n", hand.offsetOf(4) + 1)),
                  "the object 4 is not at");
    expectRefused(replaced(file, entry, std::format("{:010} 00000 n \n", hand.offsetOf(3))),
                  "the object 4 is not at");
    expectRefused(replaced(file, entry, "9999999999 00000 n \n"), "the object 4 is not at");
    expectRefused(replaced(file, "/Size 5", "/Size 4"), "the object 4 is not below the size 4");
    expectRefused(replaced(file, "/Size 5", std::format("/Size 5 /Prev {}", hand.sectionOffset())),
                  "lead back");
}

TEST_F(PdfReadbackTest, AnOlderVersionThatIsDamagedIsRefused)
{
    // The entry of the first section, which the second one replaces.
    HandMadePdf       file  = HandMadePdf::withPages(1);
    const std::string entry = std::format("{:010} 00000 n \n", file.offsetOf(3));
    file.object(3, "<< /Title (Second) >>").section(HandMadePdf::trailerOf(5));
    expectRefused(replaced(file.text(), entry, "0000000001 00000 n \n"),
                  "the object 3 is not at 1");
    expectRefused(replaced(file.text(), "/Prev ", "/Prev 1"), "no cross-reference section");
}

TEST_F(PdfReadbackTest, ADamagedObjectIsRefused)
{
    const auto withInfo = [](std::string_view entries) {
        return HandMadePdf::withPages(1, {}, entries).text();
    };
    expectRefused(withInfo("/Title "), "the object 3: an object is missing");
    expectRefused(withInfo("/Title (A) (B) "), "the object 3: '/' is missing");
    expectRefused(withInfo("/Title (A) /Title () "), "the object 3: the key Title is there twice");
    expectRefused(withInfo("/Title (A(B) "), "the object 3: 1 bytes are missing");
    expectRefused(withInfo("/Title <12x456> "), "the object 3: a hexadecimal digit is missing");
    expectRefused(withInfo(std::format("/T {}", std::string(40, '['))),
                  "the object 3: objects are nested too deeply");
    expectRefused(replaced(withInfo({}), "endobj", "endxxx"), "the object 1: 'endobj' is missing");
}

TEST_F(PdfReadbackTest, APageTreeThatDoesNotAgreeIsRefused)
{
    const std::string file = HandMadePdf::withPages(2).text();
    expectRefused(replaced(file, "/Count 2", "/Count 3"), "as many pages as it counts");
    expectRefused(replaced(file, "/Count 2", "/Coun 22"), "as many pages as it counts");
    expectRefused(replaced(file, "[ 4 0 R 5 0 R ]", "[ 4 0 R 9 0 R ]"), "the page 2 is none");
    expectRefused(replaced(file, "/Type /Page /P", "/Type /Pag  /P"), "the page 1 is none");
    expectRefused(replaced(file, "[0 0 612 792]", "[0 0 612    ]"), "the page 1 has no size");
    expectRefused(replaced(file, "/MediaBox", "/XediaBox"), "the page 1 has no size");
    expectRefused(replaced(file, "/Pages 2 0 R", "/Pages 9 0 R"), "no page tree");
    expectRefused(replaced(file, "/Root 1 0 R", "/Root 2 0 R"), "no catalog");
    expectRefused(replaced(file, "/Root 1 0 R", "/Root 9 0 R"), "no catalog");
}

}  // namespace

}  // namespace QtRocket::Gui
