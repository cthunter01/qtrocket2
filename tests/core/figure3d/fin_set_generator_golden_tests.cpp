// The fins' generator (FinSetGenerator and its ear clipper FinFaceTriangulator; Milestone 6, run
// 2, part G3) against the gui-pins family figure3d-meshes (tests/data/goldens/gui/
// figure3d-meshes/; README.md, "figure3d-meshes"), within the tolerances of decision O-M6-12
// (Figure3DMeshPinChecks.h): a fin set's faces by their invariants and area
// (finFaceDifferences(): QtRocket's ear clipper triangulates them otherwise than OpenRocket's JTS,
// decision O-M6-13), everything else by the digest of its one part (meshDigestDifferences(), the
// face triangles left out) or vertex by vertex (meshDumpDifferences()):
// - the fin cases of cases.txt (trapezoid-fins*, fins-on-ogive-transition, elliptical-fins,
//   freeform-fins-tab-fillet), replayed with QtRocket's setters, with their dumps;
// - the case of a fin of height 0, where OpenRocket fails (bug 105);
// - Java's values of the fix of OpenRocket's bug 111 and of decision O-M6-13 (the root segments
//   in ascending order), each taken back alone, refused;
// - every fin set of the 66 designs at every pinned quality. One test over all of them (one
//   process; the builder's golden, Figure3DMeshGolden, is the one parametrized by design).
// A fin set drawn in two parts (an inside appearance of its own) has its faces compared here and
// its parts by the builder's golden (the partition is part G4's).

#include <algorithm>
#include <cstddef>
#include <expected>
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

#include "QtRocket/figure3d/FinSetGenerator.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/RocketComponent.h"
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

/// What the comparisons compared.
struct FinCounts
{
    /// Fin sets compared.
    std::size_t records{0};
    /// Their digests (fin sets drawn as one part).
    std::size_t digests{0};
    /// Their faces.
    std::size_t faces{0};
    /// Their dumps.
    std::size_t dumps{0};
};

void append(Differences& out, Differences differences)
{
    for (std::string& difference : differences)
    {
        out.push_back(std::move(difference));
    }
}

/// Whether @p pin is one PRIMARY part: the whole mesh, which the generator gives.
[[nodiscard]] bool isWholeMesh(const MeshComponentPin& pin)
{
    return pin.parts.size() == 1 && pin.parts.front().role == "PRIMARY";
}

/// The outline's points of @p finSet's faces: generateContinuousFinAndTabShape()'s, the front
/// face's vertices (0 below three, which make no face).
[[nodiscard]] std::size_t outlinePointsOf(const FinSet& finSet)
{
    const std::size_t points = finSet.generateContinuousFinAndTabShape().size();
    return points >= 3 ? points : 0;
}

/// The differences between the pinned fin set @p pin and @p values, QtRocket's mesh of it: the
/// digest of its one part (a fin set of two parts is the builder's) and its faces.
[[nodiscard]] Differences finSetDifferences(const MeshComponentPin& pin, const MeshValues& values,
                                            std::size_t points, std::string_view what,
                                            FinCounts& counts)
{
    Differences out;
    ++counts.records;
    if (isWholeMesh(pin))
    {
        append(out, meshDigestDifferences(pin.parts.front().digest,
                                          computeMeshDigest(values, 2 * points), what));
        ++counts.digests;
    }
    if (!pin.face.has_value() || pin.face->points != points)
    {
        out.push_back(std::format("{}: an outline of {} points, not {}", what, points,
                                  pin.face.has_value() ? pin.face->points : 0));
        return out;
    }
    const std::vector<const MeshValues*> parts{&values};
    append(out, finFaceDifferences(*pin.face, values.vertices, parts, what));
    ++counts.faces;
    return out;
}

/// The differences between the case @p pin replayed and its records and dumps of fin sets.
[[nodiscard]] Differences finCaseDifferences(const MeshCasePin& pin, FinCounts& counts)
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
        const auto* const finSet = dynamic_cast<const FinSet*>(tree.at(record.tree));
        if (finSet == nullptr)
        {
            continue;
        }
        const MeshValues  values = meshValuesOf(FinSetGenerator::create(*finSet, quality));
        const std::size_t points = outlinePointsOf(*finSet);
        const std::string what   = std::format("{} {} {}", pin.name, record.tree, record.className);
        append(out, finSetDifferences(record, values, points, what, counts));
        for (const MeshDumpPin& dump : pin.dumps)
        {
            if (dump.tree == record.tree && dump.role == "PRIMARY")
            {
                append(out, meshDumpDifferences(dump, values, 2 * points, what + " dump"));
                ++counts.dumps;
            }
        }
    }
    return out;
}

/// Whether the case @p pin records a fin set drawn as one part.
[[nodiscard]] bool recordsAWholeFinSet(const MeshCasePin& pin)
{
    return std::ranges::any_of(pin.recorded, [](const MeshComponentPin& record) {
        return record.face.has_value() && isWholeMesh(record);
    });
}

/// The indices of the documents' members whose values the fix @p fix changes: the n of the
/// pointers' "/<collection>/<n>/" (cases.json's cases, a snapshot's components).
[[nodiscard]] std::set<std::size_t> indicesOfFix(const std::vector<MeshToolFixEntriesPin>& fixes,
                                                 std::string_view fix, std::string_view collection)
{
    std::set<std::size_t> indices;
    for (const MeshToolFixEntriesPin& entries : fixes)
    {
        const std::string name = entries.bug != 0 ? std::to_string(entries.bug) : entries.decision;
        if (name != fix)
        {
            continue;
        }
        for (const std::string& entry : entries.entries)
        {
            const std::string prefix = std::format("/{}/", collection);
            const std::size_t start  = entry.find(prefix);
            if (start == std::string::npos)
            {
                continue;
            }
            const std::size_t first = start + prefix.size();
            indices.insert(std::stoull(entry.substr(first, entry.find('/', first) - first)));
        }
    }
    return indices;
}

/// The differences between every fin set of the designs of @p pins and its pins.
[[nodiscard]] Differences designsDifferences(const Figure3DMeshPins& pins, FinCounts& counts)
{
    Differences out;
    static_cast<void>(visitFigure3DPinComponents(pins, [&out, &counts](
                                                           const Figure3DPinComponentVisit& visit) {
        const auto* const finSet = dynamic_cast<const FinSet*>(visit.component);
        if (finSet == nullptr)
        {
            return;
        }
        const MeshValues values =
            meshValuesOf(FinSetGenerator::create(*finSet, visit.renderQuality()));
        const std::string what = std::format("{} {} {} {} {}", visit.design->listed->design,
                                             meshPinQualityName(visit.quality), visit.pin->tree,
                                             visit.pin->className, visit.pin->name);
        append(out, finSetDifferences(*visit.pin, values, outlinePointsOf(*finSet), what, counts));
    }));
    return out;
}

TEST(FinSetGeneratorGolden, MakeTheMeshesOfTheFinCases)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    FinCounts   counts;
    Differences out;
    for (const MeshCasePin& pin : pins->cases)
    {
        if (pin.kind == "case")
        {
            append(out, finCaseDifferences(pin, counts));
        }
    }
    EXPECT_EQ(out, Differences{});
    // trapezoid-fins, -partition, -canted and -height-zero, fins-on-ogive-transition,
    // elliptical-fins and freeform-fins-tab-fillet (the hidden fin set and the one of the
    // inactive stage are not drawn); trapezoid-fins-partition's two parts are the builder's.
    EXPECT_EQ(counts.records, 7U);
    EXPECT_EQ(counts.faces, 7U);
    EXPECT_EQ(counts.digests, 6U);
    // The PRIMARY dumps of trapezoid-fins, trapezoid-fins-height-zero, fins-on-ogive-transition,
    // elliptical-fins and freeform-fins-tab-fillet.
    EXPECT_EQ(counts.dumps, 5U);
}

// QtRocket's fix of OpenRocket bug 105: the fin set of height 0, whose building fails in
// OpenRocket (and with it the whole 3D view), is made, with no face triangles, as the pin's dump
// gives it.
TEST(FinSetGeneratorGolden, MakeTheMeshOfAFinOfHeightZeroWhereOpenRocketFails)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const MeshCasePin* const pin = pins->findCase("trapezoid-fins-height-zero");
    ASSERT_NE(pin, nullptr);
    EXPECT_NE(pin->javaError.value_or("").find("Unable to find a convex corner"),
              std::string::npos);
    FinCounts counts;
    EXPECT_EQ(finCaseDifferences(*pin, counts), Differences{});
    EXPECT_EQ(counts.faces, 1U);
    EXPECT_EQ(counts.dumps, 1U);
}

TEST(FinSetGeneratorGolden, RefuseJavasValuesOfTheFixOfBug111)
{
    const Result<nlohmann::json> raw = loadGoldenJson(figure3DMeshPinsDirectory() / "cases.json");
    ASSERT_TRUE(raw.has_value()) << raw.error().message;
    const auto fixes = parseFigure3DMeshCases(*raw);
    ASSERT_TRUE(fixes.has_value()) << fixes.error().message;
    const Result<nlohmann::json> java = withJavaValuesOf(*raw, "111");
    ASSERT_TRUE(java.has_value()) << java.error().message;
    const auto javaCases = parseFigure3DMeshCases(*java);
    ASSERT_TRUE(javaCases.has_value()) << javaCases.error().message;

    std::size_t refused = 0;
    for (const std::size_t index : indicesOfFix(fixes->second, "111", "cases"))
    {
        const MeshCasePin& pin = javaCases->first.at(index);
        // The fin set drawn in two parts (trapezoid-fins-partition) has the root's normals in its
        // parts, which the builder's golden compares.
        if (!recordsAWholeFinSet(pin))
        {
            continue;
        }
        FinCounts counts;
        EXPECT_FALSE(finCaseDifferences(pin, counts).empty()) << pin.name;
        ++refused;
    }
    // trapezoid-fins, trapezoid-fins-canted, fins-on-ogive-transition and elliptical-fins.
    EXPECT_EQ(refused, 4U);
}

/// The differences between the fin sets of @p design's snapshots in @p document (its pins, or
/// Java's values of them) and QtRocket's meshes, by component index in the snapshot.
[[nodiscard]] std::vector<Differences> designFinSetDifferences(const Figure3DMeshPins& pins,
                                                               std::string_view        design,
                                                               const MeshDesignPin&    document)
{
    std::vector<Differences> out;
    const bool               visited = visitFigure3DPinDesign(
        pins, design, [&out, &document](const Figure3DPinDesignVisit& visit) {
            for (const auto& [quality, snapshot] : document.qualities)
            {
                for (const MeshComponentPin& pin : snapshot.components)
                {
                    out.emplace_back();
                    const auto* const finSet =
                        dynamic_cast<const FinSet*>(visit.components[pin.tree]);
                    if (finSet == nullptr)
                    {
                        continue;
                    }
                    FinCounts        counts;
                    const MeshValues values =
                        meshValuesOf(FinSetGenerator::create(*finSet, renderQualityOf(quality)));
                    out.back() =
                        finSetDifferences(pin, values, outlinePointsOf(*finSet), pin.name, counts);
                }
            }
        });
    EXPECT_TRUE(visited) << design;
    return out;
}

/// The document of the design @p design with Java's values of the fix @p fix alone
/// (withJavaValuesOf()).
[[nodiscard]] Result<MeshDesignPin> javaDesignDocument(std::string_view design,
                                                       std::string_view fix)
{
    const Result<nlohmann::json> raw =
        loadGoldenJson(figure3DMeshPinsDirectory() / std::format("{}.json", design));
    if (!raw.has_value())
    {
        return std::unexpected(raw.error());
    }
    const Result<nlohmann::json> java = withJavaValuesOf(*raw, fix);
    if (!java.has_value())
    {
        return std::unexpected(java.error());
    }
    return parseFigure3DMeshDesign(*java);
}

/// QtRocket's meshes agree with every pinned component (@p own), and differ from Java's values
/// (@p javas) exactly at the components @p changed.
void expectJavasValuesRefusedWhereChanged(const std::vector<Differences>& own,
                                          const std::vector<Differences>& javas,
                                          const std::set<std::size_t>&    changed)
{
    ASSERT_EQ(own.size(), javas.size());
    for (std::size_t k = 0; k < javas.size(); ++k)
    {
        EXPECT_EQ(own[k], Differences{}) << k;
        EXPECT_EQ(javas[k].empty(), !changed.contains(k)) << k;
    }
}

/// The fin sets of the design @p design agree with its pins, and Java's values of decision
/// O-M6-13 differ from QtRocket's meshes exactly where the decision changes them.
void expectJavasOrderOfTheRootSegmentsRefused(std::string_view design)
{
    SCOPED_TRACE(design);
    const Result<Figure3DMeshPins> pins =
        loadFigure3DMeshDesignPins(figure3DMeshPinsDirectory(), design);
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const MeshDesignPin* const document = pins->design(design);
    ASSERT_NE(document, nullptr);
    const Result<MeshDesignPin> javaDocument = javaDesignDocument(design, "O-M6-13");
    ASSERT_TRUE(javaDocument.has_value()) << javaDocument.error().message;

    const std::set<std::size_t> changed =
        indicesOfFix(document->toolFixes, "O-M6-13", "components");
    ASSERT_FALSE(changed.empty());
    expectJavasValuesRefusedWhereChanged(designFinSetDifferences(*pins, design, *document),
                                         designFinSetDifferences(*pins, design, *javaDocument),
                                         changed);
}

// Decision O-M6-13: the root segments are joined in ascending order, where OpenRocket iterates a
// HashMap whose order differs for the legacy elliptical fins of v1.0 and v1.4's roll-stabilized
// designs (keys 31 to 54 in a table of 32 buckets: 32 to 54, then 31).
TEST(FinSetGeneratorGolden, RefuseJavasOrderOfTheRootSegments)
{
    expectJavasOrderOfTheRootSegmentsRefused("legacy_v1_0_roll_stabilized");
    expectJavasOrderOfTheRootSegmentsRefused("legacy_v1_4_roll_stabilized");
}

TEST(FinSetGeneratorGolden, MakeTheMeshOfEveryPinnedFinSetOfTheDesigns)
{
    const Result<Figure3DMeshPins>& pins = figure3DMeshPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    FinCounts         counts;
    const Differences differences = designsDifferences(*pins, counts);
    EXPECT_EQ(differences, Differences{});
    // Every trapezoidal, elliptical and freeform fin set of the 66 designs at their qualities,
    // each drawn as one part.
    EXPECT_EQ(counts.records, 196U);
    EXPECT_EQ(counts.faces, 196U);
    EXPECT_EQ(counts.digests, 196U);
}

}  // namespace
}  // namespace QtRocket::Test
