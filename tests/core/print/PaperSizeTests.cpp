#include "QtRocket/print/PaperSize.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/print/PageSize.h"

namespace
{

using QtRocket::alternativeNames;
using QtRocket::defaultPaperSizeFor;
using QtRocket::defaultPaperSizeForCountry;
using QtRocket::displayName;
using QtRocket::kAllPaperSizes;
using QtRocket::PageSize;
using QtRocket::paperPageSize;
using QtRocket::PaperSize;
using QtRocket::papersizeFilePath;
using QtRocket::paperSizeFromName;
using QtRocket::paperSizeFromPapersizeFile;
using QtRocket::paperSizeFromString;
using QtRocket::paperSizeName;

// ------------------------------------------------------------------ the ported JUnit tests

// Port of TestPaperSize.testGetDefaultForCountry (swing/src/test/java/info/openrocket/swing/gui/
// print). Java's null is nullopt.
TEST(PaperSize, DefaultForCountry)
{
    EXPECT_EQ(PaperSize::LETTER, defaultPaperSizeForCountry("US"));
    EXPECT_EQ(PaperSize::LETTER, defaultPaperSizeForCountry("cA"));
    EXPECT_EQ(PaperSize::LETTER, defaultPaperSizeForCountry("mx"));

    EXPECT_EQ(PaperSize::A4, defaultPaperSizeForCountry("FI"));
    EXPECT_EQ(PaperSize::A4, defaultPaperSizeForCountry("xy"));

    EXPECT_EQ(defaultPaperSizeForCountry("FIN"), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry("a"), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry("A4"), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry(std::nullopt), std::nullopt);
}

// Port of TestPaperSize.testGetSizeFromString.
TEST(PaperSize, SizeFromString)
{
    EXPECT_EQ(PaperSize::LETTER, paperSizeFromString("Letter"));
    EXPECT_EQ(PaperSize::LEGAL, paperSizeFromString("  legal\t"));
    EXPECT_EQ(PaperSize::A4, paperSizeFromString("  A4\n"));
    EXPECT_EQ(PaperSize::A3, paperSizeFromString("A3"));

    EXPECT_EQ(paperSizeFromString("#A4"), std::nullopt);
    EXPECT_EQ(paperSizeFromString(""), std::nullopt);
    EXPECT_EQ(paperSizeFromString(std::nullopt), std::nullopt);
}

// ------------------------------------------------------------------------- QtRocket's own
//
// The answers below are Java's (OpenRocket's PaperSize and PaperOrientation on JDK 17, printed by
// the probe print-foundation of tools/openrocket-print/probes; the file cases through PAPERCONF).

/// A size with its Enum.name(), toString() and getSize() as Java gives them.
struct SizeCase
{
    PaperSize        size;
    std::string_view name;
    std::string_view shown;
    float            width;
    float            height;
};

constexpr std::array<SizeCase, 10> kSizeCases{{
    {.size = PaperSize::A1, .name = "A1", .shown = "A1", .width = 1684.0F, .height = 2384.0F},
    {.size = PaperSize::A2, .name = "A2", .shown = "A2", .width = 1191.0F, .height = 1684.0F},
    {.size = PaperSize::A3, .name = "A3", .shown = "A3", .width = 842.0F, .height = 1191.0F},
    {.size = PaperSize::A4, .name = "A4", .shown = "A4", .width = 595.0F, .height = 842.0F},
    {.size = PaperSize::A5, .name = "A5", .shown = "A5", .width = 420.0F, .height = 595.0F},
    {.size   = PaperSize::ANSI_D,
     .name   = "ANSI_D",
     .shown  = "ANSI D",
     .width  = 1584.0F,
     .height = 2448.0F},
    {.size   = PaperSize::ANSI_C,
     .name   = "ANSI_C",
     .shown  = "ANSI C",
     .width  = 1224.0F,
     .height = 1584.0F},
    {.size   = PaperSize::TABLOID,
     .name   = "TABLOID",
     .shown  = "Tabloid (ANSI B)",
     .width  = 792.0F,
     .height = 1224.0F},
    {.size   = PaperSize::LEGAL,
     .name   = "LEGAL",
     .shown  = "Legal",
     .width  = 612.0F,
     .height = 1008.0F},
    {.size   = PaperSize::LETTER,
     .name   = "LETTER",
     .shown  = "Letter (ANSI A)",
     .width  = 612.0F,
     .height = 792.0F},
}};

void expectSizeAsJava(const SizeCase& c)
{
    SCOPED_TRACE(std::string(c.name));
    EXPECT_EQ(paperSizeName(c.size), c.name);
    EXPECT_EQ(paperSizeFromName(c.name), c.size);
    EXPECT_EQ(displayName(c.size), c.shown);
    EXPECT_EQ(paperPageSize(c.size), (PageSize{.width = c.width, .height = c.height}));
}

void expectSizesAsJava(std::span<const SizeCase> cases)
{
    ASSERT_EQ(cases.size(), kAllPaperSizes.size());
    for (std::size_t i = 0; i < cases.size(); ++i)
    {
        EXPECT_EQ(kAllPaperSizes.at(i), cases[i].size);  // declaration order
        expectSizeAsJava(cases[i]);
    }
}

TEST(PaperSize, NamesAndSizesAreJavas)
{
    expectSizesAsJava(kSizeCases);
}

TEST(PaperSize, OnlyTabloidAndLetterHaveOtherNames)
{
    using Names                                     = std::array<std::string_view, 2>;
    const std::span<const std::string_view> tabloid = alternativeNames(PaperSize::TABLOID);
    const std::span<const std::string_view> letter  = alternativeNames(PaperSize::LETTER);
    ASSERT_EQ(tabloid.size(), 2U);
    ASSERT_EQ(letter.size(), 2U);
    EXPECT_EQ((Names{tabloid[0], tabloid[1]}), (Names{"Tabloid", "ANSI B"}));
    EXPECT_EQ((Names{letter[0], letter[1]}), (Names{"Letter", "ANSI A"}));
    EXPECT_TRUE(alternativeNames(PaperSize::A4).empty());
    EXPECT_TRUE(alternativeNames(PaperSize::LEGAL).empty());
}

TEST(PaperSize, ConstantNamesAreNotNames)
{
    // paperSizeFromName() reads the stored preference; Enum.valueOf is exact.
    EXPECT_EQ(paperSizeFromName("ANSI D"), std::nullopt);
    EXPECT_EQ(paperSizeFromName("letter"), std::nullopt);
    EXPECT_EQ(paperSizeFromName(""), std::nullopt);
}

/// A text and what getSizeFromString() makes of it in Java.
struct FromStringCase
{
    std::string_view         text;
    std::optional<PaperSize> size;
};

// The texts are UTF-8 here: "\xC4\xB1" is U+0131 (dotless i), "\xC4\xB0" U+0130 (capital I
// with a dot), "\xC5\xBF" U+017F (long s), "\xC2\xA0" U+00A0, "\xE2\x80\xA8" U+2028,
// "\xEF\xBB\xBF" U+FEFF and "\xC2\x85" U+0085.
constexpr std::array<FromStringCase, 30> kFromStringCases{{
    {.text = "letter", .size = PaperSize::LETTER},
    {.text = "LETTER (ANSI A)", .size = PaperSize::LETTER},
    {.text = "ansi a", .size = PaperSize::LETTER},
    {.text = "ANSI B", .size = PaperSize::TABLOID},
    {.text = "tabloid", .size = PaperSize::TABLOID},
    {.text = "a1", .size = PaperSize::A1},
    {.text = "ANSI_D", .size = std::nullopt},
    {.text = "ansi d", .size = PaperSize::ANSI_D},
    {.text = "ANSI  D", .size = std::nullopt},
    {.text = "Ansi C", .size = PaperSize::ANSI_C},
    {.text = "A 4", .size = std::nullopt},
    {.text = "A4 ", .size = PaperSize::A4},
    {.text = std::string_view("\0A4\x1F", 4), .size = PaperSize::A4},
    {.text = "ansi\xC4\xB1 a", .size = std::nullopt},
    {.text = "ans\xC4\xB1 a", .size = PaperSize::LETTER},
    {.text = "ANS\xC4\xB0 A", .size = PaperSize::LETTER},
    {.text = "tabloid (ans\xC4\xB1 b)", .size = PaperSize::TABLOID},
    {.text = "an\xC5\xBFi b", .size = PaperSize::TABLOID},
    {.text = "\xC2\xA0"
             "A4",
     .size = std::nullopt},
    {.text = "A4\xE2\x80\xA8", .size = std::nullopt},
    {.text = "Letter (ansi a)", .size = PaperSize::LETTER},
    {.text = "Legal ", .size = PaperSize::LEGAL},
    {.text = "A6", .size = std::nullopt},
    {.text = "\xEF\xBB\xBF"
             "A4",
     .size = std::nullopt},
    {.text = "letter\xC2\x85", .size = std::nullopt},
    {.text = "A2", .size = PaperSize::A2},
    {.text = "a5", .size = PaperSize::A5},
    {.text = "Tabloid (ANSI B)", .size = PaperSize::TABLOID},
    {.text = "\xFF"
             "A4",
     .size = std::nullopt},
    {.text = "  ", .size = std::nullopt},
}};

void expectFromStringAsJava(std::span<const FromStringCase> cases)
{
    for (const FromStringCase& c : cases)
    {
        EXPECT_EQ(paperSizeFromString(c.text), c.size) << '"' << c.text << '"';
    }
}

TEST(PaperSize, SizeFromStringTrimsAndIgnoresCaseAsJava)
{
    expectFromStringAsJava(kFromStringCases);
}

TEST(PaperSize, DefaultForEveryLetterCountry)
{
    for (const std::string_view country :
         {"BZ", "CA", "CL", "CO", "CR", "SV", "GT", "MX", "NI", "PA", "PH", "PR", "US", "VE", "us"})
    {
        EXPECT_EQ(defaultPaperSizeForCountry(country), PaperSize::LETTER) << country;
    }
    for (const std::string_view country : {"GB", "DE", "Us"})
    {
        EXPECT_EQ(defaultPaperSizeForCountry(country),
                  country == "Us" ? PaperSize::LETTER : PaperSize::A4)
            << country;
    }
}

TEST(PaperSize, DefaultForCountryWantsTwoAsciiLetters)
{
    EXPECT_EQ(defaultPaperSizeForCountry(""), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry("US\n"), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry(" US"), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry("1A"), std::nullopt);
    EXPECT_EQ(defaultPaperSizeForCountry("\xC3\xA9s"), std::nullopt);  // U+00E9
    EXPECT_EQ(defaultPaperSizeForCountry("U\xC4\xB1"), std::nullopt);  // dotless i
    EXPECT_EQ(defaultPaperSizeForCountry("u\xC5\xBF"), std::nullopt);  // long s
}

TEST(PaperSize, ThePapersizeFileIsPaperconfOrEtcPapersize)
{
    EXPECT_EQ(papersizeFilePath(std::nullopt), "/etc/papersize");
    EXPECT_EQ(papersizeFilePath("/home/user/papersize"), "/home/user/papersize");
    EXPECT_EQ(papersizeFilePath(""), "");
}

/// A papersize file's bytes and what getDefaultFromEtcPapersize() makes of them in Java.
struct FileCase
{
    std::string_view         name;
    std::string_view         bytes;
    std::optional<PaperSize> size;
};

constexpr std::array<FileCase, 11> kFileCases{{
    {.name = "crlf", .bytes = "# comment\r\n\r\n   \tletter  \r\nA4\n", .size = PaperSize::LETTER},
    {.name = "empty", .bytes = "", .size = std::nullopt},
    {.name = "comments", .bytes = "# only\n#\n  \n", .size = std::nullopt},
    {.name  = "bom",
     .bytes = "\xEF\xBB\xBF"
              "a4\n",
     .size  = std::nullopt},
    {.name  = "bad",
     .bytes = "\xFF\xFE"
              "A4\n",
     .size  = std::nullopt},
    {.name = "noeol", .bytes = "A4", .size = PaperSize::A4},
    {.name = "cr", .bytes = "#x\rlegal\r", .size = PaperSize::LEGAL},
    {.name = "blank", .bytes = "\n\nA5\nletter\n", .size = PaperSize::A5},
    {.name = "nel", .bytes = "A4\xC2\x85\n", .size = std::nullopt},
    {.name  = "lsep",
     .bytes = "# a\xE2\x80\xA8"
              "b\nA3\n",
     .size  = std::nullopt},
    {.name = "nul", .bytes = std::string_view("\0A4\n", 4), .size = PaperSize::A4},
}};

void expectFilesAsJava(std::span<const FileCase> cases)
{
    for (const FileCase& c : cases)
    {
        EXPECT_EQ(paperSizeFromPapersizeFile(c.bytes), c.size) << c.name;
    }
}

TEST(PaperSize, PapersizeFileAsJavaReadsIt)
{
    expectFilesAsJava(kFileCases);
    // A file that cannot be read (Java's IOException: missing, a directory, an empty name).
    EXPECT_EQ(paperSizeFromPapersizeFile(std::nullopt), std::nullopt);
}

TEST(PaperSize, CommentsAreJavaRegexComments)
{
    // "^\\s*(#.*|$)": \s is [ \t\n\x0B\f\r]; '.' takes no line terminator, so a comment holding
    // U+0085, U+2028 or U+2029 is the first line that is not one, and names no size.
    EXPECT_EQ(paperSizeFromPapersizeFile("\x0B# vertical tab\nA4\n"), PaperSize::A4);
    EXPECT_EQ(paperSizeFromPapersizeFile("\f\nA4\n"), PaperSize::A4);
    EXPECT_EQ(paperSizeFromPapersizeFile("#\xE2\x80\xA9\nA4\n"), std::nullopt);
    EXPECT_EQ(paperSizeFromPapersizeFile("#\xC2\x85"
                                         "a\nA4\n"),
              std::nullopt);
    EXPECT_EQ(paperSizeFromPapersizeFile("\xC2\xA0#\nA4\n"), std::nullopt);
    EXPECT_EQ(paperSizeFromPapersizeFile("x#\nA4\n"), std::nullopt);
    EXPECT_EQ(paperSizeFromPapersizeFile("  #x\n letter\n"), PaperSize::LETTER);
}

TEST(PaperSize, DefaultIsDecidedInJavasOrder)
{
    // PAPERSIZE first, then the file, then user.country, then the locale's country, then A4.
    EXPECT_EQ(defaultPaperSizeFor("a3", "letter\n", "US", "US"), PaperSize::A3);
    EXPECT_EQ(defaultPaperSizeFor("unknown", "letter\n", "FI", "FI"), PaperSize::LETTER);
    EXPECT_EQ(defaultPaperSizeFor(std::nullopt, "# none\n", "US", "FI"), PaperSize::LETTER);
    EXPECT_EQ(defaultPaperSizeFor(std::nullopt, std::nullopt, "FI", "US"), PaperSize::A4);
    EXPECT_EQ(defaultPaperSizeFor(std::nullopt, std::nullopt, std::nullopt, "mx"),
              PaperSize::LETTER);
    EXPECT_EQ(defaultPaperSizeFor(std::nullopt, std::nullopt, "USA", ""), PaperSize::A4);
    EXPECT_EQ(defaultPaperSizeFor(std::nullopt, std::nullopt, std::nullopt, std::nullopt),
              PaperSize::A4);
    EXPECT_EQ(defaultPaperSizeFor("", "", "", ""), PaperSize::A4);
}

}  // namespace
