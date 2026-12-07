#include "QtRocket/figure3d/AxesGenerator.h"

#include <cstdint>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/TubeGenerator.h"

namespace QtRocket
{

Mesh AxesGenerator::createArrowMesh(float shaftLength, float shaftRadius, float headLength,
                                    float headRadius)
{
    // The shaft (a cylinder).
    const Mesh shaftMesh = TubeGenerator::create(shaftRadius, shaftRadius, 0.0F, shaftLength,
                                                 RenderingConstants::kMediumSegmentCount, true);

    // The head (a cone).
    const Mesh headMesh = TubeGenerator::create(headRadius, 0.0F, 0.0F, headLength,
                                                RenderingConstants::kMediumSegmentCount, true);

    // The two meshes combined into one: the shaft's vertices and indices, then the head's,
    // shifted to the end of the shaft.
    std::vector<MeshVertex>    combinedVertices = shaftMesh.vertices();
    std::vector<std::uint32_t> combinedIndices  = shaftMesh.indices();

    const auto headVertexOffset = static_cast<std::uint32_t>(combinedVertices.size());
    for (MeshVertex vertex : headMesh.vertices())
    {
        vertex.position.x += (shaftLength / 2.0F) + (headLength / 2.0F);
        combinedVertices.push_back(vertex);
    }
    for (const std::uint32_t index : headMesh.indices())
    {
        combinedIndices.push_back(index + headVertexOffset);
    }

    return {std::move(combinedVertices), std::move(combinedIndices)};
}

}  // namespace QtRocket
