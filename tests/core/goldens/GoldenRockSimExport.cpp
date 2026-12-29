#include "goldens/GoldenRockSimExport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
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
class RockSimGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] const Json& rktMember(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw RockSimGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] std::string rktStringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw RockSimGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string rktString(const Json& object, std::string_view key)
{
    return rktStringOf(rktMember(object, key), key);
}

/// A string, or the empty one for a null.
[[nodiscard]] std::string rktStringOrNone(const Json& object, std::string_view key)
{
    const Json& value = rktMember(object, key);
    return value.is_null() ? std::string{} : rktStringOf(value, key);
}

[[nodiscard]] int rktInteger(const Json& object, std::string_view key)
{
    const Json& value = rktMember(object, key);
    if (!value.is_number_integer())
    {
        throw RockSimGoldenFormatError(std::format("{} is not an integer", key));
    }
    return value.get<int>();
}

[[nodiscard]] bool rktBoolean(const Json& object, std::string_view key)
{
    const Json& value = rktMember(object, key);
    if (!value.is_boolean())
    {
        throw RockSimGoldenFormatError(std::format("{} is not a boolean", key));
    }
    return value.get<bool>();
}

[[nodiscard]] const Json& rktArray(const Json& object, std::string_view key)
{
    const Json& value = rktMember(object, key);
    if (!value.is_array())
    {
        throw RockSimGoldenFormatError(std::format("{} is not an array", key));
    }
    return value;
}

[[nodiscard]] std::vector<std::string> rktStrings(const Json& object, std::string_view key)
{
    std::vector<std::string> strings;
    for (const Json& entry : rktArray(object, key))
    {
        strings.push_back(rktStringOf(entry, key));
    }
    return strings;
}

[[nodiscard]] GoldenRockSimInputKind rktKind(const Json& object)
{
    const std::string kind = rktString(object, "kind");
    if (kind == "example")
    {
        return GoldenRockSimInputKind::EXAMPLE;
    }
    if (kind == "synthetic")
    {
        return GoldenRockSimInputKind::SYNTHETIC;
    }
    if (kind == "text-rules")
    {
        return GoldenRockSimInputKind::TEXT_RULES;
    }
    throw RockSimGoldenFormatError(std::format("an unknown kind {}", kind));
}

[[nodiscard]] GoldenRockSimToolFix rktToolFixOf(const Json& entry)
{
    return GoldenRockSimToolFix{.id       = rktString(entry, "id"),
                                .bug      = rktString(entry, "bug"),
                                .title    = rktString(entry, "title"),
                                .source   = rktString(entry, "source"),
                                .java     = rktString(entry, "java"),
                                .qtrocket = rktString(entry, "qtrocket"),
                                .changes  = rktStrings(entry, "changes")};
}

[[nodiscard]] GoldenRockSimExportManifest rktManifestOf(const Json& document)
{
    GoldenRockSimExportManifest manifest;
    if (rktString(document, "schema") != "rocksim-export-manifest")
    {
        throw RockSimGoldenFormatError("not a rocksim-export-manifest");
    }
    manifest.schemaVersion     = rktInteger(document, "schemaVersion");
    const Json& openrocket     = rktMember(document, "openrocket");
    manifest.openrocketCommit  = rktString(openrocket, "commit");
    manifest.openrocketVersion = rktString(openrocket, "version");
    manifest.dirty             = rktBoolean(openrocket, "dirty");
    for (const Json& entry : rktArray(document, "toolFixes"))
    {
        manifest.toolFixes.push_back(rktToolFixOf(entry));
    }
    for (const Json& entry : rktArray(document, "inputs"))
    {
        manifest.inputs.push_back(GoldenRockSimInputEntry{.name  = rktString(entry, "name"),
                                                          .kind  = rktKind(entry),
                                                          .table = rktString(entry, "table")});
    }
    return manifest;
}

[[nodiscard]] GoldenRockSimDigest rktDigestFrom(const Json& entry)
{
    const Json& size = rktMember(entry, "size");
    if (!size.is_number_unsigned())
    {
        throw RockSimGoldenFormatError("size is not a count of bytes");
    }
    return GoldenRockSimDigest{.size   = size.get<std::size_t>(),
                               .sha256 = rktString(entry, "sha256")};
}

/// The export of @p golden that an entry of "reimports" or "reimportComponents" names.
[[nodiscard]] GoldenRockSimExportFile& rktExportOf(GoldenRockSimExportCase& golden,
                                                   const Json&              entry)
{
    const std::string file = rktString(entry, "file");
    const auto found = std::ranges::find(golden.exports, file, &GoldenRockSimExportFile::file);
    if (found == golden.exports.end())
    {
        throw RockSimGoldenFormatError(std::format("a reimport of {}, which is no export", file));
    }
    return *found;
}

/// The "reimports" and "reimportComponents" of @p document, filed with their exports.
void readReimports(GoldenRockSimExportCase& golden, const Json& document)
{
    for (const Json& entry : rktArray(document, "reimports"))
    {
        GoldenRockSimReimport& reimport = rktExportOf(golden, entry).reimport;
        reimport.loads                  = rktBoolean(entry, "loads");
        if (const Json& error = rktMember(entry, "error"); !error.is_null())
        {
            reimport.error = rktStringOf(error, "error");
        }
        reimport.warnings = rktStrings(entry, "warnings");
    }
    for (const Json& entry : rktArray(document, "reimportComponents"))
    {
        rktExportOf(golden, entry)
            .reimport.components.push_back(
                GoldenRockSimReimportedComponent{.depth     = rktInteger(entry, "depth"),
                                                 .javaClass = rktString(entry, "class"),
                                                 .name      = rktString(entry, "name")});
    }
}

/// export.json without the texts of the exports.
[[nodiscard]] GoldenRockSimExportCase rktCaseOf(const Json& document)
{
    GoldenRockSimExportCase golden;
    if (rktString(document, "schema") != "rocksim-export")
    {
        throw RockSimGoldenFormatError("not a rocksim-export table");
    }
    golden.schemaVersion = rktInteger(document, "schemaVersion");
    golden.input         = rktString(document, "input");
    golden.kind          = rktKind(document);
    golden.source        = rktStringOrNone(document, "source");
    golden.description   = rktStringOrNone(document, "description");
    for (const Json& entry : rktArray(document, "exports"))
    {
        golden.exports.push_back(GoldenRockSimExportFile{
            .file             = rktString(entry, "file"),
            .description      = rktStringOrNone(entry, "description"),
            .digest           = rktDigestFrom(entry),
            .openRocketDigest = rktDigestFrom(rktMember(entry, "openRocket")),
            .text             = {},
            .reimport         = {}});
    }
    readReimports(golden, document);
    return golden;
}

/// @p read of @p document, its format errors as ErrorCode::PARSE.
template <typename T, typename Reader>
[[nodiscard]] Result<T> parseRockSimGolden(const Json& document, Reader read)
{
    try
    {
        return read(document);
    }
    catch (const RockSimGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

[[nodiscard]] Result<GoldenRockSimExportManifest> loadRockSimExportManifest()
{
    const Result<Json> document = loadGoldenJson(rockSimExportGoldensDir() / "manifest.json");
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseRockSimGolden<GoldenRockSimExportManifest>(*document, rktManifestOf);
}

/// Reads the text of every export of @p golden from @p directory, byte for byte.
[[nodiscard]] Result<void> readExportTexts(GoldenRockSimExportCase&     golden,
                                           const std::filesystem::path& directory)
{
    for (GoldenRockSimExportFile& exported : golden.exports)
    {
        Result<std::string> text = readTextFile(directory / exported.file);
        if (!text)
        {
            return std::unexpected(text.error());
        }
        exported.text = std::move(*text);
    }
    return {};
}

// ============================================================================== comparing

/// The elements whose text is a text of the design's, compared exactly whatever it looks like (a
/// part named "1.50", a simulation named "[C6-0.5-0.30]").
constexpr std::array<std::string_view, 7> kTextElements{
    "Name",           "Material",   "ShroudLineMaterial", "Comments",
    "SimulationName", "EngineCode", "EngineMfg"};

[[nodiscard]] bool isDecimalDigit(char c) noexcept
{
    return c >= '0' && c <= '9';
}

/// Where the run of digits that starts at @p start of @p text ends.
[[nodiscard]] std::size_t digitsEnd(std::string_view text, std::size_t start) noexcept
{
    std::size_t end = start;
    while (end < text.size() && isDecimalDigit(text[end]))
    {
        ++end;
    }
    return end;
}

/// Whether @p token is one of the texts JAXB writes for a double that is no number.
[[nodiscard]] bool isNonFiniteToken(std::string_view token) noexcept
{
    return token == "NaN" || token == "INF" || token == "-INF";
}

/// Whether @p token is a finite double as Double.toString() writes one: an optional '-', digits,
/// '.', digits, and an optional exponent 'E' with an optional '-' and digits.
[[nodiscard]] bool isFiniteDoubleToken(std::string_view token) noexcept
{
    const std::size_t whole    = token.starts_with('-') ? 1 : 0;
    const std::size_t wholeEnd = digitsEnd(token, whole);
    if (wholeEnd == whole || wholeEnd >= token.size() || token[wholeEnd] != '.')
    {
        return false;
    }
    const std::size_t fractionEnd = digitsEnd(token, wholeEnd + 1);
    if (fractionEnd == wholeEnd + 1)
    {
        return false;
    }
    if (fractionEnd == token.size())
    {
        return true;
    }
    if (token[fractionEnd] != 'E')
    {
        return false;
    }
    const std::size_t exponent =
        token.substr(fractionEnd + 1).starts_with('-') ? fractionEnd + 2 : fractionEnd + 1;
    const std::size_t exponentEnd = digitsEnd(token, exponent);
    return exponentEnd > exponent && exponentEnd == token.size();
}

[[nodiscard]] bool isDoubleToken(std::string_view token) noexcept
{
    return isNonFiniteToken(token) || isFiniteDoubleToken(token);
}

/// A line that is one element whose text is only doubles: what stands before the text (the
/// indentation and the start tag), the doubles, and the separators between and after them.
struct DoubleLine
{
    std::string_view              head;
    std::vector<std::string_view> doubles;
    std::string                   separators;
};

/// The doubles of @p text and their separators into @p line: false when @p text is not only
/// doubles, one or several between single commas or bars, with at most one separator after the
/// last.
[[nodiscard]] bool readDoubles(std::string_view text, DoubleLine& line)
{
    std::size_t start = 0;
    while (start < text.size())
    {
        const std::size_t      end   = std::min(text.find_first_of(",|", start), text.size());
        const std::string_view token = text.substr(start, end - start);
        if (!isDoubleToken(token))
        {
            return false;
        }
        line.doubles.push_back(token);
        if (end < text.size())
        {
            line.separators += text[end];
        }
        start = end + 1;
    }
    return !line.doubles.empty();
}

/// @p line as a line of doubles, or nullopt when it is none: `<Name>text</Name>` after blanks,
/// the element none of kTextElements, the text only doubles.
[[nodiscard]] std::optional<DoubleLine> doubleLineOf(std::string_view line)
{
    const std::size_t indent = std::min(line.find_first_not_of(' '), line.size());
    if (indent >= line.size() || line[indent] != '<')
    {
        return std::nullopt;
    }
    const std::size_t nameEnd = line.find('>', indent);
    if (nameEnd == std::string_view::npos || nameEnd == indent + 1)
    {
        return std::nullopt;
    }
    const std::string_view name   = line.substr(indent + 1, nameEnd - indent - 1);
    const std::string      endTag = std::format("</{}>", name);
    if (std::ranges::find(kTextElements, name) != kTextElements.end() || !line.ends_with(endTag) ||
        line.size() < nameEnd + 1 + endTag.size())
    {
        return std::nullopt;
    }
    DoubleLine doubles{.head = line.substr(0, nameEnd + 1), .doubles = {}, .separators = {}};
    if (!readDoubles(line.substr(nameEnd + 1, line.size() - endTag.size() - nameEnd - 1), doubles))
    {
        return std::nullopt;
    }
    return doubles;
}

/// The tolerances of a comparison.
struct DoubleTolerance
{
    double relative{0.0};
    double floor{0.0};
};

/// Whether the doubles @p actual and @p expected agree (see rockSimTextDifferences()).
[[nodiscard]] bool doublesAgree(std::string_view actual, std::string_view expected,
                                const DoubleTolerance& tolerance)
{
    if (actual == expected)
    {
        return true;
    }
    if (isNonFiniteToken(actual) || isNonFiniteToken(expected))
    {
        return false;
    }
    const std::optional<double> a = Strings::javaParseDouble(actual);
    const std::optional<double> e = Strings::javaParseDouble(expected);
    if (!a.has_value() || !e.has_value())
    {
        return false;
    }
    if (*a == 0.0 && *e == 0.0)
    {
        return std::signbit(*a) == std::signbit(*e);
    }
    return std::abs(*a - *e) <= std::max(tolerance.floor, tolerance.relative * std::abs(*e));
}

/// The start of @p line without its indentation, at most 60 characters of it, to show it in a
/// difference.
[[nodiscard]] std::string shownLine(std::string_view line)
{
    constexpr std::size_t  kShown = 60;
    const std::size_t      indent = std::min(line.find_first_not_of(' '), line.size());
    const std::string_view text   = line.substr(indent);
    return text.size() <= kShown ? std::string{text} : std::string{text.substr(0, kShown)} + "...";
}

/// How the lines of doubles @p actual and @p expected differ: the first double that does not
/// agree, or nullopt when all agree. Both hold the same number of doubles.
[[nodiscard]] std::optional<std::string> doubleLineDifference(std::size_t            index,
                                                              const DoubleLine&      actual,
                                                              const DoubleLine&      expected,
                                                              const DoubleTolerance& tolerance)
{
    for (std::size_t i = 0; i < expected.doubles.size(); ++i)
    {
        if (!doublesAgree(actual.doubles[i], expected.doubles[i], tolerance))
        {
            return std::format("line {} ({}): {} where {} is expected (number {} of {})", index + 1,
                               shownLine(expected.head), actual.doubles[i], expected.doubles[i],
                               i + 1, expected.doubles.size());
        }
    }
    return std::nullopt;
}

/// How line @p index differs, or nullopt when it agrees.
[[nodiscard]] std::optional<std::string> rockSimLineDifference(std::size_t            index,
                                                               std::string_view       actual,
                                                               std::string_view       expected,
                                                               const DoubleTolerance& tolerance)
{
    if (actual == expected)
    {
        return std::nullopt;
    }
    const std::optional<DoubleLine> a = doubleLineOf(actual);
    const std::optional<DoubleLine> e = doubleLineOf(expected);
    if (a.has_value() && e.has_value() && a->head == e->head && a->separators == e->separators &&
        a->doubles.size() == e->doubles.size())
    {
        return doubleLineDifference(index, *a, *e, tolerance);
    }
    return std::format(R"(line {}: "{}" where "{}" is expected)", index + 1, shownLine(actual),
                       shownLine(expected));
}

/// The lines of @p text, split at '\n' (a last line without one included; a final '\n' starts no
/// line).
[[nodiscard]] std::vector<std::string_view> rockSimLinesOf(std::string_view text)
{
    std::vector<std::string_view> lines;
    std::size_t                   start = 0;
    while (start < text.size())
    {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

// ============================================================================== the warnings

/// The export's warning of @p line.
[[nodiscard]] std::string warningOf(const RockSimMotorLine& line)
{
    if (line.misfiledUnder.empty())
    {
        return RockSimExportContext::motorLeftOut(line.code, line.mount, line.simulation,
                                                  RockSimExportContext::kMotorNeverIgnites);
    }
    return RockSimExportContext::motorMisfiled(line.code, line.mount, line.simulation,
                                               line.misfiledUnder);
}

/// What the export of one simulation of the design synthetic-simulations warns of. The design
/// has the stages Sustainer, Boosters (a parallel stage on the sustainer's tube) and Lower stage,
/// numbered 0, 1 and 2, of which the file holds two: Stage3Parts, the sustainer with its
/// boosters, and Stage2Parts, the lower stage.
struct SimulationsFlight
{
    /// The simulation's name.
    std::string_view simulation;
    /// The code of the sustainer's motor when it never ignites, else empty.
    std::string_view sustainerThatNeverIgnites;
    /// The code of the boosters' motor, which is filed under Stage2Engines.
    std::string_view booster;
    /// The code of the lower stage's motor, which is filed under Stage1Engines.
    std::string_view lower;
};

/// The simulations of the design synthetic-simulations that have motors, in the document's
/// order (the seventh, "No motors", has none and gives no warning).
constexpr std::array<SimulationsFlight, 6> kSimulationsFlights{{
    {.simulation = "Defaults", .sustainerThatNeverIgnites = "", .booster = "C6", .lower = "F52T"},
    {.simulation                = "Average wind, into the wind",
     .sustainerThatNeverIgnites = "",
     .booster                   = "B6",
     .lower                     = "G80T"},
    {.simulation                = "Average wind & a rod direction <123>",
     .sustainerThatNeverIgnites = "",
     .booster                   = "D21T",
     .lower                     = "116G126-13A"},
    {.simulation                = "Multi-level wind, two levels above sea level",
     .sustainerThatNeverIgnites = "",
     .booster                   = "C6",
     .lower                     = "F52T"},
    {.simulation                = "Multi-level wind, 26 levels above ground",
     .sustainerThatNeverIgnites = "D12",
     .booster                   = "C6",
     .lower                     = "F52T"},
    {.simulation                = "A motor that never ignites",
     .sustainerThatNeverIgnites = "D12",
     .booster                   = "C6",
     .lower                     = "F52T"},
}};

/// The motor warnings of the design synthetic-simulations: for each simulation, in the order of
/// its motors, the sustainer's motor that never ignites and is left out, the boosters' motor,
/// which Java files under Stage2Engines though the boosters are parts of the file's first stage
/// (one warning for the two boosters: equal texts), and the lower stage's, which Java files under
/// Stage1Engines, a stage the file does not have.
[[nodiscard]] std::vector<RockSimMotorLine> simulationsMotorLines()
{
    std::vector<RockSimMotorLine> lines;
    for (const SimulationsFlight& flight : kSimulationsFlights)
    {
        if (!flight.sustainerThatNeverIgnites.empty())
        {
            lines.push_back({.simulation    = flight.simulation,
                             .mount         = "Sustainer mount",
                             .code          = flight.sustainerThatNeverIgnites,
                             .misfiledUnder = ""});
        }
        lines.push_back({.simulation    = flight.simulation,
                         .mount         = "Booster mount",
                         .code          = flight.booster,
                         .misfiledUnder = "Stage2Engines"});
        lines.push_back({.simulation    = flight.simulation,
                         .mount         = "Lower mount",
                         .code          = flight.lower,
                         .misfiledUnder = "Stage1Engines"});
    }
    return lines;
}

}  // namespace

const GoldenRockSimToolFix* GoldenRockSimExportManifest::findToolFix(std::string_view id) const
{
    const auto found = std::ranges::find(toolFixes, id, &GoldenRockSimToolFix::id);
    return found == toolFixes.end() ? nullptr : &*found;
}

const GoldenRockSimExportFile* GoldenRockSimExportCase::findExport(std::string_view file) const
{
    const auto found = std::ranges::find(exports, file, &GoldenRockSimExportFile::file);
    return found == exports.end() ? nullptr : &*found;
}

// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const RockSimExportDesignCase& design, std::ostream* out)
{
    *out << design.input;
}

std::filesystem::path rockSimExportGoldensDir()
{
    return goldensDir() / "interchange" / "rocksim-export";
}

const Result<GoldenRockSimExportManifest>& goldenRockSimExportManifest()
{
    static const Result<GoldenRockSimExportManifest> kManifest = loadRockSimExportManifest();
    return kManifest;
}

Result<GoldenRockSimExportCase> loadGoldenRockSimExportCase(std::string_view input)
{
    const Result<GoldenRockSimExportManifest>& manifest = goldenRockSimExportManifest();
    if (!manifest)
    {
        return std::unexpected(manifest.error());
    }
    const auto entry = std::ranges::find(manifest->inputs, input, &GoldenRockSimInputEntry::name);
    if (entry == manifest->inputs.end())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("the RockSim export goldens have no input {}", input));
    }
    const std::filesystem::path table    = rockSimExportGoldensDir() / entry->table;
    const Result<Json>          document = loadGoldenJson(table);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    Result<GoldenRockSimExportCase> golden =
        parseRockSimGolden<GoldenRockSimExportCase>(*document, rktCaseOf);
    if (!golden)
    {
        return golden;
    }
    if (const Result<void> read = readExportTexts(*golden, table.parent_path()); !read)
    {
        return std::unexpected(read.error());
    }
    return golden;
}

Result<LoadedDocument> loadSettledGoldenRockSimExportDesign(const GoldenRockSimExportCase& golden)
{
    if (golden.kind == GoldenRockSimInputKind::TEXT_RULES)
    {
        return fail(ErrorCode::NOT_FOUND, std::format("{} has no design", golden.input));
    }
    if (golden.kind == GoldenRockSimInputKind::EXAMPLE)
    {
        const GoldenExample* const example = findGoldenExample(golden.input);
        if (example == nullptr)
        {
            return fail(ErrorCode::NOT_FOUND, std::format("no example {}", golden.input));
        }
        return loadSettledGoldenExample(*example);
    }
    Result<std::vector<std::byte>> bytes =
        readFile(rockSimExportGoldensDir() / golden.input / golden.source);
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

std::vector<RockSimExportDesignCase> rockSimExportDesignCases()
{
    std::vector<RockSimExportDesignCase>       cases;
    const Result<GoldenRockSimExportManifest>& manifest = goldenRockSimExportManifest();
    if (!manifest)
    {
        return cases;
    }
    for (const GoldenRockSimInputEntry& input : manifest->inputs)
    {
        if (input.kind != GoldenRockSimInputKind::TEXT_RULES)
        {
            cases.push_back(RockSimExportDesignCase{.input = input.name});
        }
    }
    return cases;
}

std::string rockSimExportDesignCaseTestName(
    const ::testing::TestParamInfo<RockSimExportDesignCase>& parameter)
{
    std::string name = parameter.param.input;
    std::ranges::replace(name, '-', '_');
    return name;
}

std::vector<std::string> RockSimExpectedWarnings::texts() const
{
    std::vector<std::string> all = ofTheDesign;
    for (const RockSimMotorLine& line : ofTheMotors)
    {
        all.push_back(warningOf(line));
    }
    return all;
}

RockSimExpectedWarnings expectedRockSimExportWarnings(std::string_view input)
{
    if (input == "example-chute-release" || input == "example-dual-parachute-deployment" ||
        input == "example-two-stage-high-power-rocket")
    {
        return {.ofTheDesign = {RockSimExportContext::componentLeftOut("Rail Button")},
                .ofTheMotors = {}};
    }
    if (input == "example-parallel-booster-staging")
    {
        return {.ofTheDesign = {RockSimExportContext::componentLeftOut("Rail Button")},
                .ofTheMotors = {{.simulation    = "Simulation 1",
                                 .mount         = "Booster Motor Tube",
                                 .code          = "E12",
                                 .misfiledUnder = "Stage2Engines"}}};
    }
    if (input == "synthetic-airframe")
    {
        return {
            .ofTheDesign =
                {
                    RockSimExportContext::rocketOverride(R"(Airframe: <four> stages & "shapes")"),
                    RockSimExportContext::stageOverride("Second"),
                    RockSimExportContext::stageOverride("Third"),
                    RockSimExportContext::stageLeftOut("Fourth"),
                },
            .ofTheMotors = {}};
    }
    if (input == "synthetic-attachments")
    {
        return {.ofTheDesign =
                    {
                        RockSimExportContext::launchLugInstances("Two lugs", 2),
                        RockSimExportContext::componentLeftOut("Rail buttons"),
                        RockSimExportContext::componentLeftOut("Boxed parachute"),
                        RockSimExportContext::componentLeftOut("Boxed tube"),
                        RockSimExportContext::componentLeftOut("Boxed battery"),
                        RockSimExportContext::subcomponentOverride(
                            "Tube with a covering mass override"),
                    },
                .ofTheMotors = {}};
    }
    if (input == "synthetic-simulations")
    {
        return {.ofTheDesign = {}, .ofTheMotors = simulationsMotorLines()};
    }
    return {};
}

GoldenRockSimDigest rockSimDigestOf(std::string_view text)
{
    return GoldenRockSimDigest{
        .size   = text.size(),
        .sha256 = sha256Hex(std::as_bytes(std::span{text.data(), text.size()}))};
}

std::vector<std::string> rockSimTextDifferences(std::string_view actual, std::string_view expected,
                                                double relativeTolerance, double absoluteFloor,
                                                std::size_t maxDifferences)
{
    const DoubleTolerance    tolerance{.relative = relativeTolerance, .floor = absoluteFloor};
    std::vector<std::string> differences;
    const std::vector<std::string_view> a     = rockSimLinesOf(actual);
    const std::vector<std::string_view> e     = rockSimLinesOf(expected);
    std::size_t                         found = 0;
    if (a.size() != e.size())
    {
        ++found;
        differences.push_back(std::format("{} lines, expected {}", a.size(), e.size()));
    }
    // rockSimLinesOf() gives a last line with a line feed as one without: JAXB writes none after
    // the last tag, so the end is compared on its own.
    if (actual.ends_with('\n') != expected.ends_with('\n'))
    {
        ++found;
        differences.emplace_back(expected.ends_with('\n')
                                     ? "the text ends without a line feed, expected one"
                                     : "the text ends with a line feed, expected none");
    }
    for (std::size_t index = 0; index < std::min(a.size(), e.size()); ++index)
    {
        const std::optional<std::string> difference =
            rockSimLineDifference(index, a[index], e[index], tolerance);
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
