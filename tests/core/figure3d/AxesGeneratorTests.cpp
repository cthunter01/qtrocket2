// AxesGenerator (Milestone 6, run 2, part G1): the arrow of the origin axes. The comparison with
// OpenRocket's arrow is tube_generators_golden_tests.cpp's (the primitive "axis-arrow" of
// figure3d-meshes).

#include "QtRocket/figure3d/AxesGenerator.h"

#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/TubeGenerator.h"

namespace QtRocket
{
namespace
{

/// The arrow of AxesGenerator.createArrowMesh(0.8, 0.01, 0.2, 0.04) made by hand: the shaft's
/// filled cylinder, then the cone of the head moved by 0.8 / 2 + 0.2 / 2.
[[nodiscard]] Mesh expectedArrow()
{
    const Mesh shaft = TubeGenerator::create(0.01F, 0.01F, 0.0F, 0.8F,
                                             RenderingConstants::kMediumSegmentCount, true);
    const Mesh head  = TubeGenerator::create(0.04F, 0.0F, 0.0F, 0.2F,
                                             RenderingConstants::kMediumSegmentCount, true);
    std::vector<MeshVertex>    vertices = shaft.vertices();
    std::vector<std::uint32_t> indices  = shaft.indices();
    const auto                 offset   = static_cast<std::uint32_t>(vertices.size());
    for (MeshVertex vertex : head.vertices())
    {
        vertex.position.x += (0.8F / 2.0F) + (0.2F / 2.0F);
        vertices.push_back(vertex);
    }
    for (const std::uint32_t index : head.indices())
    {
        indices.push_back(index + offset);
    }
    return {std::move(vertices), std::move(indices)};
}

TEST(AxesGenerator, AppendsTheHeadAfterTheShaftAtTheMediumSegmentCount)
{
    const Mesh arrow = AxesGenerator::createArrowMesh(0.8F, 0.01F, 0.2F, 0.04F);
    // The meshes scout's 178 vertices and 168 triangles.
    EXPECT_EQ(arrow.vertices().size(), 178U);
    EXPECT_EQ(arrow.indices().size(), 3U * 168U);
    EXPECT_EQ(arrow, expectedArrow());

    // From the shaft's fore end to the head's tip.
    EXPECT_FLOAT_EQ(arrow.boundsMin().x, -0.4F);
    EXPECT_FLOAT_EQ(arrow.boundsMax().x, 0.6F);
    EXPECT_FLOAT_EQ(arrow.boundsMax().y, 0.04F);
}

}  // namespace
}  // namespace QtRocket
