#include "goldens/LandingDispersionPins.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The schema version of landing-dispersion.json (gen_landing_dispersion_pins.py's
/// SCHEMA_VERSION).
constexpr int kSchemaVersion = 1;

/// The cells of a parameter row: group, parameter, distribution, spread and unit.
constexpr std::size_t kParameterCells = 5;

/// An array of booleans.
[[nodiscard]] std::vector<bool> booleansOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<bool> booleans;
    for (const Json& element : value)
    {
        booleans.push_back(swingPinBool(element, what));
    }
    return booleans;
}

/// An array of arrays of strings (a table's rows).
[[nodiscard]] std::vector<std::vector<std::string>> rowsOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<std::vector<std::string>> rows;
    for (const Json& row : value)
    {
        rows.push_back(swingPinStrings(row, what));
    }
    return rows;
}

/// A walk of SwingEntryPins.
[[nodiscard]] std::vector<SwingEntryPin> walkOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<SwingEntryPin> walk;
    walk.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        walk.push_back(parseSwingEntryPin(value.at(i), i));
    }
    return walk;
}

/// An optional string member (absent or null: nullopt).
[[nodiscard]] std::optional<std::string> optionalString(const Json& object, std::string_view key,
                                                        std::string_view what)
{
    const Json* const value = swingPinOptionalMember(object, key);
    return value == nullptr || value->is_null() ? std::nullopt
                                                : std::optional(swingPinString(*value, what));
}

[[nodiscard]] LandingDispersionParameterRowPin parameterRowOf(const Json&      value,
                                                              std::string_view what)
{
    requireSwingPinMembers(value, {"cells", "bold", "editable", "help", "editor", "distributions"},
                           what);
    LandingDispersionParameterRowPin row;
    row.cells    = swingPinStrings(swingPinMember(value, "cells"), what);
    row.bold     = booleansOf(swingPinMember(value, "bold"), what);
    row.editable = booleansOf(swingPinMember(value, "editable"), what);
    if (row.cells.size() != kParameterCells || row.bold.size() != kParameterCells ||
        row.editable.size() != kParameterCells)
    {
        throw SwingPinFormatError(std::format("{}: not five cells", what));
    }
    row.help            = swingPinString(swingPinMember(value, "help"), what);
    row.editor          = swingPinString(swingPinMember(value, "editor"), what);
    const Json& offered = swingPinMember(value, "distributions");
    requireSwingPinArray(offered, what);
    for (const Json& distribution : offered)
    {
        requireSwingPinMembers(distribution, {"text", "enabled", "tip"}, what);
        row.distributions.push_back(LandingDispersionDistributionPin{
            .text    = swingPinString(swingPinMember(distribution, "text"), what),
            .enabled = swingPinBool(swingPinMember(distribution, "enabled"), what),
            .tip     = optionalString(distribution, "tip", what)});
    }
    return row;
}

[[nodiscard]] LandingDispersionSetupPin setupOf(const Json& value)
{
    requireSwingPinMembers(value, {"walk", "randomSeedEntry", "rows"}, "setup");
    LandingDispersionSetupPin setup;
    setup.walk            = walkOf(swingPinMember(value, "walk"), "setup's walk");
    setup.randomSeedEntry = swingPinCount(swingPinMember(value, "randomSeedEntry"), "setup");
    if (setup.randomSeedEntry >= setup.walk.size() ||
        setup.walk[setup.randomSeedEntry].kind != SwingEntryKind::FIELD)
    {
        throw SwingPinFormatError("setup: the seed's entry is no field of the walk");
    }
    const Json& rows = swingPinMember(value, "rows");
    requireSwingPinArray(rows, "setup's rows");
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        setup.rows.push_back(parameterRowOf(rows.at(i), std::format("setup's row {}", i)));
    }
    return setup;
}

[[nodiscard]] LandingDispersionDesignPin designOf(const Json& value, std::size_t index)
{
    const std::string what = std::format("design {}", index);
    requireSwingPinMembers(value, {"file", "simulation", "simulations", "title", "modality"}, what);
    return LandingDispersionDesignPin{
        .file        = swingPinString(swingPinMember(value, "file"), what),
        .simulation  = swingPinString(swingPinMember(value, "simulation"), what),
        .simulations = swingPinInt(swingPinMember(value, "simulations"), what),
        .title       = swingPinString(swingPinMember(value, "title"), what),
        .modality    = swingPinString(swingPinMember(value, "modality"), what)};
}

[[nodiscard]] LandingDispersionChartPin landingChartOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(value, {"title", "subtitles", "east", "north", "series", "legend"},
                           what);
    LandingDispersionChartPin chart;
    chart.title        = swingPinString(swingPinMember(value, "title"), what);
    chart.subtitles    = swingPinStrings(swingPinMember(value, "subtitles"), what);
    chart.east         = swingPinString(swingPinMember(value, "east"), what);
    chart.north        = swingPinString(swingPinMember(value, "north"), what);
    const Json& series = swingPinMember(value, "series");
    requireSwingPinArray(series, what);
    for (const Json& one : series)
    {
        requireSwingPinMembers(one, {"name", "points", "legend"}, what);
        chart.series.push_back(LandingDispersionSeriesPin{
            .name   = swingPinString(swingPinMember(one, "name"), what),
            .points = swingPinInt(swingPinMember(one, "points"), what),
            .legend = swingPinBool(swingPinMember(one, "legend"), what)});
    }
    chart.legend = swingPinStrings(swingPinMember(value, "legend"), what);
    return chart;
}

[[nodiscard]] LandingDispersionBodyPin bodyOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(
        value, {"index", "name", "summary", "chart", "columns", "columnTips", "rows"}, what);
    LandingDispersionBodyPin body;
    body.index      = swingPinInt(swingPinMember(value, "index"), what);
    body.name       = swingPinString(swingPinMember(value, "name"), what);
    body.summary    = swingPinString(swingPinMember(value, "summary"), what);
    body.chart      = landingChartOf(swingPinMember(value, "chart"), what);
    body.columns    = swingPinStrings(swingPinMember(value, "columns"), what);
    body.columnTips = swingPinStrings(swingPinMember(value, "columnTips"), what);
    body.rows       = rowsOf(swingPinMember(value, "rows"), what);
    return body;
}

[[nodiscard]] std::vector<MonteCarloMarkerPin> markersOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<MonteCarloMarkerPin> markers;
    for (const Json& one : value)
    {
        MonteCarloMarkerPin marker;
        marker.kind = swingPinString(swingPinMember(one, "kind"), what);
        if (marker.kind == "interval")
        {
            requireSwingPinMembers(one, {"kind", "start", "end", "alpha"}, what);
            marker.start = swingPinNumber(swingPinMember(one, "start"), what);
            marker.end   = swingPinNumber(swingPinMember(one, "end"), what);
            marker.alpha = swingPinNumber(swingPinMember(one, "alpha"), what);
        }
        else if (marker.kind == "value")
        {
            requireSwingPinMembers(one, {"kind", "value"}, what);
            marker.value = swingPinNumber(swingPinMember(one, "value"), what);
        }
        else
        {
            throw SwingPinFormatError(std::format("{}: no marker kind {}", what, marker.kind));
        }
        markers.push_back(marker);
    }
    return markers;
}

[[nodiscard]] MonteCarloHistogramPin histogramOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(
        value, {"title", "subtitles", "xLabel", "yLabel", "bins", "markers", "legend"}, what);
    MonteCarloHistogramPin histogram;
    histogram.title     = swingPinString(swingPinMember(value, "title"), what);
    histogram.subtitles = swingPinStrings(swingPinMember(value, "subtitles"), what);
    histogram.xLabel    = swingPinString(swingPinMember(value, "xLabel"), what);
    histogram.yLabel    = swingPinString(swingPinMember(value, "yLabel"), what);
    const Json& bins    = swingPinMember(value, "bins");
    requireSwingPinArray(bins, what);
    for (const Json& bin : bins)
    {
        requireSwingPinArray(bin, what, 3);
        histogram.bins.push_back(MonteCarloBinPin{.start = swingPinNumber(bin.at(0), what),
                                                  .end   = swingPinNumber(bin.at(1), what),
                                                  .count = swingPinNumber(bin.at(2), what)});
    }
    histogram.markers = markersOf(swingPinMember(value, "markers"), what);
    histogram.legend  = swingPinStrings(swingPinMember(value, "legend"), what);
    return histogram;
}

[[nodiscard]] MonteCarloBoxPin boxOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(
        value,
        {"title", "subtitles", "categoryLabel", "valueLabel", "category", "series", "mean",
         "median", "q1", "q3", "minRegular", "maxRegular", "markers", "legend"},
        what);
    MonteCarloBoxPin box;
    box.title         = swingPinString(swingPinMember(value, "title"), what);
    box.subtitles     = swingPinStrings(swingPinMember(value, "subtitles"), what);
    box.categoryLabel = swingPinString(swingPinMember(value, "categoryLabel"), what);
    box.valueLabel    = swingPinString(swingPinMember(value, "valueLabel"), what);
    box.category      = swingPinString(swingPinMember(value, "category"), what);
    box.series        = swingPinString(swingPinMember(value, "series"), what);
    box.mean          = swingPinNumber(swingPinMember(value, "mean"), what);
    box.median        = swingPinNumber(swingPinMember(value, "median"), what);
    box.q1            = swingPinNumber(swingPinMember(value, "q1"), what);
    box.q3            = swingPinNumber(swingPinMember(value, "q3"), what);
    box.minRegular    = swingPinNumber(swingPinMember(value, "minRegular"), what);
    box.maxRegular    = swingPinNumber(swingPinMember(value, "maxRegular"), what);
    box.markers       = markersOf(swingPinMember(value, "markers"), what);
    box.legend        = swingPinStrings(swingPinMember(value, "legend"), what);
    return box;
}

[[nodiscard]] LandingDispersionBranchPin branchOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(value, {"index", "name", "columns", "columnTips", "rows", "charts"},
                           what);
    LandingDispersionBranchPin branch;
    branch.index       = swingPinInt(swingPinMember(value, "index"), what);
    branch.name        = swingPinString(swingPinMember(value, "name"), what);
    branch.columns     = swingPinStrings(swingPinMember(value, "columns"), what);
    branch.columnTips  = swingPinStrings(swingPinMember(value, "columnTips"), what);
    branch.rows        = rowsOf(swingPinMember(value, "rows"), what);
    const Json& charts = swingPinMember(value, "charts");
    requireSwingPinArray(charts, what, branch.rows.size());
    for (std::size_t i = 0; i < charts.size(); ++i)
    {
        const Json&       pair  = charts.at(i);
        const std::string where = std::format("{}, row {}", what, i);
        requireSwingPinMembers(pair, {"histogram", "box"}, where);
        branch.charts.push_back(MonteCarloMetricChartsPin{
            .histogram = histogramOf(swingPinMember(pair, "histogram"), where + "'s histogram"),
            .box       = boxOf(swingPinMember(pair, "box"), where + "'s box")});
    }
    return branch;
}

[[nodiscard]] LandingDispersionResultsPin resultsPinOf(const Json& value, std::size_t index)
{
    const std::string what = std::format("results {}", index);
    requireSwingPinMembers(value,
                           {"case", "example", "simulation", "runCount", "seed", "title",
                            "modality", "elapsedMillis", "walk", "bodies", "branches"},
                           what);
    LandingDispersionResultsPin results;
    results.caseName      = swingPinString(swingPinMember(value, "case"), what);
    results.example       = swingPinString(swingPinMember(value, "example"), what);
    results.simulation    = swingPinString(swingPinMember(value, "simulation"), what);
    results.runCount      = swingPinInt(swingPinMember(value, "runCount"), what);
    results.seed          = swingPinInt(swingPinMember(value, "seed"), what);
    results.title         = swingPinString(swingPinMember(value, "title"), what);
    results.modality      = swingPinString(swingPinMember(value, "modality"), what);
    results.elapsedMillis = swingPinInteger(swingPinMember(value, "elapsedMillis"), what);
    results.walk          = walkOf(swingPinMember(value, "walk"), what + "'s walk");
    const Json& bodies    = swingPinMember(value, "bodies");
    requireSwingPinArray(bodies, what);
    for (std::size_t i = 0; i < bodies.size(); ++i)
    {
        results.bodies.push_back(
            bodyOf(bodies.at(i), std::format("{}, body {}", results.caseName, i)));
    }
    const Json& branches = swingPinMember(value, "branches");
    requireSwingPinArray(branches, what);
    for (std::size_t i = 0; i < branches.size(); ++i)
    {
        results.branches.push_back(
            branchOf(branches.at(i), std::format("{}, branch {}", results.caseName, i)));
    }
    return results;
}

[[nodiscard]] LandingDispersionPins pinsOf(const Json& document)
{
    requireSwingPinMembers(
        document,
        {"schema", "schemaVersion", "generator", "openrocket", "setup", "designs", "results"},
        "the document");
    if (swingPinString(swingPinMember(document, "schema"), "schema") != "landing-dispersion" ||
        swingPinInt(swingPinMember(document, "schemaVersion"), "schemaVersion") != kSchemaVersion)
    {
        throw SwingPinFormatError("not a landing-dispersion table of schema version 1");
    }
    LandingDispersionPins pins;
    pins.commit = swingPinString(swingPinMember(swingPinMember(document, "openrocket"), "commit"),
                                 "the commit");
    pins.setup  = setupOf(swingPinMember(document, "setup"));
    const Json& designs = swingPinMember(document, "designs");
    requireSwingPinArray(designs, "designs");
    for (std::size_t i = 0; i < designs.size(); ++i)
    {
        pins.designs.push_back(designOf(designs.at(i), i));
    }
    const Json& results = swingPinMember(document, "results");
    requireSwingPinArray(results, "results");
    for (std::size_t i = 0; i < results.size(); ++i)
    {
        pins.results.push_back(resultsPinOf(results.at(i), i));
    }
    return pins;
}

/// tests/data/goldens/gui/landing-dispersion/landing-dispersion.json, read and interpreted.
[[nodiscard]] Result<LandingDispersionPins> loadLandingDispersionPins()
{
    const Result<Json> document = loadGoldenJson(landingDispersionPinsPath());
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseLandingDispersionPins(*document);
}

}  // namespace

const LandingDispersionDesignPin* LandingDispersionPins::design(std::string_view file) const
{
    const auto found = std::ranges::find(designs, file, &LandingDispersionDesignPin::file);
    return found == designs.end() ? nullptr : &*found;
}

const LandingDispersionResultsPin* LandingDispersionPins::resultsOf(std::string_view caseName) const
{
    const auto found = std::ranges::find(results, caseName, &LandingDispersionResultsPin::caseName);
    return found == results.end() ? nullptr : &*found;
}

Result<LandingDispersionPins> parseLandingDispersionPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("landing-dispersion.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("landing-dispersion.json: {}", error.what()));
    }
}

Result<LandingDispersionPins> parseLandingDispersionPinsText(std::string_view text)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseLandingDispersionPins(*document);
}

std::filesystem::path landingDispersionPinsPath()
{
    return goldensDir() / "gui" / "landing-dispersion" / "landing-dispersion.json";
}

const Result<LandingDispersionPins>& landingDispersionPins()
{
    static const Result<LandingDispersionPins> kPins = loadLandingDispersionPins();
    return kPins;
}

}  // namespace QtRocket::Test
