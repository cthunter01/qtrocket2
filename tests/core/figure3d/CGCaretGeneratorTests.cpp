// CGCaretGenerator (Milestone 6, run 2, part M2): the centre of gravity's caret. The comparison
// with OpenRocket's caret is caret_marker_generators_golden_tests.cpp's (the primitives "cg-caret",
// "cg-caret-medium" and "cg-caret-high" of figure3d-meshes).

#include "QtRocket/figure3d/CGCaretGenerator.h"

#include <cstddef>
#include <cstdint>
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

TEST(CGCaretGenerator, HasTenTimesTheSegmentCountOfTrianglesAtEveryQuality)
{
    // 10 S + 10 vertices, 10 S triangles (the meshes scout's count) of S = 18, 24 and 32.
    EXPECT_EQ(CGCaretGenerator::create(RenderQuality::LOW).vertices().size(), 190U);
    EXPECT_EQ(CGCaretGenerator::create(RenderQuality::LOW).indices().size(), 3U * 180U);
    EXPECT_EQ(CGCaretGenerator::create(RenderQuality::MEDIUM).vertices().size(), 250U);
    EXPECT_EQ(CGCaretGenerator::create(RenderQuality::MEDIUM).indices().size(), 3U * 240U);
    EXPECT_EQ(CGCaretGenerator::create(RenderQuality::HIGH).vertices().size(), 330U);
    EXPECT_EQ(CGCaretGenerator::create(RenderQuality::HIGH).indices().size(), 3U * 320U);
}

TEST(CGCaretGenerator, IsAFlatDiscFacingPlusZ)
{
    const Mesh caret = CGCaretGenerator::create(RenderQuality::LOW);
    EXPECT_EQ(billboardMeshDifferences(caret), Differences{});
    EXPECT_EQ(billboardMeshDifferences(CGCaretGenerator::create(RenderQuality::MEDIUM)),
              Differences{});
    EXPECT_EQ(billboardMeshDifferences(CGCaretGenerator::create(RenderQuality::HIGH)),
              Differences{});

    // Within the radius 0.06 all round.
    EXPECT_NEAR(caret.boundsMin().x, -0.06, 1e-7);
    EXPECT_NEAR(caret.boundsMin().y, -0.06, 1e-7);
    EXPECT_NEAR(caret.boundsMax().x, 0.06, 1e-7);
    EXPECT_NEAR(caret.boundsMax().y, 0.06, 1e-7);
    EXPECT_EQ(caret.boundsMin().z, 0.0F);
    EXPECT_EQ(caret.boundsMax().z, 0.0F);
}

TEST(CGCaretGenerator, FillsTheLowerLeftAndTopRightQuartersAndRingsTheDisc)
{
    // At LOW, S = 18: the lower-left pie slice (vertices 0 to 19), its annulus (20 to 57), the
    // top-right pie slice (58 to 77), its annulus (78 to 115) and the ring of 36 segments (116 to
    // 189).
    const Mesh                     caret    = CGCaretGenerator::create(RenderQuality::LOW);
    const std::vector<MeshVertex>& vertices = caret.vertices();

    // The pie slices' centres and their rims.
    EXPECT_EQ(vertices.at(0).position.x, 0.0F);
    EXPECT_EQ(vertices.at(0).position.y, 0.0F);
    EXPECT_EQ(billboardRadiusDifferences(caret, 1, 19, 1, 0.06), Differences{});
    EXPECT_EQ(vertices.at(58).position.x, 0.0F);
    EXPECT_EQ(vertices.at(58).position.y, 0.0F);
    EXPECT_EQ(billboardRadiusDifferences(caret, 59, 19, 1, 0.06), Differences{});

    // The lower-left quarter runs from pi to 3 pi / 2, the top-right one from 0 to pi / 2.
    EXPECT_NEAR(vertices.at(1).position.x, -0.06, 1e-7);
    EXPECT_NEAR(vertices.at(1).position.y, 0.0, 1e-7);
    EXPECT_NEAR(vertices.at(19).position.x, 0.0, 1e-7);
    EXPECT_NEAR(vertices.at(19).position.y, -0.06, 1e-7);
    EXPECT_NEAR(vertices.at(59).position.x, 0.06, 1e-7);
    EXPECT_NEAR(vertices.at(59).position.y, 0.0, 1e-7);
    EXPECT_NEAR(vertices.at(77).position.x, 0.0, 1e-7);
    EXPECT_NEAR(vertices.at(77).position.y, 0.06, 1e-7);

    // The annuli and the ring: outer vertices at 0.06, inner ones at 0.9 of it.
    EXPECT_EQ(billboardRadiusDifferences(caret, 20, 38, 2, 0.06), Differences{});
    EXPECT_EQ(billboardRadiusDifferences(caret, 21, 38, 2, 0.054), Differences{});
    EXPECT_EQ(billboardRadiusDifferences(caret, 78, 38, 2, 0.06), Differences{});
    EXPECT_EQ(billboardRadiusDifferences(caret, 79, 38, 2, 0.054), Differences{});
    EXPECT_EQ(billboardRadiusDifferences(caret, 116, 74, 2, 0.06), Differences{});
    EXPECT_EQ(billboardRadiusDifferences(caret, 117, 74, 2, 0.054), Differences{});

    // The ring closes on itself: its last pair repeats its first.
    EXPECT_NEAR(vertices.at(188).position.x, vertices.at(116).position.x, 1e-7);
    EXPECT_NEAR(vertices.at(188).position.y, vertices.at(116).position.y, 1e-7);

    // The first triangles: the lower-left fan, then the annulus's (v0, v2, v1), (v1, v2, v3).
    EXPECT_EQ(billboardTriangles(caret, 0, 1), (std::vector<std::uint32_t>{0, 1, 2}));
    EXPECT_EQ(billboardTriangles(caret, 18, 2),
              (std::vector<std::uint32_t>{20, 22, 21, 21, 22, 23}));
    // The ring's first band, after the 6 S triangles of the quarters.
    EXPECT_EQ(billboardTriangles(caret, std::size_t{6} * 18, 2),
              (std::vector<std::uint32_t>{116, 118, 117, 117, 118, 119}));
}

}  // namespace
}  // namespace QtRocket::Test
