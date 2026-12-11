#include "simulation/customexpression/CustomExpressionReplayGoldens.h"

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

#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "simulation/customexpression/CustomExpressionParityCases.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of a replay file that is missing or of the wrong type: thrown by the readers below
/// and turned into the Error of the load, so that the readers read straight on.
class ReplayGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

/// The member @p key of the object @p object.
[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw ReplayGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw ReplayGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string string(const Json& object, std::string_view key)
{
    return stringOf(member(object, key), key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw ReplayGoldenFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

[[nodiscard]] std::size_t count(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_number_unsigned())
    {
        throw ReplayGoldenFormatError(std::format("{} is not a count", key));
    }
    return value.get<std::size_t>();
}

[[nodiscard]] const Json& array(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_array())
    {
        throw ReplayGoldenFormatError(std::format("{} is not an array", key));
    }
    return value;
}

[[nodiscard]] std::vector<std::string> strings(const Json& object, std::string_view key)
{
    std::vector<std::string> out;
    for (const Json& value : array(object, key))
    {
        out.push_back(stringOf(value, key));
    }
    return out;
}

[[nodiscard]] CustomExpressionComparison comparisonOf(const std::string& text)
{
    if (text == "EXACT")
    {
        return CustomExpressionComparison::EXACT;
    }
    if (text == "TOLERANCE")
    {
        return CustomExpressionComparison::TOLERANCE;
    }
    throw ReplayGoldenFormatError(
        std::format("comparison \"{}\" is neither EXACT nor TOLERANCE", text));
}

[[nodiscard]] CustomExpressionReplayExpression readExpression(const Json& object)
{
    return CustomExpressionReplayExpression{
        .name       = string(object, "name"),
        .symbol     = string(object, "symbol"),
        .unit       = string(object, "unit"),
        .expression = string(object, "expression"),
        .comparison = comparisonOf(string(object, "comparison"))};
}

/// The columns must be "t" and the expressions' symbols, in their order.
void checkColumns(const std::vector<std::string>&                      columns,
                  const std::vector<CustomExpressionReplayExpression>& expressions)
{
    bool same =
        columns.size() == expressions.size() + 1 && !columns.empty() && columns.front() == "t";
    for (std::size_t i = 0; same && i < expressions.size(); ++i)
    {
        same = columns[i + 1] == expressions[i].symbol;
    }
    if (!same)
    {
        throw ReplayGoldenFormatError("the columns are not t and the expressions' symbols");
    }
}

[[nodiscard]] CustomExpressionReplayBranch readBranch(
    const Json& object, const std::vector<CustomExpressionReplayExpression>& expressions)
{
    CustomExpressionReplayBranch branch;
    branch.name    = string(object, "name");
    branch.types   = strings(object, "types");
    branch.columns = strings(object, "columns");
    checkColumns(branch.columns, expressions);
    for (const Json& row : array(object, "rows"))
    {
        if (!row.is_array() || row.size() != branch.columns.size())
        {
            throw ReplayGoldenFormatError(std::format("row {} of branch {} is not {} numbers",
                                                      branch.rows.size(), branch.name,
                                                      branch.columns.size()));
        }
        std::vector<double> values;
        values.reserve(row.size());
        for (const Json& value : row)
        {
            values.push_back(numberOf(value, "a value"));
        }
        branch.rows.push_back(std::move(values));
    }
    return branch;
}

[[nodiscard]] CustomExpressionReplay readReplay(const Json& document)
{
    if (!member(document, "schemaVersion").is_number_integer() ||
        member(document, "schemaVersion").get<int>() != kCustomExpressionReplaySchemaVersion)
    {
        throw ReplayGoldenFormatError(
            std::format("schemaVersion is not {}", kCustomExpressionReplaySchemaVersion));
    }
    CustomExpressionReplay replay;
    replay.commit          = string(member(document, "openrocket"), "commit");
    replay.example         = string(document, "example");
    const Json& simulation = member(document, "simulation");
    replay.simulation      = count(simulation, "index");
    replay.simulationName  = string(simulation, "name");
    replay.timeStep        = numberOf(member(simulation, "timeStep"), "timeStep");
    for (const Json& expression : array(document, "expressions"))
    {
        replay.expressions.push_back(readExpression(expression));
    }
    for (const Json& branch : array(document, "branches"))
    {
        replay.branches.push_back(readBranch(branch, replay.expressions));
    }
    return replay;
}

}  // namespace

std::string customExpressionReplayFileName(std::string_view example)
{
    std::string_view base = example;
    if (base.ends_with(".ork"))
    {
        base.remove_suffix(4);
    }
    std::string slug;
    bool        separator = false;
    for (const char c : base)
    {
        const bool digit  = c >= '0' && c <= '9';
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        if (!digit && !letter)
        {
            separator = !slug.empty();
            continue;
        }
        if (separator)
        {
            slug += '-';
            separator = false;
        }
        slug += letter && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return "replay-" + slug + ".json";
}

std::filesystem::path customExpressionReplayDirectory()
{
    return goldensDir() / "custom-expressions";
}

Result<CustomExpressionReplay> loadCustomExpressionReplay(std::string_view example)
{
    const std::string file     = customExpressionReplayFileName(example);
    const auto        document = loadGoldenJson(customExpressionReplayDirectory() / file);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    try
    {
        return readReplay(*document);
    }
    catch (const ReplayGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("{}: {}", file, error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("{}: {}", file, error.what()));
    }
}

}  // namespace QtRocket::Test
