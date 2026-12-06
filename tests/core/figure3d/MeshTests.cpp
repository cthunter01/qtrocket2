#include "QtRocket/figure3d/Mesh.h"

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{
namespace
{

MeshVertex vertexAt(float x, float y, float z)
{
    return {.position  = Vector3f(x, y, z),
            .normal    = Vector3f(0.0F, 1.0F, 0.0F),
            .uv        = Vector2f(0.5F, 0.5F),
            .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
}

TEST(Mesh, KeepsItsVerticesAndIndices)
{
    const std::vector<MeshVertex> vertices{vertexAt(0.0F, 0.0F, 0.0F), vertexAt(1.0F, 0.0F, 0.0F),
                                           vertexAt(0.0F, 1.0F, 0.0F)};
    const Mesh                    mesh(vertices, {0U, 1U, 2U});
    EXPECT_EQ(vertices, mesh.vertices());
    EXPECT_EQ((std::vector<std::uint32_t>{0U, 1U, 2U}), mesh.indices());
}

TEST(Mesh, BoundsCoverEveryVertex)
{
    // Java's bounds: the min and max of every vertex's position, an unreferenced vertex included.
    const Mesh mesh(
        {vertexAt(-1.5F, 2.0F, 0.25F), vertexAt(3.0F, -4.0F, 0.5F), vertexAt(0.0F, 0.0F, -7.0F)},
        {0U, 1U, 1U});
    EXPECT_EQ(Vector3f(-1.5F, -4.0F, -7.0F), mesh.boundsMin());
    EXPECT_EQ(Vector3f(3.0F, 2.0F, 0.5F), mesh.boundsMax());
}

TEST(Mesh, BoundsOfOneVertexAreThatVertex)
{
    const Mesh mesh({vertexAt(2.0F, -3.0F, 4.0F)}, {});
    EXPECT_EQ(Vector3f(2.0F, -3.0F, 4.0F), mesh.boundsMin());
    EXPECT_EQ(Vector3f(2.0F, -3.0F, 4.0F), mesh.boundsMax());
}

TEST(Mesh, EmptyMeshHasZeroBounds)
{
    // Java sets both to (0, 0, 0) when there is no vertex (not +inf and -inf).
    const Mesh mesh({}, {});
    EXPECT_TRUE(mesh.vertices().empty());
    EXPECT_TRUE(mesh.indices().empty());
    EXPECT_EQ(Vector3f(), mesh.boundsMin());
    EXPECT_EQ(Vector3f(), mesh.boundsMax());
    EXPECT_EQ(Mesh(), mesh);
}

}  // namespace
}  // namespace QtRocket
