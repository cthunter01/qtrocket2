// The tube family's generators (TubeGenerator, TransitionGenerator, CoaxialGenerator,
// SphereGenerator, AxesGenerator; Milestone 6, run 2, part G1) against the gui-pins family
// figure3d-meshes (tests/data/goldens/gui/figure3d-meshes/; README.md, "figure3d-meshes"), within
// the tolerances of decision O-M6-12 (Figure3DMeshPinChecks.h):
// - the cases of cases.txt whose recorded component is a transition, a nose cone or a coaxial
//   component, replayed with QtRocket's setters: their meshes dumped vertex by vertex, and the
//   digests of the others;
// - the primitives "sphere" and "axis-arrow" (the arrow with QtRocket's fixes of OpenRocket's bugs
//   109 and 110, which the pin, OpenRocket's own arrow, does not have: figure3d-meshes records the
//   primitives with OpenRocket's generators alone);
// - Java's values of the fixes of OpenRocket's bugs 109, 110 and 112, each taken back alone,
//   refused;
// - every component of the 66 designs that the tube family's generators make, at every pinned
//   quality, whose mesh is one part (the inside and outside partition is the mesh builder's, part
//   G4): its digest. One test over all of them (one process; the builder's golden,
//   Figure3DMeshGolden, is the one parametrized by design).

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure3d/AxesGenerator.h"
#include "QtRocket/figure3d/CoaxialGenerator.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/TransitionGenerator.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

/// The mesh the tube family's generators make of @p component at @p quality, as
/// RocketMeshBuilder.createComponentMesh() dispatches (a Transition, a nose cone too, then a
/// Coaxial), or nullopt for a component of another generator.
[[nodiscard]] std::optional<Mesh> tubeFamilyMesh(const RocketComponent& component,
                                                 RenderQuality          quality)
{
    if (const auto* const transition = dynamic_cast<const Transition*>(&component))
    {
        return TransitionGenerator::create(*transition, quality);
    }
    if (dynamic_cast<const Coaxial*>(&component) != nullptr)
    {
        return CoaxialGenerator::create(component, quality);
    }
    return std::nullopt;
}

/// Whether @p pin is one PRIMARY part: the whole mesh, which the generator gives.
[[nodiscard]] bool isWholeMesh(const MeshComponentPin& pin)
{
    return pin.parts.size() == 1 && pin.parts.front().role == "PRIMARY";
}

/// The differences between @p pin's one part and @p mesh's digest.
[[nodiscard]] Differences digestDifferences(const MeshComponentPin& pin, const Mesh& mesh,
                                            std::string_view what)
{
    return meshDigestDifferences(pin.parts.front().digest, computeMeshDigest(meshValuesOf(mesh), 0),
                                 what);
}

/// How many records and dumps of a case's tube family components were compared.
struct CaseComparisons
{
    std::size_t records{0};
    std::size_t dumps{0};
};

/// The differences between the case @p pin replayed and its records and dumps of the tube
/// family's components that are one part; @p compared counts them.
[[nodiscard]] Differences caseDifferences(const MeshCasePin& pin, CaseComparisons& compared)
{
    const Result<Figure3DPinCase> replayed = replayFigure3DPinCase(pin);
    if (!replayed.has_value() || !pin.quality.has_value())
    {
        return {std::format("{}: not replayed", pin.name)};
    }
    const std::vector<const RocketComponent*> tree    = replayed->treeComponents();
    const RenderQuality                       quality = renderQualityOf(*pin.quality);
    Differences                               out;
    for (const MeshComponentPin& record : pin.recorded)
    {
        const std::optional<Mesh> mesh = tubeFamilyMesh(*tree.at(record.tree), quality);
        if (!mesh.has_value() || !isWholeMesh(record))
        {
            continue;
        }
        const std::string what = std::format("{} {} {}", pin.name, record.tree, record.className);
        for (std::string& difference : digestDifferences(record, *mesh, what))
        {
            out.push_back(std::move(difference));
        }
        ++compared.records;
        for (const MeshDumpPin& dump : pin.dumps)
        {
            if (dump.tree == record.tree && dump.role == "PRIMARY")
            {
                for (std::string& difference :
                     meshDumpDifferences(dump, meshValuesOf(*mesh), 0, what + " dump"))
                {
                    out.push_back(std::move(difference));
                }
                ++compared.dumps;
            }
        }
    }
    return out;
}

/// The differences of every case of @p pins (caseDifferences()).
[[nodiscard]] Differences casesDifferences(const std::vector<MeshCasePin>& cases,
                                           CaseComparisons&                compared)
{
    Differences out;
    for (const MeshCasePin& pin : cases)
    {
        if (pin.kind != "case")
        {
            continue;
        }
        for (std::string& difference : caseDifferences(pin, compared))
        {
            out.push_back(std::move(difference));
        }
    }
    return out;
}

/// The cases whose values the fix @p fix of cases.json changes (its pointers' /cases/<i>).
[[nodiscard]] std::set<std::size_t> casesOfFix(const std::vector<MeshToolFixEntriesPin>& fixes,
                                               std::string_view                          fix)
{
    std::set<std::size_t> cases;
    for (const MeshToolFixEntriesPin& entries : fixes)
    {
        if (std::to_string(entries.bug) != fix)
        {
            continue;
        }
        for (const std::string& entry : entries.entries)
        {
            constexpr std::string_view kPrefix = "/cases/";
            const std::size_t          end     = entry.find('/', kPrefix.size());
            cases.insert(std::stoull(entry.substr(kPrefix.size(), end - kPrefix.size())));
        }
    }
    return cases;
}

/// OpenRocket's arrow of the pin (the primitive "axis-arrow", made with OpenRocket's own
/// AxesGenerator from two filled TubeGenerator meshes: the pin has no fix) with QtRocket's fixes of
/// OpenRocket's bugs 109 and 110 by their rules (figure3d-meshes' fixes.py):
/// - 109: every wall normal (the surface OUTSIDE) is Java's with its x negated (the head's cone
///   has a slope; the shaft's 0, whose x stays a zero);
/// - 110: the shaft's aft cap (its vertices of the surface FORE at x = +shaftLength / 2; the
///   head's fore cap there is the head's own, after the shaft's vertices) gets the surface AFT and
///   the normal (+1, 0, 0), and its triangles (centre, i + 1, i) become (centre, i, i + 1).
[[nodiscard]] MeshDumpPin arrowWithFixesOf109And110(MeshDumpPin dump, std::size_t shaftVertices,
                                                    double shaftLength)
{
    std::set<std::uint32_t> aftCap;
    for (std::size_t i = 0; i < dump.vertices.size(); ++i)
    {
        MeshVertexPin& vertex = dump.vertices.at(i);
        if (vertex.surface == surfaceIdValue(SurfaceId::OUTSIDE))
        {
            vertex.normal[0] = -vertex.normal[0];
        }
        else if (i < shaftVertices && vertex.surface == surfaceIdValue(SurfaceId::FORE) &&
                 static_cast<float>(vertex.position[0]) == static_cast<float>(shaftLength / 2.0))
        {
            vertex.surface = surfaceIdValue(SurfaceId::AFT);
            vertex.normal  = {1.0, 0.0, 0.0};
            aftCap.insert(static_cast<std::uint32_t>(i));
        }
    }
    for (std::size_t t = 0; t + 2 < dump.indices.size(); t += 3)
    {
        if (aftCap.contains(dump.indices[t]) && aftCap.contains(dump.indices[t + 1]) &&
            aftCap.contains(dump.indices[t + 2]))
        {
            std::swap(dump.indices[t + 1], dump.indices[t + 2]);
        }
    }
    return dump;
}

/// What the sweep over the designs compared and skipped.
struct SweepCounts
{
    std::size_t compared{0};
    std::size_t partitioned{0};
};

/// The differences between the tube family's meshes of the pinned components of every design of
/// figure3d-meshes and their pinned digests.
[[nodiscard]] Differences designsDifferences(const Figure3DMeshPins& pins, SweepCounts& counts)
{
    Differences out;
    static_cast<void>(
        visitFigure3DPinComponents(pins, [&out, &counts](const Figure3DPinComponentVisit& visit) {
            const std::optional<Mesh> mesh =
                tubeFamilyMesh(*visit.component, visit.renderQuality());
            if (!mesh.has_value())
            {
                return;
            }
            if (!isWholeMesh(*visit.pin))
            {
                // The inside/outside partition is the mesh builder's (part G4).
                ++counts.partitioned;
                return;
            }
            const std::string what = std::format("{} {} {} {} {}", visit.design->listed->design,
                                                 meshPinQualityName(visit.quality), visit.pin->tree,
                                                 visit.pin->className, visit.pin->name);
            for (std::string& difference : digestDifferences(*visit.pin, *mesh, what))
            {
                out.push_back(std::move(difference));
            }
            ++counts.compared;
        }));
    return out;
}

TEST(TubeGeneratorsGolden, MakeTheMeshesOfTheCases)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    CaseComparisons compared;
    EXPECT_EQ(casesDifferences(pins->cases, compared), Differences{});
    // body-tube-hollow, body-tube-filled, the eight transitions and nose cones of the profiles'
    // cases, the two inner tubes (the mounts), the tube fins, the launch lug, the body tube of
    // hidden-components (its other components are hidden) and the nose cone and body tube of
    // inactive-stage (its other stage is inactive); the partitioned body tubes are the builder's.
    EXPECT_EQ(compared.records, 17U);
    // The PRIMARY dumps of body-tube-hollow, body-tube-filled, transition-conical-shoulders,
    // transition-ogive-zero-filled-shoulder, transition-boattail-filled, nose-cone-ogive-shoulder,
    // transition-ogive-fore-shoulder-hollow and inner-tube-motor.
    EXPECT_EQ(compared.dumps, 8U);
}

TEST(TubeGeneratorsGolden, MakeTheSphereAndTheAxisArrowOfThePrimitives)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;

    const MeshCasePin* const sphere = pins->findCase("sphere");
    ASSERT_NE(sphere, nullptr);
    ASSERT_EQ(sphere->dumps.size(), 1U);
    ASSERT_EQ(sphere->arguments.size(), 3U);
    const Mesh sphereMesh = SphereGenerator::create(static_cast<float>(sphere->arguments[0]),
                                                    static_cast<int>(sphere->arguments[1]),
                                                    static_cast<int>(sphere->arguments[2]));
    EXPECT_EQ(meshDumpDifferences(sphere->dumps.front(), meshValuesOf(sphereMesh), 0, "sphere"),
              Differences{});
    ASSERT_TRUE(sphere->mesh.has_value());
    EXPECT_EQ(meshDigestDifferences(sphere->mesh.value_or(MeshDigestPin{}),
                                    computeMeshDigest(meshValuesOf(sphereMesh), 0), "sphere"),
              Differences{});

    const MeshCasePin* const arrow = pins->findCase("axis-arrow");
    ASSERT_NE(arrow, nullptr);
    ASSERT_EQ(arrow->dumps.size(), 1U);
    ASSERT_EQ(arrow->arguments.size(), 4U);
    const Mesh arrowMesh = AxesGenerator::createArrowMesh(
        static_cast<float>(arrow->arguments[0]), static_cast<float>(arrow->arguments[1]),
        static_cast<float>(arrow->arguments[2]), static_cast<float>(arrow->arguments[3]));
    // The shaft: a filled cylinder of 24 segments, 4 n + 6 vertices.
    constexpr std::size_t kShaftVertices = (4 * 24) + 6;
    EXPECT_EQ(meshDumpDifferences(arrowWithFixesOf109And110(arrow->dumps.front(), kShaftVertices,
                                                            arrow->arguments[0]),
                                  meshValuesOf(arrowMesh), 0, "axis-arrow"),
              Differences{});
    // OpenRocket's own arrow differs by the fixes.
    EXPECT_FALSE(
        meshDumpDifferences(arrow->dumps.front(), meshValuesOf(arrowMesh), 0, "axis-arrow java")
            .empty());
}

TEST(TubeGeneratorsGolden, RefuseJavasValuesOfTheFixesOfBugs109And110And112)
{
    const Result<nlohmann::json> raw = loadGoldenJson(figure3DMeshPinsDirectory() / "cases.json");
    ASSERT_TRUE(raw.has_value()) << raw.error().message;
    const auto fixes = parseFigure3DMeshCases(*raw);
    ASSERT_TRUE(fixes.has_value()) << fixes.error().message;
    for (const std::string_view fix : {"109", "110", "112"})
    {
        SCOPED_TRACE(std::format("OpenRocket bug {}", fix));
        const Result<nlohmann::json> java = withJavaValuesOf(*raw, fix);
        ASSERT_TRUE(java.has_value()) << java.error().message;
        const auto javaCases = parseFigure3DMeshCases(*java);
        ASSERT_TRUE(javaCases.has_value()) << javaCases.error().message;
        const std::set<std::size_t> cases = casesOfFix(fixes->second, fix);
        ASSERT_FALSE(cases.empty());
        for (const std::size_t index : cases)
        {
            CaseComparisons compared;
            EXPECT_FALSE(caseDifferences(javaCases->first.at(index), compared).empty())
                << javaCases->first.at(index).name;
        }
    }
}

TEST(TubeGeneratorsGolden, MakeTheMeshOfEveryPinnedTubeFamilyComponentOfTheDesigns)
{
    const Result<Figure3DMeshPins>& pins = figure3DMeshPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    SweepCounts       counts;
    const Differences differences = designsDifferences(*pins, counts);
    EXPECT_EQ(differences, Differences{});
    // Every body tube, inner tube, coupler, engine block, centering ring, bulkhead, launch lug,
    // tube fin set, transition and nose cone of the 66 designs at their qualities, but those
    // drawn in two parts.
    EXPECT_GT(counts.compared, 500U);
    RecordProperty("compared", std::to_string(counts.compared));
    RecordProperty("partitioned", std::to_string(counts.partitioned));
}

}  // namespace
}  // namespace QtRocket::Test
