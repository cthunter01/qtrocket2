#include "componentanalysis/ComponentAnalysisDialogPins.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The schema version of component-analysis.json (gen_component_analysis_pins.py's
/// SCHEMA_VERSION).
constexpr int kSchemaVersion = 1;

/// The General tab's condition rows (ComponentAnalysisDialogProbe's: Theta, AOA, Mach and
/// RollRate, always the four).
constexpr std::size_t kConditionRowCount = 4;

/// The tables in the order of CADialogTable.
constexpr std::array<CADialogTable, kCADialogTableCount> kTables{
    CADialogTable::STABILITY, CADialogTable::DRAG, CADialogTable::ROLL};

/// An array of strings or nulls (nullopt).
[[nodiscard]] std::vector<std::optional<std::string>> optionalStringsOf(const Json&      value,
                                                                        std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<std::optional<std::string>> strings;
    for (const Json& element : value)
    {
        strings.push_back(element.is_null() ? std::nullopt
                                            : std::optional(swingPinString(element, what)));
    }
    return strings;
}

/// An array of ints.
[[nodiscard]] std::vector<int> intsOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<int> ints;
    for (const Json& element : value)
    {
        ints.push_back(swingPinInt(element, what));
    }
    return ints;
}

[[nodiscard]] std::string stringOf(const Json& object, std::string_view key)
{
    return swingPinString(swingPinMember(object, key), key);
}

[[nodiscard]] CADialogFactsPin factsOf(const Json& dialog)
{
    requireSwingPinMembers(dialog,
                           {"title", "tabs", "close", "ok", "okVisible", "labels", "analysisTabs",
                            "analysisTips", "tables"},
                           "dialog");
    CADialogFactsPin facts;
    facts.title        = stringOf(dialog, "title");
    facts.tabs         = swingPinStrings(swingPinMember(dialog, "tabs"), "tabs");
    facts.close        = stringOf(dialog, "close");
    facts.ok           = stringOf(dialog, "ok");
    facts.okVisible    = swingPinBool(swingPinMember(dialog, "okVisible"), "okVisible");
    facts.labels       = swingPinStrings(swingPinMember(dialog, "labels"), "labels");
    facts.analysisTabs = swingPinStrings(swingPinMember(dialog, "analysisTabs"), "analysisTabs");
    facts.analysisTips = swingPinStrings(swingPinMember(dialog, "analysisTips"), "analysisTips");
    const Json& tables = swingPinMember(dialog, "tables");
    requireSwingPinArray(tables, "dialog tables", kCADialogTableCount);
    for (std::size_t i = 0; i < kCADialogTableCount; ++i)
    {
        requireSwingPinMembers(tables.at(i), {"headers", "headerTips"}, "a table's headers");
        facts.tables.at(i).headers =
            swingPinStrings(swingPinMember(tables.at(i), "headers"), "headers");
        facts.tables.at(i).headerTips =
            optionalStringsOf(swingPinMember(tables.at(i), "headerTips"), "headerTips");
    }
    return facts;
}

[[nodiscard]] CADialogGeneralPin generalOf(const Json& general)
{
    requireSwingPinMembers(general,
                           {"rows", "worst", "warnings", "stages", "configuration",
                            "referenceLength", "referenceArea", "analysisTab"},
                           "general");
    CADialogGeneralPin pin;
    const Json&        rows = swingPinMember(general, "rows");
    requireSwingPinArray(rows, "general rows", kConditionRowCount);
    for (const Json& row : rows)
    {
        requireSwingPinMembers(row, {"name", "text", "unit"}, "a condition row");
        pin.rows.push_back(CADialogConditionPin{.name = stringOf(row, "name"),
                                                .text = stringOf(row, "text"),
                                                .unit = stringOf(row, "unit")});
    }
    pin.worst          = swingPinBool(swingPinMember(general, "worst"), "worst");
    pin.warnings       = swingPinStrings(swingPinMember(general, "warnings"), "warnings");
    const Json& stages = swingPinMember(general, "stages");
    requireSwingPinArray(stages, "stages");
    for (const Json& stage : stages)
    {
        requireSwingPinMembers(stage, {"text", "selected", "enabled"}, "a stage");
        pin.stages.push_back(CADialogStagePin{
            .text     = stringOf(stage, "text"),
            .selected = swingPinBool(swingPinMember(stage, "selected"), "selected"),
            .enabled  = swingPinBool(swingPinMember(stage, "enabled"), "enabled")});
    }
    pin.configuration   = stringOf(general, "configuration");
    pin.referenceLength = stringOf(general, "referenceLength");
    pin.referenceArea   = stringOf(general, "referenceArea");
    pin.analysisTab     = swingPinInt(swingPinMember(general, "analysisTab"), "analysisTab");
    return pin;
}

[[nodiscard]] std::vector<std::optional<CADialogColor>> backgroundOf(const Json& value)
{
    requireSwingPinArray(value, "background");
    std::vector<std::optional<CADialogColor>> colors;
    for (const Json& element : value)
    {
        if (element.is_null())
        {
            colors.emplace_back();
            continue;
        }
        requireSwingPinArray(element, "a background", 3);
        colors.emplace_back(CADialogColor{swingPinInt(element.at(0), "red"),
                                          swingPinInt(element.at(1), "green"),
                                          swingPinInt(element.at(2), "blue")});
    }
    return colors;
}

/// The column a key of "alternatives" names ("4"), or nullopt.
[[nodiscard]] std::optional<int> columnIndexOf(std::string_view key)
{
    if (key.empty() || key.size() > 3)
    {
        return std::nullopt;
    }
    int column = 0;
    for (const char c : key)
    {
        if (c < '0' || c > '9')
        {
            return std::nullopt;
        }
        column = (column * 10) + (c - '0');
    }
    return column;
}

[[nodiscard]] std::map<int, std::vector<std::string>> alternativesOf(const Json& value)
{
    if (!value.is_object())
    {
        throw SwingPinFormatError("alternatives: not an object");
    }
    std::map<int, std::vector<std::string>> alternatives;
    for (const auto& [column, texts] : value.items())
    {
        const std::optional<int> index = columnIndexOf(column);
        if (!index.has_value())
        {
            throw SwingPinFormatError(std::format("alternatives: the column '{}'", column));
        }
        alternatives[*index] = swingPinStrings(texts, "alternatives");
    }
    return alternatives;
}

[[nodiscard]] CADialogRowPin rowOf(const Json& row, CADialogTable table)
{
    requireSwingPinMembers(
        row, {"texts", "depth", "icon", "bold", "striped", "background", "alternatives"}, "a row");
    CADialogRowPin pin;
    pin.texts   = swingPinStrings(swingPinMember(row, "texts"), "texts");
    pin.depth   = swingPinInt(swingPinMember(row, "depth"), "depth");
    pin.icon    = swingPinBool(swingPinMember(row, "icon"), "icon");
    pin.bold    = intsOf(swingPinMember(row, "bold"), "bold");
    pin.striped = intsOf(swingPinMember(row, "striped"), "striped");
    if (table == CADialogTable::DRAG)
    {
        pin.background = backgroundOf(swingPinMember(row, "background"));
    }
    else if (swingPinOptionalMember(row, "background") != nullptr)
    {
        throw SwingPinFormatError("a background outside the drag table");
    }
    if (const Json* const alternatives = swingPinOptionalMember(row, "alternatives");
        alternatives != nullptr)
    {
        pin.alternatives = alternativesOf(*alternatives);
    }
    return pin;
}

[[nodiscard]] CADialogSetPin setOf(const Json& set)
{
    requireSwingPinMembers(set, {"set", "general", "tables"}, "a set");
    CADialogSetPin pin;
    pin.set            = stringOf(set, "set");
    pin.general        = generalOf(swingPinMember(set, "general"));
    const Json& tables = swingPinMember(set, "tables");
    requireSwingPinMembers(tables, {"stability", "drag", "roll"}, "a set's tables");
    for (const CADialogTable table : kTables)
    {
        const Json& rows = swingPinMember(tables, caDialogTableName(table));
        requireSwingPinArray(rows, caDialogTableName(table));
        for (const Json& row : rows)
        {
            pin.tables.at(static_cast<std::size_t>(table)).push_back(rowOf(row, table));
        }
    }
    return pin;
}

[[nodiscard]] CADialogPlotExportPin plotExportOf(const Json& plotExport)
{
    requireSwingPinMembers(plotExport,
                           {"range", "plotRows", "exportRows", "xAxis", "tabs", "tab", "presets",
                            "preset", "exportCount"},
                           "plotExport");
    CADialogPlotExportPin pin;
    const Json&           xAxis = swingPinMember(plotExport, "xAxis");
    requireSwingPinMembers(xAxis, {"items", "selected", "tip"}, "xAxis");
    pin.xAxisItems     = swingPinStrings(swingPinMember(xAxis, "items"), "xAxis items");
    pin.xAxisSelected  = swingPinInt(swingPinMember(xAxis, "selected"), "xAxis selected");
    pin.xAxisTip       = stringOf(xAxis, "tip");
    const Json& ranges = swingPinMember(plotExport, "range");
    requireSwingPinArray(ranges, "range", 3);
    for (const Json& range : ranges)
    {
        requireSwingPinMembers(range, {"text", "unit", "tip"}, "a range spinner");
        pin.range.push_back(CADialogRangePin{.text = stringOf(range, "text"),
                                             .unit = stringOf(range, "unit"),
                                             .tip  = stringOf(range, "tip")});
    }
    pin.tabs             = swingPinStrings(swingPinMember(plotExport, "tabs"), "tabs");
    pin.tab              = swingPinInt(swingPinMember(plotExport, "tab"), "tab");
    pin.presets          = swingPinStrings(swingPinMember(plotExport, "presets"), "presets");
    pin.preset           = swingPinInt(swingPinMember(plotExport, "preset"), "preset");
    const Json& plotRows = swingPinMember(plotExport, "plotRows");
    requireSwingPinArray(plotRows, "plotRows");
    for (const Json& row : plotRows)
    {
        requireSwingPinMembers(row, {"type", "unit", "axis", "components"}, "a plot row");
        pin.plotRows.push_back(CADialogPlotRowPin{.type       = stringOf(row, "type"),
                                                  .unit       = stringOf(row, "unit"),
                                                  .axis       = stringOf(row, "axis"),
                                                  .components = stringOf(row, "components")});
    }
    const Json& exportRows = swingPinMember(plotExport, "exportRows");
    requireSwingPinArray(exportRows, "exportRows");
    for (const Json& row : exportRows)
    {
        requireSwingPinMembers(row, {"name", "selected", "unit", "components"}, "an export row");
        pin.exportRows.push_back(CADialogExportRowPin{
            .name       = stringOf(row, "name"),
            .selected   = swingPinBool(swingPinMember(row, "selected"), "selected"),
            .unit       = stringOf(row, "unit"),
            .components = stringOf(row, "components")});
    }
    pin.exportCount = stringOf(plotExport, "exportCount");
    return pin;
}

[[nodiscard]] CADialogDesignPin designOf(const Json& design)
{
    requireSwingPinMembers(design, {"name", "file", "goldenInput", "rocket", "sets", "plotExport"},
                           "a design");
    CADialogDesignPin pin;
    pin.name         = stringOf(design, "name");
    pin.file         = stringOf(design, "file");
    pin.goldenInput  = stringOf(design, "goldenInput");
    pin.rocket       = stringOf(design, "rocket");
    const Json& sets = swingPinMember(design, "sets");
    requireSwingPinArray(sets, "sets");
    for (const Json& set : sets)
    {
        pin.sets.push_back(setOf(set));
    }
    pin.plotExport = plotExportOf(swingPinMember(design, "plotExport"));
    return pin;
}

[[nodiscard]] ComponentAnalysisDialogPins pinsOf(const Json& document)
{
    requireSwingPinMembers(
        document, {"schema", "schemaVersion", "generator", "openrocket", "dialog", "designs"},
        "the document");
    if (stringOf(document, "schema") != "component-analysis" ||
        swingPinInt(swingPinMember(document, "schemaVersion"), "schemaVersion") != kSchemaVersion)
    {
        throw SwingPinFormatError("not a component-analysis table of schema version 1");
    }
    ComponentAnalysisDialogPins pins;
    pins.schemaVersion    = kSchemaVersion;
    pins.openrocketCommit = stringOf(swingPinMember(document, "openrocket"), "commit");
    pins.dialog           = factsOf(swingPinMember(document, "dialog"));
    const Json& designs   = swingPinMember(document, "designs");
    requireSwingPinArray(designs, "designs");
    for (const Json& design : designs)
    {
        pins.designs.push_back(designOf(design));
    }
    return pins;
}

[[nodiscard]] Result<ComponentAnalysisDialogPins> loadComponentAnalysisDialogPins()
{
    const Result<Json> document = loadGoldenJson(componentAnalysisDialogPinsPath());
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseComponentAnalysisDialogPins(*document);
}

}  // namespace

std::string_view caDialogTableName(CADialogTable table) noexcept
{
    switch (table)
    {
        case CADialogTable::STABILITY:
            return "stability";
        case CADialogTable::DRAG:
            return "drag";
        case CADialogTable::ROLL:
            return "roll";
    }
    return "?";
}

const std::vector<CADialogRowPin>& CADialogSetPin::rows(CADialogTable table) const noexcept
{
    return tables.at(static_cast<std::size_t>(table));
}

const CADialogSetPin* CADialogDesignPin::set(std::string_view setName) const
{
    const auto found = std::ranges::find(sets, setName, &CADialogSetPin::set);
    return found == sets.end() ? nullptr : &*found;
}

const CADialogDesignPin* ComponentAnalysisDialogPins::design(std::string_view name) const
{
    const auto found = std::ranges::find(designs, name, &CADialogDesignPin::name);
    return found == designs.end() ? nullptr : &*found;
}

Result<ComponentAnalysisDialogPins> parseComponentAnalysisDialogPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("component-analysis.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("component-analysis.json: {}", error.what()));
    }
}

std::filesystem::path componentAnalysisDialogPinsPath()
{
    return goldensDir() / "gui" / "component-analysis" / "component-analysis.json";
}

const Result<ComponentAnalysisDialogPins>& componentAnalysisDialogPins()
{
    static const Result<ComponentAnalysisDialogPins> kPins = loadComponentAnalysisDialogPins();
    return kPins;
}

}  // namespace QtRocket::Test
