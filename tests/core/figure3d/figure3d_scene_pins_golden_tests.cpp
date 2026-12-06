// The 3D scene's pins (figure3d/Figure3DScenePins.h, Figure3DScenePinChecks.h): the reader and
// the checks on small inputs, and the committed family tests/data/goldens/gui/figure3d-scene/ on
// its own (Milestone 6, run 1): every design of OpenDesignsExitGolden pinned, every camera
// following the rules of OpenRocket's Camera and CameraController (README.md, "figure3d-scene"),
// every pick a grid of its run's components, every fix recorded with its rule where the meshes'
// family records it, each case showing its fix, and the rotation pivot marker of
// CameraPointOfInterestPassTest. The comparisons with QtRocket's camera, input and picker are
// Milestone 6's run 2 (Figure3DSceneGolden).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "figure3d/Figure3DMeshPins.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DScenePins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

/// The OpenRocket commit of the goldens (tests/data/goldens/manifest.json).
constexpr std::string_view kOpenRocketCommit = "5f164fd0e05d6e188857b0185601293b7a6e9eaf";

using Mismatches = std::vector<std::string>;
using Json       = nlohmann::json;

// ------------------------------------------------------------------------------ the reader

/// A step of a small design: a side view of a rocket 0.4 m long at a distance of 30.
[[nodiscard]] Json smallStep()
{
    return Json::parse(R"({
 "step": "initial", "viewport": [800, 400, 800, 400], "angleX": 0, "angleY": 0, "distance": 30,
 "fov": 0.17453292, "aspect": 2, "near": 0.1, "far": 750, "minZoom": 1.5, "maxZoom": 600,
 "centerOfInterest": [4, 0.2, 0], "viewOffset": [0, 0, 0], "lookAt": [4, 0.2, 0],
 "position": [4, 0.2, 30], "view": [1,0,0,0, 0,1,0,0, 0,0,1,0, -4,-0.2,-30,1],
 "projection": [5.7150264,0,0,0, 0,11.430053,0,0, 0,0,-1.0002668,-1, 0,0,-0.20002668,0],
 "zoomScale": 1, "focusedDistance": 30, "fitting": true, "rotateRocketOnDrag": true,
 "rocketYaw": 0, "rocketRoll": 0, "rocketTransform": [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1],
 "pivot": [4, 0, 0], "marker": [4, 0, 0], "light": [-0.40824828, -0.81649655, -0.40824828]})");
}

/// The pick of a small design: the nose cone (code 0) in columns 5 to 9 of rows 9 and 10, the
/// body tube (code 1) in columns 10 to 29 of rows 8 to 11.
[[nodiscard]] Json smallPick()
{
    Json rows = Json::array();
    for (std::size_t row = 0; row < kScenePickRows; ++row)
    {
        std::string text(kScenePickColumns, kScenePickNothing);
        if (row == 9 || row == 10)
        {
            std::fill(text.begin() + 5, text.begin() + 10, '0');
        }
        if (row >= 8 && row <= 11)
        {
            std::fill(text.begin() + 10, text.begin() + 30, '1');
        }
        rows.push_back(text);
    }
    Json pick    = Json::parse(R"({"step": "initial",
 "rays": [{"cell": [0, 0], "origin": [4, 0.2, 30], "direction": [-0.1676115, 0.08165687, -0.9824656]},
          {"cell": [10, 20], "origin": [4, 0.2, 30], "direction": [0.0043743453, -0.0043743453, -0.9999808]},
          {"cell": [19, 39], "origin": [4, 0.2, 30], "direction": [0.1676115, -0.08165688, -0.9824656]}],
 "samples": [{"tree": 3, "cell": [10, 20], "distance": 29.97}]})");
    pick["rows"] = rows;
    return pick;
}

[[nodiscard]] Json smallDesign()
{
    Json design     = Json::parse(R"({
 "schema": "figure3d-scene", "schemaVersion": 1, "generator": "test",
 "openrocket": {"commit": "c"}, "design": "example_a", "kind": "example",
 "file": "data/examples/A.ork", "configuration": "id",
 "settings": {"quality": "HIGH", "rotateRocketOnDrag": true, "dragSensitivity": 1},
 "bounds": [0, -0.02, -0.02, 0.4, 0.02, 0.02],
 "components": [{"tree": 2, "class": "NoseCone", "name": "Nose", "code": "0"},
                {"tree": 3, "class": "BodyTube", "name": "Body", "code": "1"}],
 "viewport": [800, 400, 800, 400], "toolFixes": []})");
    design["steps"] = Json::array({smallStep()});
    design["picks"] = Json::array({smallPick()});
    return design;
}

TEST(Figure3DScenePins, ReadsASmallDesign)
{
    const Result<SceneDesignPin> design = parseFigure3DSceneDesign(smallDesign());
    ASSERT_TRUE(design.has_value()) << design.error().message;
    EXPECT_EQ(design->design, "example_a");
    EXPECT_EQ(design->configuration, "id");
    EXPECT_EQ(design->run.settings.quality, "HIGH");
    ASSERT_EQ(design->run.components.size(), 2U);
    EXPECT_EQ(design->run.components.back().code, '1');
    const SceneCameraPin* const initial = design->run.step("initial");
    ASSERT_NE(initial, nullptr);
    EXPECT_EQ(initial->distance, 30.0);
    EXPECT_EQ(initial->farPlane, 750.0);
    EXPECT_EQ(initial->view.at(14), -30.0) << "column-major";
    EXPECT_TRUE(initial->fitting);
    const ScenePickPin* const pick = design->run.pick("initial");
    ASSERT_NE(pick, nullptr);
    EXPECT_EQ(design->run.pickedAt(*pick, 9, 5), 2U);
    EXPECT_EQ(design->run.pickedAt(*pick, 10, 29), 3U);
    EXPECT_EQ(design->run.pickedAt(*pick, 10, 30), std::nullopt);
    ASSERT_EQ(pick->rays.size(), 3U);
    EXPECT_EQ(pick->rays.back().column, 39U);
    ASSERT_EQ(pick->samples.size(), 1U);
    EXPECT_EQ(pick->samples.front().tree, 3U);
    EXPECT_EQ(design->run.step("zoom-2"), nullptr);
}

TEST(Figure3DScenePins, RefusesAJavaValueWithoutItsEntry)
{
    Json design                             = smallDesign();
    design["picks"][0]["java"]["rows"]["9"] = std::string(kScenePickColumns, kScenePickNothing);
    const Result<SceneDesignPin> pin        = parseFigure3DSceneDesign(design);
    ASSERT_FALSE(pin.has_value());
    EXPECT_NE(pin.error().message.find("/picks/0/rows/9"), std::string::npos)
        << pin.error().message;
}

TEST(Figure3DScenePins, RefusesAnEntryWithoutItsJavaValue)
{
    Json design         = smallDesign();
    design["toolFixes"] = Json::parse(R"([{"bug": 104, "entries": ["/picks/0/rows/9"]}])");
    const Result<SceneDesignPin> pin = parseFigure3DSceneDesign(design);
    ASSERT_FALSE(pin.has_value());
    EXPECT_NE(pin.error().message.find("/picks/0/rows/9"), std::string::npos)
        << pin.error().message;
    design["picks"][0]["java"]["rows"]["9"] = std::string(kScenePickColumns, kScenePickNothing);
    EXPECT_TRUE(parseFigure3DSceneDesign(design).has_value()) << "with its Java value";
}

/// @p design with the JSON value at @p pointer replaced by @p value.
[[nodiscard]] Json changed(Json design, std::string_view pointer, const Json& value)
{
    design[Json::json_pointer(std::string(pointer))] = value;
    return design;
}

TEST(Figure3DScenePins, RefusesWhatTheReadmeDoesNotList)
{
    const Json design = smallDesign();
    for (const Json& wrong : {
             changed(design, "/schemaVersion", 2),
             changed(design, "/picks/0/rows/3", std::string(kScenePickColumns - 1, '.')),
             changed(design, "/picks/0/rows/3", "z" + std::string(kScenePickColumns - 1, '.')),
             changed(design, "/picks/0/samples/0/tree", 2),
             changed(design, "/picks/0/samples/0/cell", Json::array({20, 0})),
             changed(design, "/components/0/code", "01"),
             changed(design, "/components/0/code", "."),
             changed(design, "/components/1/code", "0"),
             changed(design, "/settings/quality", "ULTRA"),
             changed(design, "/steps/0/view", Json::array({1, 0, 0})),
         })
    {
        EXPECT_FALSE(parseFigure3DSceneDesign(wrong).has_value()) << wrong.dump();
    }
}

// ------------------------------------------------------------------------------ the checks

/// The small design's run, or a failure.
[[nodiscard]] SceneRunPin smallRun()
{
    const Result<SceneDesignPin> design = parseFigure3DSceneDesign(smallDesign());
    if (!design.has_value())
    {
        ADD_FAILURE() << design.error().message;
        return {};
    }
    return design->run;
}

TEST(Figure3DScenePins, ComparesTheCameraWithinTheTolerances)
{
    const SceneRunPin run = smallRun();
    ASSERT_EQ(run.steps.size(), 1U);
    const SceneCameraPin&   step   = run.steps.front();
    const SceneCameraValues values = sceneCameraValuesOf(step);
    EXPECT_EQ(sceneCameraDifferences(step, values, "initial"), Mismatches{});
    SceneCameraValues within = values;
    within.distance += 2e-4F;  // 30 * 1e-5 = 3e-4
    within.angleX += 5e-6F;
    within.view[14] -= 2e-4F;
    EXPECT_EQ(sceneCameraDifferences(step, within, "initial"), Mismatches{})
        << "1e-5, relative above 1";
    SceneCameraValues beyond = values;
    beyond.distance += 4e-4F;
    beyond.angleX += 2e-5F;
    beyond.fitting = false;
    EXPECT_EQ(sceneCameraDifferences(step, beyond, "initial").size(), 3U);
    SceneCameraValues resized = values;
    resized.viewport.at(0)    = 600;
    EXPECT_EQ(sceneCameraDifferences(step, resized, "initial").size(), 1U);
}

/// The index of the cell (@p row, @p column) in ScenePickValues::cells.
[[nodiscard]] constexpr std::size_t cellIndex(std::size_t row, std::size_t column) noexcept
{
    return (row * kScenePickColumns) + column;
}

TEST(Figure3DScenePins, APickMayDifferOnlyToANeighboursValue)
{
    const SceneRunPin run = smallRun();
    ASSERT_EQ(run.picks.size(), 1U);
    const ScenePickPin&   pick   = run.picks.front();
    const ScenePickValues values = scenePickValuesOf(run, pick);
    ASSERT_EQ(values.cells.size(), kScenePickRows * kScenePickColumns);
    EXPECT_EQ(scenePickDifferences(run, pick, values, "initial"), Mismatches{});
    // An edge moved by a cell: the nose cone one column further, the body tube one row higher,
    // nothing at the tube's lower end.
    ScenePickValues moved             = values;
    moved.cells.at(cellIndex(9, 10))  = 2U;
    moved.cells.at(cellIndex(7, 20))  = 3U;
    moved.cells.at(cellIndex(11, 29)) = std::nullopt;
    EXPECT_EQ(scenePickDifferences(run, pick, moved, "initial"), Mismatches{});
    // Two cells away, a component inside another's, nothing inside one, a grid of another size.
    ScenePickValues wrong            = values;
    wrong.cells.at(cellIndex(9, 11)) = 2U;
    wrong.cells.at(cellIndex(6, 20)) = 3U;
    wrong.cells.at(cellIndex(9, 20)) = std::nullopt;
    EXPECT_EQ(scenePickDifferences(run, pick, wrong, "initial").size(), 3U);
    ScenePickValues smaller = values;
    smaller.cells.pop_back();
    EXPECT_EQ(scenePickDifferences(run, pick, smaller, "initial").size(), 1U);
}

TEST(Figure3DScenePins, APinnedComponentMayNotVanishBetweenItsNeighbours)
{
    const SceneRunPin run = smallRun();
    ASSERT_EQ(run.picks.size(), 1U);
    const ScenePickPin& pick = run.picks.front();
    // The nose cone, two rows thin, picked nowhere: each of its cells holds a neighbour's value
    // (nothing), which a cell may; the converse finds each of its ten cells.
    ScenePickValues vanished = scenePickValuesOf(run, pick);
    for (const std::size_t row : {9U, 10U})
    {
        for (std::size_t column = 5; column < 10; ++column)
        {
            vanished.cells.at(cellIndex(row, column)) = std::nullopt;
        }
    }
    const Mismatches differences = scenePickDifferences(run, pick, vanished, "vanished");
    EXPECT_EQ(differences.size(), 10U);
    EXPECT_TRUE(std::ranges::all_of(differences, [](const std::string& text) {
        return text.contains("component 2, pinned at");
    })) << differences.front();
}

TEST(Figure3DScenePins, ComparesASampleByItsComponentAndItsDistance)
{
    const SceneRunPin run = smallRun();
    ASSERT_EQ(run.picks.size(), 1U);
    const ScenePickSamplePin& sample = run.picks.front().samples.front();
    EXPECT_EQ(scenePickSampleDifferences(sample, 3U, 29.97F, "body"), Mismatches{});
    EXPECT_EQ(scenePickSampleDifferences(sample, 3U, 29.97F + 2e-3F, "body"), Mismatches{})
        << "1e-4, relative above 1";
    EXPECT_EQ(scenePickSampleDifferences(sample, 3U, 29.97F + 4e-3F, "body").size(), 1U);
    EXPECT_EQ(scenePickSampleDifferences(sample, 2U, 29.97F, "body").size(), 1U)
        << "the component exactly: a sample lies 2 pixels from any edge";
    EXPECT_EQ(scenePickSampleDifferences(sample, std::nullopt, 0.0F, "body").size(), 1U);
    const ScenePickRayPin& ray = run.picks.front().rays.at(1);
    EXPECT_EQ(scenePickRayDifferences(ray, {4.0F, 0.2F, 30.0F},
                                      {0.0043743453F, -0.0043743453F, -0.9999808F}, "pick"),
              Mismatches{});
    EXPECT_EQ(scenePickRayDifferences(ray, {4.0F, 0.2F, 30.0F}, {0.0F, 0.0F, -1.0F}, "pick").size(),
              3U);
}

// ------------------------------------------------------------------------------ the family

/// The family, or a failure.
[[nodiscard]] const Figure3DScenePins* family()
{
    const Result<Figure3DScenePins>& pins = figure3DScenePins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// Every run of the family with its name: the designs' and the cases' (the scaled one too).
[[nodiscard]] std::vector<std::pair<std::string, const SceneRunPin*>> allRuns(
    const Figure3DScenePins& pins)
{
    std::vector<std::pair<std::string, const SceneRunPin*>> runs;
    runs.reserve(pins.documents.size() + pins.cases.size());
    for (const auto& [name, design] : pins.documents)
    {
        runs.emplace_back(name, &design.run);
    }
    for (const SceneCasePin& pin : pins.cases)
    {
        if (pin.run.has_value())
        {
            runs.emplace_back("case " + pin.name, &*pin.run);
        }
    }
    return runs;
}

TEST(Figure3DScenePinsGolden, TheFamilyLoads)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, kFigure3DScenePinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, kOpenRocketCommit);
    EXPECT_EQ(pins->index.size(), 66U);
    EXPECT_EQ(pins->documents.size(), 50U) << "every example's re-save has its example's run";
    EXPECT_EQ(pins->constants.steps.size(), 19U);
    EXPECT_EQ(pins->constants.picked,
              (std::vector<std::string>{"initial", "rocket-drag", "camera-orbit"}));
    EXPECT_EQ(pins->constants.modes, (std::vector<std::string>{"FINISHED", "UNFINISHED", "XRAY"}));
    EXPECT_EQ(pins->cases.size(), 11U);
}

/// The mismatches of the index's design @p listed with the exit suite's @p design.
[[nodiscard]] Mismatches indexMismatches(const SceneIndexDesignPin&                 listed,
                                         const std::pair<std::string, std::string>& design)
{
    Mismatches mismatches;
    if (listed.design != design.first || listed.kind != design.second)
    {
        mismatches.push_back(std::format("{} ({}), not {} ({})", listed.design, listed.kind,
                                         design.first, design.second));
        return mismatches;
    }
    if (!listed.sameAs.empty() &&
        (listed.kind != "example-resave" || "resave_" + listed.sameAs != listed.design))
    {
        mismatches.push_back(std::format("{}: the run of '{}'", listed.design, listed.sameAs));
    }
    const std::filesystem::path repository = testDataDir().parent_path().parent_path();
    if (!std::filesystem::is_regular_file(repository / std::filesystem::path(listed.file)))
    {
        mismatches.push_back(std::format("{}: no file {}", listed.design, listed.file));
    }
    return mismatches;
}

TEST(Figure3DScenePinsGolden, PinsEveryDesignOfTheExitSuite)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const Result<std::vector<std::pair<std::string, std::string>>> designs = figure3DPinDesigns();
    ASSERT_TRUE(designs.has_value()) << designs.error().message;
    ASSERT_EQ(pins->index.size(), designs->size());
    Mismatches mismatches;
    for (std::size_t i = 0; i < designs->size(); ++i)
    {
        const Mismatches found = indexMismatches(pins->index[i], (*designs)[i]);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
        if (pins->design((*designs)[i].first) == nullptr)
        {
            mismatches.push_back(std::format("{}: no document", (*designs)[i].first));
        }
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

// The rules of OpenRocket's Camera, CameraController and Scene (README.md, "figure3d-scene", "A
// step"): every committed step follows them.

/// Whether @p actual lies within kSceneValueTolerance max(1, |expected|) of @p expected.
[[nodiscard]] bool close(double expected, double actual) noexcept
{
    return std::abs(expected - actual) <= kSceneValueTolerance * std::max(1.0, std::abs(expected));
}

void expectClose(double expected, double actual, std::string_view what, Mismatches& out)
{
    if (!close(expected, actual))
    {
        out.push_back(std::format("{}: {} instead of {}", what, actual, expected));
    }
}

void expectTrue(bool condition, std::string_view what, Mismatches& out)
{
    if (!condition)
    {
        out.emplace_back(what);
    }
}

/// The point @p point (homogeneous 1) under the column-major @p matrix.
[[nodiscard]] std::array<double, 3> transformed(const std::array<double, 16>& matrix,
                                                const std::array<double, 3>&  point) noexcept
{
    std::array<double, 3> result{};
    for (std::size_t row = 0; row < 3; ++row)
    {
        result.at(row) = matrix.at(12 + row);
        for (std::size_t column = 0; column < 3; ++column)
        {
            result.at(row) += matrix.at((column * 4) + row) * point.at(column);
        }
    }
    return result;
}

/// Camera.updateViewMatrix(): the eye, and the view matrix that takes it to the origin and the
/// look-at target to (0, 0, -distance).
void viewRules(const SceneCameraPin& c, const std::string& what, Mismatches& out)
{
    const double                sinYaw   = std::sin(c.angleX);
    const double                cosYaw   = std::cos(c.angleX);
    const double                sinPitch = std::sin(c.angleY);
    const double                cosPitch = std::cos(c.angleY);
    const std::array<double, 3> orbit{c.distance * sinYaw * cosPitch, c.distance * sinPitch,
                                      c.distance * cosYaw * cosPitch};
    for (std::size_t i = 0; i < 3; ++i)
    {
        expectClose(c.centerOfInterest.at(i) + c.viewOffset.at(i), c.lookAt.at(i),
                    std::format("{}: lookAt[{}]", what, i), out);
        expectClose(c.lookAt.at(i) + orbit.at(i), c.position.at(i),
                    std::format("{}: position[{}]", what, i), out);
    }
    // The coordinates' magnitude, which the floats' rounding scales.
    const double scale =
        std::max({1.0, c.distance, std::abs(c.position.at(0)), std::abs(c.position.at(1)),
                  std::abs(c.position.at(2)), std::abs(c.lookAt.at(0)), std::abs(c.lookAt.at(1)),
                  std::abs(c.lookAt.at(2))});
    const std::array<double, 3> eye    = transformed(c.view, c.position);
    const std::array<double, 3> target = transformed(c.view, c.lookAt);
    const std::array<double, 3> ahead{0.0, 0.0, -c.distance};
    for (std::size_t i = 0; i < 3; ++i)
    {
        expectTrue(std::abs(eye.at(i)) <= kSceneValueTolerance * scale,
                   std::format("{}: the view takes the eye to {} along {}", what, eye.at(i), i),
                   out);
        expectTrue(
            std::abs(target.at(i) - ahead.at(i)) <= kSceneValueTolerance * scale,
            std::format("{}: the view takes the target to {} along {}", what, target.at(i), i),
            out);
    }
}

/// JOML's perspective() of Camera.updateProjectionMatrix() and Camera's effective planes.
void projectionRules(const SceneCameraPin& c, const std::string& what, Mismatches& out)
{
    expectClose(std::clamp(c.distance * 0.02, 0.002, 0.1), c.nearPlane, what + ": near", out);
    expectClose(std::max(100.0, c.distance * 25.0), c.farPlane, what + ": far", out);
    const double           halfHeight = std::tan(c.fov * 0.5);
    const double           depth      = c.nearPlane - c.farPlane;
    std::array<double, 16> expected{};
    expected.at(0)  = 1.0 / (halfHeight * c.aspect);
    expected.at(5)  = 1.0 / halfHeight;
    expected.at(10) = (c.farPlane + c.nearPlane) / depth;
    expected.at(11) = -1.0;
    expected.at(14) = (c.farPlane + c.farPlane) * c.nearPlane / depth;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        expectClose(expected.at(i), c.projection.at(i), std::format("{}: projection[{}]", what, i),
                    out);
    }
}

/// CameraController's zoom: the scale of the fitted distance, its limits and Camera.fitBounds()'s
/// zoom limits.
void zoomRules(const SceneCameraPin& c, const std::string& what, Mismatches& out)
{
    expectClose(c.focusedDistance / c.distance, c.zoomScale, what + ": zoomScale", out);
    if (c.fitting)
    {
        expectClose(1.0, c.zoomScale, what + ": fitting at a scale", out);
    }
    const double minZoom = std::max(0.1, c.focusedDistance * 0.05);
    expectClose(minZoom, c.minZoom, what + ": minZoom", out);
    expectClose(std::max(minZoom * 20.0, c.focusedDistance * 20.0), c.maxZoom, what + ": maxZoom",
                out);
    expectTrue(c.distance >= c.minZoom * (1 - kSceneValueTolerance) &&
                   c.distance <= c.maxZoom * (1 + kSceneValueTolerance),
               what + ": the distance outside the zoom limits", out);
}

/// Scene's rocket rotation T(pivot) Ry(yaw) Rx(roll) T(-pivot), the marker, the light.
void sceneRules(const SceneCameraPin& c, const std::string& what, Mismatches& out)
{
    const double cy = std::cos(c.rocketYaw);
    const double sy = std::sin(c.rocketYaw);
    const double cr = std::cos(c.rocketRoll);
    const double sr = std::sin(c.rocketRoll);
    // Ry(yaw) Rx(roll), column-major.
    std::array<double, 16>      expected{cy,      0.0, -sy,     0.0, sy * sr, cr,  cy * sr, 0.0,
                                         sy * cr, -sr, cy * cr, 0.0, 0.0,     0.0, 0.0,     1.0};
    const std::array<double, 3> rotated = transformed(expected, c.pivot);
    for (std::size_t i = 0; i < 3; ++i)
    {
        expected.at(12 + i) = c.pivot.at(i) - rotated.at(i);
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        expectClose(expected.at(i), c.rocketTransform.at(i),
                    std::format("{}: rocketTransform[{}]", what, i), out);
    }
    expectTrue(c.marker == (c.rotateRocketOnDrag ? c.pivot : c.lookAt),
               what + ": the marker is not the drag mode's pivot", out);
    const double length = std::hypot(c.light.at(0), c.light.at(1), c.light.at(2));
    expectClose(1.0, length, what + ": the light's length", out);
}

[[nodiscard]] Mismatches cameraRuleMismatches(const std::string& name, const SceneRunPin& run)
{
    Mismatches out;
    for (const SceneCameraPin& c : run.steps)
    {
        const std::string what = std::format("{} {}", name, c.step);
        viewRules(c, what, out);
        projectionRules(c, what, out);
        zoomRules(c, what, out);
        sceneRules(c, what, out);
    }
    return out;
}

TEST(Figure3DScenePinsGolden, EveryCameraFollowsTheRules)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches mismatches;
    for (const auto& [name, run] : allRuns(*pins))
    {
        const Mismatches found = cameraRuleMismatches(name, *run);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

// The steps' own effects (the probe's script, ScenePinsProbe.steps(); README.md, "The steps"),
// with the preferences' defaults every design has: "Rotate rocket when dragging" on, the drag
// sensitivity 1, so 0.01 radians per pixel at a zoom of at most 100 % (the runs of the kind
// "sensitivity": 0.01 times theirs).

constexpr double kRadiansPerPixel = 0.01;

/// The roll of a rocket drag of @p dy pixels at @p radiansPerPixel that ends at the yaw @p yaw:
/// Scene.orbitRocket() turns it back while the yaw lies strictly between pi/2 and 3 pi/2.
[[nodiscard]] double rollOf(double dy, double radiansPerPixel, double yaw) noexcept
{
    const double reduced = yaw - (2 * std::numbers::pi * std::floor(yaw / (2 * std::numbers::pi)));
    const bool   behind  = reduced > std::numbers::pi / 2 && reduced < 3 * std::numbers::pi / 2;
    return (behind ? -dy : dy) * radiansPerPixel;
}

/// The step @p name of @p run, or a mismatch.
[[nodiscard]] const SceneCameraPin& stepOf(const SceneRunPin& run, std::string_view name,
                                           Mismatches& out)
{
    static const SceneCameraPin kNone{};
    const SceneCameraPin* const step = run.step(name);
    if (step == nullptr)
    {
        out.push_back(std::format("no step {}", name));
        return kNone;
    }
    return *step;
}

[[nodiscard]] bool sameView(const SceneCameraPin& a, const SceneCameraPin& b) noexcept
{
    return a.angleX == b.angleX && a.angleY == b.angleY && a.distance == b.distance &&
           a.centerOfInterest == b.centerOfInterest && a.viewOffset == b.viewOffset;
}

/// The rocket drags, the light drag and the camera's orbits.
void dragEffects(const SceneRunPin& run, const std::string& name, Mismatches& out)
{
    const double          perPixel = kRadiansPerPixel * run.settings.dragSensitivity;
    const SceneCameraPin& initial  = stepOf(run, "initial", out);
    const SceneCameraPin& drag     = stepOf(run, "rocket-drag", out);
    expectClose(120 * perPixel, drag.rocketYaw, name + ": the drag's yaw", out);
    expectClose(rollOf(40, perPixel, 120 * perPixel), drag.rocketRoll, name + ": the drag's roll",
                out);
    expectTrue(sameView(initial, drag) && initial.pivot == drag.pivot,
               name + ": a rocket drag moves the camera", out);
    const SceneCameraPin& light = stepOf(run, "light-drag", out);
    expectTrue(sameView(drag, light) && drag.rocketTransform == light.rocketTransform &&
                   drag.light != light.light,
               name + ": the light drag turns the light alone", out);
    const SceneCameraPin& zoomed = stepOf(run, "rocket-drag-zoomed", out);
    if (run.settings.dragSensitivity >= 1)
    {
        expectTrue(zoomed.rocketYaw > std::numbers::pi / 2 && zoomed.rocketRoll < drag.rocketRoll,
                   name + ": past a yaw of pi/2 the roll does not turn back", out);
    }
    const SceneCameraPin& orbit = stepOf(run, "camera-orbit", out);
    expectTrue(!orbit.rotateRocketOnDrag && orbit.rocketYaw == 0 && orbit.rocketRoll == 0,
               name + ": the camera's orbit turns the rocket", out);
    expectClose(-100 * perPixel, orbit.angleX, name + ": the orbit's yaw", out);
    expectClose(50 * perPixel, orbit.angleY, name + ": the orbit's pitch", out);
    const SceneCameraPin& pole = stepOf(run, "camera-orbit-pole", out);
    expectClose(-70 * perPixel, pole.angleX, name + ": the pole orbit's yaw", out);
    expectClose(170 * perPixel, pole.angleY, name + ": past the pole", out);
}

/// The wheel and the pan.
void wheelEffects(const SceneRunPin& run, const std::string& name, Mismatches& out)
{
    const SceneCameraPin& light = stepOf(run, "light-drag", out);
    const SceneCameraPin& out1  = stepOf(run, "wheel-out", out);
    expectClose(light.distance + 1, out1.distance, name + ": a notch out", out);
    expectTrue(!out1.fitting, name + ": fitting after the wheel", out);
    const SceneCameraPin& in3 = stepOf(run, "wheel-in-3", out);
    expectClose(std::max(out1.distance - 3, static_cast<double>(in3.minZoom)), in3.distance,
                name + ": three notches in", out);
    const SceneCameraPin& pan = stepOf(run, "pan", out);
    expectTrue(pan.distance == in3.distance && pan.angleX == in3.angleX &&
                   pan.angleY == in3.angleY && pan.viewOffset != in3.viewOffset,
               name + ": the pan", out);
    const SceneCameraPin& limit   = stepOf(run, "wheel-in-at-limit", out);
    const SceneCameraPin& nearest = stepOf(run, "zoom-100", out);
    expectTrue(
        limit.distance == nearest.distance && limit.centerOfInterest == nearest.centerOfInterest,
        name + ": a notch at the nearest distance moves the camera", out);
}

/// The zoom selector, zoom to fit, F and the resizes.
void zoomEffects(const SceneRunPin& run, const std::string& name, Mismatches& out)
{
    expectClose(2, stepOf(run, "zoom-2", out).zoomScale, name + ": 200 %", out);
    const SceneCameraPin& farthest = stepOf(run, "zoom-0.01", out);
    expectClose(0.05, farthest.zoomScale, name + ": 5 % at least", out);
    const SceneCameraPin& nearest = stepOf(run, "zoom-100", out);
    expectClose(20, nearest.zoomScale, name + ": 2000 % at most", out);
    const SceneCameraPin& initial = stepOf(run, "initial", out);
    const SceneCameraPin& fit     = stepOf(run, "zoom-to-fit", out);
    expectTrue(fit.fitting && fit.angleX == 0 && fit.angleY == 0 && fit.rocketYaw == 0 &&
                   fit.rocketRoll == 0 && fit.viewOffset == std::array<double, 3>{},
               name + ": zoom to fit keeps an orientation", out);
    expectClose(initial.distance, fit.distance, name + ": zoom to fit's distance", out);
    const SceneCameraPin& pole  = stepOf(run, "camera-orbit-pole", out);
    const SceneCameraPin& focus = stepOf(run, "focus-F", out);
    expectTrue(focus.fitting && focus.angleX == pole.angleX && focus.angleY == pole.angleY,
               name + ": F does not keep the angles", out);
    const SceneCameraPin& zoomed  = stepOf(run, "zoom-1.5", out);
    const SceneCameraPin& resized = stepOf(run, "resize-600x400-unfitted", out);
    // The framebuffer keeps the run's display scale.
    const auto scaled = [&](int width, int height) {
        return std::array<int, 4>{width, height, width * initial.viewport[2] / initial.viewport[0],
                                  height * initial.viewport[3] / initial.viewport[1]};
    };
    expectTrue(!resized.fitting && resized.distance == zoomed.distance &&
                   resized.viewport == scaled(600, 400),
               name + ": a resize refits an unfitted camera", out);
    expectClose(1.5, resized.aspect, name + ": the aspect of 600 x 400", out);
    const SceneCameraPin& square = stepOf(run, "resize-400x400", out);
    expectTrue(stepOf(run, "zoom-1", out).fitting && square.fitting &&
                   square.distance != resized.distance && square.viewport == scaled(400, 400),
               name + ": a resize of a fitted camera does not refit", out);
}

TEST(Figure3DScenePinsGolden, EveryStepDoesWhatItSays)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches mismatches;
    for (const auto& [name, run] : allRuns(*pins))
    {
        // The runs of the kind "sensitivity" have another drag sensitivity alone.
        const bool otherSensitivity = name.starts_with("case sensitivity-");
        expectTrue(run->settings.rotateRocketOnDrag &&
                       (otherSensitivity || run->settings.dragSensitivity == 1.0) &&
                       run->settings.quality == "HIGH",
                   name + ": not the preferences' defaults", mismatches);
        dragEffects(*run, name, mismatches);
        wheelEffects(*run, name, mismatches);
        zoomEffects(*run, name, mismatches);
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

/// The problems of @p run's picks: a ray not from the eye or of no unit length, an initial pick of
/// nothing.
[[nodiscard]] Mismatches pickMismatches(const std::string& name, const SceneRunPin& run)
{
    Mismatches out;
    for (const ScenePickPin& pick : run.picks)
    {
        const SceneCameraPin* const step = run.step(pick.step);
        for (const ScenePickRayPin& ray : pick.rays)
        {
            expectTrue(step != nullptr && ray.origin == step->position,
                       std::format("{} {}: a ray not from the eye", name, pick.step), out);
            expectClose(1.0,
                        std::hypot(ray.direction.at(0), ray.direction.at(1), ray.direction.at(2)),
                        std::format("{} {}: a ray's direction", name, pick.step), out);
        }
        const bool hits = std::ranges::any_of(pick.rows, [](const std::string& row) {
            return row.find_first_not_of(kScenePickNothing) != std::string::npos;
        });
        expectTrue(hits, std::format("{} {}: nothing is picked", name, pick.step), out);
    }
    return out;
}

TEST(Figure3DScenePinsGolden, EveryPickIsOfItsCamera)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches mismatches;
    for (const auto& [name, run] : allRuns(*pins))
    {
        const Mismatches found = pickMismatches(name, *run);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

/// The checks of Figure3DScenePinChecks.h find no difference between @p run and its own values.
[[nodiscard]] Mismatches selfMismatches(const std::string& name, const SceneRunPin& run)
{
    Mismatches out;
    for (const SceneCameraPin& step : run.steps)
    {
        const Mismatches found =
            sceneCameraDifferences(step, sceneCameraValuesOf(step), name + " " + step.step);
        out.insert(out.end(), found.begin(), found.end());
    }
    for (const ScenePickPin& pick : run.picks)
    {
        const Mismatches found =
            scenePickDifferences(run, pick, scenePickValuesOf(run, pick), name + " " + pick.step);
        out.insert(out.end(), found.begin(), found.end());
    }
    return out;
}

TEST(Figure3DScenePinsGolden, EveryRecordMatchesItself)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches mismatches;
    for (const auto& [name, run] : allRuns(*pins))
    {
        const Mismatches found = selfMismatches(name, *run);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

/// The problems of the scene's fixes: a fix the meshes' family does not record alike, one whose
/// values are no pick's.
[[nodiscard]] Mismatches fixRuleMismatches(const Figure3DScenePins& scene,
                                           const Figure3DMeshPins&  meshes)
{
    Mismatches out;
    for (const MeshToolFixPin& fix : scene.toolFixes)
    {
        const auto mesh = std::ranges::find(meshes.toolFixes, fix.bug, &MeshToolFixPin::bug);
        if (fix.bug == 0 || mesh == meshes.toolFixes.end() || mesh->rule != fix.rule ||
            mesh->source != fix.source || mesh->java != fix.java || mesh->qtrocket != fix.qtrocket)
        {
            out.push_back(
                std::format("fix {} {}: not figure3d-meshes' fix", fix.bug, fix.decision));
        }
    }
    for (const auto& [name, design] : scene.documents)
    {
        for (const MeshToolFixEntriesPin& fix : design.toolFixes)
        {
            for (const std::string& entry : fix.entries)
            {
                expectTrue(entry.starts_with("/picks/"),
                           std::format("{}: fix {} changes {}", name, fix.bug, entry), out);
            }
        }
    }
    return out;
}

TEST(Figure3DScenePinsGolden, RecordsEveryFixWithItsRule)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const Result<Figure3DMeshPins>& meshes = figure3DMeshPins();
    ASSERT_TRUE(meshes.has_value()) << meshes.error().message;
    std::vector<int> bugs;
    bugs.reserve(pins->toolFixes.size());
    for (const MeshToolFixPin& fix : pins->toolFixes)
    {
        bugs.push_back(fix.bug);
    }
    EXPECT_EQ(bugs, (std::vector<int>{104, 106, 107, 108}))
        << "the fixes that move OpenRocket's geometry: the others change normals, windings and "
           "orders, which no pick sees";
    EXPECT_EQ(fixRuleMismatches(*pins, *meshes), Mismatches{});
}

/// The fixes (bug numbers) a document lists.
[[nodiscard]] std::set<int> bugsOf(const std::vector<MeshToolFixEntriesPin>& fixes)
{
    std::set<int> bugs;
    for (const MeshToolFixEntriesPin& fix : fixes)
    {
        bugs.insert(fix.bug);
    }
    return bugs;
}

/// The designs whose picks a fix changes that does not change their meshes.
[[nodiscard]] Mismatches meshFixMismatches(const Figure3DScenePins& scene,
                                           const Figure3DMeshPins&  meshes)
{
    Mismatches out;
    for (const auto& [name, design] : scene.documents)
    {
        const MeshDesignPin* const mesh = meshes.design(name);
        if (mesh == nullptr)
        {
            out.push_back(std::format("{}: no meshes", name));
            continue;
        }
        if (!std::ranges::includes(bugsOf(mesh->toolFixes), bugsOf(design.toolFixes)))
        {
            out.push_back(std::format("{}: a pick changed by a fix of no mesh", name));
        }
    }
    return out;
}

/// The fixes the document of @p design lists (none for no document).
[[nodiscard]] std::set<int> bugsOfDesign(const Figure3DScenePins& pins, std::string_view design)
{
    const SceneDesignPin* const document = pins.design(design);
    return document == nullptr ? std::set<int>{-1} : bugsOf(document->toolFixes);
}

TEST(Figure3DScenePinsGolden, ThePicksChangeWhereTheMeshesDo)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const Result<Figure3DMeshPins>& meshes = figure3DMeshPins();
    ASSERT_TRUE(meshes.has_value()) << meshes.error().message;
    EXPECT_EQ(meshFixMismatches(*pins, *meshes), Mismatches{});
    EXPECT_EQ(bugsOfDesign(*pins, "example_tube_fin_rocket"), std::set<int>{104});
    EXPECT_EQ(bugsOfDesign(*pins, "example_simulation_extensions"), std::set<int>{108});
    EXPECT_EQ(bugsOfDesign(*pins, "example_a_simple_model_rocket"), std::set<int>{});
}

/// The fixes whose entries lie in the case of index @p index.
[[nodiscard]] std::set<int> bugsOfCase(const Figure3DScenePins& pins, std::size_t index)
{
    const std::string prefix = std::format("/cases/{}/", index);
    std::set<int>     bugs;
    for (const MeshToolFixEntriesPin& fix : pins.caseToolFixes)
    {
        if (std::ranges::any_of(fix.entries,
                                [&](const std::string& e) { return e.starts_with(prefix); }))
        {
            bugs.insert(fix.bug);
        }
    }
    return bugs;
}

/// The cases of cases.txt that are not, in order, @p expected's cases each changed by its fix
/// alone.
[[nodiscard]] Mismatches caseFixMismatches(const Figure3DScenePins&                        pins,
                                           const std::vector<std::pair<std::string, int>>& expected)
{
    Mismatches out;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const bool shows = i < pins.cases.size() && pins.cases[i].name == expected[i].first &&
                           pins.cases[i].kind == "case" &&
                           bugsOfCase(pins, i) == std::set<int>{expected[i].second};
        expectTrue(shows,
                   std::format("{}: not bug {} alone", expected[i].first, expected[i].second), out);
    }
    return out;
}

TEST(Figure3DScenePinsGolden, EachCaseShowsItsFix)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(caseFixMismatches(*pins, {{"tube-fins", 104},
                                        {"mass-component-off-axis", 106},
                                        {"motor-in-unticked-mount", 107},
                                        {"fins-canted", 108}}),
              Mismatches{});
    ASSERT_GE(pins->cases.size(), 6U);
    EXPECT_EQ(pins->cases[4].name, "hidden-components");
    EXPECT_EQ(pins->cases[5].name, "inactive-stage");
    EXPECT_EQ(bugsOfCase(*pins, 4), std::set<int>{}) << "no fix moves a hidden component";
    EXPECT_EQ(bugsOfCase(*pins, 5), std::set<int>{});
}

/// The classes of the components @p name's run selects, in tree order.
[[nodiscard]] std::vector<std::string> selectableClasses(const Figure3DScenePins& pins,
                                                         std::string_view         name)
{
    const SceneCasePin* const pin = pins.findCase(name);
    std::vector<std::string>  classes;
    if (pin != nullptr && pin->run.has_value())
    {
        for (const SceneComponentPin& component : pin->run->components)
        {
            classes.push_back(component.className);
        }
    }
    return classes;
}

TEST(Figure3DScenePinsGolden, WhatIsNotDrawnIsNotPicked)
{
    // A hidden component (a mount with its motor, a fin set) and the components of an inactive
    // stage are no scene objects: no pick reaches them.
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(selectableClasses(*pins, "hidden-components"), std::vector<std::string>{"BodyTube"});
    EXPECT_EQ(selectableClasses(*pins, "inactive-stage"),
              (std::vector<std::string>{"NoseCone", "BodyTube"}));
    const SceneCasePin* const inactive = pins->findCase("inactive-stage");
    ASSERT_NE(inactive, nullptr);
    EXPECT_EQ(inactive->stagesActive, (std::vector<bool>{true, false}));
    ASSERT_EQ(inactive->components.size(), 4U);
    EXPECT_EQ(inactive->components.back().stage, 1U);
}

/// Java's run of the case @p name of the family's cases.json (withJavaValues()), or a failure.
[[nodiscard]] SceneRunPin javaCaseRun(std::string_view name)
{
    const Result<Json> document = loadGoldenJson("gui/figure3d-scene/cases.json");
    if (!document.has_value())
    {
        ADD_FAILURE() << document.error().message;
        return {};
    }
    const Result<Json> java = withJavaValues(*document);
    if (!java.has_value())
    {
        ADD_FAILURE() << java.error().message;
        return {};
    }
    const auto cases = parseFigure3DSceneCases(*java);
    if (!cases.has_value())
    {
        ADD_FAILURE() << cases.error().message;
        return {};
    }
    const auto found = std::ranges::find(cases->first, name, &SceneCasePin::name);
    if (found == cases->first.end() || !found->run.has_value())
    {
        ADD_FAILURE() << "no case " << name;
        return {};
    }
    return found->run.value_or(SceneRunPin{});
}

/// What the checks find in Java's picks @p java against QtRocket's pinned @p pinned: the grids,
/// and each pinned sample against Java's pick at its cell (with Java's distance where Java's
/// sample of the component lies there, else the pinned one).
[[nodiscard]] Mismatches javaPickMismatches(const SceneRunPin& pinned, const SceneRunPin& java)
{
    Mismatches out;
    for (std::size_t p = 0; p < std::min(pinned.picks.size(), java.picks.size()); ++p)
    {
        const ScenePickPin& own    = pinned.picks[p];
        const ScenePickPin& theirs = java.picks[p];
        const Mismatches    grid =
            scenePickDifferences(pinned, own, scenePickValuesOf(java, theirs), own.step);
        out.insert(out.end(), grid.begin(), grid.end());
        for (const ScenePickSamplePin& sample : own.samples)
        {
            const auto javaSample =
                std::ranges::find_if(theirs.samples, [&](const ScenePickSamplePin& s) {
                    return s.tree == sample.tree && s.row == sample.row &&
                           s.column == sample.column;
                });
            const double distance =
                javaSample == theirs.samples.end() ? sample.distance : javaSample->distance;
            const Mismatches found =
                scenePickSampleDifferences(sample, java.pickedAt(theirs, sample.row, sample.column),
                                           static_cast<float>(distance), own.step);
            out.insert(out.end(), found.begin(), found.end());
        }
    }
    return out;
}

TEST(Figure3DScenePinsGolden, TheChecksRefuseJavasPicksWhereAFixMovesTheGeometry)
{
    // Each fix of a case moves OpenRocket's geometry enough that the checks refuse OpenRocket's own
    // picks there: a picker that left the fix out would fail.
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    for (const std::string_view name :
         {"tube-fins", "mass-component-off-axis", "motor-in-unticked-mount", "fins-canted"})
    {
        const SceneCasePin* const pin = pins->findCase(name);
        ASSERT_NE(pin, nullptr);
        ASSERT_TRUE(pin->run.has_value());
        const SceneRunPin pinned = pin->run.value_or(SceneRunPin{});
        EXPECT_FALSE(javaPickMismatches(pinned, javaCaseRun(name)).empty()) << name;
    }
}

/// The marker scene of the case @p name, or a failure.
[[nodiscard]] SceneMarkerPin markerCase(const Figure3DScenePins& pins, std::string_view name)
{
    const SceneCasePin* const pin = pins.findCase(name);
    if (pin == nullptr || !pin->marker.has_value())
    {
        ADD_FAILURE() << "no marker case " << name;
        return {};
    }
    return *pin->marker;
}

TEST(Figure3DScenePinsGolden, TheMarkerIsThePivotOrTheLookAt)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const SceneMarkerPin rotation = markerCase(*pins, "rocket-rotation-mode-uses-scene-pivot");
    const SceneMarkerPin orbit =
        markerCase(*pins, "camera-orbit-mode-uses-effective-look-at-target");
    // Port of CameraPointOfInterestPassTest.rocketRotationModeUsesScenePivot's assertions, on the
    // pinned values: the marker is the scene's pivot, not the look-at target.
    EXPECT_EQ(rotation.markerRotateRocket, rotation.pivot);
    EXPECT_NE(rotation.markerRotateRocket, rotation.lookAt);
    EXPECT_EQ(rotation.pivot, (std::array<double, 3>{5.0, 0.0, 0.0}));
    // And of cameraOrbitModeUsesEffectiveLookAtTarget's: the effective look-at target.
    EXPECT_EQ(orbit.markerOrbitCamera, orbit.lookAt);
    const SceneMarkerValues values{
        .pivot              = {5.0F, 0.0F, 0.0F},
        .lookAt             = {4.719913F, 1.1479026F, -0.6006481F},
        .markerRotateRocket = {5.0F, 0.0F, 0.0F},
        .markerOrbitCamera  = {4.719913F, 1.1479026F, -0.6006481F},
    };
    EXPECT_EQ(sceneMarkerDifferences(rotation, values, "rotation"), Mismatches{});
    EXPECT_EQ(sceneMarkerDifferences(orbit, values, "orbit").size(), 2U)
        << "no pivot taken from the camera: (0, 0, 0)";
}

/// The run of the case @p name, or a failure.
[[nodiscard]] SceneRunPin caseRun(const Figure3DScenePins& pins, std::string_view name)
{
    const SceneCasePin* const pin = pins.findCase(name);
    if (pin == nullptr || !pin->run.has_value() || pin->run->steps.empty() ||
        pin->run->picks.empty())
    {
        ADD_FAILURE() << "no run of the case " << name;
        return {};
    }
    return *pin->run;
}

/// The document of the design the case @p name scales, or null.
[[nodiscard]] const SceneDesignPin* scaledDesign(const Figure3DScenePins& pins,
                                                 std::string_view         name)
{
    const SceneCasePin* const pin = pins.findCase(name);
    return pin == nullptr ? nullptr : pins.design(pin->design);
}

/// The differences of the scaled run @p scaled from the design's @p design: every step's camera
/// but its viewport, and every pick within the neighbour rule.
[[nodiscard]] Mismatches scaledMismatches(const SceneRunPin& design, const SceneRunPin& scaled)
{
    Mismatches out;
    for (std::size_t i = 0; i < std::min(design.steps.size(), scaled.steps.size()); ++i)
    {
        SceneCameraValues camera = sceneCameraValuesOf(scaled.steps[i]);
        camera.viewport          = design.steps[i].viewport;
        const Mismatches found =
            sceneCameraDifferences(design.steps[i], camera, "scaled " + design.steps[i].step);
        out.insert(out.end(), found.begin(), found.end());
    }
    for (std::size_t i = 0; i < std::min(design.picks.size(), scaled.picks.size()); ++i)
    {
        const Mismatches found = scenePickDifferences(design, design.picks[i],
                                                      scenePickValuesOf(scaled, scaled.picks[i]),
                                                      "scaled " + design.picks[i].step);
        out.insert(out.end(), found.begin(), found.end());
    }
    return out;
}

TEST(Figure3DScenePinsGolden, TheScaledDesignPicksAsAtScaleOne)
{
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const SceneRunPin           scaled = caseRun(*pins, "scaled-1.25");
    const SceneDesignPin* const design = scaledDesign(*pins, "scaled-1.25");
    ASSERT_NE(design, nullptr);
    EXPECT_EQ(scaled.viewport, (std::array<int, 4>{800, 400, 1000, 500}));
    ASSERT_EQ(scaled.steps.size(), design->run.steps.size());
    ASSERT_EQ(scaled.picks.size(), design->run.picks.size());
    // OpenRocket gives the wheel and the pan the window's size and the raycaster alone the
    // framebuffer's: every step's camera is the design's but for the framebuffer (a port that gave
    // the wheel or the pan the framebuffer would zoom towards another point, pan at another
    // speed), and the picks at the framebuffer's rounded pixels (Math.round(12.5) is 13) move
    // edges alone.
    EXPECT_EQ(scaledMismatches(design->run, scaled), Mismatches{});
    const SceneCameraPin* const resized = scaled.step("resize-600x400-unfitted");
    ASSERT_NE(resized, nullptr);
    EXPECT_EQ(resized->viewport, (std::array<int, 4>{600, 400, 750, 500})) << "the scale kept";
}

TEST(Figure3DScenePinsGolden, TheDragSensitivityScalesEveryDrag)
{
    // The Graphics page's "3D drag sensitivity" (0.01f * sensitivity * the zoom's factor radians
    // per pixel): "A simple model rocket" at 2.5 and 0.3.
    const Figure3DScenePins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const SceneCasePin* const fast = pins->findCase("sensitivity-2.5");
    const SceneCasePin* const slow = pins->findCase("sensitivity-0.3");
    ASSERT_NE(fast, nullptr);
    ASSERT_NE(slow, nullptr);
    EXPECT_EQ(fast->kind, "sensitivity");
    EXPECT_EQ(fast->design, "example_a_simple_model_rocket");
    const SceneRunPin fastRun = caseRun(*pins, "sensitivity-2.5");
    const SceneRunPin slowRun = caseRun(*pins, "sensitivity-0.3");
    EXPECT_EQ(fastRun.settings.dragSensitivity, 2.5);
    EXPECT_NEAR(slowRun.settings.dragSensitivity, 0.3, 1e-7);
    const SceneCameraPin* const fastDrag = fastRun.step("rocket-drag");
    const SceneCameraPin* const slowDrag = slowRun.step("rocket-drag");
    ASSERT_NE(fastDrag, nullptr);
    ASSERT_NE(slowDrag, nullptr);
    // 120 x 40 pixels: a yaw of 3 turns the roll back (Scene.orbitRocket()); a yaw of 0.36 does
    // not.
    EXPECT_NEAR(fastDrag->rocketYaw, 3.0, 1e-5);
    EXPECT_NEAR(fastDrag->rocketRoll, -1.0, 1e-5);
    EXPECT_NEAR(slowDrag->rocketYaw, 0.36, 1e-5);
    EXPECT_NEAR(slowDrag->rocketRoll, 0.12, 1e-5);
}

}  // namespace
}  // namespace QtRocket::Test
