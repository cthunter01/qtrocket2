#include "QtRocket/print/ReportFontMetrics.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "TestPaths.h"
#include "print/ReportLayoutProbeTranscript.h"

// The metrics of the reports' font against what iText 5.5.13.3 reads from the same file: the
// probe report-layout of tools/openrocket-print/probes (its font section: every glyph of the
// Basic Multilingual Plane, a few code points beyond it, the widths of some texts, the ascent
// and the descent), and font files cut off or damaged, which are refused without a read outside
// them (the sanitizer builds check that).

namespace
{

using QtRocket::ErrorCode;
using QtRocket::ReportFontMetrics;
using QtRocket::Result;
using QtRocket::Test::bundledReportFont;
using QtRocket::Test::ReportProbeFont;
using QtRocket::Test::reportProbeFont;
using QtRocket::Test::ReportProbeWidth;

[[nodiscard]] std::filesystem::path fontDirectory()
{
    return QtRocket::Test::dataDir() / "fonts" / "dejavu";
}

/// The decimal text of a float that Java printed (Float.toString()), as that float.
[[nodiscard]] float javaFloat(std::string_view text)
{
    const std::optional<double> value = QtRocket::Strings::javaParseDouble(text);
    if (!value.has_value())
    {
        ADD_FAILURE() << "no number: " << text;
        return 0.0F;
    }
    return static_cast<float>(*value);
}

/// A font file put together from its tables, as big-endian bytes.
class FontFile
{
public:
    /// Adds the table @p tag with the content @p bytes.
    void add(std::string_view tag, std::vector<std::uint8_t> bytes)
    {
        m_tables.emplace_back(std::string(tag), std::move(bytes));
    }

    /// The file: the version, the directory and the tables one after the other.
    [[nodiscard]] std::vector<std::byte> bytes(std::uint32_t version = 0x00010000U) const
    {
        std::vector<std::uint8_t> out;
        put32(out, version);
        put16(out, static_cast<std::uint32_t>(m_tables.size()));
        put16(out, 0);
        put16(out, 0);
        put16(out, 0);
        std::size_t offset = 12 + (16 * m_tables.size());
        for (const auto& [tag, content] : m_tables)
        {
            for (const char c : tag)
            {
                out.push_back(static_cast<std::uint8_t>(c));
            }
            put32(out, 0);  // the checksum, which nothing reads
            put32(out, static_cast<std::uint32_t>(offset));
            put32(out, static_cast<std::uint32_t>(content.size()));
            offset += content.size();
        }
        for (const auto& [tag, content] : m_tables)
        {
            out.insert(out.end(), content.begin(), content.end());
        }
        std::vector<std::byte> result;
        result.reserve(out.size());
        for (const std::uint8_t value : out)
        {
            result.push_back(static_cast<std::byte>(value));
        }
        return result;
    }

    static void put16(std::vector<std::uint8_t>& out, std::uint32_t value)
    {
        out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    }

    static void put32(std::vector<std::uint8_t>& out, std::uint32_t value)
    {
        put16(out, value >> 16);
        put16(out, value & 0xFFFFU);
    }

private:
    std::vector<std::pair<std::string, std::vector<std::uint8_t>>> m_tables;
};

/// @p count bytes of zeros with the 16-bit numbers @p values at their offsets.
[[nodiscard]] std::vector<std::uint8_t> tableOf(
    std::size_t count, const std::vector<std::pair<std::size_t, std::uint32_t>>& values)
{
    std::vector<std::uint8_t> table(count, 0);
    for (const auto& [offset, value] : values)
    {
        table.at(offset)     = static_cast<std::uint8_t>((value >> 8) & 0xFFU);
        table.at(offset + 1) = static_cast<std::uint8_t>(value & 0xFFU);
    }
    return table;
}

/// A cmap table with one subtable for platform 3 and @p encoding.
[[nodiscard]] std::vector<std::uint8_t> cmapOf(std::uint32_t                    encoding,
                                               const std::vector<std::uint8_t>& subtable)
{
    std::vector<std::uint8_t> cmap;
    FontFile::put16(cmap, 0);
    FontFile::put16(cmap, 1);
    FontFile::put16(cmap, 3);
    FontFile::put16(cmap, encoding);
    FontFile::put32(cmap, 12);
    cmap.insert(cmap.end(), subtable.begin(), subtable.end());
    return cmap;
}

/// One segment of a format 4 subtable.
struct Segment
{
    std::uint32_t start;
    std::uint32_t end;
    std::uint32_t delta;
    /// The segment's idRangeOffset.
    std::uint32_t rangeOffset;
};

/// A format 4 subtable of @p segments with the glyph index array @p glyphIds.
[[nodiscard]] std::vector<std::uint8_t> format4Of(const std::vector<Segment>&       segments,
                                                  const std::vector<std::uint32_t>& glyphIds)
{
    std::vector<std::uint8_t> body;
    FontFile::put16(body, 0);  // language
    FontFile::put16(body, static_cast<std::uint32_t>(2 * segments.size()));
    FontFile::put16(body, 0);
    FontFile::put16(body, 0);
    FontFile::put16(body, 0);
    for (const Segment& segment : segments)
    {
        FontFile::put16(body, segment.end);
    }
    FontFile::put16(body, 0);
    for (const Segment& segment : segments)
    {
        FontFile::put16(body, segment.start);
    }
    for (const Segment& segment : segments)
    {
        FontFile::put16(body, segment.delta);
    }
    for (const Segment& segment : segments)
    {
        FontFile::put16(body, segment.rangeOffset);
    }
    for (const std::uint32_t glyph : glyphIds)
    {
        FontFile::put16(body, glyph);
    }
    std::vector<std::uint8_t> subtable;
    FontFile::put16(subtable, 4);
    FontFile::put16(subtable, static_cast<std::uint32_t>(body.size() + 4));
    subtable.insert(subtable.end(), body.begin(), body.end());
    return subtable;
}

/// A format 12 subtable of the groups @p groups (first, last, first glyph).
[[nodiscard]] std::vector<std::uint8_t> format12Of(
    const std::vector<std::vector<std::uint32_t>>& groups)
{
    std::vector<std::uint8_t> subtable;
    FontFile::put16(subtable, 12);
    FontFile::put16(subtable, 0);
    FontFile::put32(subtable, static_cast<std::uint32_t>(16 + (12 * groups.size())));
    FontFile::put32(subtable, 0);
    FontFile::put32(subtable, static_cast<std::uint32_t>(groups.size()));
    for (const std::vector<std::uint32_t>& group : groups)
    {
        FontFile::put32(subtable, group.at(0));
        FontFile::put32(subtable, group.at(1));
        FontFile::put32(subtable, group.at(2));
    }
    return subtable;
}

/// A small font of 1000 units per em and three glyph widths, 500, 250 and 1001 units, with the
/// character map @p cmap; the typographic ascender is 800 and the descender -200.
[[nodiscard]] FontFile smallFont(std::vector<std::uint8_t> cmap, std::uint32_t unitsPerEm = 1000,
                                 std::uint32_t advanceCount = 3)
{
    FontFile font;
    font.add("head", tableOf(54, {{18, unitsPerEm}}));
    font.add("hhea", tableOf(36, {{34, advanceCount}}));
    font.add("hmtx", tableOf(12, {{0, 500}, {4, 250}, {8, 1001}}));
    font.add("OS/2", tableOf(78, {{68, 800}, {70, 0x10000U - 200U}}));
    font.add("cmap", std::move(cmap));
    return font;
}

/// A character map of format 4: 'A' to 'C' are the glyphs 1 to 3 by a delta, 'a' to 'c' the
/// glyphs 2, 0 and 9 through the glyph index array.
[[nodiscard]] std::vector<std::uint8_t> smallFormat4()
{
    return cmapOf(
        1, format4Of({{.start = 'A', .end = 'C', .delta = 0x10000U - 0x40U, .rangeOffset = 0},
                      {.start = 'a', .end = 'c', .delta = 0, .rangeOffset = 4},
                      {.start = 0xFFFF, .end = 0xFFFF, .delta = 1, .rangeOffset = 0}},
                     {2, 0, 9}));
}

[[nodiscard]] ErrorCode errorOf(const Result<ReportFontMetrics>& result)
{
    return result.has_value() ? ErrorCode::UNKNOWN : result.error().code;
}

TEST(ReportFontMetrics, TheBundledFontIsOpenRocketsByteForByte)
{
    // swing/src/main/resources/dejavu-font/ of OpenRocket: DejaVuSerif.ttf, LICENSE and README.
    const auto digestOf = [](const std::filesystem::path& path) -> std::string {
        const Result<std::vector<std::byte>> bytes = QtRocket::readFile(path);
        return bytes.has_value() ? QtRocket::sha256Hex(*bytes) : bytes.error().toString();
    };
    EXPECT_EQ(std::filesystem::file_size(fontDirectory() / "DejaVuSerif.ttf"), 363200U);
    EXPECT_EQ(digestOf(fontDirectory() / "DejaVuSerif.ttf"),
              "dd57b942eecc8913755ca43fba47d10cb451d19467c0e983d654bd9eea337143");
    EXPECT_EQ(digestOf(fontDirectory() / "LICENSE"),
              "d75938dec098f06f0ac3c00853065d94f020be1c3c62ef1dc2975ba15b4d9b0e");
    EXPECT_EQ(digestOf(fontDirectory() / "README"),
              "de5bd29cd380cafbb4bdb41189302a565208a3c7ba5ddcdc2850768900d13291");
    EXPECT_EQ(
        QtRocket::Test::dataDir() / QtRocket::pathFromUtf8(ReportFontMetrics::kBundledFontPath),
        fontDirectory() / "DejaVuSerif.ttf");
}

TEST(ReportFontMetrics, ReadsTheFontsUnitsPerEm)
{
    EXPECT_EQ(bundledReportFont().unitsPerEm(), 2048);
}

TEST(ReportFontMetrics, EveryGlyphOfTheBasicMultilingualPlaneIsAsWideAsITextReadsIt)
{
    const ReportFontMetrics& font  = bundledReportFont();
    const ReportProbeFont&   probe = reportProbeFont();
    ASSERT_EQ(probe.glyphs.size(), 3297U);
    std::size_t wrong = 0;
    for (const auto& [codePoint, width] : probe.glyphs)
    {
        if (!font.hasGlyph(codePoint) || font.glyphWidth(codePoint) != width)
        {
            ++wrong;
            ADD_FAILURE() << std::format("U+{:04X}: {}, iText reads {}",
                                         static_cast<std::uint32_t>(codePoint),
                                         font.glyphWidth(codePoint), width);
        }
        ASSERT_LT(wrong, 10U);
    }
    // And no code point has a glyph that iText finds none for.
    std::size_t withGlyph = 0;
    for (char32_t codePoint = 0; codePoint <= 0xFFFF; ++codePoint)
    {
        withGlyph += font.hasGlyph(codePoint) ? 1U : 0U;
    }
    EXPECT_EQ(withGlyph, probe.glyphs.size());
}

/// Fails for each of the probe's code points beyond the Basic Multilingual Plane that @p font
/// reads another way than iText.
void expectTheProbedSupplementaryGlyphs(const ReportFontMetrics& font)
{
    for (const ReportProbeFont::Supplementary& probed : reportProbeFont().supplementary)
    {
        SCOPED_TRACE(static_cast<std::uint32_t>(probed.codePoint));
        EXPECT_EQ(font.hasGlyph(probed.codePoint), probed.exists);
        EXPECT_EQ(font.glyphWidth(probed.codePoint), probed.width);
    }
}

TEST(ReportFontMetrics, ReadsTheGlyphsBeyondTheBasicMultilingualPlane)
{
    // The font's character map of platform 3 and encoding 10 (format 12).
    const ReportFontMetrics& font = bundledReportFont();
    ASSERT_EQ(reportProbeFont().supplementary.size(), 4U);
    expectTheProbedSupplementaryGlyphs(font);
    EXPECT_TRUE(font.hasGlyph(U'\U0001D7D8'));
    EXPECT_EQ(font.glyphWidth(U'\U0001D7D8'), 695);
    EXPECT_FALSE(font.hasGlyph(U'\U0001F600'));
    EXPECT_FALSE(font.hasGlyph(char32_t{0x110000}));
    EXPECT_EQ(font.glyphWidth(char32_t{0xFFFFFFFF}), 0);
}

TEST(ReportFontMetrics, MeasuresTextsAsITextDoes)
{
    // BaseFont.getWidth(String) and getWidthPoint(String, float): float arithmetic.
    const ReportFontMetrics& font = bundledReportFont();
    ASSERT_EQ(reportProbeFont().widths.size(), 9U);
    for (const ReportProbeWidth& probed : reportProbeFont().widths)
    {
        SCOPED_TRACE(probed.text);
        EXPECT_EQ(font.textWidthUnits(probed.text), probed.units);
        EXPECT_EQ(font.textWidth(probed.text, 9.0F), javaFloat(probed.at9));
        EXPECT_EQ(font.textWidth(probed.text, 12.0F), javaFloat(probed.at12));
    }
}

TEST(ReportFontMetrics, PinsOfTheReportsTexts)
{
    const ReportFontMetrics& font = bundledReportFont();
    EXPECT_EQ(font.textWidthUnits("Altitude"), 4037);
    EXPECT_EQ(font.textWidthUnits("Rocket Design"), 7336);
    EXPECT_EQ(font.textWidth("Rocket Design", 12.0F), 88.032005F);
    EXPECT_EQ(font.textWidth("Altitude", 9.0F), 36.333F);
    EXPECT_EQ(font.glyphWidth(U' '), 317);
    // The zero width space is a glyph without a width, the multiplication sign one of 837.
    EXPECT_TRUE(font.hasGlyph(U'\u200B'));
    EXPECT_EQ(font.glyphWidth(U'\u200B'), 0);
    EXPECT_EQ(font.glyphWidth(U'\u00D7'), 837);
    // No glyph: a Chinese character and the tab.
    EXPECT_FALSE(font.hasGlyph(U'\u4E2D'));
    EXPECT_EQ(font.glyphWidth(U'\u4E2D'), 0);
    EXPECT_FALSE(font.hasGlyph(U'\t'));
    EXPECT_EQ(font.glyphWidth(U'\t'), 0);
    EXPECT_FALSE(font.hasGlyph(U'\n'));
    // iText leaves the character without a glyph out of the sum.
    EXPECT_EQ(font.textWidthUnits("A\xE4\xB8\xAD"
                                  "B"),
              font.textWidthUnits("AB"));
    EXPECT_EQ(font.textWidthUnits(""), 0);
    // Glyph 0, the box of a missing character: 1229 units of 2048.
    EXPECT_EQ(font.missingGlyphWidth(), 600);
}

TEST(ReportFontMetrics, ReadsTheTypographicAscentAndDescent)
{
    // BaseFont.getFontDescriptor(ASCENT, 9) and (DESCENT, 9): OS/2's sTypoAscender 1556 and
    // sTypoDescender -492 of 2048 units.
    const ReportFontMetrics& font = bundledReportFont();
    EXPECT_EQ(font.ascent(9.0F), javaFloat(reportProbeFont().ascentAt9));
    EXPECT_EQ(font.descent(9.0F), javaFloat(reportProbeFont().descentAt9));
    EXPECT_EQ(font.ascent(9.0F), 6.8378906F);
    EXPECT_EQ(font.descent(9.0F), -2.1621094F);
}

TEST(ReportFontMetrics, AFileThatIsNoFontIsRefused)
{
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes({})), ErrorCode::PARSE);
    const std::vector<std::byte> three(3, std::byte{0});
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(three)), ErrorCode::PARSE);
    // An OpenType font with PostScript outlines and a text.
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(smallFormat4()).bytes(0x4F54544FU))),
              ErrorCode::UNSUPPORTED_FORMAT);
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(QtRocket::stringToBytes("This is no font."))),
              ErrorCode::UNSUPPORTED_FORMAT);
    const Result<ReportFontMetrics> missing =
        ReportFontMetrics::fromFile(fontDirectory() / "no-such-font.ttf");
    EXPECT_EQ(errorOf(missing), ErrorCode::IO);
}

TEST(ReportFontMetrics, AFontFileCutOffAnywhereIsRefusedOrReadWithinItsBytes)
{
    const Result<std::vector<std::byte>> whole =
        QtRocket::readFile(fontDirectory() / "DejaVuSerif.ttf");
    ASSERT_TRUE(whole.has_value());
    // Every length up to the table directory's end and beyond it, then lengths across the file.
    std::vector<std::size_t> lengths;
    lengths.reserve(400 + (whole->size() / 1987) + 1);
    for (std::size_t length = 0; length < 400; ++length)
    {
        lengths.push_back(length);
    }
    for (std::size_t length = 400; length < whole->size(); length += 1987)
    {
        lengths.push_back(length);
    }
    std::size_t refused = 0;
    for (const std::size_t length : lengths)
    {
        // A copy of its own, so that a read beyond the cut is a read outside an allocation.
        const std::vector<std::byte>    cut(whole->begin(),
                                            whole->begin() + static_cast<std::ptrdiff_t>(length));
        const Result<ReportFontMetrics> font = ReportFontMetrics::fromBytes(cut);
        if (!font.has_value())
        {
            ++refused;
            EXPECT_EQ(font.error().code, ErrorCode::PARSE) << length;
        }
        else
        {
            EXPECT_EQ(font->glyphWidth(U'A'), 722) << length;
        }
    }
    // A cut loses one of the five tables read unless it is behind the last of them.
    EXPECT_GT(refused, 400U);
    EXPECT_LT(refused, lengths.size());
}

TEST(ReportFontMetrics, ReadsACharacterMapOfFormat4)
{
    const Result<ReportFontMetrics> font =
        ReportFontMetrics::fromBytes(smallFont(smallFormat4()).bytes());
    ASSERT_TRUE(font.has_value()) << font.error().toString();
    EXPECT_EQ(font->unitsPerEm(), 1000);
    // By the segment's delta: glyphs 1, 2 and 3; a glyph at or beyond hhea's count of widths
    // takes the last width.
    EXPECT_EQ(font->glyphWidth(U'A'), 250);
    EXPECT_EQ(font->glyphWidth(U'B'), 1001);
    EXPECT_EQ(font->glyphWidth(U'C'), 1001);
    // Through the glyph index array: glyphs 2, 0 and 9. A code point mapped to glyph 0 has a
    // glyph, as iText's map holds it.
    EXPECT_EQ(font->glyphWidth(U'a'), 1001);
    EXPECT_TRUE(font->hasGlyph(U'b'));
    EXPECT_EQ(font->glyphWidth(U'b'), 500);
    EXPECT_EQ(font->glyphWidth(U'c'), 1001);
    // Outside the segments, U+FFFF (the map's end mark) and beyond the plane.
    EXPECT_FALSE(font->hasGlyph(U'D'));
    EXPECT_FALSE(font->hasGlyph(U'@'));
    EXPECT_FALSE(font->hasGlyph(U'\uFFFF'));
    EXPECT_FALSE(font->hasGlyph(U'\U0001D7D8'));
    EXPECT_EQ(font->missingGlyphWidth(), 500);
    EXPECT_EQ(font->textWidthUnits("AaZ"), 1251);
    EXPECT_EQ(font->ascent(10.0F), 8.0F);
    EXPECT_EQ(font->descent(10.0F), -2.0F);
}

TEST(ReportFontMetrics, AGlyphWidthIsAnIntegerDivision)
{
    // 500, 250 and 1001 units of 3 per em: 166666, 83333 and 333666 thousandths.
    const Result<ReportFontMetrics> font =
        ReportFontMetrics::fromBytes(smallFont(smallFormat4(), 3).bytes());
    ASSERT_TRUE(font.has_value()) << font.error().toString();
    EXPECT_EQ(font->missingGlyphWidth(), 166666);
    EXPECT_EQ(font->glyphWidth(U'A'), 83333);
    EXPECT_EQ(font->glyphWidth(U'B'), 333666);
}

TEST(ReportFontMetrics, PrefersTheCharacterMapOfFormat12)
{
    // Both subtables: the one of platform 3 and encoding 10 decides, as in iText.
    std::vector<std::uint8_t>       cmap;
    const std::vector<std::uint8_t> bmp =
        format4Of({{.start = 'A', .end = 'A', .delta = 0x10000U - 0x40U, .rangeOffset = 0},
                   {.start = 0xFFFF, .end = 0xFFFF, .delta = 1, .rangeOffset = 0}},
                  {});
    const std::vector<std::uint8_t> full = format12Of({{'A', 'B', 1}, {0x1F600, 0x1F600, 2}});
    FontFile::put16(cmap, 0);
    FontFile::put16(cmap, 2);
    FontFile::put16(cmap, 3);
    FontFile::put16(cmap, 1);
    FontFile::put32(cmap, 20);
    FontFile::put16(cmap, 3);
    FontFile::put16(cmap, 10);
    FontFile::put32(cmap, static_cast<std::uint32_t>(20 + bmp.size()));
    cmap.insert(cmap.end(), bmp.begin(), bmp.end());
    cmap.insert(cmap.end(), full.begin(), full.end());
    const Result<ReportFontMetrics> font = ReportFontMetrics::fromBytes(smallFont(cmap).bytes());
    ASSERT_TRUE(font.has_value()) << font.error().toString();
    EXPECT_EQ(font->glyphWidth(U'A'), 250);
    EXPECT_EQ(font->glyphWidth(U'B'), 1001);
    EXPECT_FALSE(font->hasGlyph(U'C'));
    EXPECT_EQ(font->glyphWidth(U'\U0001F600'), 1001);
    EXPECT_FALSE(font->hasGlyph(U'\U0001F601'));
    EXPECT_FALSE(font->hasGlyph(U'@'));
}

TEST(ReportFontMetrics, ADamagedFontIsRefused)
{
    // A table that lies outside the file.
    const FontFile         outside = smallFont(smallFormat4());
    std::vector<std::byte> bytes   = outside.bytes();
    bytes.resize(bytes.size() - 1);
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(bytes)), ErrorCode::PARSE);
    // A table that is missing.
    FontFile noWidths;
    noWidths.add("head", tableOf(54, {{18, 1000}}));
    noWidths.add("hhea", tableOf(36, {{34, 3}}));
    noWidths.add("OS/2", tableOf(78, {}));
    noWidths.add("cmap", smallFormat4());
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(noWidths.bytes())), ErrorCode::PARSE);
    // No units per em, no widths, more widths than the table hmtx holds.
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(smallFormat4(), 0).bytes())),
              ErrorCode::PARSE);
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(smallFormat4(), 1000, 0).bytes())),
              ErrorCode::PARSE);
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(smallFormat4(), 1000, 4).bytes())),
              ErrorCode::PARSE);
    // A character map for another platform alone.
    std::vector<std::uint8_t> macintosh = smallFormat4();
    macintosh.at(5)                     = 1;
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(macintosh).bytes())),
              ErrorCode::UNSUPPORTED_FORMAT);
    // A subtable that starts outside the table, and one cut off after its format.
    std::vector<std::uint8_t> beyond = smallFormat4();
    beyond.at(8)                     = 0x7F;
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(beyond).bytes())), ErrorCode::PARSE);
    std::vector<std::uint8_t> shortMap = smallFormat4();
    shortMap.resize(16);
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(shortMap).bytes())), ErrorCode::PARSE);
}

/// The small font with a character map of format 12 of @p groups, as ReportFontMetrics reads it.
[[nodiscard]] Result<ReportFontMetrics> fontWith(
    const std::vector<std::vector<std::uint32_t>>& groups)
{
    return ReportFontMetrics::fromBytes(smallFont(cmapOf(10, format12Of(groups))).bytes());
}

TEST(ReportFontMetrics, ADamagedCharacterMapOfFormat12IsRefused)
{
    EXPECT_TRUE(fontWith({{'A', 'B', 1}, {'D', 'D', 2}}).has_value());
    // Groups out of order, overlapping, backwards or beyond Unicode.
    EXPECT_EQ(errorOf(fontWith({{'D', 'D', 2}, {'A', 'B', 1}})), ErrorCode::PARSE);
    EXPECT_EQ(errorOf(fontWith({{'A', 'C', 1}, {'C', 'D', 2}})), ErrorCode::PARSE);
    EXPECT_EQ(errorOf(fontWith({{'B', 'A', 1}})), ErrorCode::PARSE);
    EXPECT_EQ(errorOf(fontWith({{'A', 0x110000, 1}})), ErrorCode::PARSE);
    // More groups than the subtable holds: a count of 0xFFFFFFFF is refused, not looped over.
    std::vector<std::uint8_t> subtable = format12Of({{'A', 'B', 1}});
    std::ranges::fill(std::span(subtable).subspan(12, 4), std::uint8_t{0xFF});
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(cmapOf(10, subtable)).bytes())),
              ErrorCode::PARSE);
    // A length beyond the table.
    std::vector<std::uint8_t> longer = format12Of({{'A', 'B', 1}});
    longer.at(7)                     = 0xFF;
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(cmapOf(10, longer)).bytes())),
              ErrorCode::PARSE);
}

TEST(ReportFontMetrics, AGlyphIndexOutsideAFormat4MapIsNoGlyph)
{
    // 'a' to 'c' through the glyph index array, which holds one entry: 'b' and 'c' point
    // beyond it and are skipped, as iText skips them.
    const std::vector<std::uint8_t> cmap =
        cmapOf(1, format4Of({{.start = 'a', .end = 'c', .delta = 0, .rangeOffset = 4},
                             {.start = 0xFFFF, .end = 0xFFFF, .delta = 1, .rangeOffset = 0}},
                            {1}));
    const Result<ReportFontMetrics> font = ReportFontMetrics::fromBytes(smallFont(cmap).bytes());
    ASSERT_TRUE(font.has_value()) << font.error().toString();
    EXPECT_EQ(font->glyphWidth(U'a'), 250);
    EXPECT_FALSE(font->hasGlyph(U'b'));
    EXPECT_FALSE(font->hasGlyph(U'c'));
    // A segment count beyond the subtable.
    std::vector<std::uint8_t> manySegments = cmap;
    manySegments.at(12 + 6)                = 0xFF;
    EXPECT_EQ(errorOf(ReportFontMetrics::fromBytes(smallFont(manySegments).bytes())),
              ErrorCode::PARSE);
}

}  // namespace
