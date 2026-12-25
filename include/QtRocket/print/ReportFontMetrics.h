#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// The metrics of the font the printed reports are set in, read from the TrueType file itself:
/// what OpenRocket's reports get from iText 5.5.13.3 for the DejaVu Serif it bundles
/// (ITextHelper.getBaseFont(): BaseFont.createFont("/dejavu-font/DejaVuSerif.ttf", IDENTITY_H,
/// EMBEDDED), a TrueTypeFontUnicode). The reports' layout (ReportParagraph, ReportTable,
/// ReportFlow) breaks lines and places texts with these widths alone, so a report is laid out
/// in the core, without a GUI font; the GUI embeds the same file and draws each text where the
/// layout put it. QtRocket ships the font as OpenRocket does, in the data directory
/// (kBundledFontPath).
///
/// iText's rules, which the probe report-layout of tools/openrocket-print pins:
/// - a glyph's width is its advance in the table hmtx times 1000 divided by the font's units per
///   em (head), an integer division: thousandths of the font size. A glyph index at or beyond
///   hhea's numberOfHMetrics takes the last advance;
/// - a code point's glyph comes from the cmap subtable of platform 3 and encoding 10 (format 12)
///   when the font has one, else from the one of platform 3 and encoding 1 (format 4); a code
///   point the subtable does not map has no glyph and the width 0;
/// - a text's width is the sum of its code points' widths, as a float times 0.001F times the font
///   size (BaseFont.getWidthPoint()); no kerning;
/// - the ascent and descent are the OS/2 table's typographic ones times the size over the units
///   per em (BaseFont.getFontDescriptor(ASCENT) and (DESCENT)); the layout does not use them.
///
/// A font file is read with every offset checked: a file that is cut off, or whose tables point
/// outside it, is a PARSE error and never read beyond its end.
class ReportFontMetrics
{
public:
    /// Where the reports' font is in the data directory (data/ in the source tree,
    /// share/QtRocket/ beside an installed program): OpenRocket's
    /// swing/src/main/resources/dejavu-font/DejaVuSerif.ttf, byte for byte.
    static constexpr std::string_view kBundledFontPath = "fonts/dejavu/DejaVuSerif.ttf";

    /// The metrics of the TrueType font in @p font (the whole file).
    [[nodiscard]] static Result<ReportFontMetrics> fromBytes(std::span<const std::byte> font);

    /// The metrics of the TrueType font file @p path.
    [[nodiscard]] static Result<ReportFontMetrics> fromFile(const std::filesystem::path& path);

    /// head's unitsPerEm (2048 for DejaVu Serif).
    [[nodiscard]] int unitsPerEm() const noexcept { return m_unitsPerEm; }

    /// True when the font's character map maps @p codePoint (BaseFont.charExists()).
    [[nodiscard]] bool hasGlyph(char32_t codePoint) const noexcept;

    /// The width of @p codePoint's glyph in thousandths of the font size (BaseFont.getWidth(int)),
    /// 0 when the font has no glyph for it.
    [[nodiscard]] int glyphWidth(char32_t codePoint) const noexcept;

    /// The width of glyph 0, the box a font shows for a character it lacks, in thousandths of the
    /// font size.
    [[nodiscard]] int missingGlyphWidth() const noexcept { return m_widths.front(); }

    /// The sum of glyphWidth() over the code points of the UTF-8 @p text
    /// (BaseFont.getWidth(String)).
    [[nodiscard]] int textWidthUnits(std::string_view text) const noexcept;

    /// The width of the UTF-8 @p text at @p size points: float(textWidthUnits()) * 0.001F * size
    /// (BaseFont.getWidthPoint(String, float), float arithmetic).
    [[nodiscard]] float textWidth(std::string_view text, float size) const noexcept;

    /// OS/2's sTypoAscender at @p size points.
    [[nodiscard]] float ascent(float size) const noexcept;

    /// OS/2's sTypoDescender at @p size points (negative: below the baseline).
    [[nodiscard]] float descent(float size) const noexcept;

private:
    /// A run of code points mapped to consecutive glyphs (a group of a format 12 subtable).
    struct Group
    {
        std::uint32_t first{0};
        std::uint32_t last{0};
        std::uint32_t firstGlyph{0};
    };

    ReportFontMetrics() = default;

    /// The glyph index of @p codePoint, or -1.
    [[nodiscard]] std::int64_t glyphOf(char32_t codePoint) const noexcept;

    int m_unitsPerEm{0};
    int m_typoAscender{0};
    int m_typoDescender{0};
    /// The first numberOfHMetrics glyphs' widths in thousandths of the font size; never empty.
    std::vector<int> m_widths;
    /// The format 12 subtable's groups, in increasing order and apart; empty when the font's
    /// character map is the format 4 one.
    std::vector<Group> m_groups;
    /// The format 4 subtable: the glyph of each code point of the Basic Multilingual Plane, -1
    /// for none; empty when the character map is the format 12 one.
    std::vector<std::int32_t> m_bmpGlyphs;
};

}  // namespace QtRocket
