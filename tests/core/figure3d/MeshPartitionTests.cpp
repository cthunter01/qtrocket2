#include "QtRocket/figure3d/MeshPartition.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

/// A vertex of @p surface at (x, 0, 0) with the texture coordinates (u, 0.5).
[[nodiscard]] MeshVertex vertexOf(SurfaceId surface, float x, float u)
{
    return MeshVertex{.position  = Vector3f{x, 0.0F, 0.0F},
                      .normal    = Vector3f{0.0F, 1.0F, 0.0F},
                      .uv        = Vector2f{u, 0.5F},
                      .surfaceId = surfaceIdValue(surface)};
}

/// A mesh of one triangle of each surface, in the order OUTSIDE, INSIDE, FORE, AFT, RIGHT, EDGE:
/// the vertices 3 s .. 3 s + 2 of each surface s.
[[nodiscard]] std::shared_ptr<const Mesh> meshOfEverySurface()
{
    std::vector<MeshVertex>    vertices;
    std::vector<std::uint32_t> indices;
    for (const SurfaceId surface : {SurfaceId::OUTSIDE, SurfaceId::INSIDE, SurfaceId::FORE,
                                    SurfaceId::AFT, SurfaceId::RIGHT, SurfaceId::EDGE})
    {
        const auto first = static_cast<std::uint32_t>(vertices.size());
        vertices.push_back(vertexOf(surface, 0.0F, 0.25F));
        vertices.push_back(vertexOf(surface, 1.0F, 0.5F));
        vertices.push_back(vertexOf(surface, 2.0F, 0.75F));
        indices.insert(indices.end(), {first, first + 1, first + 2});
    }
    return std::make_shared<const Mesh>(std::move(vertices), std::move(indices));
}

[[nodiscard]] ComponentAppearancesSnapshot appearancesOf(bool separate, bool edgesSameAsInside)
{
    ComponentAppearancesSnapshot appearances;
    appearances.separateInsideOutside = separate;
    appearances.edgesSameAsInside     = edgesSameAsInside;
    return appearances;
}

/// The surfaces of @p mesh's triangles' first vertices, in order.
[[nodiscard]] std::vector<std::int32_t> triangleSurfaces(const Mesh& mesh)
{
    std::vector<std::int32_t> surfaces;
    for (std::size_t i = 0; i < mesh.indices().size(); i += 3)
    {
        surfaces.push_back(mesh.vertices().at(mesh.indices()[i]).surfaceId);
    }
    return surfaces;
}

/// @p vertices with the u of each vertex of the surface RIGHT replaced by 1 - u (Java's
/// mirrorFinRightTextureCoordinates(), written out).
[[nodiscard]] std::vector<MeshVertex> withRightSideMirrored(std::vector<MeshVertex> vertices)
{
    for (MeshVertex& vertex : vertices)
    {
        if (vertex.surfaceId == surfaceIdValue(SurfaceId::RIGHT))
        {
            vertex.uv.x = 1.0F - vertex.uv.x;
        }
    }
    return vertices;
}

TEST(MeshPartition, WithoutASeparateInsideTheWholeMeshIsThePrimaryPart)
{
    const std::shared_ptr<const Mesh>      mesh = meshOfEverySurface();
    const std::vector<MeshPartition::Part> parts =
        MeshPartition::partition(mesh, appearancesOf(false, true), true);
    ASSERT_EQ(parts.size(), 1U);
    EXPECT_EQ(parts[0].role, ComponentAppearanceRole::PRIMARY);
    // The same mesh object, shared.
    EXPECT_EQ(parts[0].mesh, mesh);
}

TEST(MeshPartition, TheInsideAndTheRightSideAreTheSecondaryPart)
{
    const std::shared_ptr<const Mesh>      mesh = meshOfEverySurface();
    const std::vector<MeshPartition::Part> parts =
        MeshPartition::partition(mesh, appearancesOf(true, false), false);
    ASSERT_EQ(parts.size(), 2U);
    EXPECT_EQ(parts[0].role, ComponentAppearanceRole::PRIMARY);
    EXPECT_EQ(parts[1].role, ComponentAppearanceRole::SECONDARY);
    EXPECT_EQ(triangleSurfaces(*parts[0].mesh),
              (std::vector<std::int32_t>{0, 2, 3, 5}));  // OUTSIDE, FORE, AFT, EDGE
    EXPECT_EQ(triangleSurfaces(*parts[1].mesh),
              (std::vector<std::int32_t>{1, 4}));  // INSIDE, RIGHT
    // Every vertex is kept, as are the indices and the bounds.
    EXPECT_EQ(parts[0].mesh->vertices(), mesh->vertices());
    EXPECT_EQ(parts[1].mesh->vertices(), mesh->vertices());
    EXPECT_EQ(parts[1].mesh->indices(), (std::vector<std::uint32_t>{3, 4, 5, 12, 13, 14}));
    EXPECT_EQ(parts[0].mesh->boundsMin(), mesh->boundsMin());
    EXPECT_EQ(parts[1].mesh->boundsMax(), mesh->boundsMax());
}

TEST(MeshPartition, EdgesSameAsInsideMoveTheCapsAndEdgesToTheSecondaryPart)
{
    const std::vector<MeshPartition::Part> parts =
        MeshPartition::partition(meshOfEverySurface(), appearancesOf(true, true), false);
    ASSERT_EQ(parts.size(), 2U);
    EXPECT_EQ(triangleSurfaces(*parts[0].mesh), (std::vector<std::int32_t>{0}));
    EXPECT_EQ(triangleSurfaces(*parts[1].mesh), (std::vector<std::int32_t>{1, 2, 3, 4, 5}));
}

TEST(MeshPartition, AFinSetsSecondaryPartMirrorsTheRightSidesTextureCoordinates)
{
    const std::shared_ptr<const Mesh>      mesh = meshOfEverySurface();
    const std::vector<MeshPartition::Part> parts =
        MeshPartition::partition(mesh, appearancesOf(true, false), true);
    ASSERT_EQ(parts.size(), 2U);
    // The primary part keeps the mesh's vertices; the secondary part has them with the right
    // side's u mirrored, and nothing else changed.
    EXPECT_EQ(parts[0].mesh->vertices(), mesh->vertices());
    EXPECT_EQ(parts[1].mesh->vertices(), withRightSideMirrored(mesh->vertices()));
    EXPECT_NE(parts[1].mesh->vertices(), mesh->vertices());
}

TEST(MeshPartition, MirrorRightTextureCoordinatesChangesTheRightSideAlone)
{
    const std::vector<MeshVertex> source{vertexOf(SurfaceId::RIGHT, 0.0F, 0.25F),
                                         vertexOf(SurfaceId::OUTSIDE, 0.0F, 0.25F)};
    const std::vector<MeshVertex> mirrored = MeshPartition::mirrorRightTextureCoordinates(source);
    ASSERT_EQ(mirrored.size(), 2U);
    EXPECT_EQ(mirrored[0].uv.x, 0.75F);
    EXPECT_EQ(mirrored[1].uv.x, 0.25F);
}

TEST(MeshPartition, APartWithoutTrianglesIsDropped)
{
    // Only outside triangles: the primary part alone (a new mesh of the same triangles).
    const std::vector<MeshVertex> vertices{
        vertexOf(SurfaceId::OUTSIDE, 0.0F, 0.0F), vertexOf(SurfaceId::OUTSIDE, 1.0F, 0.0F),
        vertexOf(SurfaceId::OUTSIDE, 2.0F, 0.0F), vertexOf(SurfaceId::INSIDE, 3.0F, 0.0F)};
    const auto outside =
        std::make_shared<const Mesh>(vertices, std::vector<std::uint32_t>{0, 1, 2});
    std::vector<MeshPartition::Part> parts =
        MeshPartition::partition(outside, appearancesOf(true, false), false);
    ASSERT_EQ(parts.size(), 1U);
    EXPECT_EQ(parts[0].role, ComponentAppearanceRole::PRIMARY);
    EXPECT_EQ(*parts[0].mesh, *outside);

    const auto inside = std::make_shared<const Mesh>(vertices, std::vector<std::uint32_t>{3, 3, 3});
    parts             = MeshPartition::partition(inside, appearancesOf(true, false), false);
    ASSERT_EQ(parts.size(), 1U);
    EXPECT_EQ(parts[0].role, ComponentAppearanceRole::SECONDARY);
}

TEST(MeshPartition, AMeshWithoutTrianglesIsOnePrimaryPart)
{
    const auto mesh = std::make_shared<const Mesh>(
        std::vector<MeshVertex>{vertexOf(SurfaceId::INSIDE, 0.0F, 0.0F)},
        std::vector<std::uint32_t>{});
    const std::vector<MeshPartition::Part> parts =
        MeshPartition::partition(mesh, appearancesOf(true, false), false);
    ASSERT_EQ(parts.size(), 1U);
    EXPECT_EQ(parts[0].role, ComponentAppearanceRole::PRIMARY);
    EXPECT_EQ(parts[0].mesh, mesh);
}

TEST(MeshPartition, ATriangleAcrossTheBoundaryIsAProgrammingError)
{
    const std::vector<MeshVertex> vertices{vertexOf(SurfaceId::OUTSIDE, 0.0F, 0.0F),
                                           vertexOf(SurfaceId::OUTSIDE, 1.0F, 0.0F),
                                           vertexOf(SurfaceId::INSIDE, 2.0F, 0.0F)};
    const auto mesh = std::make_shared<const Mesh>(vertices, std::vector<std::uint32_t>{0, 1, 2});
    EXPECT_THROW(
        static_cast<void>(MeshPartition::partition(mesh, appearancesOf(true, false), false)),
        BugError);
    // Not separated, the triangle is never classified.
    EXPECT_EQ(MeshPartition::partition(mesh, appearancesOf(false, false), false).size(), 1U);
}

TEST(MeshPartition, AnIncompleteTriangleOrAnIndexOutOfRangeIsAProgrammingError)
{
    const std::vector<MeshVertex> vertices{vertexOf(SurfaceId::OUTSIDE, 0.0F, 0.0F),
                                           vertexOf(SurfaceId::OUTSIDE, 1.0F, 0.0F),
                                           vertexOf(SurfaceId::OUTSIDE, 2.0F, 0.0F)};
    const auto                    incomplete =
        std::make_shared<const Mesh>(vertices, std::vector<std::uint32_t>{0, 1, 2, 0});
    EXPECT_THROW(
        static_cast<void>(MeshPartition::partition(incomplete, appearancesOf(true, false), false)),
        BugError);
    const auto outOfRange =
        std::make_shared<const Mesh>(vertices, std::vector<std::uint32_t>{0, 1, 3});
    EXPECT_THROW(
        static_cast<void>(MeshPartition::partition(outOfRange, appearancesOf(true, false), false)),
        BugError);
    EXPECT_THROW(
        static_cast<void>(MeshPartition::partition(nullptr, appearancesOf(true, false), false)),
        BugError);
}

}  // namespace
}  // namespace QtRocket
