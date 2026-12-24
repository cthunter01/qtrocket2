#include "goldens/GoldenSvgExport.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

// ============================================================================== reading

/// A member of a table that is missing or of the wrong type: thrown by the readers below and
/// turned into the Error of the parse, so that the readers read straight on.
class SvgGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] const Json& svgMember(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw SvgGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] std::string svgStringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw SvgGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string svgString(const Json& object, std::string_view key)
{
    return svgStringOf(svgMember(object, key), key);
}

[[nodiscard]] long long svgIntegerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw SvgGoldenFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

[[nodiscard]] int svgInteger(const Json& object, std::string_view key)
{
    return static_cast<int>(svgIntegerOf(svgMember(object, key), key));
}

[[nodiscard]] double svgNumber(const Json& object, std::string_view key)
{
    const Json& value = svgMember(object, key);
    if (!value.is_number())
    {
        throw SvgGoldenFormatError(std::format("{} is not a number", key));
    }
    return value.get<double>();
}

[[nodiscard]] bool svgBoolean(const Json& object, std::string_view key)
{
    const Json& value = svgMember(object, key);
    if (!value.is_boolean())
    {
        throw SvgGoldenFormatError(std::format("{} is not a boolean", key));
    }
    return value.get<bool>();
}

[[nodiscard]] const Json& svgArray(const Json& object, std::string_view key)
{
    const Json& value = svgMember(object, key);
    if (!value.is_array())
    {
        throw SvgGoldenFormatError(std::format("{} is not an array", key));
    }
    return value;
}

/// A colour as [red, green, blue].
[[nodiscard]] Color svgColor(const Json& object, std::string_view key)
{
    const Json& value = svgMember(object, key);
    if (!value.is_array() || value.size() != 3)
    {
        throw SvgGoldenFormatError(std::format("{} is not [red, green, blue]", key));
    }
    return Color{static_cast<int>(svgIntegerOf(value.at(0), key)),
                 static_cast<int>(svgIntegerOf(value.at(1), key)),
                 static_cast<int>(svgIntegerOf(value.at(2), key))};
}

[[nodiscard]] GoldenSvgInputKind svgKind(const Json& object)
{
    const std::string kind = svgString(object, "kind");
    if (kind == "example")
    {
        return GoldenSvgInputKind::EXAMPLE;
    }
    if (kind == "synthetic")
    {
        return GoldenSvgInputKind::SYNTHETIC;
    }
    throw SvgGoldenFormatError(std::format("an unknown kind {}", kind));
}

[[nodiscard]] GoldenSvgOptionSet svgOptionSetOf(const Json& entry)
{
    return GoldenSvgOptionSet{
        .name        = svgString(entry, "name"),
        .description = svgString(entry, "description"),
        .options =
            SvgExportOptions{svgColor(entry, "strokeColor"), svgNumber(entry, "strokeWidthMm"),
                             svgBoolean(entry, "drawCrosshair"), svgColor(entry, "crosshairColor"),
                             svgNumber(entry, "crosshairSizeMm"), svgBoolean(entry, "showLabels"),
                             svgColor(entry, "labelColor"), svgNumber(entry, "partSpacingM")}};
}

[[nodiscard]] GoldenSvgToolFix svgToolFixOf(const Json& entry)
{
    GoldenSvgToolFix fix{.bug         = svgInteger(entry, "bug"),
                         .description = svgString(entry, "description"),
                         .changes     = {}};
    for (const Json& change : svgArray(entry, "changes"))
    {
        fix.changes.push_back(svgStringOf(change, "changes"));
    }
    return fix;
}

[[nodiscard]] GoldenSvgExportManifest svgManifestOf(const Json& document)
{
    GoldenSvgExportManifest manifest;
    if (svgString(document, "schema") != "svg-export-manifest")
    {
        throw SvgGoldenFormatError("not an svg-export-manifest");
    }
    manifest.schemaVersion     = svgInteger(document, "schemaVersion");
    const Json& openrocket     = svgMember(document, "openrocket");
    manifest.openrocketCommit  = svgString(openrocket, "commit");
    manifest.openrocketVersion = svgString(openrocket, "version");
    manifest.dirty             = svgBoolean(openrocket, "dirty");
    for (const Json& entry : svgArray(document, "options"))
    {
        manifest.options.push_back(svgOptionSetOf(entry));
    }
    for (const Json& entry : svgArray(document, "toolFixes"))
    {
        manifest.toolFixes.push_back(svgToolFixOf(entry));
    }
    for (const Json& entry : svgArray(document, "inputs"))
    {
        manifest.inputs.push_back(GoldenSvgInputEntry{.name  = svgString(entry, "name"),
                                                      .kind  = svgKind(entry),
                                                      .table = svgString(entry, "table")});
    }
    return manifest;
}

[[nodiscard]] GoldenSvgDigest svgDigestFrom(const Json& entry)
{
    const long long size = svgIntegerOf(svgMember(entry, "size"), "size");
    if (size < 0)
    {
        throw SvgGoldenFormatError("a negative size");
    }
    return GoldenSvgDigest{.size   = static_cast<std::size_t>(size),
                           .sha256 = svgString(entry, "sha256")};
}

[[nodiscard]] GoldenSvgOfferedComponent svgOfferedOf(const Json& entry, bool singles)
{
    GoldenSvgOfferedComponent offered{.path      = svgString(entry, "path"),
                                      .javaClass = svgString(entry, "class"),
                                      .name      = svgString(entry, "name"),
                                      .alone     = std::nullopt};
    if (singles)
    {
        if (const Json& alone = svgMember(entry, "alone"); !alone.is_null())
        {
            offered.alone = svgDigestFrom(alone);
        }
    }
    else if (entry.contains("alone"))
    {
        throw SvgGoldenFormatError("an export alone without singles");
    }
    return offered;
}

/// export.json without the texts of the sheets.
[[nodiscard]] GoldenSvgExportCase svgCaseOf(const Json& document)
{
    GoldenSvgExportCase golden;
    if (svgString(document, "schema") != "svg-export")
    {
        throw SvgGoldenFormatError("not an svg-export table");
    }
    golden.schemaVersion = svgInteger(document, "schemaVersion");
    golden.input         = svgString(document, "input");
    golden.kind          = svgKind(document);
    golden.source        = svgString(document, "source");
    if (golden.kind == GoldenSvgInputKind::SYNTHETIC)
    {
        golden.description = svgString(document, "description");
    }
    for (const Json& entry : svgArray(document, "sheets"))
    {
        GoldenSvgSheet sheet{.options = svgString(entry, "options"),
                             .file    = svgString(entry, "file"),
                             .digest  = svgDigestFrom(entry),
                             .text    = {}};
        golden.sheets.push_back(std::move(sheet));
    }
    if (const Json& singles = svgMember(document, "singles"); !singles.is_null())
    {
        golden.singles = svgStringOf(singles, "singles");
    }
    for (const Json& entry : svgArray(document, "offered"))
    {
        golden.offered.push_back(svgOfferedOf(entry, golden.singles.has_value()));
    }
    return golden;
}

/// @p read of @p document, its format errors as ErrorCode::PARSE.
template <typename T, typename Reader>
[[nodiscard]] Result<T> parseSvgGolden(const Json& document, Reader read)
{
    try
    {
        return read(document);
    }
    catch (const SvgGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

[[nodiscard]] Result<GoldenSvgExportManifest> loadSvgManifest()
{
    const Result<Json> document = loadGoldenJson(svgExportGoldensDir() / "manifest.json");
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseSvgGolden<GoldenSvgExportManifest>(*document, svgManifestOf);
}

/// Reads the text of every sheet of @p golden from @p directory.
[[nodiscard]] Result<void> readSheetTexts(GoldenSvgExportCase&         golden,
                                          const std::filesystem::path& directory)
{
    for (GoldenSvgSheet& sheet : golden.sheets)
    {
        Result<std::string> text = readTextFile(directory / sheet.file);
        if (!text)
        {
            return std::unexpected(text.error());
        }
        sheet.text = std::move(*text);
    }
    return {};
}

// ============================================================================== comparing

[[nodiscard]] bool isAsciiDigit(char c) noexcept
{
    return c >= '0' && c <= '9';
}

/// Where the number that starts at @p start of @p line ends (one past its last digit), or nullopt
/// when none starts there (see svgSheetDifferences()).
[[nodiscard]] std::optional<std::size_t> svgNumberEnd(std::string_view line, std::size_t start)
{
    if (start > 0 && (isAsciiDigit(line[start - 1]) || line[start - 1] == '.'))
    {
        return std::nullopt;
    }
    std::size_t end = start;
    if (end < line.size() && line[end] == '-')
    {
        ++end;
    }
    const std::size_t digits = end;
    while (end < line.size() && isAsciiDigit(line[end]))
    {
        ++end;
    }
    if (end == digits || end >= line.size() || line[end] != '.')
    {
        return std::nullopt;
    }
    ++end;
    for (int decimal = 0; decimal < 3; ++decimal, ++end)
    {
        if (end >= line.size() || !isAsciiDigit(line[end]))
        {
            return std::nullopt;
        }
    }
    if (end < line.size() && (isAsciiDigit(line[end]) || line[end] == '.'))
    {
        return std::nullopt;
    }
    return end;
}

/// A piece of a sheet's line: a number or the text between two numbers.
struct SheetToken
{
    bool             number{false};
    std::string_view text;
};

[[nodiscard]] std::vector<SheetToken> sheetTokensOf(std::string_view line)
{
    std::vector<SheetToken> tokens;
    std::size_t             textStart = 0;
    std::size_t             position  = 0;
    while (position < line.size())
    {
        const std::optional<std::size_t> end = svgNumberEnd(line, position);
        if (!end.has_value())
        {
            ++position;
            continue;
        }
        if (position > textStart)
        {
            tokens.push_back(
                {.number = false, .text = line.substr(textStart, position - textStart)});
        }
        tokens.push_back({.number = true, .text = line.substr(position, *end - position)});
        position  = *end;
        textStart = *end;
    }
    if (line.size() > textStart)
    {
        tokens.push_back({.number = false, .text = line.substr(textStart)});
    }
    return tokens;
}

/// The lines of @p text, split at '\n' (a last line without one included).
[[nodiscard]] std::vector<std::string_view> sheetLinesOf(std::string_view text)
{
    std::vector<std::string_view> lines;
    std::size_t                   start = 0;
    while (start < text.size())
    {
        const std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos)
        {
            lines.push_back(text.substr(start));
            break;
        }
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

/// Whether the numbers @p actual and @p expected agree within @p tolerance.
[[nodiscard]] bool sheetNumbersAgree(std::string_view actual, std::string_view expected,
                                     double tolerance)
{
    const std::optional<double> a = Strings::javaParseDouble(actual);
    const std::optional<double> e = Strings::javaParseDouble(expected);
    // The slack covers the decimal text's binary rounding: 0.001 apart is within 0.001.
    return a.has_value() && e.has_value() && std::abs(*a - *e) <= tolerance + 1e-9;
}

/// Whether the pieces @p actual and @p expected agree (numbers within @p tolerance).
[[nodiscard]] bool sheetTokensAgree(const SheetToken& actual, const SheetToken& expected,
                                    double tolerance)
{
    return actual.number == expected.number &&
           (actual.number ? sheetNumbersAgree(actual.text, expected.text, tolerance)
                          : actual.text == expected.text);
}

/// The start of @p line, at most 40 characters of it, to name it in a difference.
[[nodiscard]] std::string lineStart(std::string_view line)
{
    constexpr std::size_t kShown = 40;
    return line.size() <= kShown ? std::string{line} : std::string{line.substr(0, kShown)} + "...";
}

/// How line @p index differs (none when it agrees within @p tolerance): its first piece that
/// differs, or its count of pieces.
[[nodiscard]] std::optional<std::string> lineDifference(std::size_t index, std::string_view actual,
                                                        std::string_view expected, double tolerance)
{
    const std::vector<SheetToken> a = sheetTokensOf(actual);
    const std::vector<SheetToken> e = sheetTokensOf(expected);
    for (std::size_t i = 0; i < std::min(a.size(), e.size()); ++i)
    {
        if (!sheetTokensAgree(a[i], e[i], tolerance))
        {
            return std::format(R"(line {} ({}): "{}" where "{}" is expected (piece {} of {}))",
                               index + 1, lineStart(actual), lineStart(a[i].text),
                               lineStart(e[i].text), i + 1, e.size());
        }
    }
    if (a.size() == e.size())
    {
        return std::nullopt;
    }
    return std::format("line {} ({}): {} pieces where {} are expected", index + 1,
                       lineStart(actual), a.size(), e.size());
}

}  // namespace

const GoldenSvgOptionSet* GoldenSvgExportManifest::findOptions(std::string_view name) const
{
    const auto found = std::ranges::find(options, name, &GoldenSvgOptionSet::name);
    return found == options.end() ? nullptr : &*found;
}

const GoldenSvgToolFix* GoldenSvgExportManifest::findToolFix(int bug) const
{
    const auto found = std::ranges::find(toolFixes, bug, &GoldenSvgToolFix::bug);
    return found == toolFixes.end() ? nullptr : &*found;
}

const GoldenSvgSheet* GoldenSvgExportCase::findSheet(std::string_view options) const
{
    const auto found = std::ranges::find(sheets, options, &GoldenSvgSheet::options);
    return found == sheets.end() ? nullptr : &*found;
}

std::filesystem::path svgExportGoldensDir()
{
    return goldensDir() / "interchange" / "svg-export";
}

const Result<GoldenSvgExportManifest>& goldenSvgExportManifest()
{
    static const Result<GoldenSvgExportManifest> kManifest = loadSvgManifest();
    return kManifest;
}

Result<GoldenSvgExportCase> loadGoldenSvgExportCase(std::string_view input)
{
    const Result<GoldenSvgExportManifest>& manifest = goldenSvgExportManifest();
    if (!manifest)
    {
        return std::unexpected(manifest.error());
    }
    const auto entry = std::ranges::find(manifest->inputs, input, &GoldenSvgInputEntry::name);
    if (entry == manifest->inputs.end())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("the SVG export goldens have no input {}", input));
    }
    const std::filesystem::path table    = svgExportGoldensDir() / entry->table;
    const Result<Json>          document = loadGoldenJson(table);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    Result<GoldenSvgExportCase> golden = parseSvgGolden<GoldenSvgExportCase>(*document, svgCaseOf);
    if (!golden)
    {
        return golden;
    }
    if (const Result<void> read = readSheetTexts(*golden, table.parent_path()); !read)
    {
        return std::unexpected(read.error());
    }
    return golden;
}

Result<LoadedDocument> loadSettledGoldenSvgExportDesign(const GoldenSvgExportCase& golden)
{
    if (golden.kind == GoldenSvgInputKind::EXAMPLE)
    {
        const GoldenExample* const example = findGoldenExample(golden.input);
        if (example == nullptr)
        {
            return fail(ErrorCode::NOT_FOUND, std::format("no example {}", golden.input));
        }
        return loadSettledGoldenExample(*example);
    }
    Result<std::vector<std::byte>> bytes =
        readFile(svgExportGoldensDir() / golden.input / golden.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    Result<LoadedDocument> loaded = loadGoldenExampleFromBytes(std::move(*bytes));
    if (!loaded)
    {
        return loaded;
    }
    if (const Result<int> settled = settleGoldenExample(*loaded); !settled)
    {
        return std::unexpected(settled.error());
    }
    return loaded;
}

GoldenSvgDigest svgDigestOf(std::string_view text)
{
    return GoldenSvgDigest{.size   = text.size(),
                           .sha256 = sha256Hex(std::as_bytes(std::span{text.data(), text.size()}))};
}

std::vector<std::string> svgSheetDifferences(std::string_view actual, std::string_view expected,
                                             double tolerance, std::size_t maxDifferences)
{
    std::vector<std::string>            differences;
    const std::vector<std::string_view> a     = sheetLinesOf(actual);
    const std::vector<std::string_view> e     = sheetLinesOf(expected);
    std::size_t                         found = 0;
    if (a.size() != e.size())
    {
        ++found;
        differences.push_back(std::format("{} lines, expected {}", a.size(), e.size()));
    }
    // sheetLinesOf() gives a last line without its '\n' as one with it: the line ends are
    // SvgBuilder's rule (LF, the last line included), so the final one is compared on its own.
    if (actual.ends_with('\n') != expected.ends_with('\n'))
    {
        ++found;
        differences.emplace_back(expected.ends_with('\n')
                                     ? "the last line ends without a line feed, expected one"
                                     : "the last line ends with a line feed, expected none");
    }
    for (std::size_t index = 0; index < std::min(a.size(), e.size()); ++index)
    {
        const std::optional<std::string> difference =
            lineDifference(index, a[index], e[index], tolerance);
        if (!difference.has_value())
        {
            continue;
        }
        if (++found <= maxDifferences)
        {
            differences.push_back(*difference);
        }
    }
    if (found > maxDifferences)
    {
        differences.push_back(std::format("and {} more", found - maxDifferences));
    }
    return differences;
}

}  // namespace QtRocket::Test
