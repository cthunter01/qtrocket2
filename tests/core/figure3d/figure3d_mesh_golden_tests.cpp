// The 3D view's scene snapshots (RocketMeshBuilder::buildSnapshot(); Milestone 6, run 2, part G4;
// the exit E1's first golden) against the gui-pins family figure3d-meshes
// (tests/data/goldens/gui/figure3d-meshes/; README.md, "figure3d-meshes"), within the tolerances of
// decision O-M6-12 (Figure3DMeshPinChecks.h; the comparisons are Figure3DSnapshotSupport.h's):
// - Figure3DMeshGolden, one test per design of the index (the 66 designs of OpenDesignsExitGolden,
//   each loaded through G1's per-design load with its own pins alone): at every quality the index
//   lists for it, the snapshot of its selected flight configuration, every pinned component (its
//   parts, instances with their model matrices and world bounds, fin faces and motor) and the
//   totals; and, for a design's own document (not an example's re-save, whose document is its
//   example's), the Java values of each fix the document records, taken back one fix at a time
//   (withJavaValuesOf()), refused where the fix changes them;
// - Figure3DMeshGoldenCases: every case of cases.json replayed with QtRocket's setters and its
//   snapshot compared (its recorded components, its dumps vertex by vertex, its stages and
//   totals), the primitives the tube family's generators make (the sphere, the origin axes' arrow;
//   the carets' and the point of interest's are group M's, part M2), and the Java values of every
//   fix of cases.json refused in every case the fix changes.

#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPins.h"
#include "figure3d/Figure3DSnapshotSupport.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;
using Snapshots   = std::map<MeshPinQuality, Figure3DSnapshotValues>;

void appendAll(Differences& out, Differences differences)
{
    for (std::string& difference : differences)
    {
        out.push_back(std::move(difference));
    }
}

/// The designs of the family's index.json, in its order (the test's parameters; empty when the
/// index does not read, which Figure3DMeshGoldenCases.ListsEveryDesignOfTheIndex reports).
[[nodiscard]] std::vector<std::string> pinnedDesignNames()
{
    const Result<nlohmann::json> index = loadGoldenJson(figure3DMeshPinsDirectory() / "index.json");
    std::vector<std::string>     names;
    if (!index.has_value() || !index->contains("designs"))
    {
        return names;
    }
    for (const nlohmann::json& design : index->at("designs"))
    {
        names.push_back(design.at("design").get<std::string>());
    }
    return names;
}

/// The names of the fixes @p fixes records, each once.
[[nodiscard]] std::set<std::string> fixNamesOf(const std::vector<MeshToolFixEntriesPin>& fixes)
{
    std::set<std::string> names;
    for (const MeshToolFixEntriesPin& entries : fixes)
    {
        names.insert(figure3DFixName(entries));
    }
    return names;
}

// ------------------------------------------------------------------------------------ the designs

/// QtRocket's snapshots of @p visit's design at every quality the index lists for it.
[[nodiscard]] Snapshots designSnapshots(const Figure3DPinDesignVisit& visit)
{
    Snapshots snapshots;
    for (const MeshPinQuality quality : visit.listed->qualities)
    {
        const RocketSceneSnapshot snapshot =
            RocketMeshBuilder::buildSnapshot(visit.design->rocket(), renderQualityOf(quality));
        snapshots.emplace(quality, figure3DSnapshotValuesOf(snapshot, visit.components));
    }
    return snapshots;
}

/// The differences between @p snapshots and @p visit's pins, at every quality.
[[nodiscard]] Differences designDifferences(const Figure3DPinDesignVisit& visit,
                                            const Snapshots&              snapshots)
{
    Differences out;
    for (const auto& [quality, values] : snapshots)
    {
        const std::string what =
            std::format("{} {}", visit.listed->design, meshPinQualityName(quality));
        const MeshSnapshotPin* const pin = visit.pins->at(quality);
        if (pin == nullptr)
        {
            out.push_back(std::format("{}: not pinned", what));
            continue;
        }
        appendAll(out, figure3DSnapshotDifferences(*pin, values, what));
    }
    return out;
}

/// How many of a fix's values were refused.
struct Refusals
{
    std::size_t components{0};
    std::size_t totals{0};
};

/// Whether QtRocket's @p actual refuses the pinned component @p java (Java's values of a fix): it
/// does not draw it, or differs from it.
[[nodiscard]] bool refusesComponent(const MeshComponentPin&       java,
                                    const Figure3DSnapshotValues& actual)
{
    const Figure3DSnapshotComponent* const component = actual.find(java.tree);
    return component == nullptr || !figure3DSnapshotComponentDifferences(java, *component).empty();
}

[[nodiscard]] bool sameTotals(const MeshTotalsPin& a, const MeshTotalsPin& b) noexcept
{
    return a.objects == b.objects && a.drawnVertices == b.drawnVertices &&
           a.drawnTriangles == b.drawnTriangles;
}

/// The values of the fix @p fix of the design's document @p raw (@p pins its QtRocket values) that
/// @p snapshots does not refuse when Java's are put back for that fix alone, as text, and a fix
/// whose pointers name no compared value (no component and no totals: nothing would be refused);
/// @p refused counts those it refuses.
[[nodiscard]] Differences unrefusedFix(const nlohmann::json& raw, const MeshDesignPin& pins,
                                       const Snapshots& snapshots, const std::string& fix,
                                       Refusals& refused)
{
    const std::string            what = std::format("{} fix {}", pins.design, fix);
    const Result<nlohmann::json> java = withJavaValuesOf(raw, fix);
    if (!java.has_value())
    {
        return {std::format("{}: {}", what, java.error().message)};
    }
    const Result<MeshDesignPin> javaPins = parseFigure3DMeshDesign(*java);
    if (!javaPins.has_value())
    {
        return {std::format("{}: {}", what, javaPins.error().message)};
    }
    const std::set<std::pair<std::optional<MeshPinQuality>, std::size_t>> targets =
        figure3DFixTargets(pins.toolFixes, fix, "components");
    const std::set<MeshPinQuality> totals = figure3DFixTotals(pins.toolFixes, fix);
    if (targets.empty() && totals.empty())
    {
        return {std::format("{}: no compared value", what)};
    }
    Differences out;
    for (const auto& [quality, index] : targets)
    {
        if (!quality.has_value())
        {
            out.push_back(std::format("{}: a value of no quality", what));
            continue;
        }
        const MeshSnapshotPin* const javaSnapshot = javaPins->at(*quality);
        const auto                   actual       = snapshots.find(*quality);
        if (javaSnapshot == nullptr || actual == snapshots.end() ||
            index >= javaSnapshot->components.size())
        {
            out.push_back(std::format("{}: a value of no compared component", what));
            continue;
        }
        const MeshComponentPin& component = javaSnapshot->components[index];
        if (refusesComponent(component, actual->second))
        {
            ++refused.components;
        }
        else
        {
            out.push_back(std::format("{} {}: component {} '{}' with Java's values not refused",
                                      what, meshPinQualityName(*quality), component.tree,
                                      component.name));
        }
    }
    for (const MeshPinQuality quality : totals)
    {
        const MeshSnapshotPin* const javaSnapshot = javaPins->at(quality);
        const auto                   actual       = snapshots.find(quality);
        if (javaSnapshot != nullptr && actual != snapshots.end() &&
            !sameTotals(javaSnapshot->totals, actual->second.totals))
        {
            ++refused.totals;
        }
        else
        {
            out.push_back(
                std::format("{} {}: Java's totals not refused", what, meshPinQualityName(quality)));
        }
    }
    return out;
}

/// unrefusedFix() of every fix of @p visit's own document (an example's re-save has its example's
/// document, whose test refuses them).
[[nodiscard]] Differences unrefusedFixes(const Figure3DPinDesignVisit& visit,
                                         const Snapshots& snapshots, Refusals& refused)
{
    if (!visit.listed->sameAs.empty() || visit.pins->toolFixes.empty())
    {
        return {};
    }
    const Result<nlohmann::json> raw =
        loadGoldenJson(figure3DMeshPinsDirectory() / visit.listed->pins);
    if (!raw.has_value())
    {
        return {raw.error().message};
    }
    Differences out;
    for (const std::string& fix : fixNamesOf(visit.pins->toolFixes))
    {
        appendAll(out, unrefusedFix(*raw, *visit.pins, snapshots, fix, refused));
    }
    return out;
}

/// What a design's test compared.
struct DesignComparison
{
    bool        visited{false};
    std::size_t components{0};
    Differences differences;
    Differences unrefused;
    Refusals    refused;
};

/// The comparison of the design @p design with its pins.
[[nodiscard]] DesignComparison compareDesign(const std::string& design)
{
    DesignComparison               comparison;
    const Result<Figure3DMeshPins> pins =
        loadFigure3DMeshDesignPins(figure3DMeshPinsDirectory(), design);
    if (!pins.has_value())
    {
        comparison.differences.push_back(pins.error().message);
        return comparison;
    }
    comparison.visited =
        visitFigure3DPinDesign(*pins, design, [&comparison](const Figure3DPinDesignVisit& visit) {
            const Snapshots snapshots = designSnapshots(visit);
            for (const auto& [quality, values] : snapshots)
            {
                comparison.components += values.components.size();
            }
            comparison.differences = designDifferences(visit, snapshots);
            comparison.unrefused   = unrefusedFixes(visit, snapshots, comparison.refused);
        });
    return comparison;
}

class Figure3DMeshGolden : public ::testing::TestWithParam<std::string>
{ };

TEST_P(Figure3DMeshGolden, BuildsThePinnedSnapshotsAndRefusesJavasValuesOfTheFixes)
{
    const DesignComparison comparison = compareDesign(GetParam());
    EXPECT_TRUE(comparison.visited);
    EXPECT_GT(comparison.components, 0U);
    EXPECT_EQ(comparison.differences, Differences{});
    EXPECT_EQ(comparison.unrefused, Differences{});
    RecordProperty("components", std::to_string(comparison.components));
    RecordProperty("refusedComponents", std::to_string(comparison.refused.components));
    RecordProperty("refusedTotals", std::to_string(comparison.refused.totals));
}

// The test's name is the design's (index.json's names are identifiers).
INSTANTIATE_TEST_SUITE_P(Designs, Figure3DMeshGolden, ::testing::ValuesIn(pinnedDesignNames()),
                         [](const ::testing::TestParamInfo<std::string>& param) {
                             return param.param;
                         });

// -------------------------------------------------------------------------------------- the cases

/// The differences between the case @p pin replayed, QtRocket's snapshot of it, and the pin, or
/// nullopt when the case does not replay.
[[nodiscard]] std::optional<Differences> replayedCaseDifferences(const MeshCasePin& pin)
{
    const Result<Figure3DPinCase> replayed = replayFigure3DPinCase(pin);
    if (!replayed.has_value() || !pin.quality.has_value())
    {
        return std::nullopt;
    }
    const std::vector<const RocketComponent*> tree = replayed->treeComponents();
    const RocketSceneSnapshot                 snapshot =
        RocketMeshBuilder::buildSnapshot(*replayed->rocket, renderQualityOf(*pin.quality));
    return figure3DCaseSnapshotDifferences(pin, figure3DCaseLineTrees(replayed->components, tree),
                                           figure3DSnapshotValuesOf(snapshot, tree));
}

/// replayedCaseDifferences() of @p pin, a case that does not replay a difference.
[[nodiscard]] Differences caseDifferences(const MeshCasePin& pin)
{
    std::optional<Differences> differences = replayedCaseDifferences(pin);
    if (!differences.has_value())
    {
        return {std::format("{}: not replayed", pin.name)};
    }
    return std::move(*differences);
}

/// What the cases' test compared.
struct CaseCounts
{
    std::size_t cases{0};
    std::size_t dumps{0};
    std::size_t primitives{0};
};

/// The differences of every case and tube family primitive of @p cases.
[[nodiscard]] Differences casesDifferences(const std::vector<MeshCasePin>& cases,
                                           CaseCounts&                     counts)
{
    Differences out;
    for (const MeshCasePin& pin : cases)
    {
        if (pin.kind == "case")
        {
            appendAll(out, caseDifferences(pin));
            ++counts.cases;
            counts.dumps += pin.dumps.size();
        }
        else if (std::optional<Differences> primitive = figure3DPrimitiveDifferences(pin))
        {
            appendAll(out, std::move(*primitive));
            ++counts.primitives;
        }
    }
    return out;
}

TEST(Figure3DMeshGoldenCases, BuildTheSnapshotsOfTheCasesAndTheTubeFamilysPrimitives)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    CaseCounts counts;
    EXPECT_EQ(casesDifferences(pins->cases, counts), Differences{});
    // The 32 cases of kind "case" with their 20 dumps (19 cases' PRIMARY part and
    // inner-tube-motor's MOTOR), and the sphere and the axis arrow (the carets and the point of
    // interest are part M2's).
    EXPECT_EQ(counts.cases, 32U);
    EXPECT_EQ(counts.dumps, 20U);
    EXPECT_EQ(counts.primitives, 2U);
}

// QtRocket's fix of OpenRocket bug 105: the fin set of height 0, whose snapshot fails in
// OpenRocket (a BugException that stops the whole 3D view), is built, its faces without
// triangles.
TEST(Figure3DMeshGoldenCases, BuildTheFinSetOfHeightZeroWhereOpenRocketFailsBug105)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const MeshCasePin* const pin = pins->findCase("trapezoid-fins-height-zero");
    ASSERT_NE(pin, nullptr);
    EXPECT_TRUE(pin->javaError.has_value());
    EXPECT_EQ(caseDifferences(*pin), Differences{});
}

/// Why the case @p index of the Java document @p java (QtRocket's cases.json with one fix's Java
/// values) is not refused, or nullopt when it is: Java fails to build it (its result an "error",
/// which QtRocket builds: BuildTheSnapshotsOfTheCases...), or the case replays and QtRocket's
/// snapshot of it differs from Java's values. A case that does not parse or replay is compared
/// with nothing, and so not refused.
[[nodiscard]] std::optional<std::string> javaCaseNotRefused(const nlohmann::json& java,
                                                            std::size_t           index)
{
    const nlohmann::json& javaCase = java.at("cases").at(index);
    const std::string     name     = javaCase.at("name").get<std::string>();
    if (javaCase.at("result").contains("error"))
    {
        return std::nullopt;
    }
    // The case alone in a document of cases.json's head, which the reader parses.
    nlohmann::json single = java;
    single["cases"]       = nlohmann::json::array({javaCase});
    single["toolFixes"]   = nlohmann::json::array();
    const auto parsed     = parseFigure3DMeshCases(single);
    if (!parsed.has_value())
    {
        return std::format("case {} with Java's values: {}", name, parsed.error().message);
    }
    if (parsed->first.size() != 1)
    {
        return std::format("case {} with Java's values: {} cases", name, parsed->first.size());
    }
    const std::optional<Differences> differences = replayedCaseDifferences(parsed->first.front());
    if (!differences.has_value())
    {
        return std::format("case {} with Java's values: not replayed", name);
    }
    if (differences->empty())
    {
        return std::format("case {} with Java's values not refused", name);
    }
    return std::nullopt;
}

/// The cases of the fix @p fix of cases.json (@p raw, @p fixes its toolFixes) whose Java values
/// QtRocket does not refuse; @p refused counts the others.
[[nodiscard]] Differences unrefusedCases(const nlohmann::json&                     raw,
                                         const std::vector<MeshToolFixEntriesPin>& fixes,
                                         const std::string& fix, std::size_t& refused)
{
    const Result<nlohmann::json> java = withJavaValuesOf(raw, fix);
    if (!java.has_value())
    {
        return {std::format("fix {}: {}", fix, java.error().message)};
    }
    const std::set<std::pair<std::optional<MeshPinQuality>, std::size_t>> targets =
        figure3DFixTargets(fixes, fix, "cases");
    if (targets.empty())
    {
        return {std::format("fix {}: no case", fix)};
    }
    Differences out;
    for (const auto& [quality, index] : targets)
    {
        if (const std::optional<std::string> problem = javaCaseNotRefused(*java, index))
        {
            out.push_back(std::format("fix {}: {}", fix, *problem));
        }
        else
        {
            ++refused;
        }
    }
    return out;
}

/// unrefusedCases() of every fix of @p fixes; @p refused counts the refused cases.
[[nodiscard]] Differences unrefusedCasesOfEveryFix(const nlohmann::json&                     raw,
                                                   const std::vector<MeshToolFixEntriesPin>& fixes,
                                                   std::size_t& refused)
{
    Differences out;
    for (const std::string& fix : fixNamesOf(fixes))
    {
        appendAll(out, unrefusedCases(raw, fixes, fix, refused));
    }
    return out;
}

TEST(Figure3DMeshGoldenCases, RefuseJavasValuesOfEachFixInEveryCaseItChanges)
{
    const Result<nlohmann::json> raw = loadGoldenJson(figure3DMeshPinsDirectory() / "cases.json");
    ASSERT_TRUE(raw.has_value()) << raw.error().message;
    const auto cases = parseFigure3DMeshCases(*raw);
    ASSERT_TRUE(cases.has_value()) << cases.error().message;
    const std::set<std::string> fixes = fixNamesOf(cases->second);
    // Every numbered fix of the geometry, 104 to 114, has a case (O-M6-13 has none: legacy v1.0's
    // and v1.4's roll-stabilized designs alone, Figure3DMeshGolden's).
    EXPECT_EQ(fixes, (std::set<std::string>{"104", "105", "106", "107", "108", "109", "110", "111",
                                            "112", "113", "114"}));
    std::size_t refused = 0;
    EXPECT_EQ(unrefusedCasesOfEveryFix(*raw, cases->second, refused), Differences{});
    // 104 1, 105 1, 106 1, 107 1, 108 1, 109 9, 110 3, 111 5, 112 2, 113 2, 114 3. Of 113's two,
    // inner-tube-motor-unticked is refused through fix 107 (QtRocket draws no motor in a mount
    // whose box is unticked, so Java's motor values meet none); inner-tube-motor refuses 113
    // itself.
    EXPECT_EQ(refused, 29U);
}

/// The fixes recorded in the documents of the designs and the cases, from index.json.
[[nodiscard]] std::set<std::string> indexFixNames(const Figure3DMeshPins& pins)
{
    std::set<std::string> names;
    for (const MeshToolFixPin& fix : pins.toolFixes)
    {
        names.insert(fix.bug != 0 ? std::to_string(fix.bug) : fix.decision);
    }
    return names;
}

/// The designs of @p pins' index, in its order.
[[nodiscard]] std::vector<std::string> indexDesignNames(const Figure3DMeshPins& pins)
{
    std::vector<std::string> names;
    names.reserve(pins.index.size());
    for (const MeshIndexDesignPin& design : pins.index)
    {
        names.push_back(design.design);
    }
    return names;
}

TEST(Figure3DMeshGoldenCases, ListsEveryDesignOfTheIndexAndEveryFix)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const std::vector<std::string> listed = indexDesignNames(*pins);
    // Figure3DMeshGolden's parameters are the index's designs, all 66.
    EXPECT_EQ(pinnedDesignNames(), listed);
    EXPECT_EQ(listed.size(), 66U);
    // OpenRocket's bugs 104 to 114 and decision O-M6-13, whose Java values Figure3DMeshGolden and
    // RefuseJavasValuesOfEachFixInEveryCaseItChanges refuse.
    EXPECT_EQ(indexFixNames(*pins),
              (std::set<std::string>{"104", "105", "106", "107", "108", "109", "110", "111", "112",
                                     "113", "114", "O-M6-13"}));
}

}  // namespace
}  // namespace QtRocket::Test
