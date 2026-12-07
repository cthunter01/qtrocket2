// The billboard meshes' generators (CGCaretGenerator, CPCaretGenerator and
// CameraPointOfInterestGenerator; Milestone 6, run 2, part M2) against the gui-pins family
// figure3d-meshes (tests/data/goldens/gui/figure3d-meshes/; README.md, "figure3d-meshes"), within
// the tolerances of decision O-M6-12 (Figure3DMeshPinChecks.h): the primitives "cg-caret" and
// "cp-caret" (LOW), "cg-caret-medium", "cp-caret-medium", "cg-caret-high", "cp-caret-high" and
// "point-of-interest", each dumped vertex by vertex and its digest. No fix of OpenRocket's bugs
// 104-114 changes them: OpenRocket's generators are QtRocket's. One test, one read of the cases.

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/CGCaretGenerator.h"
#include "QtRocket/figure3d/CPCaretGenerator.h"
#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

/// The mesh QtRocket makes of the primitive @p pin when a billboard generator makes it (its
/// generator's name, at its quality), or nullopt for a primitive of another generator.
[[nodiscard]] std::optional<Mesh> billboardMeshOf(const MeshCasePin& pin)
{
    if (pin.generator == "CameraPointOfInterestGenerator.create")
    {
        return CameraPointOfInterestGenerator::create();
    }
    if (!pin.quality.has_value())
    {
        return std::nullopt;
    }
    const RenderQuality quality = renderQualityOf(*pin.quality);
    if (pin.generator == "CGCaretGenerator.create")
    {
        return CGCaretGenerator::create(quality);
    }
    if (pin.generator == "CPCaretGenerator.create")
    {
        return CPCaretGenerator::create(quality);
    }
    return std::nullopt;
}

/// Appends @p more to @p out.
void appendDifferences(Differences& out, Differences more)
{
    for (std::string& difference : more)
    {
        out.push_back(std::move(difference));
    }
}

/// The differences between the primitives of @p cases that a billboard generator makes and
/// QtRocket's meshes (the dump vertex by vertex, the digest), their names in @p compared.
[[nodiscard]] Differences billboardPrimitiveDifferences(const std::vector<MeshCasePin>& cases,
                                                        std::vector<std::string>&       compared)
{
    Differences out;
    for (const MeshCasePin& pin : cases)
    {
        const std::optional<Mesh> mesh =
            pin.kind == "primitive" ? billboardMeshOf(pin) : std::nullopt;
        if (!mesh.has_value())
        {
            continue;
        }
        compared.push_back(pin.name);
        if (pin.dumps.size() != 1 || !pin.mesh.has_value() || !pin.arguments.empty())
        {
            out.push_back(pin.name + ": not one dump and a digest of no arguments");
            continue;
        }
        const MeshValues values = meshValuesOf(*mesh);
        appendDifferences(out, meshDumpDifferences(pin.dumps.front(), values, 0, pin.name));
        appendDifferences(out, meshDigestDifferences(*pin.mesh, computeMeshDigest(values, 0),
                                                     pin.name + " digest"));
    }
    return out;
}

/// The indices of the cases whose values a fix of @p fixes changes ("/cases/<index>/...").
[[nodiscard]] std::set<std::size_t> fixedCaseIndices(
    const std::vector<MeshToolFixEntriesPin>& fixes)
{
    constexpr std::string_view kPrefix = "/cases/";
    std::set<std::size_t>      out;
    for (const MeshToolFixEntriesPin& fix : fixes)
    {
        for (const std::string& entry : fix.entries)
        {
            if (entry.starts_with(kPrefix))
            {
                out.insert(std::stoul(entry.substr(kPrefix.size())));
            }
        }
    }
    return out;
}

/// The names among @p names of the cases of @p pins that a fix of the cases changes (their indices
/// in "toolFixes": fixedCaseIndices()).
[[nodiscard]] std::vector<std::string> namesOfFixedCases(const Figure3DMeshPins&         pins,
                                                         const std::vector<std::string>& names)
{
    std::set<std::string> fixed;
    for (const std::size_t index : fixedCaseIndices(pins.caseToolFixes))
    {
        fixed.insert(index < pins.cases.size() ? pins.cases[index].name : "?");
    }
    std::vector<std::string> out;
    for (const std::string& name : names)
    {
        if (fixed.contains(name))
        {
            out.push_back(name);
        }
    }
    return out;
}

TEST(CaretMarkerGeneratorsGolden, MakeTheCaretsAndThePivotMarkerOfThePrimitives)
{
    const Result<Figure3DMeshPins> pins = loadFigure3DMeshCasePins(figure3DMeshPinsDirectory());
    ASSERT_TRUE(pins.has_value()) << pins.error().message;

    std::vector<std::string> compared;
    EXPECT_EQ(billboardPrimitiveDifferences(pins->cases, compared), Differences{});
    EXPECT_EQ(compared, (std::vector<std::string>{"cg-caret", "cp-caret", "cg-caret-medium",
                                                  "cp-caret-medium", "cg-caret-high",
                                                  "cp-caret-high", "point-of-interest"}));

    // No fix changes a value of theirs: the pins are OpenRocket's own carets and marker (cases
    // that fixes change exist: fixedCaseIndices() reads them).
    EXPECT_FALSE(fixedCaseIndices(pins->caseToolFixes).empty());
    EXPECT_EQ(namesOfFixedCases(*pins, compared), std::vector<std::string>{});

    // The comparison sees the quality: the caret of LOW is not MEDIUM's.
    const MeshCasePin* const lowCaret = pins->findCase("cg-caret");
    ASSERT_NE(lowCaret, nullptr);
    ASSERT_EQ(lowCaret->dumps.size(), 1U);
    EXPECT_FALSE(meshDumpDifferences(lowCaret->dumps.front(),
                                     meshValuesOf(CGCaretGenerator::create(RenderQuality::MEDIUM)),
                                     0, "cg-caret at MEDIUM")
                     .empty());
}

}  // namespace
}  // namespace QtRocket::Test
