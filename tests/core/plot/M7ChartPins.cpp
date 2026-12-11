#include "plot/M7ChartPins.h"

#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of the table that is missing or of the wrong type: thrown by the readers below and
/// turned into the Error of the parse, so that the readers read straight on.
class ChartPinFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw ChartPinFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw ChartPinFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

[[nodiscard]] double number(const Json& object, std::string_view key)
{
    return numberOf(member(object, key), key);
}

[[nodiscard]] int integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw ChartPinFormatError(std::format("{} is not an integer", what));
    }
    return value.get<int>();
}

[[nodiscard]] std::string string(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_string())
    {
        throw ChartPinFormatError(std::format("{} is not a string", key));
    }
    return value.get<std::string>();
}

/// The string @p key of @p object, or empty when it has none (the optional errors).
[[nodiscard]] std::string optionalString(const Json& object, std::string_view key)
{
    return object.contains(key) ? string(object, key) : std::string{};
}

[[nodiscard]] bool boolean(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_boolean())
    {
        throw ChartPinFormatError(std::format("{} is not a boolean", key));
    }
    return value.get<bool>();
}

/// Refuses @p value unless it is an array (of @p size elements, unless @p size is 0).
void requireArray(const Json& value, std::string_view what, std::size_t size = 0)
{
    if (!value.is_array())
    {
        throw ChartPinFormatError(std::format("{} is not an array", what));
    }
    if (size != 0 && value.size() != size)
    {
        throw ChartPinFormatError(std::format("{} does not hold {} elements", what, size));
    }
}

[[nodiscard]] const Json& array(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

[[nodiscard]] std::vector<double> numbers(const Json& object, std::string_view key)
{
    std::vector<double> values;
    for (const Json& value : array(object, key))
    {
        values.push_back(numberOf(value, key));
    }
    return values;
}

/// [lower, upper], or nullopt for null.
[[nodiscard]] ChartPinRange rangeOf(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (value.is_null())
    {
        return std::nullopt;
    }
    requireArray(value, key, 2);
    return std::array<double, 2>{numberOf(value.at(0), key), numberOf(value.at(1), key)};
}

[[nodiscard]] std::vector<ChartPinBin> binsOf(const Json& value, std::string_view what)
{
    std::vector<ChartPinBin> bins;
    requireArray(value, what);
    for (const Json& bin : value)
    {
        requireArray(bin, what, 4);
        bins.push_back(ChartPinBin{.start = numberOf(bin.at(0), what),
                                   .end   = numberOf(bin.at(1), what),
                                   .count = integerOf(bin.at(2), what),
                                   .x     = numberOf(bin.at(3), what)});
    }
    return bins;
}

[[nodiscard]] ChartPinAutoRange autoRangeOf(const Json& value)
{
    return ChartPinAutoRange{.settings       = string(value, "settings"),
                             .data           = rangeOf(value, "data"),
                             .includesZero   = boolean(value, "includesZero"),
                             .stickyZero     = boolean(value, "stickyZero"),
                             .rangeType      = string(value, "rangeType"),
                             .fixedAutoRange = number(value, "fixedAutoRange"),
                             .minimumSize    = number(value, "minimumSize"),
                             .lowerMargin    = number(value, "lowerMargin"),
                             .upperMargin    = number(value, "upperMargin"),
                             .range          = rangeOf(value, "range"),
                             .error          = optionalString(value, "error")};
}

[[nodiscard]] ChartPinSeries seriesOf(const Json& value)
{
    ChartPinSeries series{.name   = string(value, "name"),
                          .bins   = integerOf(member(value, "bins"), "bins"),
                          .range  = rangeOf(value, "range"),
                          .values = numbers(value, "values"),
                          .result = std::nullopt,
                          .error  = optionalString(value, "error")};
    const Json&    result = member(value, "result");
    if (!result.is_null())
    {
        series.result = binsOf(result, "result");
    }
    return series;
}

[[nodiscard]] ChartPinValueSet valueSetOf(const Json& value)
{
    const Json& histogram = member(value, "histogram");
    const Json& box       = member(value, "box");
    return ChartPinValueSet{
        .name      = string(value, "name"),
        .values    = numbers(value, "values"),
        .histogram = ChartPinHistogram{.bins       = binsOf(member(histogram, "bins"), "bins"),
                                       .xRange     = rangeOf(histogram, "xRange"),
                                       .yRange     = rangeOf(histogram, "yRange"),
                                       .chartError = optionalString(histogram, "chartError")},
        .box       = ChartPinBox{.mean       = number(box, "mean"),
                                 .median     = number(box, "median"),
                                 .q1         = number(box, "q1"),
                                 .q3         = number(box, "q3"),
                                 .minRegular = number(box, "minRegular"),
                                 .maxRegular = number(box, "maxRegular"),
                                 .minOutlier = number(box, "minOutlier"),
                                 .maxOutlier = number(box, "maxOutlier"),
                                 .outliers   = numbers(box, "outliers"),
                                 .valueRange = rangeOf(box, "valueRange"),
                                 .chartError = optionalString(box, "chartError")}};
}

[[nodiscard]] M7ChartPins tableOf(const Json& document)
{
    if (string(document, "schema") != "m7-chart-pins")
    {
        throw ChartPinFormatError(R"(the schema is not "m7-chart-pins")");
    }
    const Json& openrocket = member(document, "openrocket");
    M7ChartPins table{.schemaVersion      = integerOf(member(document, "schemaVersion"), "schema"),
                      .openrocketCommit   = string(openrocket, "commit"),
                      .openrocketVersion  = string(openrocket, "version"),
                      .dirty              = boolean(openrocket, "dirty"),
                      .jfreechart         = string(document, "jfreechart"),
                      .binsForSampleCount = {},
                      .autoRanges         = {},
                      .histogramSeries    = {},
                      .valueSets          = {}};
    for (const Json& pair : array(document, "binsForSampleCount"))
    {
        requireArray(pair, "binsForSampleCount", 2);
        table.binsForSampleCount.push_back(
            {integerOf(pair.at(0), "a sample count"), integerOf(pair.at(1), "a bin count")});
    }
    for (const Json& value : array(document, "autoRanges"))
    {
        table.autoRanges.push_back(autoRangeOf(value));
    }
    for (const Json& value : array(document, "histogramSeries"))
    {
        table.histogramSeries.push_back(seriesOf(value));
    }
    for (const Json& value : array(document, "valueSets"))
    {
        table.valueSets.push_back(valueSetOf(value));
    }
    return table;
}

[[nodiscard]] Result<M7ChartPins> loadM7ChartPins()
{
    const Result<Json> document =
        loadGoldenJson(std::filesystem::path("plots") / "m7-chart-pins.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    try
    {
        return tableOf(*document);
    }
    catch (const ChartPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("m7-chart-pins.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("m7-chart-pins.json: {}", error.what()));
    }
}

}  // namespace

const Result<M7ChartPins>& m7ChartPins()
{
    static const Result<M7ChartPins> kTable = loadM7ChartPins();
    return kTable;
}

}  // namespace QtRocket::Test
