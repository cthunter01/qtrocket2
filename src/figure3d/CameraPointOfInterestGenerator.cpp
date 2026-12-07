#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"

#include <cstdint>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

namespace
{

using Vertices = std::vector<MeshVertex>;
using Indices  = std::vector<std::uint32_t>;

/// A vertex at (@p x, @p y, 0) with the normal (0, 0, 1), the texture coordinates (0, 0) and the
/// surface OUTSIDE (Java's new Vertex(new Vector3f(x, y, 0.0f), normal, texCoords, 0)).
[[nodiscard]] MeshVertex markerVertex(float x, float y) noexcept
{
    return MeshVertex{.position  = Vector3f(x, y, 0.0F),
                      .normal    = Vector3f(0.0F, 0.0F, 1.0F),
                      .uv        = Vector2f(0.0F, 0.0F),
                      .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
}

/// The corners of a rectangle, from (@p minX, @p minY) to (@p maxX, @p maxY).
struct ArmRectangle
{
    float minX{0.0F};
    float minY{0.0F};
    float maxX{0.0F};
    float maxY{0.0F};
};

/// addRectangle: the four corners counter-clockwise from the lower left, and the triangles
/// (0, 1, 2) and (0, 2, 3).
void addRectangle(Vertices& vertices, Indices& indices, const ArmRectangle& rectangle)
{
    const auto baseIndex = static_cast<std::uint32_t>(vertices.size());
    vertices.push_back(markerVertex(rectangle.minX, rectangle.minY));
    vertices.push_back(markerVertex(rectangle.maxX, rectangle.minY));
    vertices.push_back(markerVertex(rectangle.maxX, rectangle.maxY));
    vertices.push_back(markerVertex(rectangle.minX, rectangle.maxY));

    indices.push_back(baseIndex);
    indices.push_back(baseIndex + 1U);
    indices.push_back(baseIndex + 2U);
    indices.push_back(baseIndex);
    indices.push_back(baseIndex + 2U);
    indices.push_back(baseIndex + 3U);
}

}  // namespace

Mesh CameraPointOfInterestGenerator::create()
{
    Vertices vertices;
    Indices  indices;

    addRectangle(vertices, indices,
                 ArmRectangle{.minX = -kArmLength,
                              .minY = -kArmThickness * 0.5F,
                              .maxX = kArmLength,
                              .maxY = kArmThickness * 0.5F});
    addRectangle(vertices, indices,
                 ArmRectangle{.minX = -kArmThickness * 0.5F,
                              .minY = -kArmLength,
                              .maxX = kArmThickness * 0.5F,
                              .maxY = kArmLength});

    return {std::move(vertices), std::move(indices)};
}

}  // namespace QtRocket
