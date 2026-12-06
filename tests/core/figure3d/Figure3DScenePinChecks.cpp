#include "figure3d/Figure3DScenePinChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "figure3d/Figure3DScenePins.h"

namespace QtRocket::Test
{

namespace
{

using Differences = std::vector<std::string>;

/// Whether @p actual differs from @p expected by more than @p tolerance max(1, |expected|) (a NaN
/// equals a NaN alone).
[[nodiscard]] bool differs(double expected, double actual, double tolerance) noexcept
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) != std::isnan(actual);
    }
    return std::abs(expected - actual) > tolerance * std::max(1.0, std::abs(expected));
}

void compareValue(double expected, float actual, std::string_view what, Differences& out)
{
    if (differs(expected, static_cast<double>(actual), kSceneValueTolerance))
    {
        out.push_back(std::format("{}: {} instead of {}", what, actual, expected));
    }
}

template <std::size_t N>
void compareValues(const std::array<double, N>& expected, const std::array<float, N>& actual,
                   std::string_view what, Differences& out)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        if (differs(expected.at(i), static_cast<double>(actual.at(i)), kSceneValueTolerance))
        {
            out.push_back(
                std::format("{}[{}]: {} instead of {}", what, i, actual.at(i), expected.at(i)));
        }
    }
}

void compareFlag(bool expected, bool actual, std::string_view what, Differences& out)
{
    if (expected != actual)
    {
        out.push_back(std::format("{}: {} instead of {}", what, actual, expected));
    }
}

[[nodiscard]] std::string pickedText(std::optional<std::size_t> tree)
{
    return tree.has_value() ? std::format("component {}", *tree) : std::string("nothing");
}

/// Whether @p actual is the pinned value of the cell (@p row, @p column) of @p pick or of one of
/// its eight neighbours.
[[nodiscard]] bool pickAccepted(const SceneRunPin& run, const ScenePickPin& pick, std::size_t row,
                                std::size_t column, std::optional<std::size_t> actual)
{
    const std::size_t firstRow    = row == 0 ? 0 : row - 1;
    const std::size_t lastRow     = std::min(row + 1, kScenePickRows - 1);
    const std::size_t firstColumn = column == 0 ? 0 : column - 1;
    const std::size_t lastColumn  = std::min(column + 1, kScenePickColumns - 1);
    for (std::size_t r = firstRow; r <= lastRow; ++r)
    {
        for (std::size_t c = firstColumn; c <= lastColumn; ++c)
        {
            if (run.pickedAt(pick, r, c) == actual)
            {
                return true;
            }
        }
    }
    return false;
}

/// Whether @p pinned, the pinned value of the cell (@p row, @p column), is QtRocket's value of the
/// cell or of one of its eight neighbours in @p actual.
[[nodiscard]] bool pinnedPickFound(const ScenePickValues& actual, std::size_t row,
                                   std::size_t column, std::optional<std::size_t> pinned)
{
    const std::size_t firstRow    = row == 0 ? 0 : row - 1;
    const std::size_t lastRow     = std::min(row + 1, kScenePickRows - 1);
    const std::size_t firstColumn = column == 0 ? 0 : column - 1;
    const std::size_t lastColumn  = std::min(column + 1, kScenePickColumns - 1);
    for (std::size_t r = firstRow; r <= lastRow; ++r)
    {
        for (std::size_t c = firstColumn; c <= lastColumn; ++c)
        {
            if (actual.at(r, c) == pinned)
            {
                return true;
            }
        }
    }
    return false;
}

}  // namespace

std::optional<std::size_t> ScenePickValues::at(std::size_t row, std::size_t column) const
{
    const std::size_t index = (row * kScenePickColumns) + column;
    return column < kScenePickColumns && index < cells.size() ? cells.at(index) : std::nullopt;
}

std::vector<std::string> sceneCameraDifferences(const SceneCameraPin&    expected,
                                                const SceneCameraValues& actual,
                                                std::string_view         what)
{
    Differences out;
    if (expected.viewport != actual.viewport)
    {
        out.push_back(std::format("{}: the viewport {}x{} ({}x{}) instead of {}x{} ({}x{})", what,
                                  actual.viewport.at(0), actual.viewport.at(1),
                                  actual.viewport.at(2), actual.viewport.at(3),
                                  expected.viewport.at(0), expected.viewport.at(1),
                                  expected.viewport.at(2), expected.viewport.at(3)));
    }
    const auto name = [&](std::string_view value) { return std::format("{}'s {}", what, value); };
    compareValue(expected.angleX, actual.angleX, name("angleX"), out);
    compareValue(expected.angleY, actual.angleY, name("angleY"), out);
    compareValue(expected.distance, actual.distance, name("distance"), out);
    compareValue(expected.fov, actual.fov, name("fov"), out);
    compareValue(expected.aspect, actual.aspect, name("aspect"), out);
    compareValue(expected.nearPlane, actual.nearPlane, name("near"), out);
    compareValue(expected.farPlane, actual.farPlane, name("far"), out);
    compareValue(expected.minZoom, actual.minZoom, name("minZoom"), out);
    compareValue(expected.maxZoom, actual.maxZoom, name("maxZoom"), out);
    compareValues(expected.centerOfInterest, actual.centerOfInterest, name("centerOfInterest"),
                  out);
    compareValues(expected.viewOffset, actual.viewOffset, name("viewOffset"), out);
    compareValues(expected.lookAt, actual.lookAt, name("lookAt"), out);
    compareValues(expected.position, actual.position, name("position"), out);
    compareValues(expected.view, actual.view, name("view"), out);
    compareValues(expected.projection, actual.projection, name("projection"), out);
    compareValue(expected.zoomScale, actual.zoomScale, name("zoomScale"), out);
    compareValue(expected.focusedDistance, actual.focusedDistance, name("focusedDistance"), out);
    compareFlag(expected.fitting, actual.fitting, name("fitting"), out);
    compareFlag(expected.rotateRocketOnDrag, actual.rotateRocketOnDrag, name("rotateRocketOnDrag"),
                out);
    compareValue(expected.rocketYaw, actual.rocketYaw, name("rocketYaw"), out);
    compareValue(expected.rocketRoll, actual.rocketRoll, name("rocketRoll"), out);
    compareValues(expected.rocketTransform, actual.rocketTransform, name("rocketTransform"), out);
    compareValues(expected.pivot, actual.pivot, name("pivot"), out);
    compareValues(expected.marker, actual.marker, name("marker"), out);
    compareValues(expected.light, actual.light, name("light"), out);
    return out;
}

std::vector<std::string> scenePickDifferences(const SceneRunPin& run, const ScenePickPin& expected,
                                              const ScenePickValues& actual, std::string_view what)
{
    Differences out;
    if (actual.cells.size() != kScenePickRows * kScenePickColumns)
    {
        out.push_back(std::format("{}: {} cells instead of {}", what, actual.cells.size(),
                                  kScenePickRows * kScenePickColumns));
        return out;
    }
    for (std::size_t row = 0; row < kScenePickRows; ++row)
    {
        for (std::size_t column = 0; column < kScenePickColumns; ++column)
        {
            const std::optional<std::size_t> picked = actual.at(row, column);
            const std::optional<std::size_t> pinned = run.pickedAt(expected, row, column);
            if (!pickAccepted(run, expected, row, column, picked))
            {
                out.push_back(std::format("{}: the cell ({}, {}) picks {} instead of {}", what, row,
                                          column, pickedText(picked), pickedText(pinned)));
            }
            // And the converse: what the pin picks there QtRocket picks within a cell of it (so a
            // component cannot vanish between its neighbours' values).
            if (!pinnedPickFound(actual, row, column, pinned))
            {
                out.push_back(
                    std::format("{}: {}, pinned at the cell ({}, {}), is picked nowhere "
                                "within a cell of it",
                                what, pickedText(pinned), row, column));
            }
        }
    }
    return out;
}

std::vector<std::string> scenePickRayDifferences(const ScenePickRayPin&      expected,
                                                 const std::array<float, 3>& origin,
                                                 const std::array<float, 3>& direction,
                                                 std::string_view            what)
{
    Differences       out;
    const std::string cell =
        std::format("{}'s ray of ({}, {})", what, expected.row, expected.column);
    compareValues(expected.origin, origin, std::format("{}'s origin", cell), out);
    compareValues(expected.direction, direction, std::format("{}'s direction", cell), out);
    return out;
}

std::vector<std::string> scenePickSampleDifferences(const ScenePickSamplePin&  expected,
                                                    std::optional<std::size_t> pickedTree,
                                                    float distance, std::string_view what)
{
    Differences out;
    if (pickedTree != expected.tree)
    {
        out.push_back(std::format("{}: the cell ({}, {}) picks {} instead of component {}", what,
                                  expected.row, expected.column, pickedText(pickedTree),
                                  expected.tree));
        return out;
    }
    if (differs(expected.distance, static_cast<double>(distance), kScenePickDistanceTolerance))
    {
        out.push_back(
            std::format("{}: the hit of component {} at ({}, {}) lies at {} instead of {}", what,
                        expected.tree, expected.row, expected.column, distance, expected.distance));
    }
    return out;
}

std::vector<std::string> sceneMarkerDifferences(const SceneMarkerPin&    expected,
                                                const SceneMarkerValues& actual,
                                                std::string_view         what)
{
    Differences out;
    compareValues(expected.pivot, actual.pivot, std::format("{}'s pivot", what), out);
    compareValues(expected.lookAt, actual.lookAt, std::format("{}'s lookAt", what), out);
    compareValues(expected.markerRotateRocket, actual.markerRotateRocket,
                  std::format("{}'s marker (rotate rocket)", what), out);
    compareValues(expected.markerOrbitCamera, actual.markerOrbitCamera,
                  std::format("{}'s marker (orbit camera)", what), out);
    return out;
}

namespace
{

template <std::size_t N>
[[nodiscard]] std::array<float, N> floatsOf(const std::array<double, N>& values)
{
    std::array<float, N> floats{};
    std::ranges::transform(values, floats.begin(),
                           [](double value) { return static_cast<float>(value); });
    return floats;
}

}  // namespace

SceneCameraValues sceneCameraValuesOf(const SceneCameraPin& pin)
{
    return SceneCameraValues{
        .viewport           = pin.viewport,
        .angleX             = static_cast<float>(pin.angleX),
        .angleY             = static_cast<float>(pin.angleY),
        .distance           = static_cast<float>(pin.distance),
        .fov                = static_cast<float>(pin.fov),
        .aspect             = static_cast<float>(pin.aspect),
        .nearPlane          = static_cast<float>(pin.nearPlane),
        .farPlane           = static_cast<float>(pin.farPlane),
        .minZoom            = static_cast<float>(pin.minZoom),
        .maxZoom            = static_cast<float>(pin.maxZoom),
        .centerOfInterest   = floatsOf(pin.centerOfInterest),
        .viewOffset         = floatsOf(pin.viewOffset),
        .lookAt             = floatsOf(pin.lookAt),
        .position           = floatsOf(pin.position),
        .view               = floatsOf(pin.view),
        .projection         = floatsOf(pin.projection),
        .zoomScale          = static_cast<float>(pin.zoomScale),
        .focusedDistance    = static_cast<float>(pin.focusedDistance),
        .fitting            = pin.fitting,
        .rotateRocketOnDrag = pin.rotateRocketOnDrag,
        .rocketYaw          = static_cast<float>(pin.rocketYaw),
        .rocketRoll         = static_cast<float>(pin.rocketRoll),
        .rocketTransform    = floatsOf(pin.rocketTransform),
        .pivot              = floatsOf(pin.pivot),
        .marker             = floatsOf(pin.marker),
        .light              = floatsOf(pin.light),
    };
}

ScenePickValues scenePickValuesOf(const SceneRunPin& run, const ScenePickPin& pick)
{
    ScenePickValues values;
    values.cells.reserve(kScenePickRows * kScenePickColumns);
    for (std::size_t row = 0; row < kScenePickRows; ++row)
    {
        for (std::size_t column = 0; column < kScenePickColumns; ++column)
        {
            values.cells.push_back(run.pickedAt(pick, row, column));
        }
    }
    return values;
}

}  // namespace QtRocket::Test
