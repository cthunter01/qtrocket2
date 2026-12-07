#include "QtRocket/figure3d/CPCaretGenerator.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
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
/// surface OUTSIDE (Java's new Vertex(new Vector3f(x, y, 0), normal, texCoords, 0)).
[[nodiscard]] MeshVertex caretVertex(float x, float y) noexcept
{
    return MeshVertex{.position  = Vector3f(x, y, 0.0F),
                      .normal    = Vector3f(0.0F, 0.0F, 1.0F),
                      .uv        = Vector2f(0.0F, 0.0F),
                      .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
}

/// The angle of the vertex @p i of @p segments: (float) i / segments * 2 * (float) Math.PI, in
/// float.
[[nodiscard]] float circleAngle(int i, int segments) noexcept
{
    return ((static_cast<float>(i) / static_cast<float>(segments)) * 2.0F) * JomlMath::kPi;
}

/// The vertex at @p angle on the circle of @p radius: ((float) Math.cos(angle) * radius,
/// (float) Math.sin(angle) * radius, 0), in float.
[[nodiscard]] MeshVertex circleVertex(float angle, float radius) noexcept
{
    return caretVertex(static_cast<float>(std::cos(static_cast<double>(angle))) * radius,
                       static_cast<float>(std::sin(static_cast<double>(angle))) * radius);
}

/// The index the next vertex of @p vertices gets.
[[nodiscard]] int nextIndex(const Vertices& vertices)
{
    return static_cast<int>(vertices.size());
}

/// Appends the triangle (a, b, c).
void addTriangle(Indices& indices, int a, int b, int c)
{
    indices.push_back(static_cast<std::uint32_t>(a));
    indices.push_back(static_cast<std::uint32_t>(b));
    indices.push_back(static_cast<std::uint32_t>(c));
}

/// generateRing: a ring from @p innerRadius to @p outerRadius, segments + 1 pairs of an outer and
/// an inner vertex (the first pair repeated at the end), each band of two triangles (v0, v2, v1)
/// and (v1, v2, v3).
void generateRing(Vertices& vertices, Indices& indices, float outerRadius, float innerRadius,
                  int segments)
{
    const int baseIndex = nextIndex(vertices);

    for (int i = 0; i <= segments; ++i)
    {
        const float angle = circleAngle(i, segments);
        vertices.push_back(circleVertex(angle, outerRadius));
        vertices.push_back(circleVertex(angle, innerRadius));
    }

    for (int i = 0; i < segments; ++i)
    {
        const int v0 = baseIndex + (i * 2);
        const int v1 = baseIndex + (i * 2) + 1;
        const int v2 = baseIndex + (i * 2) + 2;
        const int v3 = baseIndex + (i * 2) + 3;

        addTriangle(indices, v0, v2, v1);
        addTriangle(indices, v1, v2, v3);
    }
}

/// generateFilledCircle: a disc of @p radius, its centre and segments + 1 vertices on its rim,
/// joined by a fan.
void generateFilledCircle(Vertices& vertices, Indices& indices, float radius, int segments)
{
    const int baseIndex = nextIndex(vertices);

    // The centre vertex.
    vertices.push_back(caretVertex(0.0F, 0.0F));

    // The vertices on the rim.
    for (int i = 0; i <= segments; ++i)
    {
        vertices.push_back(circleVertex(circleAngle(i, segments), radius));
    }

    // The triangles.
    for (int i = 0; i < segments; ++i)
    {
        addTriangle(indices, baseIndex, baseIndex + i + 1, baseIndex + i + 2);
    }
}

}  // namespace

Mesh CPCaretGenerator::create(RenderQuality quality)
{
    Vertices vertices;
    Indices  indices;

    const int segments = RenderingConstants::segmentCount(quality);

    // The outer ring.
    generateRing(vertices, indices, kRadius, kRadius * 0.9F, segments);
    // The filled inner circle.
    generateFilledCircle(vertices, indices, kRadius * 0.75F, segments);

    return {std::move(vertices), std::move(indices)};
}

}  // namespace QtRocket
