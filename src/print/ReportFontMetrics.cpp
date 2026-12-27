#include "QtRocket/print/ReportFontMetrics.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The last code point of Unicode.
constexpr std::uint32_t kLastCodePoint = 0x10FFFF;
/// The code points of the Basic Multilingual Plane, which a format 4 subtable maps.
constexpr std::size_t kBmpSize = 0x10000;

/// Big-endian numbers read from a part of the font file. A read outside the part gives 0 and
/// is remembered: ok() is then false, and the caller reports the font as cut off.
class FontBytes
{
public:
    explicit FontBytes(std::span<const std::byte> bytes) noexcept : m_bytes(bytes) { }

    [[nodiscard]] std::size_t size() const noexcept { return m_bytes.size(); }
    [[nodiscard]] bool        ok() const noexcept { return m_ok; }

    /// True when @p length bytes from @p offset are inside the part.
    [[nodiscard]] bool holds(std::size_t offset, std::size_t length) const noexcept
    {
        return offset <= m_bytes.size() && length <= m_bytes.size() - offset;
    }

    [[nodiscard]] std::uint32_t u16(std::size_t offset) noexcept
    {
        if (!holds(offset, 2))
        {
            m_ok = false;
            return 0;
        }
        return (std::to_integer<std::uint32_t>(m_bytes[offset]) << 8) |
               std::to_integer<std::uint32_t>(m_bytes[offset + 1]);
    }

    [[nodiscard]] int i16(std::size_t offset) noexcept
    {
        const std::uint32_t value = u16(offset);
        return value >= 0x8000U ? static_cast<int>(value) - 0x10000 : static_cast<int>(value);
    }

    [[nodiscard]] std::uint32_t u32(std::size_t offset) noexcept
    {
        if (!holds(offset, 4))
        {
            m_ok = false;
            return 0;
        }
        return (u16(offset) << 16) | u16(offset + 2);
    }

    /// The @p length bytes from @p offset, or nothing when they are not all inside the part.
    [[nodiscard]] std::optional<FontBytes> part(std::size_t offset,
                                                std::size_t length) const noexcept
    {
        if (!holds(offset, length))
        {
            return std::nullopt;
        }
        return FontBytes{m_bytes.subspan(offset, length)};
    }

    /// The bytes from @p offset to the end, or nothing when @p offset is beyond it.
    [[nodiscard]] std::optional<FontBytes> from(std::size_t offset) const noexcept
    {
        if (offset > m_bytes.size())
        {
            return std::nullopt;
        }
        return FontBytes{m_bytes.subspan(offset)};
    }

private:
    std::span<const std::byte> m_bytes;
    bool                       m_ok{true};
};

[[nodiscard]] std::unexpected<Error> malformed(std::string_view what)
{
    return fail(ErrorCode::PARSE, std::format("The font file is damaged: {}", what));
}

/// The table @p tag (four characters) of the font @p file, whose directory is checked first.
[[nodiscard]] Result<FontBytes> findTable(FontBytes file, std::string_view tag)
{
    constexpr std::size_t kDirectoryStart = 12;
    constexpr std::size_t kEntrySize      = 16;
    const std::size_t     tableCount      = file.u16(4);
    if (!file.ok() || !file.holds(kDirectoryStart, tableCount * kEntrySize))
    {
        return malformed("its table directory is cut off");
    }
    std::uint32_t wanted = 0;
    for (const char c : tag)
    {
        wanted = (wanted << 8) | static_cast<std::uint32_t>(static_cast<unsigned char>(c));
    }
    for (std::size_t i = 0; i < tableCount; ++i)
    {
        const std::size_t entry = kDirectoryStart + (i * kEntrySize);
        if (file.u32(entry) != wanted)
        {
            continue;
        }
        const std::optional<FontBytes> table = file.part(file.u32(entry + 8), file.u32(entry + 12));
        if (!table.has_value())
        {
            return malformed(std::format("its table {} lies outside the file", tag));
        }
        return *table;
    }
    return malformed(std::format("it has no table {}", tag));
}

/// A group of a format 12 subtable.
struct CodeGroup
{
    std::uint32_t first{0};
    std::uint32_t last{0};
    std::uint32_t firstGlyph{0};
};

/// The groups of the format 12 subtable that starts @p cmapRest: in increasing order, apart,
/// within Unicode.
[[nodiscard]] Result<std::vector<CodeGroup>> readFormat12(FontBytes cmapRest)
{
    constexpr std::size_t          kHeaderSize = 16;
    constexpr std::size_t          kGroupSize  = 12;
    const std::size_t              length      = cmapRest.u32(4);
    const std::size_t              groupCount  = cmapRest.u32(12);
    const std::optional<FontBytes> own         = cmapRest.part(0, length);
    if (!cmapRest.ok() || !own.has_value() || length < kHeaderSize ||
        groupCount > (length - kHeaderSize) / kGroupSize)
    {
        return malformed("its character map (format 12) is cut off");
    }
    FontBytes              subtable = *own;
    std::vector<CodeGroup> groups;
    groups.reserve(groupCount);
    for (std::size_t i = 0; i < groupCount; ++i)
    {
        const std::size_t at = kHeaderSize + (i * kGroupSize);
        const CodeGroup   group{.first      = subtable.u32(at),
                                .last       = subtable.u32(at + 4),
                                .firstGlyph = subtable.u32(at + 8)};
        const bool        afterTheLast = groups.empty() || group.first > groups.back().last;
        if (group.first > group.last || group.last > kLastCodePoint || !afterTheLast)
        {
            return malformed("the groups of its character map (format 12) are out of order");
        }
        groups.push_back(group);
    }
    return groups;
}

/// The glyph of every code point of the Basic Multilingual Plane (-1: none) that the format 4
/// subtable that starts @p cmapRest maps: segment by segment in the table's order, a later
/// segment's mapping replacing an earlier one's, and an entry of the glyph index array outside
/// the subtable skipped (as iText fills its map, TrueTypeFont.readFormat4()).
[[nodiscard]] Result<std::vector<std::int32_t>> readFormat4(FontBytes cmapRest)
{
    constexpr std::size_t          kHeaderSize  = 14;
    const std::size_t              length       = cmapRest.u16(2);
    const std::size_t              segmentCount = cmapRest.u16(6) / 2;
    const std::size_t              endCodes     = kHeaderSize;
    const std::size_t              startCodes   = endCodes + (2 * segmentCount) + 2;
    const std::size_t              deltas       = startCodes + (2 * segmentCount);
    const std::size_t              rangeOffsets = deltas + (2 * segmentCount);
    const std::size_t              glyphIds     = rangeOffsets + (2 * segmentCount);
    const std::optional<FontBytes> own          = cmapRest.part(0, length);
    if (!cmapRest.ok() || !own.has_value() || length < glyphIds)
    {
        return malformed("its character map (format 4) is cut off");
    }
    FontBytes                 subtable     = *own;
    const auto                glyphIdCount = static_cast<std::int64_t>((length - glyphIds) / 2);
    std::vector<std::int32_t> glyphs(kBmpSize, -1);
    for (std::size_t segment = 0; segment < segmentCount; ++segment)
    {
        const std::uint32_t start       = subtable.u16(startCodes + (2 * segment));
        const std::uint32_t end         = subtable.u16(endCodes + (2 * segment));
        const std::uint32_t delta       = subtable.u16(deltas + (2 * segment));
        const std::uint32_t rangeOffset = subtable.u16(rangeOffsets + (2 * segment));
        for (std::uint32_t code = start; code <= end && code != 0xFFFFU; ++code)
        {
            std::uint32_t glyph = (code + delta) & 0xFFFFU;
            if (rangeOffset != 0)
            {
                // The entry of the glyph index array that the offset, counted from its own place
                // in the table, and the code's place in its segment point at.
                const std::int64_t index = static_cast<std::int64_t>(segment) + (rangeOffset / 2) +
                                           (code - start) - static_cast<std::int64_t>(segmentCount);
                if (index < 0 || index >= glyphIdCount)
                {
                    continue;
                }
                const std::size_t at = glyphIds + (2 * static_cast<std::size_t>(index));
                glyph                = (subtable.u16(at) + delta) & 0xFFFFU;
            }
            glyphs[code] = static_cast<std::int32_t>(glyph);
        }
    }
    return glyphs;
}

/// What the table cmap gives: one of the two.
struct CharacterMap
{
    std::vector<CodeGroup>    groups;
    std::vector<std::int32_t> bmpGlyphs;
};

/// The subtable of @p cmap for platform 3 with @p encoding in @p format, if the table lists one.
[[nodiscard]] Result<std::optional<FontBytes>> findSubtable(FontBytes cmap, std::uint32_t encoding,
                                                            std::uint32_t format)
{
    constexpr std::size_t   kRecordsStart      = 4;
    constexpr std::size_t   kRecordSize        = 8;
    constexpr std::uint32_t kMicrosoftPlatform = 3;
    const std::size_t       recordCount        = cmap.u16(2);
    if (!cmap.ok() || !cmap.holds(kRecordsStart, recordCount * kRecordSize))
    {
        return malformed("its character map's directory is cut off");
    }
    for (std::size_t i = 0; i < recordCount; ++i)
    {
        const std::size_t record = kRecordsStart + (i * kRecordSize);
        if (cmap.u16(record) != kMicrosoftPlatform || cmap.u16(record + 2) != encoding)
        {
            continue;
        }
        std::optional<FontBytes> subtable = cmap.from(cmap.u32(record + 4));
        if (!subtable.has_value())
        {
            return malformed("a character map lies outside its table");
        }
        const std::uint32_t found = subtable->u16(0);
        if (!subtable->ok())
        {
            return malformed("a character map is cut off");
        }
        if (found == format)
        {
            return subtable;
        }
    }
    return std::optional<FontBytes>{};
}

[[nodiscard]] Result<CharacterMap> readCharacterMap(FontBytes cmap)
{
    constexpr std::uint32_t                kUnicodeFullEncoding = 10;
    constexpr std::uint32_t                kUnicodeBmpEncoding  = 1;
    CharacterMap                           map;
    const Result<std::optional<FontBytes>> full = findSubtable(cmap, kUnicodeFullEncoding, 12);
    if (!full.has_value())
    {
        return std::unexpected(full.error());
    }
    if (full->has_value())
    {
        Result<std::vector<CodeGroup>> groups = readFormat12(**full);
        if (!groups.has_value())
        {
            return std::unexpected(groups.error());
        }
        map.groups = std::move(*groups);
        return map;
    }
    const Result<std::optional<FontBytes>> bmp = findSubtable(cmap, kUnicodeBmpEncoding, 4);
    if (!bmp.has_value())
    {
        return std::unexpected(bmp.error());
    }
    if (!bmp->has_value())
    {
        return fail(ErrorCode::UNSUPPORTED_FORMAT,
                    "The font file has no Unicode character map (platform 3, encoding 10 in "
                    "format 12 or encoding 1 in format 4)");
    }
    Result<std::vector<std::int32_t>> glyphs = readFormat4(**bmp);
    if (!glyphs.has_value())
    {
        return std::unexpected(glyphs.error());
    }
    map.bmpGlyphs = std::move(*glyphs);
    return map;
}

/// The numbers of the tables head, hhea and OS/2.
struct FontHeader
{
    int         unitsPerEm{0};
    std::size_t advanceCount{0};
    int         typoAscender{0};
    int         typoDescender{0};
};

[[nodiscard]] Result<FontHeader> readHeader(FontBytes file)
{
    constexpr std::size_t kUnitsPerEmOffset    = 18;
    constexpr std::size_t kAdvanceCountOffset  = 34;
    constexpr std::size_t kTypoAscenderOffset  = 68;
    constexpr std::size_t kTypoDescenderOffset = 70;
    Result<FontBytes>     head                 = findTable(file, "head");
    if (!head.has_value())
    {
        return std::unexpected(head.error());
    }
    Result<FontBytes> hhea = findTable(file, "hhea");
    if (!hhea.has_value())
    {
        return std::unexpected(hhea.error());
    }
    Result<FontBytes> os2 = findTable(file, "OS/2");
    if (!os2.has_value())
    {
        return std::unexpected(os2.error());
    }
    FontHeader header;
    header.unitsPerEm    = static_cast<int>(head->u16(kUnitsPerEmOffset));
    header.advanceCount  = hhea->u16(kAdvanceCountOffset);
    header.typoAscender  = os2->i16(kTypoAscenderOffset);
    header.typoDescender = os2->i16(kTypoDescenderOffset);
    if (!head->ok() || !hhea->ok() || !os2->ok())
    {
        return malformed("its table head, hhea or OS/2 is cut off");
    }
    if (header.unitsPerEm == 0)
    {
        return malformed("its units per em are 0");
    }
    if (header.advanceCount == 0)
    {
        return malformed("it has no glyph widths");
    }
    return header;
}

}  // namespace

Result<ReportFontMetrics> ReportFontMetrics::fromBytes(std::span<const std::byte> font)
{
    constexpr std::uint32_t kTrueTypeVersion = 0x00010000U;
    constexpr std::uint32_t kAppleTrueType   = 0x74727565U;  // "true"
    FontBytes               file{font};
    const std::uint32_t     version = file.u32(0);
    if (!file.ok())
    {
        return malformed("it is cut off");
    }
    if (version != kTrueTypeVersion && version != kAppleTrueType)
    {
        return fail(ErrorCode::UNSUPPORTED_FORMAT, "The font file is not a TrueType font");
    }
    const Result<FontHeader> header = readHeader(file);
    if (!header.has_value())
    {
        return std::unexpected(header.error());
    }
    Result<FontBytes> hmtx = findTable(file, "hmtx");
    if (!hmtx.has_value())
    {
        return std::unexpected(hmtx.error());
    }
    if (!hmtx->holds(0, header->advanceCount * 4))
    {
        return malformed("its table hmtx is cut off");
    }
    const Result<FontBytes> cmap = findTable(file, "cmap");
    if (!cmap.has_value())
    {
        return std::unexpected(cmap.error());
    }
    Result<CharacterMap> map = readCharacterMap(*cmap);
    if (!map.has_value())
    {
        return std::unexpected(map.error());
    }

    ReportFontMetrics metrics;
    metrics.m_unitsPerEm    = header->unitsPerEm;
    metrics.m_typoAscender  = header->typoAscender;
    metrics.m_typoDescender = header->typoDescender;
    metrics.m_widths.reserve(header->advanceCount);
    for (std::size_t glyph = 0; glyph < header->advanceCount; ++glyph)
    {
        // iText's TrueTypeFont.readGlyphWidths(): an int division.
        const int advance = static_cast<int>(hmtx->u16(glyph * 4));
        metrics.m_widths.push_back(advance * 1000 / header->unitsPerEm);
    }
    metrics.m_groups.reserve(map->groups.size());
    for (const CodeGroup& group : map->groups)
    {
        metrics.m_groups.push_back(
            {.first = group.first, .last = group.last, .firstGlyph = group.firstGlyph});
    }
    metrics.m_bmpGlyphs = std::move(map->bmpGlyphs);
    return metrics;
}

Result<ReportFontMetrics> ReportFontMetrics::fromFile(const std::filesystem::path& path)
{
    const Result<std::vector<std::byte>> bytes = readFile(path);
    if (!bytes.has_value())
    {
        return std::unexpected(bytes.error());
    }
    Result<ReportFontMetrics> metrics = fromBytes(*bytes);
    if (!metrics.has_value())
    {
        Error error   = metrics.error();
        error.message = std::format("{}: {}", pathToUtf8(path), error.message);
        return std::unexpected(std::move(error));
    }
    return metrics;
}

std::int64_t ReportFontMetrics::glyphOf(char32_t codePoint) const noexcept
{
    const auto code = static_cast<std::uint32_t>(codePoint);
    if (!m_bmpGlyphs.empty())
    {
        return code < m_bmpGlyphs.size() ? std::int64_t{m_bmpGlyphs[code]} : std::int64_t{-1};
    }
    // The first group that ends at or after the code point holds it, or none does.
    const auto group = std::ranges::lower_bound(m_groups, code, {}, &Group::last);
    if (group == m_groups.end() || group->first > code)
    {
        return -1;
    }
    return std::int64_t{group->firstGlyph} + (code - group->first);
}

bool ReportFontMetrics::hasGlyph(char32_t codePoint) const noexcept
{
    return glyphOf(codePoint) >= 0;
}

int ReportFontMetrics::glyphWidth(char32_t codePoint) const noexcept
{
    const std::int64_t glyph = glyphOf(codePoint);
    if (glyph < 0)
    {
        return 0;
    }
    // TrueTypeFont.getGlyphWidth(): a glyph beyond the widths takes the last one.
    const auto last = static_cast<std::int64_t>(m_widths.size()) - 1;
    return m_widths[static_cast<std::size_t>(std::min(glyph, last))];
}

int ReportFontMetrics::textWidthUnits(std::string_view text) const noexcept
{
    int         total    = 0;
    std::size_t position = 0;
    while (position < text.size())
    {
        total += glyphWidth(Strings::nextCodePoint(text, position));
    }
    return total;
}

float ReportFontMetrics::textWidth(std::string_view text, float size) const noexcept
{
    return static_cast<float>(textWidthUnits(text)) * 0.001F * size;
}

float ReportFontMetrics::ascent(float size) const noexcept
{
    return static_cast<float>(m_typoAscender) * size / static_cast<float>(m_unitsPerEm);
}

float ReportFontMetrics::descent(float size) const noexcept
{
    return static_cast<float>(m_typoDescender) * size / static_cast<float>(m_unitsPerEm);
}

}  // namespace QtRocket
