// CPCaretGenerator (Milestone 6, run 2, part M2): the centre of pressure's caret. The comparison
// with OpenRocket's caret is caret_marker_generators_golden_tests.cpp's (the primitives "cp-caret",
// "cp-caret-medium" and "cp-caret-high" of figure3d-meshes).

#include "QtRocket/figure3d/CPCaretGenerator.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "figure3d/BillboardMeshTestSupport.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

TEST(CPCaretGenerator, HasThreeTimesTheSegmentCountOfTrianglesAtEveryQuality)
{
    // 3 S + 4 vertices, 3 S triangles (the meshes scout's count) of S = 18, 24 and 32.
    EXPECT_EQ(CPCaretGenerator::create(RenderQuality::LOW).vertices().size(), 58U);
    EXPECT_EQ(CPCaretGenerator::create(RenderQuality::LOW).indices().size(), 3U * 54U);
    EXPECT_EQ(CPCaretGenerator::create(RenderQuality::MEDIUM).vertices().size(), 76U);
    EXPECT_EQ(CPCaretGenerator::create(RenderQuality::MEDIUM).indices().size(), 3U * 72U);
    EXPECT_EQ(CPCaretGenerator::create(RenderQuality::HIGH).vertices().size(), 100U);
    EXPECT_EQ(CPCaretGenerator::create(RenderQuality::HIGH).indices().size(), 3U * 96U);
}

TEST(CPCaretGenerator, IsAFlatDiscFacingPlusZ)
{
    const Mesh caret = CPCaretGenerator::create(RenderQuality::LOW);
    EXPECT_EQ(billboardMeshDifferences(caret), Differences{});
    EXPECT_EQ(billboardMeshDifferences(CPCaretGenerator::create(RenderQuality::MEDIUM)),
              Differences{});
    EXPECT_EQ(billboardMeshDifferences(CPCaretGenerator::create(RenderQuality::HIGH)),
              Differences{});

    // Within the radius 0.06. At LOW, 18 segments of 20 degrees put no vertex at a quarter turn:
    // the highest is at 80 degrees.
    EXPECT_NEAR(caret.boundsMin().x, -0.06, 1e-7);
    EXPECT_NEAR(caret.boundsMax().x, 0.06, 1e-7);
    EXPECT_NEAR(caret.boundsMin().y, -0.06 * std::sin(80.0 * std::numbers::pi / 180.0), 1e-7);
    EXPECT_NEAR(caret.boundsMax().y, 0.06 * std::sin(80.0 * std::numbers::pi / 180.0), 1e-7);
    EXPECT_EQ(caret.boundsMin().z, 0.0F);
    EXPECT_EQ(caret.boundsMax().z, 0.0F);

    // At HIGH, 32 segments reach the quarter turns.
    const Mesh high = CPCaretGenerator::create(RenderQuality::HIGH);
    EXPECT_NEAR(high.boundsMin().y, -0.06, 1e-7);
    EXPECT_NEAR(high.boundsMax().y, 0.06, 1e-7);
}

TEST(CPCaretGenerator, RingsAFilledCircle)
{
    // At LOW, S = 18: the ring (vertices 0 to 37), then the filled circle (its centre 38, its rim
    // 39 to 57).
    const Mesh                     caret    = CPCaretGenerator::create(RenderQuality::LOW);
    const std::vector<MeshVertex>& vertices = caret.vertices();

    // The ring: outer vertices at 0.06, inner ones at 0.9 of it, from the angle 0.
    EXPECT_EQ(billboardRadiusDifferences(caret, 0, 38, 2, 0.06), Differences{});
    EXPECT_EQ(billboardRadiusDifferences(caret, 1, 38, 2, 0.054), Differences{});
    EXPECT_EQ(vertices.at(0).position.x, 0.06F);
    EXPECT_EQ(vertices.at(0).position.y, 0.0F);
    EXPECT_NEAR(vertices.at(36).position.x, vertices.at(0).position.x, 1e-7);
    EXPECT_NEAR(vertices.at(36).position.y, vertices.at(0).position.y, 1e-7);

    // The filled circle: its centre and its rim at 0.75 of the radius.
    EXPECT_EQ(vertices.at(38).position.x, 0.0F);
    EXPECT_EQ(vertices.at(38).position.y, 0.0F);
    EXPECT_EQ(billboardRadiusDifferences(caret, 39, 19, 1, 0.045), Differences{});

    // The ring's first band (v0, v2, v1), (v1, v2, v3), then the circle's first fan triangle.
    EXPECT_EQ(billboardTriangles(caret, 0, 2), (std::vector<std::uint32_t>{0, 2, 1, 1, 2, 3}));
    EXPECT_EQ(billboardTriangles(caret, 36, 1), (std::vector<std::uint32_t>{38, 39, 40}));
}

}  // namespace
}  // namespace QtRocket::Test
