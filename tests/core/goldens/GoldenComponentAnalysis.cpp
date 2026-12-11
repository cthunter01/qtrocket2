#include "goldens/GoldenComponentAnalysis.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of a table that is missing or of the wrong type: thrown by the readers below and
/// turned into the Error of the parse, so that the readers read straight on.
class CAGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

/// The names of the data types, in the order of CADataTypeId.
constexpr std::array<std::pair<CADataTypeId, std::string_view>, 14> kTypeNames{{
    {CADataTypeId::CP_X, "CP_X"},
    {CADataTypeId::CNA, "CNA"},
    {CADataTypeId::PRESSURE_CD, "PRESSURE_CD"},
    {CADataTypeId::BASE_CD, "BASE_CD"},
    {CADataTypeId::FRICTION_CD, "FRICTION_CD"},
    {CADataTypeId::PER_INSTANCE_CD, "PER_INSTANCE_CD"},
    {CADataTypeId::TOTAL_CD, "TOTAL_CD"},
    {CADataTypeId::ROLL_FORCING_COEFFICIENT, "ROLL_FORCING_COEFFICIENT"},
    {CADataTypeId::ROLL_DAMPING_COEFFICIENT, "ROLL_DAMPING_COEFFICIENT"},
    {CADataTypeId::TOTAL_ROLL_COEFFICIENT, "TOTAL_ROLL_COEFFICIENT"},
    {CADataTypeId::WIND_DIRECTION, "WIND_DIRECTION"},
    {CADataTypeId::AOA, "AOA"},
    {CADataTypeId::MACH, "MACH"},
    {CADataTypeId::ROLL_RATE, "ROLL_RATE"},
}};

[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw CAGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw CAGoldenFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

[[nodiscard]] double number(const Json& object, std::string_view key)
{
    return numberOf(member(object, key), key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw CAGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string string(const Json& object, std::string_view key)
{
    return stringOf(member(object, key), key);
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw CAGoldenFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

[[nodiscard]] int integer(const Json& object, std::string_view key)
{
    return static_cast<int>(integerOf(member(object, key), key));
}

[[nodiscard]] std::size_t count(const Json& object, std::string_view key)
{
    const long long value = integerOf(member(object, key), key);
    if (value < 0)
    {
        throw CAGoldenFormatError(std::format("{} is negative", key));
    }
    return static_cast<std::size_t>(value);
}

[[nodiscard]] bool booleanOf(const Json& value, std::string_view what)
{
    if (!value.is_boolean())
    {
        throw CAGoldenFormatError(std::format("{} is not a boolean", what));
    }
    return value.get<bool>();
}

[[nodiscard]] bool boolean(const Json& object, std::string_view key)
{
    return booleanOf(member(object, key), key);
}

/// Refuses @p value unless it is an array.
void requireArray(const Json& value, std::string_view what)
{
    if (!value.is_array())
    {
        throw CAGoldenFormatError(std::format("{} is not an array", what));
    }
}

[[nodiscard]] const Json& array(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

/// Refuses @p value unless it is an array of @p size elements.
void requireRow(const Json& value, std::size_t size, std::string_view what)
{
    requireArray(value, what);
    if (value.size() != size)
    {
        throw CAGoldenFormatError(std::format("{} has not {} elements", what, size));
    }
}

[[nodiscard]] std::vector<double> numbers(const Json& value, std::string_view what)
{
    requireArray(value, what);
    std::vector<double> values;
    for (const Json& element : value)
    {
        values.push_back(numberOf(element, what));
    }
    return values;
}

[[nodiscard]] CADataTypeId typeOf(const Json& value, std::string_view what)
{
    const std::string                 name = stringOf(value, what);
    const std::optional<CADataTypeId> type = goldenCADataType(name);
    if (!type.has_value())
    {
        throw CAGoldenFormatError(std::format("{}: no data type {}", what, name));
    }
    return *type;
}

[[nodiscard]] GoldenCAConditions conditionsOf(const Json& value)
{
    return GoldenCAConditions{.theta    = number(value, "theta"),
                              .aoa      = number(value, "aoa"),
                              .mach     = number(value, "mach"),
                              .rollRate = number(value, "rollRate")};
}

[[nodiscard]] GoldenCASweepDefinition sweepDefinitionOf(const Json& value)
{
    const std::string components = string(value, "components");
    if (components != "all" && components != "assemblies")
    {
        throw CAGoldenFormatError(std::format("a sweep's components are {}", components));
    }
    GoldenCASweepDefinition sweep{.name          = string(value, "name"),
                                  .domain        = typeOf(member(value, "domain"), "domain"),
                                  .min           = number(value, "min"),
                                  .max           = number(value, "max"),
                                  .delta         = number(value, "delta"),
                                  .stride        = count(value, "stride"),
                                  .rocketStride  = count(value, "rocketStride"),
                                  .allComponents = components == "all",
                                  .values        = numbers(member(value, "values"), "values")};
    if (sweep.stride == 0 || sweep.rocketStride == 0)
    {
        throw CAGoldenFormatError("a sweep's stride is 0");
    }
    return sweep;
}

[[nodiscard]] GoldenCAExport exportOf(const Json& value)
{
    GoldenCAExport csv{.sweep               = string(value, "sweep"),
                       .fields              = {},
                       .fieldSeparator      = string(value, "fieldSeparator"),
                       .decimalPlaces       = integer(value, "decimalPlaces"),
                       .exponentialNotation = boolean(value, "exponentialNotation"),
                       .commentStarter      = string(value, "commentStarter"),
                       .analysisComments    = boolean(value, "analysisComments"),
                       .fieldDescriptions   = boolean(value, "fieldDescriptions")};
    for (const Json& field : array(value, "fields"))
    {
        csv.fields.push_back(typeOf(field, "fields"));
    }
    if (string(value, "components") != "rocket" || string(value, "units") != "default")
    {
        throw CAGoldenFormatError("the export is not of the rocket's columns in the default units");
    }
    return csv;
}

[[nodiscard]] GoldenCAManifest manifestOf(const Json& document)
{
    if (string(document, "schema") != "component-analysis-manifest")
    {
        throw CAGoldenFormatError(R"(the schema is not "component-analysis-manifest")");
    }
    GoldenCAManifest manifest;
    manifest.schemaVersion     = integer(document, "schemaVersion");
    const Json& openrocket     = member(document, "openrocket");
    manifest.openrocketCommit  = string(openrocket, "commit");
    manifest.openrocketVersion = string(openrocket, "version");
    manifest.dirty             = boolean(openrocket, "dirty");
    const Json& conditions     = member(document, "conditions");
    manifest.worst             = conditionsOf(member(conditions, "worst"));
    manifest.fixed             = conditionsOf(member(conditions, "fixed"));
    manifest.supersonic        = conditionsOf(member(conditions, "supersonic"));
    for (const Json& sweep : array(document, "sweeps"))
    {
        manifest.sweeps.push_back(sweepDefinitionOf(sweep));
    }
    manifest.csv = exportOf(member(document, "csv"));
    for (const Json& fix : array(document, "toolFixes"))
    {
        manifest.toolFixes.push_back(integer(fix, "bug"));
    }
    for (const Json& input : array(document, "inputs"))
    {
        manifest.inputs.push_back(GoldenCAInputEntry{.name = string(input, "name"),
                                                     .kind = string(input, "kind"),
                                                     .file = string(input, "file")});
    }
    if (manifest.findSweep(manifest.csv.sweep) == nullptr)
    {
        throw CAGoldenFormatError(std::format("the export's sweep {} is none", manifest.csv.sweep));
    }
    return manifest;
}

/// [path, name, depth, motor, each, all, cg, cp, cna].
[[nodiscard]] GoldenCAStabilityRow stabilityRowOf(const Json& value)
{
    requireRow(value, 9, "a stability row");
    const Json& r = value;
    return GoldenCAStabilityRow{.path          = stringOf(r.at(0), "path"),
                                .name          = stringOf(r.at(1), "name"),
                                .depth         = static_cast<int>(integerOf(r.at(2), "depth")),
                                .motor         = booleanOf(r.at(3), "motor"),
                                .eachMass      = numberOf(r.at(4), "each"),
                                .aggregateMass = numberOf(r.at(5), "all"),
                                .cg            = numberOf(r.at(6), "cg"),
                                .cp            = numberOf(r.at(7), "cp"),
                                .cna           = numberOf(r.at(8), "cna")};
}

/// [path, name, pressure, base, friction, per instance, total].
[[nodiscard]] GoldenCADragRow dragRowOf(const Json& value)
{
    requireRow(value, 7, "a drag row");
    const Json& r = value;
    return GoldenCADragRow{.path          = stringOf(r.at(0), "path"),
                           .name          = stringOf(r.at(1), "name"),
                           .pressureCD    = numberOf(r.at(2), "pressure"),
                           .baseCD        = numberOf(r.at(3), "base"),
                           .frictionCD    = numberOf(r.at(4), "friction"),
                           .perInstanceCD = numberOf(r.at(5), "per instance"),
                           .totalCD       = numberOf(r.at(6), "total")};
}

/// [path, name, forcing, damping, total].
[[nodiscard]] GoldenCARollRow rollRowOf(const Json& value)
{
    requireRow(value, 5, "a roll row");
    const Json& r = value;
    return GoldenCARollRow{.path        = stringOf(r.at(0), "path"),
                           .name        = stringOf(r.at(1), "name"),
                           .rollForcing = numberOf(r.at(2), "forcing"),
                           .rollDamping = numberOf(r.at(3), "damping"),
                           .totalRoll   = numberOf(r.at(4), "total")};
}

[[nodiscard]] GoldenCATables tablesOf(const Json& value)
{
    GoldenCATables tables{.theta           = number(value, "theta"),
                          .referenceLength = number(value, "refLength"),
                          .referenceArea   = number(value, "refArea"),
                          .stability       = {},
                          .drag            = {},
                          .roll            = {},
                          .warnings        = {}};
    for (const Json& r : array(value, "stability"))
    {
        tables.stability.push_back(stabilityRowOf(r));
    }
    for (const Json& r : array(value, "drag"))
    {
        tables.drag.push_back(dragRowOf(r));
    }
    for (const Json& r : array(value, "roll"))
    {
        tables.roll.push_back(rollRowOf(r));
    }
    for (const Json& warning : array(value, "warnings"))
    {
        tables.warnings.push_back(stringOf(warning, "warnings"));
    }
    return tables;
}

[[nodiscard]] GoldenCAConfiguration configurationOf(const Json& value)
{
    const Json& worst = member(value, "worst");
    return GoldenCAConfiguration{.index           = integer(value, "index"),
                                 .id              = string(value, "id"),
                                 .isDefault       = boolean(value, "isDefault"),
                                 .name            = string(value, "name"),
                                 .worstTheta      = number(worst, "theta"),
                                 .worstRecomputed = boolean(worst, "recomputed"),
                                 .worst           = tablesOf(member(worst, "tables")),
                                 .fixed = tablesOf(member(member(value, "fixed"), "tables"))};
}

/// [path, name, type, minimum, maximum, [values]].
[[nodiscard]] GoldenCAColumn columnOf(const Json& value)
{
    requireRow(value, 6, "a column");
    const Json& r = value;
    return GoldenCAColumn{.path    = stringOf(r.at(0), "path"),
                          .name    = stringOf(r.at(1), "name"),
                          .type    = typeOf(r.at(2), "type"),
                          .minimum = numberOf(r.at(3), "minimum"),
                          .maximum = numberOf(r.at(4), "maximum"),
                          .values  = numbers(r.at(5), "values")};
}

[[nodiscard]] GoldenCASweep sweepOf(const Json& value)
{
    GoldenCASweep sweep{
        .name = string(value, "name"), .points = count(value, "points"), .columns = {}};
    for (const Json& column : array(value, "columns"))
    {
        sweep.columns.push_back(columnOf(column));
    }
    return sweep;
}

[[nodiscard]] GoldenCAInput inputOf(const Json& document)
{
    if (string(document, "schema") != "component-analysis")
    {
        throw CAGoldenFormatError(R"(the schema is not "component-analysis")");
    }
    GoldenCAInput input;
    input.schemaVersion = integer(document, "schemaVersion");
    input.input         = string(document, "input");
    input.selectedIndex = integer(document, "selectedIndex");
    for (const Json& configuration : array(document, "configurations"))
    {
        input.configurations.push_back(configurationOf(configuration));
    }
    input.supersonic = tablesOf(member(member(document, "supersonic"), "tables"));
    for (const Json& sweep : array(document, "sweeps"))
    {
        input.sweeps.push_back(sweepOf(sweep));
    }
    input.csv = string(document, "csv");
    return input;
}

/// @p read of @p document, its format errors as ErrorCode::PARSE.
template <typename T, typename Reader>
[[nodiscard]] Result<T> parse(const Json& document, Reader read)
{
    try
    {
        return read(document);
    }
    catch (const CAGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

[[nodiscard]] Result<GoldenCAManifest> loadManifest()
{
    const Result<Json> document = loadGoldenJson(componentAnalysisGoldensDir() / "manifest.json");
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseGoldenCAManifest(*document);
}

}  // namespace

std::size_t GoldenCASweepDefinition::strideOf(std::string_view path) const
{
    return path == "/" ? rocketStride : stride;
}

std::vector<std::size_t> GoldenCASweepDefinition::storedIndices(std::string_view path) const
{
    const std::size_t        step = strideOf(path);
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < values.size(); i += step)
    {
        indices.push_back(i);
    }
    if (!values.empty() && indices.back() != values.size() - 1)
    {
        indices.push_back(values.size() - 1);
    }
    return indices;
}

const GoldenCASweepDefinition* GoldenCAManifest::findSweep(std::string_view name) const
{
    const auto found = std::ranges::find(sweeps, name, &GoldenCASweepDefinition::name);
    return found == sweeps.end() ? nullptr : &*found;
}

const GoldenCASweep* GoldenCAInput::findSweep(std::string_view name) const
{
    const auto found = std::ranges::find(sweeps, name, &GoldenCASweep::name);
    return found == sweeps.end() ? nullptr : &*found;
}

std::filesystem::path componentAnalysisGoldensDir()
{
    return goldensDir() / "analysis" / "component-analysis";
}

Result<GoldenCAManifest> parseGoldenCAManifest(const nlohmann::json& document)
{
    return parse<GoldenCAManifest>(document, manifestOf);
}

Result<GoldenCAInput> parseGoldenCAInput(const nlohmann::json& document)
{
    return parse<GoldenCAInput>(document, inputOf);
}

const Result<GoldenCAManifest>& goldenCAManifest()
{
    static const Result<GoldenCAManifest> kManifest = loadManifest();
    return kManifest;
}

Result<GoldenCAInput> loadGoldenCAInput(std::string_view input)
{
    const Result<GoldenCAManifest>& manifest = goldenCAManifest();
    if (!manifest)
    {
        return std::unexpected(manifest.error());
    }
    const auto entry = std::ranges::find(manifest->inputs, input, &GoldenCAInputEntry::name);
    if (entry == manifest->inputs.end())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("the component analysis goldens have no input {}", input));
    }
    const Result<Json> document = loadGoldenJson(componentAnalysisGoldensDir() / entry->file);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseGoldenCAInput(*document);
}

std::optional<CADataTypeId> goldenCADataType(std::string_view name)
{
    for (const auto& [id, typeName] : kTypeNames)
    {
        if (typeName == name)
        {
            return id;
        }
    }
    return std::nullopt;
}

std::string_view goldenCADataTypeName(CADataTypeId id)
{
    for (const auto& [typeId, typeName] : kTypeNames)
    {
        if (typeId == id)
        {
            return typeName;
        }
    }
    return {};
}

}  // namespace QtRocket::Test
