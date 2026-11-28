#include "figure/CaliperSnapPins.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of the table that is missing or of the wrong type, or an index out of range: thrown
/// by the readers below and turned into the Error of the parse, so that the readers read straight
/// on.
class CaliperPinsFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

/// The member @p key of the object @p object.
[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw CaliperPinsFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw CaliperPinsFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw CaliperPinsFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw CaliperPinsFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

/// A non-negative integer.
[[nodiscard]] std::size_t countOf(const Json& value, std::string_view what)
{
    const long long number = integerOf(value, what);
    if (number < 0)
    {
        throw CaliperPinsFormatError(std::format("{} is negative", what));
    }
    return static_cast<std::size_t>(number);
}

/// Refuses @p value unless it is an array of @p size elements (of any size when @p size is
/// nullopt).
void requireArray(const Json& value, std::string_view what,
                  std::optional<std::size_t> size = std::nullopt)
{
    if (!value.is_array())
    {
        throw CaliperPinsFormatError(std::format("{} is not an array", what));
    }
    if (size.has_value() && value.size() != *size)
    {
        throw CaliperPinsFormatError(
            std::format("{} has {} elements, not {}", what, value.size(), *size));
    }
}

/// The member @p key of the object @p object, which must be an array.
[[nodiscard]] const Json& arrayMember(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

[[nodiscard]] CaliperMode modeOf(const Json& value, std::string_view what)
{
    const std::string name = stringOf(value, what);
    for (const CaliperMode mode :
         {CaliperMode::VERTICAL, CaliperMode::HORIZONTAL, CaliperMode::BOTH})
    {
        if (name == caliperModeName(mode))
        {
            return mode;
        }
    }
    throw CaliperPinsFormatError(std::format("{} is no caliper mode: {}", what, name));
}

[[nodiscard]] FigureView viewOf(const Json& value)
{
    const std::string name = stringOf(value, "the view");
    for (const FigureView view : kAllFigureViews)
    {
        if (name == figureViewName(view))
        {
            return view;
        }
    }
    throw CaliperPinsFormatError(std::format("no view {}", name));
}

[[nodiscard]] CaliperSnapPixel pixelOf(const Json& value, std::string_view what)
{
    requireArray(value, what, 2);
    return CaliperSnapPixel{.x = static_cast<int>(integerOf(value.at(0), what)),
                            .y = static_cast<int>(integerOf(value.at(1), what))};
}

/// [x, y], or nullopt for null.
[[nodiscard]] std::optional<Point2D> pointOf(const Json& value, std::string_view what)
{
    if (value.is_null())
    {
        return std::nullopt;
    }
    requireArray(value, what, 2);
    return Point2D{numberOf(value.at(0), what), numberOf(value.at(1), what)};
}

/// A point's [x, y, z] or a line's [x1, y1, z1, x2, y2, z2]: the point or start, and the end.
struct Coordinates
{
    Coordinate                start;
    std::optional<Coordinate> end;
};

[[nodiscard]] Coordinates coordinatesOf(const Json& numbers)
{
    requireArray(numbers, "the coordinates");
    if (numbers.size() != 3 && numbers.size() != 6)
    {
        throw CaliperPinsFormatError(
            std::format("{} coordinates: neither a point nor a line", numbers.size()));
    }
    const auto  at = [&numbers](std::size_t i) { return numberOf(numbers.at(i), "a coordinate"); };
    Coordinates coordinates{.start = Coordinate{at(0), at(1), at(2)}, .end = std::nullopt};
    if (numbers.size() == 6)
    {
        coordinates.end = Coordinate{at(3), at(4), at(5)};
    }
    return coordinates;
}

/// An answer of a search: an index below @p count, or nullopt for -1.
[[nodiscard]] std::optional<std::size_t> answerOf(const Json& value, std::size_t count)
{
    const long long index = integerOf(value, "a search's answer");
    if (index == -1)
    {
        return std::nullopt;
    }
    if (index < 0 || std::cmp_greater_equal(index, count))
    {
        throw CaliperPinsFormatError(
            std::format("a search's answer {} is out of the block's {} targets", index, count));
    }
    return static_cast<std::size_t>(index);
}

/// The features of the table: an orientation and a description each.
struct Feature
{
    CaliperMode orientation{CaliperMode::BOTH};
    std::string description;
};

[[nodiscard]] std::vector<Feature> featuresOf(const Json& document)
{
    const Json&          value = arrayMember(document, "features");
    std::vector<Feature> features;
    features.reserve(value.size());
    for (const Json& pair : value)
    {
        requireArray(pair, "a feature", 2);
        features.push_back(Feature{.orientation = modeOf(pair.at(0), "a feature's orientation"),
                                   .description = stringOf(pair.at(1), "a feature's description")});
    }
    return features;
}

/// The fix's record of a target: the bug and OpenRocket's own coordinates of the same type.
[[nodiscard]] CaliperSnapOpenRocketPin openRocketOf(const Json& value, bool isLine)
{
    const int bug = static_cast<int>(integerOf(member(value, "bug"), "the bug"));
    if (bug != 86 && bug != 87)
    {
        throw CaliperPinsFormatError(std::format("a fix of bug {}", bug));
    }
    const Coordinates coordinates = coordinatesOf(member(value, "openrocket"));
    if (coordinates.end.has_value() != isLine)
    {
        throw CaliperPinsFormatError("OpenRocket's target is of another type");
    }
    return CaliperSnapOpenRocketPin{.bug = bug, .start = coordinates.start, .end = coordinates.end};
}

[[nodiscard]] CaliperSnapTargetPin targetOf(const Json& row, const std::vector<Feature>& features,
                                            std::size_t modes, std::size_t count,
                                            std::size_t components)
{
    requireArray(row, "a target");
    if (row.size() != 5 && row.size() != 6)
    {
        throw CaliperPinsFormatError(std::format("a target of {} elements", row.size()));
    }
    CaliperSnapTargetPin target;
    target.treeIndex = countOf(row.at(0), "a target's component");
    if (target.treeIndex >= components)
    {
        throw CaliperPinsFormatError(std::format("no component {}", target.treeIndex));
    }
    const std::size_t feature = countOf(row.at(1), "a target's feature");
    if (feature >= features.size())
    {
        throw CaliperPinsFormatError(std::format("no feature {}", feature));
    }
    target.orientation            = features[feature].orientation;
    target.description            = features[feature].description;
    const Coordinates coordinates = coordinatesOf(row.at(2));
    target.start                  = coordinates.start;
    target.end                    = coordinates.end;
    target.pixel                  = pixelOf(row.at(3), "a target's pixel");
    const Json& searches          = row.at(4);
    requireArray(searches, "a target's searches", modes);
    for (const Json& answers : searches)
    {
        requireArray(answers, "a search", 2);
        target.searches.push_back(CaliperSnapSearchPin{.nearest = answerOf(answers.at(0), count),
                                                       .drag    = answerOf(answers.at(1), count)});
    }
    if (row.size() == 6)
    {
        target.openRocket = openRocketOf(row.at(5), target.isLine());
    }
    return target;
}

[[nodiscard]] CaliperSnapBlockPin blockOf(const Json& value, const std::vector<Feature>& features,
                                          std::size_t components)
{
    CaliperSnapBlockPin block;
    for (const Json& mode : arrayMember(value, "modes"))
    {
        const CaliperMode caliperMode = modeOf(mode, "a block's mode");
        if (caliperMode == CaliperMode::BOTH)
        {
            throw CaliperPinsFormatError("a block of the mode BOTH");
        }
        block.modes.push_back(caliperMode);
    }
    if (block.modes.empty())
    {
        throw CaliperPinsFormatError("a block of no mode");
    }
    const Json& targets = arrayMember(value, "targets");
    for (const Json& target : targets)
    {
        block.targets.push_back(
            targetOf(target, features, block.modes.size(), targets.size(), components));
    }
    return block;
}

[[nodiscard]] CaliperPositionsPin positionsOf(const Json& row, std::string_view mode)
{
    requireArray(row, mode, 4);
    return CaliperPositionsPin{.first    = numberOf(row.at(0), mode),
                               .second   = numberOf(row.at(1), mode),
                               .distance = numberOf(row.at(2), mode),
                               .text     = stringOf(row.at(3), mode)};
}

[[nodiscard]] CaliperSnapScenarioPin scenarioOf(const Json&                 value,
                                                const std::vector<Feature>& features,
                                                std::size_t                 components)
{
    CaliperSnapScenarioPin scenario;
    scenario.view           = viewOf(member(value, "view"));
    scenario.rotation       = numberOf(member(value, "rotation"), "the rotation");
    scenario.scale          = numberOf(member(value, "scale"), "the scale");
    scenario.origin         = pixelOf(member(value, "origin"), "the origin");
    scenario.size           = pixelOf(member(value, "size"), "the size");
    scenario.cg             = pointOf(member(value, "cg"), "the CG");
    scenario.cp             = pointOf(member(value, "cp"), "the CP");
    const Json& calipers    = member(value, "calipers");
    scenario.calipers.at(0) = positionsOf(member(calipers, "VERTICAL"), "VERTICAL");
    scenario.calipers.at(1) = positionsOf(member(calipers, "HORIZONTAL"), "HORIZONTAL");
    for (const Json& block : arrayMember(value, "blocks"))
    {
        scenario.blocks.push_back(blockOf(block, features, components));
    }
    return scenario;
}

[[nodiscard]] CaliperSnapDesignPin designOf(const Json& value, const std::vector<Feature>& features)
{
    CaliperSnapDesignPin design;
    design.source = stringOf(member(value, "source"), "the source");
    design.name   = stringOf(member(value, "name"), "the name");
    for (const Json& component : arrayMember(value, "components"))
    {
        design.components.push_back(stringOf(component, "a component"));
    }
    for (const Json& scenario : arrayMember(value, "scenarios"))
    {
        design.scenarios.push_back(scenarioOf(scenario, features, design.components.size()));
    }
    return design;
}

[[nodiscard]] CaliperSnapPins pinsOf(const Json& document)
{
    if (stringOf(member(document, "schema"), "the schema") != "calipers")
    {
        throw CaliperPinsFormatError("not the schema \"calipers\"");
    }
    CaliperSnapPins pins;
    pins.schemaVersion =
        static_cast<int>(integerOf(member(document, "schemaVersion"), "the schema version"));
    if (pins.schemaVersion != kCaliperSnapPinsSchemaVersion)
    {
        throw CaliperPinsFormatError(std::format("schema version {}, not {}", pins.schemaVersion,
                                                 kCaliperSnapPinsSchemaVersion));
    }
    pins.openrocketCommit =
        stringOf(member(member(document, "openrocket"), "commit"), "the commit");
    const std::vector<Feature> features = featuresOf(document);
    for (const Json& design : arrayMember(document, "designs"))
    {
        pins.designs.push_back(designOf(design, features));
    }
    return pins;
}

/// tests/data/goldens/gui/calipers/snap-targets.json, read and interpreted.
[[nodiscard]] Result<CaliperSnapPins> loadCaliperSnapPins()
{
    const Result<Json> document =
        loadGoldenJson(std::filesystem::path("gui") / "calipers" / "snap-targets.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseCaliperSnapPins(*document);
}

}  // namespace

Point2D CaliperSnapScenarioPin::modelPoint(CaliperSnapPixel pixel) const noexcept
{
    return Point2D{static_cast<double>(pixel.x - origin.x) / scale,
                   static_cast<double>(pixel.y - origin.y) / -scale};
}

const CaliperPositionsPin& CaliperSnapScenarioPin::calipersOf(CaliperMode mode) const
{
    QTROCKET_ASSERT(mode != CaliperMode::BOTH);
    return mode == CaliperMode::VERTICAL ? calipers.at(0) : calipers.at(1);
}

const CaliperSnapDesignPin* CaliperSnapPins::find(std::string_view source,
                                                  std::string_view name) const
{
    const auto found = std::ranges::find_if(designs, [&](const CaliperSnapDesignPin& design) {
        return design.source == source && design.name == name;
    });
    return found == designs.end() ? nullptr : &*found;
}

Result<CaliperSnapPins> parseCaliperSnapPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const CaliperPinsFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("snap-targets.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("snap-targets.json: {}", error.what()));
    }
}

Result<CaliperSnapPins> parseCaliperSnapPinsText(std::string_view text)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseCaliperSnapPins(*document);
}

const Result<CaliperSnapPins>& caliperSnapPins()
{
    static const Result<CaliperSnapPins> kPins = loadCaliperSnapPins();
    return kPins;
}

}  // namespace QtRocket::Test
