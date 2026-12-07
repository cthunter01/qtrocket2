// The 3D meshes' pins (figure3d/Figure3DMeshPins.h, Figure3DMeshPinChecks.h): the reader and the
// checks on small inputs, and the committed family tests/data/goldens/gui/figure3d-meshes/ on its
// own (Milestone 6, run 1): every design of OpenDesignsExitGolden pinned, every snapshot adding
// up, every case's dump giving its record's digests by the checks' own computation, and every fix
// of OpenRocket's bugs 104-114 recorded with its rule and its values. The comparisons with
// QtRocket's generators are Milestone 6's run 2 (Figure3DMeshGolden).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
// The complete type of Result<nlohmann::json>, which misc-include-cleaner does not see as a use.
#include <nlohmann/json.hpp>  // IWYU pragma: keep
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

/// The OpenRocket commit of the goldens (tests/data/goldens/manifest.json).
constexpr std::string_view kOpenRocketCommit = "5f164fd0e05d6e188857b0185601293b7a6e9eaf";

using Mismatches = std::vector<std::string>;

// ------------------------------------------------------------------------------ the reader

constexpr std::string_view kSmallDesign = R"({
 "schema": "figure3d-meshes", "schemaVersion": 1, "generator": "test", "openrocket": {"commit": "c"},
 "design": "example_a", "kind": "example", "file": "data/examples/A.ork",
 "qualities": {"HIGH": {
  "configuration": "id",
  "components": [
   {"tree": 3, "class": "NoseCone", "name": "Nose",
    "instances": [{"model": [20,0,0,0, 0,20,0,0, 0,0,20,0, 1,0,0,1], "worldAabb": [0,-1,-1,2,1,1]}],
    "parts": [{"role": "PRIMARY", "vertices": 3, "triangles": 1, "bounds": [0,0,0,1,1,0],
               "indexHash": "756241e1be8c9396",
               "surfaces": {"OUTSIDE": {"vertices": 3, "triangles": 1, "sumPosition": [1,1,0],
                                        "sumNormal": [0,0,3], "sumUv": [0,0], "area": 0.5,
                                        "orientedArea": [0,0,0.5], "degenerate": 0, "flipped": 0,
                                        "java": {"sumNormal": [0,0,-3], "flipped": 1}}},
               "samples": [[0, 0,0,0, 0,0,1, 0,0, 0], [1, 1,0,0, 0,0,1, 0,0, 0],
                           [2, 0,1,0, "NaN",0,1, 0,0, 0]],
               "java": {"samples": {"0": [null,null,null,null,null,-1,null,null,null]}}}],
    "motor": {"manufacturer": "Estes", "designation": "C6", "digest": "d", "length": 0.07,
              "diameter": 0.018, "instances": [],
              "mesh": {"vertices": 0, "triangles": 0, "bounds": [0,0,0,0,0,0],
                       "indexHash": "cbf29ce484222325", "surfaces": {}, "samples": []}}}
  ],
  "totals": {"objects": 1, "drawnVertices": 3, "drawnTriangles": 1}}},
 "toolFixes": [{"bug": 109, "entries": ["/qualities/HIGH/components/0/parts/0/samples/0",
   "/qualities/HIGH/components/0/parts/0/surfaces/OUTSIDE/flipped",
   "/qualities/HIGH/components/0/parts/0/surfaces/OUTSIDE/sumNormal"]}]
})";

[[nodiscard]] Result<MeshDesignPin> parseDesignText(std::string_view text)
{
    const Result<nlohmann::json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseFigure3DMeshDesign(*document);
}

TEST(Figure3DMeshPins, ReadsASmallDesign)
{
    const Result<MeshDesignPin> design = parseDesignText(kSmallDesign);
    ASSERT_TRUE(design.has_value()) << design.error().message;
    EXPECT_EQ(design->design, "example_a");
    const MeshSnapshotPin* const high = design->at(MeshPinQuality::HIGH);
    ASSERT_NE(high, nullptr);
    EXPECT_EQ(design->at(MeshPinQuality::LOW), nullptr);
    ASSERT_EQ(high->components.size(), 1U);
    const MeshComponentPin* const nose = high->find(3);
    ASSERT_NE(nose, nullptr);
    EXPECT_EQ(nose->className, "NoseCone");
    ASSERT_EQ(nose->parts.size(), 1U);
    const MeshDigestPin& digest = nose->parts.front().digest;
    EXPECT_EQ(digest.indexHash, 0x756241e1be8c9396ULL);
    ASSERT_EQ(digest.surfaces.size(), 1U);
    EXPECT_EQ(digest.surfaces.at(0).flipped, 0U) << "QtRocket's value, not Java's";
    EXPECT_EQ(digest.surfaces.at(0).sumNormal[2], 3.0);
    ASSERT_EQ(digest.samples.size(), 3U);
    EXPECT_TRUE(std::isnan(digest.samples[2].vertex.normal[0]));
    EXPECT_EQ(nose->instances.front().model[12], 1.0);
    EXPECT_EQ(nose->motor.value_or(MeshMotorPin{}).designation, "C6");
    EXPECT_FALSE(nose->face.has_value());
    EXPECT_EQ(high->totals.drawnVertices, 3U);
    ASSERT_EQ(design->toolFixes.size(), 1U);
    EXPECT_EQ(design->toolFixes.front().bug, 109);
    EXPECT_EQ(design->toolFixes.front().entries.size(), 3U);
}

TEST(Figure3DMeshPins, FindsThePointersOfTheJavaValues)
{
    const Result<nlohmann::json> document = parseGoldenJson(kSmallDesign);
    ASSERT_TRUE(document.has_value());
    const std::vector<std::string> expected{
        "/qualities/HIGH/components/0/parts/0/samples/0",
        "/qualities/HIGH/components/0/parts/0/surfaces/OUTSIDE/flipped",
        "/qualities/HIGH/components/0/parts/0/surfaces/OUTSIDE/sumNormal"};
    EXPECT_EQ(javaValuePointers(*document), expected);
}

/// The small design's Java values of the fix @p fix alone (withJavaValuesOf()), interpreted.
[[nodiscard]] Result<MeshDesignPin> javaValuesOfFix(std::string_view text, std::string_view fix)
{
    const Result<nlohmann::json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    const Result<nlohmann::json> java = withJavaValuesOf(*document, fix);
    if (!java.has_value())
    {
        return std::unexpected(java.error());
    }
    return parseFigure3DMeshDesign(*java);
}

TEST(Figure3DMeshPins, TakesBackTheJavaValuesOfOneFixAlone)
{
    // The small design's values of fix 109 split between 109 (the sample) and 110 (the surface);
    // the sample's Java row as the generator writes it, ten values (Java's normal z -1).
    std::string            text(kSmallDesign);
    const std::string_view row = "[null,null,null,null,null,-1,null,null,null]";
    text.replace(text.find(row), row.size(), "[null,null,null,null,null,null,-1,null,null,null]");
    const std::string_view entries =
        R"({"bug": 109, "entries": ["/qualities/HIGH/components/0/parts/0/samples/0",)";
    text.replace(text.find(entries), entries.size(),
                 R"({"bug": 109, "entries": ["/qualities/HIGH/components/0/parts/0/samples/0"]},
                   {"bug": 110, "entries": [)");

    const Result<MeshDesignPin> of109 = javaValuesOfFix(text, "109");
    ASSERT_TRUE(of109.has_value()) << of109.error().message;
    const MeshDigestPin& digest109 =
        of109->at(MeshPinQuality::HIGH)->components.front().parts.front().digest;
    EXPECT_EQ(digest109.samples[0].vertex.normal[2], -1.0) << "Java's sample";
    EXPECT_EQ(digest109.surfaces.at(0).flipped, 0U) << "QtRocket's value: another fix's";
    EXPECT_EQ(digest109.surfaces.at(0).sumNormal[2], 3.0);
    EXPECT_TRUE(of109->toolFixes.empty());

    const Result<MeshDesignPin> of110 = javaValuesOfFix(text, "110");
    ASSERT_TRUE(of110.has_value()) << of110.error().message;
    const MeshDigestPin& digest110 =
        of110->at(MeshPinQuality::HIGH)->components.front().parts.front().digest;
    EXPECT_EQ(digest110.samples[0].vertex.normal[2], 1.0);
    EXPECT_EQ(digest110.surfaces.at(0).flipped, 1U);
    EXPECT_EQ(digest110.surfaces.at(0).sumNormal[2], -3.0);

    // A fix the document has no value of.
    const Result<MeshDesignPin> of111 = javaValuesOfFix(text, "111");
    ASSERT_FALSE(of111.has_value());
    EXPECT_EQ(of111.error().code, ErrorCode::NOT_FOUND);
}

TEST(Figure3DMeshPins, RefusesAJavaValueWithoutItsEntry)
{
    std::string text(kSmallDesign);
    text.replace(text.find(R"("/qualities/HIGH/components/0/parts/0/samples/0",)"),
                 std::string_view(R"("/qualities/HIGH/components/0/parts/0/samples/0",)").size(),
                 "");
    const Result<MeshDesignPin> design = parseDesignText(text);
    ASSERT_FALSE(design.has_value());
    EXPECT_NE(design.error().message.find("samples/0"), std::string::npos)
        << design.error().message;
}

TEST(Figure3DMeshPins, RefusesAnEntryWithoutItsJavaValue)
{
    std::string text(kSmallDesign);
    text.replace(text.find(R"(, "flipped": 1})"), std::string_view(R"(, "flipped": 1})").size(),
                 "}");
    const Result<MeshDesignPin> design = parseDesignText(text);
    ASSERT_FALSE(design.has_value());
    EXPECT_NE(design.error().message.find("OUTSIDE/flipped"), std::string::npos)
        << design.error().message;
}

TEST(Figure3DMeshPins, RefusesAnotherSchema)
{
    std::string text(kSmallDesign);
    text.replace(text.find(R"("schemaVersion": 1)"),
                 std::string_view(R"("schemaVersion": 1)").size(), R"("schemaVersion": 2)");
    EXPECT_FALSE(parseDesignText(text).has_value());
}

// ------------------------------------------------------------------------------ the checks

TEST(Figure3DMeshPins, SamplesEightVerticesByTheRule)
{
    EXPECT_TRUE(meshSampleIndices(0).empty());
    EXPECT_EQ(meshSampleIndices(5), (std::vector<std::size_t>{0, 1, 2, 3, 4}));
    EXPECT_EQ(meshSampleIndices(8), (std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 7}));
    EXPECT_EQ(meshSampleIndices(9), (std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 8}));
    EXPECT_EQ(meshSampleIndices(4102),
              (std::vector<std::size_t>{0, 585, 1171, 1757, 2343, 2929, 3515, 4101}));
}

TEST(Figure3DMeshPins, HashesTheIndicesWithFnv1a)
{
    const std::vector<std::uint32_t> indices{0, 1, 2};
    EXPECT_EQ(meshIndexHash({}, 0), 0xcbf29ce484222325ULL);
    EXPECT_EQ(meshIndexHash(indices, 0), 0x756241e1be8c9396ULL);
    EXPECT_EQ(meshIndexHash(indices, 3), 0xcbf29ce484222325ULL) << "a face triangle is left out";
}

/// A right triangle of legs 1 in the plane z = 0, wound counter-clockwise seen from +z, with the
/// normals @p nz along z.
[[nodiscard]] MeshValues triangleMesh(float nz)
{
    MeshValues mesh;
    for (const auto& [x, y] :
         std::array<std::pair<float, float>, 3>{{{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}}})
    {
        mesh.vertices.push_back(MeshVertexValues{
            .position = {x, y, 0}, .normal = {0, 0, nz}, .uv = {x, y}, .surface = 0});
    }
    mesh.indices = {0, 1, 2};
    return mesh;
}

TEST(Figure3DMeshPins, DigestsATriangle)
{
    const MeshDigestPin digest = computeMeshDigest(triangleMesh(1), 0);
    EXPECT_EQ(digest.vertices, 3U);
    EXPECT_EQ(digest.triangles, 1U);
    EXPECT_EQ(digest.bounds, (std::array<double, 6>{0, 0, 0, 1, 1, 0}));
    EXPECT_EQ(digest.indexHash, 0x756241e1be8c9396ULL);
    ASSERT_EQ(digest.surfaces.size(), 1U);
    const MeshSurfacePin& outside = digest.surfaces.at(0);
    EXPECT_EQ(outside.vertices, 3U);
    EXPECT_EQ(outside.triangles, 1U);
    EXPECT_EQ(outside.area, 0.5);
    EXPECT_EQ(outside.orientedArea, (std::array<double, 3>{0, 0, 0.5}));
    EXPECT_EQ(outside.sumPosition, (std::array<double, 3>{1, 1, 0}));
    EXPECT_EQ(outside.sumNormal, (std::array<double, 3>{0, 0, 3}));
    EXPECT_EQ(outside.flipped, 0U);
    EXPECT_EQ(outside.degenerate, 0U);
    ASSERT_EQ(digest.samples.size(), 3U);
    EXPECT_EQ(digest.samples[1].vertex.position, (std::array<double, 3>{1, 0, 0}));
    EXPECT_EQ(computeMeshDigest(triangleMesh(-1), 0).surfaces.at(0).flipped, 1U);
}

TEST(Figure3DMeshPins, CountsADegenerateTriangleApart)
{
    MeshValues mesh              = triangleMesh(-1);
    mesh.vertices[2].position    = {2, 0, 0};
    const MeshSurfacePin outside = computeMeshDigest(mesh, 0).surfaces.at(0);
    EXPECT_EQ(outside.degenerate, 1U);
    EXPECT_EQ(outside.flipped, 0U) << "a degenerate triangle faces nowhere";
    EXPECT_EQ(outside.fragile, 0U) << "on the axis (y and z of 0, which stay 0)";
}

TEST(Figure3DMeshPins, CountsTheTrianglesTheLastBitsCouldReclassify)
{
    // Three distinct points on a line (p, 2 p and 4 p, exactly in floats), off the axes: a move of
    // their coordinates by an ulp could give the triangle an area above the threshold.
    MeshValues sliver           = triangleMesh(1);
    sliver.vertices[0].position = {0.1F, 0.2F, 0.3F};
    sliver.vertices[1].position = {0.2F, 0.4F, 0.6F};
    sliver.vertices[2].position = {0.4F, 0.8F, 1.2F};
    const MeshSurfacePin thin   = computeMeshDigest(sliver, 0).surfaces.at(0);
    EXPECT_EQ(thin.degenerate, 1U);
    EXPECT_EQ(thin.fragile, 1U);
    // Nearly on that line (0.9 for 1.2: a cross product of about 3e-9, at the floats' resolution
    // here): not degenerate, but an ulp could make it so.
    MeshValues almost           = sliver;
    almost.vertices[2].position = {0.3F, 0.6F, 0.9F};
    const MeshSurfacePin nearly = computeMeshDigest(almost, 0).surfaces.at(0);
    EXPECT_EQ(nearly.degenerate, 0U);
    EXPECT_EQ(nearly.fragile, 1U);
    // Two vertices at the same place stay there: no reclassification.
    MeshValues repeated           = sliver;
    repeated.vertices[2].position = repeated.vertices[1].position;
    EXPECT_EQ(computeMeshDigest(repeated, 0).surfaces.at(0).fragile, 0U);
    // A triangle of legs 1 is far from both thresholds.
    EXPECT_EQ(computeMeshDigest(triangleMesh(1), 0).surfaces.at(0).fragile, 0U);
}

TEST(Figure3DMeshPins, LetsAFragileTriangleBeClassifiedOtherwise)
{
    MeshDigestPin pinned                 = computeMeshDigest(triangleMesh(1), 0);
    pinned.surfaces.at(0).degenerate     = 1;
    pinned.surfaces.at(0).flipped        = 1;
    const MeshDigestPin actual           = computeMeshDigest(triangleMesh(1), 0);
    const Mismatches    withoutAllowance = meshDigestDifferences(pinned, actual, "exact");
    EXPECT_EQ(withoutAllowance.size(), 2U);
    pinned.surfaces.at(0).fragile = 1;
    EXPECT_EQ(meshDigestDifferences(pinned, actual, "fragile"), Mismatches{});
    pinned.surfaces.at(0).degenerate = 2;
    EXPECT_EQ(meshDigestDifferences(pinned, actual, "beyond").size(), 1U);
}

TEST(Figure3DMeshPins, ComparesWithinTheTolerances)
{
    const MeshDigestPin expected = computeMeshDigest(triangleMesh(1), 0);
    EXPECT_EQ(meshDigestDifferences(expected, expected, "same"), Mismatches{});
    MeshValues nudged = triangleMesh(1);
    nudged.vertices[1].position[0] += 5e-7F;
    EXPECT_EQ(meshDigestDifferences(expected, computeMeshDigest(nudged, 0), "nudged"),
              Mismatches{});
    MeshValues moved = triangleMesh(1);
    moved.vertices[1].position[0] += 3e-6F;
    EXPECT_FALSE(meshDigestDifferences(expected, computeMeshDigest(moved, 0), "moved").empty());
    MeshValues turned = triangleMesh(1);
    turned.indices    = {0, 2, 1};
    EXPECT_FALSE(meshDigestDifferences(expected, computeMeshDigest(turned, 0), "turned").empty());
}

TEST(Figure3DMeshPins, ComparesANanWithANanAlone)
{
    MeshValues nan             = triangleMesh(1);
    nan.vertices[0].normal[0]  = std::numeric_limits<float>::quiet_NaN();
    const MeshDigestPin pinned = computeMeshDigest(nan, 0);
    EXPECT_EQ(meshDigestDifferences(pinned, computeMeshDigest(nan, 0), "nan"), Mismatches{});
    EXPECT_FALSE(
        meshDigestDifferences(pinned, computeMeshDigest(triangleMesh(1), 0), "number").empty());
}

TEST(Figure3DMeshPins, ComparesAnInstance)
{
    MeshInstancePin pinned;
    pinned.model     = {20, 0, 0, 0, 0, 20, 0, 0, 0, 0, 20, 0, 1, 0, 0, 1};
    pinned.worldAabb = {0, -1, -1, 2, 1, 1};
    MeshInstanceValues actual;
    actual.model     = {20, 0, 0, 0, 0, 20, 0, 0, 0, 0, 20, 0, 1.000005F, 0, 0, 1};
    actual.worldAabb = {0, -1, -1, 2.00001F, 1, 1};
    EXPECT_EQ(meshInstanceDifferences(pinned, actual, "instance"), Mismatches{});
    actual.model[13] = 0.0001F;
    EXPECT_EQ(meshInstanceDifferences(pinned, actual, "instance").size(), 1U);
}

/// A fin set's mesh of the outline @p outline (x, y): its front face's vertices at z = +0.5, its
/// back face's at z = -0.5, and the front triangles @p front with the back face mirroring them.
[[nodiscard]] MeshValues finMesh(std::span<const std::pair<float, float>>         outline,
                                 const std::vector<std::array<std::uint32_t, 3>>& front)
{
    MeshValues mesh;
    for (const float z : {0.5F, -0.5F})
    {
        for (const auto& [x, y] : outline)
        {
            mesh.vertices.push_back(MeshVertexValues{.position = {x, y, z},
                                                     .normal   = {0, 0, z > 0 ? 1.0F : -1.0F},
                                                     .uv       = {x, y},
                                                     .surface  = z > 0 ? 4 : 0});
        }
    }
    const auto n = static_cast<std::uint32_t>(outline.size());
    for (const auto& [a, b, c] : front)
    {
        mesh.indices.insert(mesh.indices.end(), {a, b, c, a + n, c + n, b + n});
    }
    return mesh;
}

/// An L of six points: the square 2 x 2 without its upper right quarter.
constexpr std::array<std::pair<float, float>, 6> kLOutline{
    {{0.0F, 0.0F}, {2.0F, 0.0F}, {2.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 2.0F}, {0.0F, 2.0F}}};

[[nodiscard]] Mismatches faceDifferences(const MeshValues& mesh, const FinFacePin& pinned)
{
    return finFaceDifferences(pinned, mesh.vertices, {&mesh}, "fin");
}

TEST(Figure3DMeshPins, ChecksAFinFaceByItsInvariants)
{
    const MeshValues good = finMesh(kLOutline, {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 5}});
    std::vector<std::string> problems;
    const FinFacePin         pinned = computeFinFace(good.vertices, {&good}, 6, problems);
    EXPECT_EQ(problems, Mismatches{});
    EXPECT_EQ(pinned.triangles, 4U);
    EXPECT_EQ(pinned.area, 3.0);
    EXPECT_EQ(pinned.perimeter, 8.0);
    EXPECT_EQ(faceDifferences(good, pinned), Mismatches{});
    // Another triangulation of the same outline: the same invariants.
    const MeshValues other = finMesh(kLOutline, {{1, 2, 3}, {0, 1, 3}, {0, 3, 5}, {3, 4, 5}});
    EXPECT_EQ(faceDifferences(other, pinned), Mismatches{});
}

/// A fin's outline as generateContinuousFinAndTabShape() gives one of "Two stage high power
/// rocket" (the points 3 and 4, and 0, 7 and 8, the same once welded): a hexagon.
constexpr std::array<std::pair<float, float>, 9> kRepeatingOutline{{{0.0F, 0.0F},
                                                                    {0.0381F, 0.1524F},
                                                                    {0.1143F, 0.1524F},
                                                                    {0.14605F, 0.0F},
                                                                    {0.14605F, 0.0F},
                                                                    {0.14605F, -0.01143F},
                                                                    {0.0F, -0.01143F},
                                                                    {0.0F, 0.0F},
                                                                    {0.0F, 0.0F}}};

TEST(Figure3DMeshPins, ComparesTheFaceOfARepeatedPointByItsSolidTriangles)
{
    // JTS's triangulation: six triangles, two of them of a repeated point (no area); the outline
    // runs clockwise in x and y, the triangles counter-clockwise.
    const MeshValues jts = finMesh(
        kRepeatingOutline, {{0, 2, 1}, {0, 3, 2}, {3, 5, 3}, {0, 5, 3}, {0, 6, 5}, {1, 0, 0}});
    std::vector<std::string> problems;
    FinFacePin               pinned = computeFinFace(jts.vertices, {&jts}, 9, problems);
    EXPECT_EQ(problems, Mismatches{});
    pinned.welded = 6;
    EXPECT_EQ(pinned.triangles, 6U);
    EXPECT_EQ(pinned.degenerate, 2U);
    // An ear clipper of the welded hexagon: four triangles, none degenerate.
    const MeshValues clipped =
        finMesh(kRepeatingOutline, {{0, 2, 1}, {0, 3, 2}, {0, 5, 3}, {0, 6, 5}});
    EXPECT_EQ(faceDifferences(clipped, pinned), Mismatches{});
    // The digests leave the faces out.
    EXPECT_EQ(computeMeshDigest(jts, 18).triangles, 0U);
    // A degenerate triangle of QtRocket's own is refused, and so is a triangle too few.
    const Mismatches degenerate = faceDifferences(jts, pinned);
    ASSERT_EQ(degenerate.size(), 1U);
    EXPECT_NE(degenerate.front().find("degenerate"), std::string::npos) << degenerate.front();
    const MeshValues missing = finMesh(kRepeatingOutline, {{0, 2, 1}, {0, 3, 2}, {0, 5, 3}});
    EXPECT_FALSE(faceDifferences(missing, pinned).empty());
}

TEST(Figure3DMeshPins, DerivesTheFaceAreaToleranceFromThePositionTolerance)
{
    const FinFacePin face{.points = 6, .area = 3.0, .perimeter = 8.0};
    const double     e = kMeshPositionTolerance;
    EXPECT_DOUBLE_EQ(finFaceAreaTolerance(face),
                     (std::sqrt(2.0) * 8.0 * e) + (2.0 * 6.0 * e * e) + (1e-8 * 3.0));
}

TEST(Figure3DMeshPins, RefusesAFinFaceOutsideItsOutline)
{
    const MeshValues good = finMesh(kLOutline, {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 5}});
    std::vector<std::string> problems;
    const FinFacePin         pinned = computeFinFace(good.vertices, {&good}, 6, problems);
    // The diagonal (2, 4) runs outside the L, across the notch.
    const MeshValues outside = finMesh(kLOutline, {{0, 1, 2}, {2, 4, 0}, {2, 3, 4}, {0, 4, 5}});
    EXPECT_FALSE(faceDifferences(outside, pinned).empty());
    const MeshValues clockwise = finMesh(kLOutline, {{0, 2, 1}, {0, 2, 3}, {0, 3, 4}, {0, 4, 5}});
    EXPECT_FALSE(faceDifferences(clockwise, pinned).empty());
    MeshValues unmirrored = good;
    std::swap(unmirrored.indices[4], unmirrored.indices[5]);
    EXPECT_FALSE(faceDifferences(unmirrored, pinned).empty());
}

// ------------------------------------------------------------------------------ the family

/// The family, or a failure.
[[nodiscard]] const Figure3DMeshPins* family()
{
    const Result<Figure3DMeshPins>& pins = figure3DMeshPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The names and kinds of OpenDesignsExitGolden's designs, in its order (figure3DPinDesigns()).
[[nodiscard]] std::vector<std::pair<std::string, std::string>> exitSuiteDesigns()
{
    Result<std::vector<std::pair<std::string, std::string>>> designs = figure3DPinDesigns();
    if (!designs.has_value())
    {
        ADD_FAILURE() << designs.error().message;
        return {};
    }
    return std::move(*designs);
}

TEST(Figure3DMeshPinsGolden, TheFamilyLoads)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, kFigure3DMeshPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, kOpenRocketCommit);
    EXPECT_EQ(pins->index.size(), 66U);
    EXPECT_EQ(pins->documents.size(), 50U) << "the sixteen re-saves have their examples' snapshots";
    EXPECT_EQ(pins->cases.size(), 41U);
}

/// The mismatches of the index's design @p listed with the exit suite's @p design.
[[nodiscard]] Mismatches indexMismatches(const MeshIndexDesignPin&                  listed,
                                         const std::pair<std::string, std::string>& design)
{
    Mismatches mismatches;
    if (listed.design != design.first || listed.kind != design.second)
    {
        mismatches.push_back(std::format("{} ({}), not {} ({})", listed.design, listed.kind,
                                         design.first, design.second));
        return mismatches;
    }
    const std::vector<MeshPinQuality> qualities =
        listed.kind == "example"
            ? std::vector<MeshPinQuality>{MeshPinQuality::LOW, MeshPinQuality::MEDIUM,
                                          MeshPinQuality::HIGH}
            : std::vector<MeshPinQuality>{MeshPinQuality::HIGH};
    if (listed.qualities != qualities)
    {
        mismatches.push_back(std::format("{}: other qualities", listed.design));
    }
    const std::string sameAs = listed.kind == "example-resave"
                                   ? listed.design.substr(std::string_view("resave_").size())
                                   : std::string();
    if (listed.sameAs != sameAs)
    {
        mismatches.push_back(std::format("{}: the snapshot of '{}'", listed.design, listed.sameAs));
    }
    const std::filesystem::path repository = testDataDir().parent_path().parent_path();
    if (!std::filesystem::is_regular_file(repository / std::filesystem::path(listed.file)))
    {
        mismatches.push_back(std::format("{}: no file {}", listed.design, listed.file));
    }
    return mismatches;
}

TEST(Figure3DMeshPinsGolden, PinsEveryDesignOfTheExitSuite)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const std::vector<std::pair<std::string, std::string>> designs = exitSuiteDesigns();
    ASSERT_EQ(designs.size(), 66U);
    ASSERT_EQ(pins->index.size(), designs.size());
    Mismatches mismatches;
    for (std::size_t i = 0; i < designs.size(); ++i)
    {
        const Mismatches found = indexMismatches(pins->index[i], designs[i]);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
        if (pins->design(designs[i].first) == nullptr)
        {
            mismatches.push_back(std::format("{}: no document", designs[i].first));
        }
    }
    EXPECT_EQ(mismatches, Mismatches{});
}

/// The problems of a digest on its own: its samples by the rule, its surfaces' vertices adding up
/// to its vertices, its bounds in order, each sample's surface among its surfaces.
void checkDigest(const MeshDigestPin& digest, std::string_view what, Mismatches& out)
{
    std::vector<std::size_t> sampled;
    for (const MeshSamplePin& sample : digest.samples)
    {
        sampled.push_back(sample.index);
        if (!digest.surfaces.contains(sample.vertex.surface))
        {
            out.push_back(std::format("{}: sample {} of a surface it has not", what, sample.index));
        }
    }
    if (sampled != meshSampleIndices(digest.vertices))
    {
        out.push_back(std::format("{}: not the samples of the rule", what));
    }
    std::size_t vertices = 0;
    for (const auto& [id, surface] : digest.surfaces)
    {
        vertices += surface.vertices;
    }
    if (vertices != digest.vertices)
    {
        out.push_back(std::format("{}: its surfaces have {} of its {} vertices", what, vertices,
                                  digest.vertices));
    }
    for (std::size_t i = 0; i < 3; ++i)
    {
        if (digest.vertices != 0 && digest.bounds.at(i) > digest.bounds.at(i + 3))
        {
            out.push_back(std::format("{}: bounds out of order", what));
        }
    }
}

/// What a snapshot draws: its components' parts times their instances and its motors' instances.
[[nodiscard]] MeshTotalsPin drawnTotals(const MeshSnapshotPin& snapshot)
{
    MeshTotalsPin totals;
    for (const MeshComponentPin& component : snapshot.components)
    {
        for (const MeshPartPin& part : component.parts)
        {
            totals.objects += component.instances.size();
            totals.drawnVertices += part.digest.vertices * component.instances.size();
            totals.drawnTriangles += part.digest.triangles * component.instances.size();
        }
        // No motor: no instances, nothing drawn.
        const MeshMotorPin motor     = component.motor.value_or(MeshMotorPin{});
        const std::size_t  instances = motor.instances.size();
        totals.objects += instances;
        totals.drawnVertices += motor.mesh.vertices * instances;
        totals.drawnTriangles += motor.mesh.triangles * instances;
    }
    return totals;
}

/// The problems of a fin set's faces on their own: the front triangles that are not degenerate
/// number the welded points less two (any triangulation of the welded outline), or none for an
/// outline without area (bug 105's); none clockwise.
void checkFace(const FinFacePin& face, std::string_view what, Mismatches& out)
{
    const std::size_t solid      = face.triangles - face.degenerate;
    const bool        triangular = face.welded >= 3 && solid == face.welded - 2;
    if (face.points < 3 || face.welded > face.points || face.clockwise != 0 ||
        face.degenerate > face.triangles || (!triangular && (solid != 0 || face.area != 0)))
    {
        out.push_back(std::format("{}: its faces ({} triangles, {} degenerate, {} welded points)",
                                  what, face.triangles, face.degenerate, face.welded));
    }
}

/// The problems of a component on its own: its parts' roles and shared vertices, its triangles
/// adding up (the surfaces'), its faces' invariants, its instances.
void checkComponent(const MeshComponentPin& component, std::string_view what, Mismatches& out)
{
    std::size_t surfaceTriangles = 0;
    std::size_t partTriangles    = 0;
    for (std::size_t i = 0; i < component.parts.size(); ++i)
    {
        const MeshPartPin& part = component.parts[i];
        checkDigest(part.digest, std::format("{} {}", what, part.role), out);
        if (part.role != (i == 0 ? "PRIMARY" : "SECONDARY") ||
            part.digest.vertices != component.parts.front().digest.vertices)
        {
            out.push_back(std::format("{}: the part {} {}", what, i, part.role));
        }
        partTriangles += part.digest.triangles;
        for (const auto& [id, surface] : part.digest.surfaces)
        {
            surfaceTriangles += surface.triangles;
            if (surface.fragile > surface.triangles)
            {
                out.push_back(std::format("{}: more fragile triangles than triangles", what));
            }
        }
    }
    if (surfaceTriangles != partTriangles)
    {
        out.push_back(std::format("{}: {} triangles in its surfaces, {} in its parts", what,
                                  surfaceTriangles, partTriangles));
    }
    if (component.face.has_value())
    {
        checkFace(*component.face, what, out);
    }
    if (component.parts.empty() == !component.instances.empty())
    {
        out.push_back(std::format("{}: {} instances of {} parts", what, component.instances.size(),
                                  component.parts.size()));
    }
    if (component.motor.has_value())
    {
        checkDigest(component.motor->mesh, std::format("{} motor", what), out);
    }
}

[[nodiscard]] Mismatches snapshotMismatches(const MeshSnapshotPin& snapshot, std::string_view what)
{
    Mismatches  mismatches;
    std::size_t previous = 0;
    for (const MeshComponentPin& component : snapshot.components)
    {
        const std::string name = std::format("{} component {}", what, component.tree);
        if (component.tree <= previous && &component != &snapshot.components.front())
        {
            mismatches.push_back(name + ": out of tree order");
        }
        previous = component.tree;
        checkComponent(component, name, mismatches);
    }
    const MeshTotalsPin totals = drawnTotals(snapshot);
    if (totals.objects != snapshot.totals.objects ||
        totals.drawnVertices != snapshot.totals.drawnVertices ||
        totals.drawnTriangles != snapshot.totals.drawnTriangles)
    {
        mismatches.push_back(std::format("{}: totals {} {} {}, the components {} {} {}", what,
                                         snapshot.totals.objects, snapshot.totals.drawnVertices,
                                         snapshot.totals.drawnTriangles, totals.objects,
                                         totals.drawnVertices, totals.drawnTriangles));
    }
    return mismatches;
}

TEST(Figure3DMeshPinsGolden, EverySnapshotAddsUp)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches  mismatches;
    std::size_t snapshots = 0;
    for (const auto& [name, design] : pins->documents)
    {
        for (const auto& [quality, snapshot] : design.qualities)
        {
            const Mismatches found = snapshotMismatches(
                snapshot, std::format("{} {}", name, meshPinQualityName(quality)));
            mismatches.insert(mismatches.end(), found.begin(), found.end());
            ++snapshots;
        }
    }
    EXPECT_EQ(mismatches, Mismatches{});
    EXPECT_EQ(snapshots, 50U + (2U * 16U));
}

/// A case's recorded component @p component as values, from the case's dumps (its parts', then
/// its motor's) and its own record (its instances, its outline's points).
[[nodiscard]] MeshComponentValues valuesOfDumped(const MeshCasePin&      pin,
                                                 const MeshComponentPin& component)
{
    MeshComponentValues values;
    for (const MeshDumpPin& dump : pin.dumps)
    {
        if (dump.tree != component.tree)
        {
            continue;
        }
        if (dump.role == "MOTOR")
        {
            values.motor = MeshMotorValues{.mesh = meshValuesOf(dump), .instances = {}};
        }
        else
        {
            values.parts.push_back(MeshPartValues{.role = dump.role, .mesh = meshValuesOf(dump)});
        }
    }
    const auto asFloats = [](const MeshInstancePin& instance) {
        MeshInstanceValues floats;
        std::ranges::transform(instance.model, floats.model.begin(),
                               [](double v) { return static_cast<float>(v); });
        std::ranges::transform(instance.worldAabb, floats.worldAabb.begin(),
                               [](double v) { return static_cast<float>(v); });
        return floats;
    };
    std::ranges::transform(component.instances, std::back_inserter(values.instances), asFloats);
    if (values.motor.has_value() && component.motor.has_value())
    {
        const MeshMotorPin& pinned = component.motor.value();
        MeshMotorValues&    motor  = values.motor.value();
        std::ranges::transform(pinned.instances, std::back_inserter(motor.instances), asFloats);
    }
    values.finOutlinePoints = component.face.has_value() ? component.face->points : 0;
    return values;
}

/// The mismatches of a case's dumped components with their records, by the checks' own
/// computation: what QtRocket's generators must reproduce.
[[nodiscard]] Mismatches caseMismatches(const MeshCasePin& pin)
{
    Mismatches mismatches;
    if (pin.kind == "primitive")
    {
        const MeshValues mesh = meshValuesOf(pin.dumps.at(0));
        mismatches            = meshDigestDifferences(pin.mesh.value_or(MeshDigestPin{}),
                                                      computeMeshDigest(mesh, 0), pin.name);
        const Mismatches dump = meshDumpDifferences(pin.dumps.at(0), mesh, 0, pin.name);
        mismatches.insert(mismatches.end(), dump.begin(), dump.end());
        return mismatches;
    }
    for (const MeshComponentPin& component : pin.recorded)
    {
        const MeshComponentValues values = valuesOfDumped(pin, component);
        if (values.parts.empty())
        {
            continue;  // recorded alone (+)
        }
        const Mismatches found = meshComponentDifferences(component, values);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
    }
    return mismatches;
}

TEST(Figure3DMeshPinsGolden, EveryDumpGivesItsRecord)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches  mismatches;
    std::size_t dumped = 0;
    for (const MeshCasePin& pin : pins->cases)
    {
        const Mismatches found = caseMismatches(pin);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
        dumped += pin.dumps.size();
    }
    EXPECT_EQ(mismatches, Mismatches{});
    EXPECT_EQ(dumped, 29U);
}

/// The surfaces of @p pinned whose fragile triangles @p computed does not have alike.
void compareFragile(const MeshDigestPin& pinned, const MeshDigestPin& computed,
                    std::string_view what, Mismatches& out)
{
    for (const auto& [id, surface] : pinned.surfaces)
    {
        const auto found = computed.surfaces.find(id);
        if (found == computed.surfaces.end() || found->second.fragile != surface.fragile)
        {
            out.push_back(std::format("{} {}: other fragile triangles", what, id));
        }
    }
}

/// The surfaces whose fragile triangles the checks' own computation from @p pin's dumps does not
/// give as the probe's digests have them.
[[nodiscard]] Mismatches fragileMismatches(const MeshCasePin& pin)
{
    Mismatches mismatches;
    if (pin.kind == "primitive")
    {
        compareFragile(pin.mesh.value_or(MeshDigestPin{}),
                       computeMeshDigest(meshValuesOf(pin.dumps.at(0)), 0), pin.name, mismatches);
        return mismatches;
    }
    for (const MeshComponentPin& component : pin.recorded)
    {
        const MeshComponentValues values = valuesOfDumped(pin, component);
        for (std::size_t i = 0; i < std::min(values.parts.size(), component.parts.size()); ++i)
        {
            compareFragile(component.parts[i].digest,
                           computeMeshDigest(values.parts[i].mesh, 2 * values.finOutlinePoints),
                           std::format("{} component {}", pin.name, component.tree), mismatches);
        }
    }
    return mismatches;
}

/// The fragile triangles of @p pin's recorded components.
[[nodiscard]] std::size_t fragileOf(const MeshCasePin& pin)
{
    std::size_t fragile = 0;
    for (const MeshComponentPin& component : pin.recorded)
    {
        for (const MeshPartPin& part : component.parts)
        {
            for (const auto& [id, surface] : part.digest.surfaces)
            {
                fragile += surface.fragile;
            }
        }
    }
    return fragile;
}

TEST(Figure3DMeshPinsGolden, EveryDumpHasItsRecordsFragileTriangles)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    Mismatches  mismatches;
    std::size_t fragile = 0;
    for (const MeshCasePin& pin : pins->cases)
    {
        const Mismatches found = fragileMismatches(pin);
        mismatches.insert(mismatches.end(), found.begin(), found.end());
        fragile += fragileOf(pin);
    }
    EXPECT_EQ(mismatches, Mismatches{});
    EXPECT_GT(fragile, 0U) << "the cases show fragile triangles";
}

TEST(Figure3DMeshPinsGolden, TheChecksSeeAChangedDump)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MeshCasePin* const fins = pins->findCase("trapezoid-fins");
    ASSERT_NE(fins, nullptr);
    ASSERT_EQ(fins->recorded.size(), 1U);
    const MeshComponentPin&   component = fins->recorded.front();
    const MeshComponentValues values    = valuesOfDumped(*fins, component);
    ASSERT_EQ(values.parts.size(), 1U);
    EXPECT_EQ(meshComponentDifferences(component, values), Mismatches{});
    // A root patch's normal as OpenRocket has it (bug 111): the EDGE sums and a sample change.
    MeshComponentValues javaNormal = values;
    MeshVertexValues&   last       = javaNormal.parts.front().mesh.vertices.back();
    last.normal                    = {-last.normal[0], -last.normal[1], -last.normal[2]};
    EXPECT_FALSE(meshComponentDifferences(component, javaNormal).empty());
    // Two indices of an edge band swapped: the index hash changes.
    MeshComponentValues         swapped = values;
    std::vector<std::uint32_t>& indices = swapped.parts.front().mesh.indices;
    std::swap(indices[indices.size() - 1], indices[indices.size() - 2]);
    EXPECT_FALSE(meshComponentDifferences(component, swapped).empty());
    // A fin turned by 1e-4 rad more than pinned (bug 108's rule half applied).
    MeshComponentValues turned = values;
    turned.instances.front().model[2] += 2e-3F;
    EXPECT_FALSE(meshComponentDifferences(component, turned).empty());
}

/// The identity of a fix, "104" or "O-M6-13".
[[nodiscard]] std::string identityOf(int bug, const std::string& decision)
{
    return bug != 0 ? std::to_string(bug) : decision;
}

TEST(Figure3DMeshPinsGolden, RecordsEveryFixWithItsRule)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    std::vector<std::string> fixes;
    Mismatches               mismatches;
    for (const MeshToolFixPin& fix : pins->toolFixes)
    {
        const std::string identity = identityOf(fix.bug, fix.decision);
        fixes.push_back(identity);
        if (fix.rule.empty() || fix.java.empty() || fix.qtrocket.empty() || fix.source.empty() ||
            fix.files.empty())
        {
            mismatches.push_back(identity + ": not described");
        }
    }
    const std::vector<std::string> expected{"104", "105", "106", "107", "108", "109",
                                            "110", "111", "112", "113", "114", "O-M6-13"};
    EXPECT_EQ(fixes, expected);
    EXPECT_EQ(mismatches, Mismatches{});
    // Every fix of a bug shows on a case of its own.
    std::set<std::string> onCases;
    for (const MeshToolFixEntriesPin& fix : pins->caseToolFixes)
    {
        onCases.insert(identityOf(fix.bug, fix.decision));
    }
    for (int bug = 104; bug <= 114; ++bug)
    {
        EXPECT_TRUE(onCases.contains(std::to_string(bug))) << "bug " << bug;
    }
}

TEST(Figure3DMeshPinsGolden, AFinOfHeightZeroHasNoFace)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MeshCasePin* const fins = pins->findCase("trapezoid-fins-height-zero");
    ASSERT_NE(fins, nullptr);
    const std::string javaError = fins->javaError.value_or("");
    EXPECT_NE(javaError.find("Unable to find a convex corner"), std::string::npos)
        << "OpenRocket's view fails (bug 105): " << javaError;
    ASSERT_EQ(fins->recorded.size(), 1U);
    ASSERT_TRUE(fins->recorded.front().face.has_value());
    EXPECT_EQ(
        fins->recorded.front().face.value_or(FinFacePin{.points = 1, .triangles = 1}).triangles,
        0U);
    EXPECT_FALSE(fins->recorded.front().parts.empty()) << "the rest of the fin set is drawn";
}

/// The face of the fin set @p tree of @p snapshot: 9 points, 6 welded, JTS's 6 front triangles of
/// which 2 are degenerate.
void expectRepeatedPointFace(const MeshSnapshotPin& snapshot, std::size_t tree)
{
    const MeshComponentPin* const fins = snapshot.find(tree);
    ASSERT_NE(fins, nullptr) << tree;
    const FinFacePin face = fins->face.value_or(FinFacePin{});
    EXPECT_EQ(face.points, 9U) << tree;
    EXPECT_EQ(face.welded, 6U) << tree;
    EXPECT_EQ(face.triangles, 6U) << tree;
    EXPECT_EQ(face.degenerate, 2U) << tree;
}

TEST(Figure3DMeshPinsGolden, TheFacesOfARepeatedPointAreComparedByTheirSolidTriangles)
{
    // Both trapezoidal fin sets of "Two stage high power rocket" repeat two of their outline's
    // points: JTS makes six front triangles, two of them degenerate; any triangulation of the
    // welded hexagon makes four.
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MeshDesignPin* const design = pins->design("example_two_stage_high_power_rocket");
    ASSERT_NE(design, nullptr);
    const MeshSnapshotPin* const high = design->at(MeshPinQuality::HIGH);
    ASSERT_NE(high, nullptr);
    expectRepeatedPointFace(*high, 22);
    expectRepeatedPointFace(*high, 49);
}

TEST(Figure3DMeshPinsGolden, LeavesOutHiddenComponentsAndInactiveStages)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MeshCasePin* const hidden = pins->findCase("hidden-components");
    ASSERT_NE(hidden, nullptr);
    ASSERT_EQ(hidden->components.size(), 3U);
    ASSERT_EQ(hidden->recorded.size(), 1U) << "the hidden mount, its motor and fins are not drawn";
    EXPECT_EQ(hidden->recorded.front().className, "BodyTube");
    EXPECT_EQ(hidden->totals.value_or(MeshTotalsPin{}).objects, 1U);
    const MeshCasePin* const inactive = pins->findCase("inactive-stage");
    ASSERT_NE(inactive, nullptr);
    EXPECT_EQ(inactive->stagesActive, (std::vector<bool>{true, false}));
    ASSERT_EQ(inactive->components.size(), 4U);
    EXPECT_EQ(inactive->components.at(2).stage, 1U);
    EXPECT_EQ(inactive->components.at(3).depth, 2U);
    ASSERT_EQ(inactive->recorded.size(), 2U) << "the inactive stage's body tube and fins are not";
    EXPECT_EQ(inactive->totals.value_or(MeshTotalsPin{}).objects, 2U);
}

/// The digest of the first part of the first recorded component of the case @p name (empty for
/// none).
[[nodiscard]] MeshDigestPin firstPartOfCase(const Figure3DMeshPins& pins, std::string_view name)
{
    const MeshCasePin* const pin = pins.findCase(name);
    return pin == nullptr || pin->recorded.empty() || pin->recorded.front().parts.empty()
               ? MeshDigestPin{}
               : pin->recorded.front().parts.front().digest;
}

TEST(Figure3DMeshPinsGolden, TheStraightConesHaveTheConicalProfile)
{
    // TransitionGenerator.isConical(): POWER 1 and PARABOLIC 0 are straight cones of two rings, as
    // CONICAL; HAACK is a curved profile of 31 rings.
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    const MeshDigestPin power     = firstPartOfCase(*pins, "transition-power-one");
    const MeshDigestPin parabolic = firstPartOfCase(*pins, "transition-parabolic-zero");
    const MeshDigestPin haack     = firstPartOfCase(*pins, "transition-haack");
    EXPECT_EQ(power.vertices, 292U);
    EXPECT_EQ(power.triangles, 192U);
    EXPECT_EQ(parabolic.vertices, power.vertices);
    EXPECT_EQ(parabolic.triangles, power.triangles);
    EXPECT_GT(haack.triangles, 10 * power.triangles);
}

TEST(Figure3DMeshPinsGolden, KeepsTheClassificationsMargins)
{
    const Figure3DMeshPins* const pins = family();
    ASSERT_NE(pins, nullptr);
    EXPECT_LT(pins->margins.at("largestDegenerateTwiceArea"), kMeshDegenerateTwiceArea / 10);
    EXPECT_GT(pins->margins.at("smallestTwiceArea"), kMeshDegenerateTwiceArea * 10);
    EXPECT_GT(pins->margins.at("smallestCosine"), 1e-4);
}

}  // namespace
}  // namespace QtRocket::Test
