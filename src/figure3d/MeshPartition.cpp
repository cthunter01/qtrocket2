#include "QtRocket/figure3d/MeshPartition.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

/// usesSecondaryAppearance() of the surface of @p mesh's vertex @p index (Java reads
/// mesh.getVertices().get(index).surfaceID; an index out of range is Java's
/// IndexOutOfBoundsException, a programming error here).
[[nodiscard]] bool vertexUsesSecondary(const Mesh& mesh, std::uint32_t index,
                                       bool edgesSameAsInside)
{
    QTROCKET_ASSERT(index < mesh.vertices().size());
    return usesSecondaryAppearance(static_cast<SurfaceId>(mesh.vertices()[index].surfaceId),
                                   edgesSameAsInside);
}

}  // namespace

std::vector<MeshPartition::Part> MeshPartition::partition(
    const std::shared_ptr<const Mesh>& mesh, const ComponentAppearancesSnapshot& appearances,
    bool mirrorRightTextureCoordinates)
{
    QTROCKET_ASSERT(mesh != nullptr);
    if (!appearances.separateInsideOutside)
    {
        return {Part{.mesh = mesh, .role = ComponentAppearanceRole::PRIMARY}};
    }

    const std::vector<std::uint32_t>& indices = mesh->indices();
    std::vector<std::uint32_t>        primaryIndices;
    std::vector<std::uint32_t>        secondaryIndices;
    primaryIndices.reserve(indices.size());
    secondaryIndices.reserve(indices.size());
    if (indices.size() % 3 != 0)
    {
        bug("Component mesh index count is not divisible by three");
    }
    for (std::size_t i = 0; i < indices.size(); i += 3)
    {
        const std::uint32_t i0 = indices[i];
        const std::uint32_t i1 = indices[i + 1];
        const std::uint32_t i2 = indices[i + 2];
        const bool secondary   = vertexUsesSecondary(*mesh, i0, appearances.edgesSameAsInside);
        if (secondary != vertexUsesSecondary(*mesh, i1, appearances.edgesSameAsInside) ||
            secondary != vertexUsesSecondary(*mesh, i2, appearances.edgesSameAsInside))
        {
            bug("Mesh triangle crosses a component appearance boundary");
        }
        std::vector<std::uint32_t>& target = secondary ? secondaryIndices : primaryIndices;
        target.push_back(i0);
        target.push_back(i1);
        target.push_back(i2);
    }

    std::vector<Part> parts;
    parts.reserve(2);
    if (!primaryIndices.empty())
    {
        parts.push_back(
            Part{.mesh = std::make_shared<const Mesh>(mesh->vertices(), std::move(primaryIndices)),
                 .role = ComponentAppearanceRole::PRIMARY});
    }
    if (!secondaryIndices.empty())
    {
        std::vector<MeshVertex> vertices =
            mirrorRightTextureCoordinates
                ? MeshPartition::mirrorRightTextureCoordinates(mesh->vertices())
                : mesh->vertices();
        parts.push_back(Part{
            .mesh = std::make_shared<const Mesh>(std::move(vertices), std::move(secondaryIndices)),
            .role = ComponentAppearanceRole::SECONDARY});
    }
    if (parts.empty())
    {
        parts.push_back(Part{.mesh = mesh, .role = ComponentAppearanceRole::PRIMARY});
    }
    return parts;
}

std::vector<MeshVertex> MeshPartition::mirrorRightTextureCoordinates(
    const std::vector<MeshVertex>& source)
{
    std::vector<MeshVertex> mirrored;
    mirrored.reserve(source.size());
    for (const MeshVertex& vertex : source)
    {
        MeshVertex copy = vertex;
        if (vertex.surfaceId == surfaceIdValue(SurfaceId::RIGHT))
        {
            copy.uv.x = 1.0F - copy.uv.x;
        }
        mirrored.push_back(copy);
    }
    return mirrored;
}

}  // namespace QtRocket
