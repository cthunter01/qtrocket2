#include "QtRocket/figure3d/MassObjectGenerator.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/MassObjectRadius.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/MassObject.h"

namespace QtRocket
{

namespace
{

/// The offset of the shape from the axis in mesh space.
struct RadialOffset
{
    float y{0.0F};
    float z{0.0F};
};

/// The vertices: (stacks + 1) rings of (slices + 1).
[[nodiscard]] std::vector<MeshVertex> massObjectVertices(const MassObject& massObject, int slices,
                                                         int stacks, float dx, float halfLength,
                                                         RadialOffset offset)
{
    std::vector<MeshVertex> vertices;
    for (int j = 0; j <= stacks; ++j)
    {
        const float currentX = static_cast<float>(j) * dx;
        // Force the radius to zero for the final stack of vertices to close the shape.
        const float r =
            (j == stacks)
                ? 0.0F
                : static_cast<float>(massObjectRadius(massObject, static_cast<double>(currentX)));
        // The texture's v coordinate.
        const float v = static_cast<float>(j) / static_cast<float>(stacks);

        for (int i = 0; i <= slices; ++i)
        {
            // The texture's u coordinate.
            const float u     = static_cast<float>(i) / static_cast<float>(slices);
            const float angle = (u * 2.0F) * JomlMath::kPi;

            const auto y = static_cast<float>(std::cos(static_cast<double>(angle)));
            const auto z = static_cast<float>(std::sin(static_cast<double>(angle)));

            const Vector3f position(currentX - halfLength, (y * r) + offset.y, (z * r) + offset.z);
            // A simple radial normal, pointing outwards from the x axis.
            const Vector3f normal = Vector3f(0.0F, y, z).normalize();
            vertices.push_back(MeshVertex{.position  = position,
                                          .normal    = normal,
                                          .uv        = Vector2f(u, v),
                                          .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)});
        }
    }
    return vertices;
}

/// The triangles: two per quad, one in each band whose ring collapses to a point.
[[nodiscard]] std::vector<std::uint32_t> massObjectIndices(int slices, int stacks)
{
    std::vector<std::uint32_t> indices;
    for (int j = 0; j < stacks; ++j)
    {
        for (int i = 0; i < slices; ++i)
        {
            const int row1 = j * (slices + 1);
            const int row2 = (j + 1) * (slices + 1);

            const auto p1 = static_cast<std::uint32_t>(row1 + i);
            const auto p2 = static_cast<std::uint32_t>(row2 + i);
            const auto p3 = static_cast<std::uint32_t>(row2 + i + 1);
            const auto p4 = static_cast<std::uint32_t>(row1 + i + 1);

            // The first and last rings collapse to a point. Emit only the non-degenerate half of
            // those endpoint quads; middle bands still need both triangles.
            if (j > 0)
            {
                indices.push_back(p1);
                indices.push_back(p4);
                indices.push_back(p2);
            }
            if (j < stacks - 1)
            {
                indices.push_back(p4);
                indices.push_back(p3);
                indices.push_back(p2);
            }
        }
    }
    return indices;
}

}  // namespace

Mesh MassObjectGenerator::create(const MassObject& massObject, RenderQuality quality)
{
    const int slices = RenderingConstants::complexSegmentCount(quality);
    const int stacks = RenderingConstants::segmentCount(quality);

    const auto  length     = static_cast<float>(massObject.getLength());
    const float dx         = length / static_cast<float>(stacks);
    const float halfLength = length / 2.0F;

    // The radial offset due to the component's position: in OpenRocket, the radial direction is
    // an angle from the +y axis towards +z; mesh space is OpenRocket's frame with z negated.
    const RadialOffset offset{
        .y = static_cast<float>(massObject.getRadialPosition() *
                                std::cos(massObject.getRadialDirection())),
        // QtRocket's fix of OpenRocket bug 106 (MassObjectGenerator.java:57; figure3d-meshes'
        // fixes.py): z negated, so that an off-axis mass object is drawn on the side its radial
        // direction says, not mirrored.
        .z = -static_cast<float>(massObject.getRadialPosition() *
                                 std::sin(massObject.getRadialDirection())),
    };

    std::vector<MeshVertex> vertices =
        massObjectVertices(massObject, slices, stacks, dx, halfLength, offset);
    return {std::move(vertices), massObjectIndices(slices, stacks)};
}

}  // namespace QtRocket
