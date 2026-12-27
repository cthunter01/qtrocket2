#include "print/MonteCarloReportGoldens.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenMonteCarlo.h"
#include "print/PrintReportGoldens.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

[[nodiscard]] std::filesystem::path familyFile(std::string_view file)
{
    return std::filesystem::path{"print"} / "monte-carlo-report" / std::string{file};
}

[[nodiscard]] Error parseError(std::string_view file, std::string_view what)
{
    return Error{
        .code = ErrorCode::PARSE, .message = std::format("{}: {}", file, what), .where = {}};
}

[[nodiscard]] std::string textOf(const Json& object, std::string_view key)
{
    return object.at(key).get<std::string>();
}

[[nodiscard]] std::vector<std::string> textsOf(const Json& object, std::string_view key)
{
    return object.at(key).get<std::vector<std::string>>();
}

/// The page of the paper @p name, upright: a PaperSize's, or iText's A6, which OpenRocket's
/// print settings do not offer; nothing for another name.
[[nodiscard]] std::optional<PageSize> paperNamed(std::string_view name)
{
    if (name == "A6")
    {
        return PageSize{.width = 297.0F, .height = 420.0F, .rotation = 0};
    }
    const std::optional<PaperSize> paper = paperSizeFromName(name);
    return paper.has_value() ? std::optional<PageSize>(paperPageSize(*paper)) : std::nullopt;
}

/// The members a case has in the manifest and in its own file alike, but for its name and its
/// counts. Throws nlohmann's exception for a member that is missing or of another type, and
/// gives a message for a paper or an orientation that is none.
[[nodiscard]] std::optional<std::string> readCaseKeys(const Json&           object,
                                                      MonteCarloReportCase& reportCase)
{
    reportCase.kind                             = textOf(object, "kind");
    reportCase.about                            = textOf(object, "about");
    reportCase.paper                            = textOf(object, "paper");
    const std::optional<PageSize>         paper = paperNamed(reportCase.paper);
    const std::optional<PaperOrientation> orientation =
        paperOrientationFromName(textOf(object, "orientation"));
    if (!paper.has_value() || !orientation.has_value())
    {
        return std::format("the case {}: no such paper or orientation", reportCase.name);
    }
    reportCase.orientation = *orientation;
    reportCase.pageSize    = orient(reportCase.orientation, *paper);
    return std::nullopt;
}

[[nodiscard]] MonteCarloReportToolFix toolFixOf(const Json& entry)
{
    return MonteCarloReportToolFix{.switchName = textOf(entry, "switch"),
                                   .bug        = textOf(entry, "bug"),
                                   .source     = textOf(entry, "source"),
                                   .java       = textOf(entry, "java"),
                                   .qtrocket   = textOf(entry, "qtrocket"),
                                   .rule       = textOf(entry, "rule"),
                                   .cases      = textsOf(entry, "cases")};
}

/// The manifest's chartStyle into @p manifest, each value by its path without the leading
/// slash.
void readChartStyle(const Json& style, MonteCarloReportManifest& manifest)
{
    const Json flat = style.flatten();
    for (const auto& [path, value] : flat.items())
    {
        const std::string name = path.substr(1);
        if (value.is_boolean())
        {
            manifest.chartStyleNumbers.emplace(name, value.get<bool>() ? 1.0 : 0.0);
        }
        else if (value.is_number())
        {
            manifest.chartStyleNumbers.emplace(name, value.get<double>());
        }
        else
        {
            manifest.chartStyleTexts.emplace(name, value.get<std::string>());
        }
    }
}

/// The manifest of @p json; a message for what cannot be read of it.
[[nodiscard]] std::optional<std::string> readManifestOf(const Json&               json,
                                                        MonteCarloReportManifest& manifest)
{
    manifest.family             = textOf(json, "family");
    manifest.itext              = textOf(json, "itext");
    manifest.openRocketCommit   = textOf(json.at("openrocket"), "commit");
    const Json& constants       = json.at("constants");
    manifest.chartPixelWidth    = constants.at("chartPixelWidth").get<double>();
    manifest.chartPixelHeight   = constants.at("chartPixelHeight").get<double>();
    manifest.chartPairGapPixels = constants.at("chartPairGapPixels").get<double>();
    manifest.chartMaximumWidth  = constants.at("chartMaximumWidth").get<double>();
    manifest.chartMaximumHeight = constants.at("chartMaximumHeight").get<double>();
    manifest.pairMaximumHeight  = constants.at("pairMaximumHeight").get<double>();
    manifest.margin             = constants.at("margin").get<double>();
    manifest.imageDrop          = constants.at("imageDrop").get<double>();
    manifest.nearTie            = constants.at("nearTie").get<double>();
    readChartStyle(json.at("chartStyle"), manifest);
    for (const Json& entry : json.at("toolFixes"))
    {
        manifest.toolFixes.push_back(toolFixOf(entry));
    }
    for (const Json& entry : json.at("kept"))
    {
        manifest.kept.push_back({.caseName = textOf(entry, "case"), .text = textOf(entry, "kept")});
    }
    for (const Json& entry : json.at("cases"))
    {
        MonteCarloReportCase reportCase;
        reportCase.name = textOf(entry, "name");
        if (std::optional<std::string> problem = readCaseKeys(entry, reportCase);
            problem.has_value())
        {
            return problem;
        }
        reportCase.entries = entry.at("entries").get<int>();
        reportCase.omitted = entry.at("omitted").get<int>();
        reportCase.file    = textOf(entry, "file");
        reportCase.pages   = entry.at("pages").get<int>();
        reportCase.charts  = entry.at("charts").get<int>();
        manifest.cases.push_back(std::move(reportCase));
    }
    return std::nullopt;
}

[[nodiscard]] Result<MonteCarloReportManifest> readManifest()
{
    constexpr std::string_view kFile = "manifest.json";
    const Result<Json>         json  = loadGoldenJson(familyFile(kFile));
    if (!json.has_value())
    {
        return std::unexpected(json.error());
    }
    MonteCarloReportManifest manifest;
    try
    {
        if (const std::optional<std::string> problem = readManifestOf(*json, manifest);
            problem.has_value())
        {
            return std::unexpected(parseError(kFile, *problem));
        }
    }
    catch (const Json::exception& exception)
    {
        return std::unexpected(parseError(kFile, exception.what()));
    }
    return manifest;
}

[[nodiscard]] std::optional<MonteCarloMetric> metricNamed(std::string_view name)
{
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        if (monteCarloMetricName(metric) == name)
        {
            return metric;
        }
    }
    return std::nullopt;
}

/// A chart of a case's list; nothing for a kind or a metric that is none.
[[nodiscard]] std::optional<MonteCarloReportChart> chartOf(const Json& entry)
{
    MonteCarloReportChart  chart;
    const std::string      kind  = textOf(entry, "kind");
    const std::string_view named = kind;
    chart.entry                  = entry.at("entry").get<std::size_t>();
    if (named == "LANDING")
    {
        chart.kind = MonteCarloReportChart::Kind::LANDING;
        chart.id   = textOf(entry, "body");
        return chart;
    }
    if (named != "HISTOGRAM" && named != "BOX_PLOT")
    {
        return std::nullopt;
    }
    chart.kind = named == "HISTOGRAM" ? MonteCarloReportChart::Kind::HISTOGRAM
                                      : MonteCarloReportChart::Kind::BOX_PLOT;
    chart.id   = textOf(entry, "branch");
    const std::optional<MonteCarloMetric> metric = metricNamed(textOf(entry, "metric"));
    if (!metric.has_value())
    {
        return std::nullopt;
    }
    chart.metric = *metric;
    return chart;
}

[[nodiscard]] MonteCarloReportChartAxis chartAxisOf(const Json& axis)
{
    MonteCarloReportChartAxis read{
        .label = textOf(axis, "label"), .lower = std::nullopt, .upper = std::nullopt};
    if (axis.contains("lower"))
    {
        read.lower = axis.at("lower").get<double>();
        read.upper = axis.at("upper").get<double>();
    }
    return read;
}

[[nodiscard]] Color chartColorOf(const Json& color)
{
    return Color{color.at(0).get<int>(), color.at(1).get<int>(), color.at(2).get<int>(),
                 color.at(3).get<int>()};
}

[[nodiscard]] MonteCarloReportChartSeries chartSeriesOf(const Json& series)
{
    MonteCarloReportChartSeries read{.name = textOf(series, "name"), .points = {}};
    for (const Json& point : series.at("points"))
    {
        read.points.emplace_back(point.at(0).get<double>(), point.at(1).get<double>());
    }
    return read;
}

[[nodiscard]] MonteCarloReportChartBox chartBoxOf(const Json& box)
{
    return MonteCarloReportChartBox{.mean           = box.at("mean").get<double>(),
                                    .median         = box.at("median").get<double>(),
                                    .q1             = box.at("q1").get<double>(),
                                    .q3             = box.at("q3").get<double>(),
                                    .minimumRegular = box.at("minimumRegular").get<double>(),
                                    .maximumRegular = box.at("maximumRegular").get<double>(),
                                    .outliers = box.at("outliers").get<std::vector<double>>()};
}

[[nodiscard]] MonteCarloReportChartMarker chartMarkerOf(const Json& marker)
{
    const bool        interval = textOf(marker, "type") == "INTERVAL";
    const char* const start    = interval ? "start" : "value";
    return MonteCarloReportChartMarker{.interval = interval,
                                       .name  = interval ? std::string{} : textOf(marker, "name"),
                                       .start = marker.at(start).get<double>(),
                                       .end   = marker.at(interval ? "end" : "value").get<double>(),
                                       .strokeWidth = marker.at("stroke").at("width").get<double>(),
                                       .color       = chartColorOf(marker.at("color"))};
}

/// What @p entry, which is @p chart, shows.
[[nodiscard]] MonteCarloReportChartRecord chartRecordOf(const Json&                  entry,
                                                        const MonteCarloReportChart& chart)
{
    MonteCarloReportChartRecord record;
    record.chart      = chart;
    record.title      = textOf(entry, "title");
    record.subtitles  = textsOf(entry, "subtitles");
    record.horizontal = textOf(entry, "orientation") == "HORIZONTAL";
    record.renderer   = textOf(entry, "renderer");
    record.domainAxis = chartAxisOf(entry.at("domainAxis"));
    record.rangeAxis  = chartAxisOf(entry.at("rangeAxis"));
    record.legend     = textsOf(entry, "legend");
    if (chart.kind == MonteCarloReportChart::Kind::LANDING)
    {
        for (const Json& series : entry.at("series"))
        {
            record.series.push_back(chartSeriesOf(series));
        }
        return record;
    }
    if (chart.kind == MonteCarloReportChart::Kind::HISTOGRAM)
    {
        record.metricName = textOf(entry, "series");
        for (const Json& bin : entry.at("bins"))
        {
            record.bins.push_back({.start = bin.at(0).get<double>(),
                                   .end   = bin.at(1).get<double>(),
                                   .count = bin.at(2).get<int>()});
        }
    }
    else
    {
        record.metricName = textOf(entry, "row");
        record.category   = textOf(entry, "column");
        record.box        = chartBoxOf(entry.at("box"));
    }
    for (const Json& marker : entry.at("markers"))
    {
        record.markers.push_back(chartMarkerOf(marker));
    }
    return record;
}

/// The case's charts and what they show; a message for a chart of no kind or metric.
[[nodiscard]] std::optional<std::string> readCharts(const Json&               json,
                                                    MonteCarloReportCaseData& data)
{
    for (const Json& entry : json.at("charts"))
    {
        const std::optional<MonteCarloReportChart> chart = chartOf(entry);
        if (!chart.has_value())
        {
            return std::format("the chart {} is of no kind or metric", data.charts.size());
        }
        data.charts.push_back(*chart);
        data.chartRecords.push_back(chartRecordOf(entry, *chart));
    }
    if (json.contains("javaCharts"))
    {
        for (const Json& entry : json.at("javaCharts"))
        {
            data.javaCharts.push_back({.chart      = entry.at("chart").get<std::size_t>(),
                                       .domainAxis = chartAxisOf(entry.at("domainAxis")),
                                       .rangeAxis  = chartAxisOf(entry.at("rangeAxis"))});
        }
    }
    return std::nullopt;
}

/// An entry of a case: its names and its result, the embedded case of the Monte Carlo goldens'
/// schema with the entry's elapsed time.
[[nodiscard]] Result<MonteCarloReportData::Entry> entryOf(const Json& entry)
{
    Result<GoldenMonteCarloCase> golden = parseGoldenMonteCarloCase(entry.at("result"));
    if (!golden.has_value())
    {
        return std::unexpected(golden.error());
    }
    const std::span<const MonteCarloRunResult> runs = golden->runs();
    return MonteCarloReportData::Entry{
        .simulationName    = textOf(entry, "simulation"),
        .configurationName = textOf(entry, "configuration"),
        .result            = std::make_shared<const MonteCarloResult>(
            golden->monteCarloSettings(), golden->nominal(),
            std::vector<MonteCarloRunResult>(runs.begin(), runs.end()),
            entry.at("elapsedMillis").get<std::int64_t>())};
}

/// The case of @p json; a message for what cannot be read of it.
[[nodiscard]] std::optional<std::string> readCaseOf(const Json&               json,
                                                    MonteCarloReportCaseData& data)
{
    data.info.name = textOf(json, "case");
    if (std::optional<std::string> problem = readCaseKeys(json, data.info); problem.has_value())
    {
        return problem;
    }
    // The file's own page size, which is the paper's in the orientation.
    const Json& size             = json.at("pageSize");
    data.info.pageSize           = PageSize{.width    = size.at("width").get<float>(),
                                            .height   = size.at("height").get<float>(),
                                            .rotation = size.at("rotation").get<int>()};
    data.fixes                   = textsOf(json, "fixes");
    data.data.omittedSimulations = textsOf(json, "omitted");
    for (const Json& entry : json.at("entries"))
    {
        Result<MonteCarloReportData::Entry> made = entryOf(entry);
        if (!made.has_value())
        {
            return std::format("an entry's result: {}", made.error().toString());
        }
        data.data.entries.push_back(std::move(*made));
    }
    if (std::optional<std::string> problem = readCharts(json, data); problem.has_value())
    {
        return problem;
    }
    std::vector<std::string> problems;
    data.pages = printReportPagesOf(json.at("pages"), "page", problems);
    if (json.contains("javaPages"))
    {
        data.javaPages = printReportPagesOf(json.at("javaPages"), "Java's page", problems);
    }
    if (!problems.empty())
    {
        return std::format("{} (and {} more)", problems.front(), problems.size() - 1);
    }
    data.info.entries = static_cast<int>(data.data.entries.size());
    data.info.omitted = static_cast<int>(data.data.omittedSimulations.size());
    data.info.pages   = static_cast<int>(data.pages.size());
    data.info.charts  = static_cast<int>(data.charts.size());
    return std::nullopt;
}

[[nodiscard]] Result<MonteCarloReportCaseData> readCase(const MonteCarloReportCase& reportCase)
{
    const Result<Json> json = loadGoldenJson(familyFile(reportCase.file));
    if (!json.has_value())
    {
        return std::unexpected(json.error());
    }
    MonteCarloReportCaseData data;
    data.info.file = reportCase.file;
    try
    {
        if (const std::optional<std::string> problem = readCaseOf(*json, data); problem.has_value())
        {
            return std::unexpected(parseError(reportCase.file, *problem));
        }
    }
    catch (const Json::exception& exception)
    {
        return std::unexpected(parseError(reportCase.file, exception.what()));
    }
    return data;
}

[[nodiscard]] bool within(double a, double b) noexcept
{
    return std::abs(a - b) <= kPrintReportPositionTolerance;
}

[[nodiscard]] bool samePlace(const Rectangle2D& a, const Rectangle2D& b) noexcept
{
    return within(a.x, b.x) && within(a.y, b.y) && within(a.x + a.width, b.x + b.width) &&
           within(a.y + a.height, b.y + b.height);
}

}  // namespace

std::filesystem::path monteCarloReportGoldenDir()
{
    return goldensDir() / "print" / "monte-carlo-report";
}

const Result<MonteCarloReportManifest>& monteCarloReportManifest()
{
    static const Result<MonteCarloReportManifest> kManifest = readManifest();
    return kManifest;
}

std::vector<MonteCarloReportCase> monteCarloReportCases()
{
    const Result<MonteCarloReportManifest>& manifest = monteCarloReportManifest();
    return manifest.has_value() ? manifest->cases : std::vector<MonteCarloReportCase>{};
}

std::string monteCarloReportCaseTestName(const ::testing::TestParamInfo<MonteCarloReportCase>& info)
{
    std::string name = info.param.name;
    std::ranges::replace(name, '-', '_');
    return name;
}

const Result<MonteCarloReportCaseData>& loadMonteCarloReportCase(
    const MonteCarloReportCase& reportCase)
{
    // The files by name; a map's nodes stay where they are. The tests of one process ask from one
    // thread.
    static std::map<std::string, Result<MonteCarloReportCaseData>, std::less<>> s_files;
    const auto found = s_files.find(reportCase.file);
    if (found != s_files.end())
    {
        return found->second;
    }
    return s_files.emplace(reportCase.file, readCase(reportCase)).first->second;
}

std::vector<std::string> monteCarloReportChartDifferences(const PrintReportPage&     expected,
                                                          std::span<const PrintItem> items)
{
    std::vector<std::string> differences;
    for (const PrintReportBox& box : expected.boxes)
    {
        if (box.chart < 0)
        {
            continue;
        }
        const auto found = std::ranges::find_if(items, [&](const PrintItem& item) {
            return item.kind() == PrintItem::Kind::CHART && samePlace(item.bounds(), box.bounds);
        });
        if (found == items.end())
        {
            differences.push_back(std::format("no chart at ({:.3f}, {:.3f}) for the chart {}",
                                              box.bounds.x, box.bounds.y, box.chart));
        }
        else if (found->reference() != box.chart)
        {
            differences.push_back(std::format("the chart at ({:.3f}, {:.3f}) is {}, not {}",
                                              box.bounds.x, box.bounds.y, found->reference(),
                                              box.chart));
        }
    }
    return differences;
}

}  // namespace QtRocket::Test
