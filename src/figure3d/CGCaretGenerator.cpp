#include "QtRocket/figure3d/CGCaretGenerator.h"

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

/// (float) Math.cos(angle) * radius, in float.
[[nodiscard]] float cosTimes(float angle, float radius) noexcept
{
    return static_cast<float>(std::cos(static_cast<double>(angle))) * radius;
}

/// (float) Math.sin(angle) * radius, in float.
[[nodiscard]] float sinTimes(float angle, float radius) noexcept
{
    return static_cast<float>(std::sin(static_cast<double>(angle))) * radius;
}

/// A quarter's angle: startAngle + (float) i / segments * (float) Math.PI / 2f, in float.
[[nodiscard]] float quarterAngle(float startAngle, int i, int segments) noexcept
{
    return startAngle +
           (((static_cast<float>(i) / static_cast<float>(segments)) * JomlMath::kPi) / 2.0F);
}

/// The ring's angle: (float) i / segments * 2 * (float) Math.PI, in float.
[[nodiscard]] float ringAngle(int i, int segments) noexcept
{
    return ((static_cast<float>(i) / static_cast<float>(segments)) * 2.0F) * JomlMath::kPi;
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

/// Appends the two triangles (v0, v2, v1) and (v1, v2, v3) of the band between the pairs i and
/// i + 1 of outer and inner vertices from @p baseIndex.
void addBandQuad(Indices& indices, int baseIndex, int i)
{
    const int v0 = baseIndex + (i * 2);
    const int v1 = baseIndex + (i * 2) + 1;
    const int v2 = baseIndex + (i * 2) + 2;
    const int v3 = baseIndex + (i * 2) + 3;

    addTriangle(indices, v0, v2, v1);
    addTriangle(indices, v1, v2, v3);
}

/// generatePieSlice: a quarter disc of @p radius from @p startAngle, its centre and segments + 1
/// vertices on the rim, joined by a fan.
void generatePieSlice(Vertices& vertices, Indices& indices, float radius, int segments,
                      float startAngle)
{
    const int baseIndex = nextIndex(vertices);

    // The centre vertex.
    vertices.push_back(caretVertex(0.0F, 0.0F));

    // The vertices on the rim.
    for (int i = 0; i <= segments; ++i)
    {
        const float angle = quarterAngle(startAngle, i, segments);
        vertices.push_back(caretVertex(cosTimes(angle, radius), sinTimes(angle, radius)));
    }

    // The triangles.
    for (int i = 0; i < segments; ++i)
    {
        addTriangle(indices, baseIndex, baseIndex + i + 1, baseIndex + i + 2);
    }
}

/// generateQuarterAnnulus: the border of a quarter, from radius * (1 - borderThicknessRatio) to
/// @p radius from @p startAngle, segments + 1 pairs of an outer and an inner vertex.
void generateQuarterAnnulus(Vertices& vertices, Indices& indices, float radius,
                            float borderThicknessRatio, int segments, float startAngle)
{
    const int   baseIndex   = nextIndex(vertices);
    const float innerRadius = radius * (1.0F - borderThicknessRatio);

    for (int i = 0; i <= segments; ++i)
    {
        const float angle = quarterAngle(startAngle, i, segments);
        vertices.push_back(caretVertex(cosTimes(angle, radius), sinTimes(angle, radius)));
        vertices.push_back(caretVertex(cosTimes(angle, innerRadius), sinTimes(angle, innerRadius)));
    }

    for (int i = 0; i < segments; ++i)
    {
        addBandQuad(indices, baseIndex, i);
    }
}

/// generateRing: a ring from @p innerRadius to @p outerRadius all the way round, segments + 1
/// pairs of an outer and an inner vertex (the first pair repeated at the end).
void generateRing(Vertices& vertices, Indices& indices, float outerRadius, float innerRadius,
                  int segments)
{
    const int baseIndex = nextIndex(vertices);

    for (int i = 0; i <= segments; ++i)
    {
        const float angle = ringAngle(i, segments);
        vertices.push_back(caretVertex(cosTimes(angle, outerRadius), sinTimes(angle, outerRadius)));
        vertices.push_back(caretVertex(cosTimes(angle, innerRadius), sinTimes(angle, innerRadius)));
    }

    for (int i = 0; i < segments; ++i)
    {
        addBandQuad(indices, baseIndex, i);
    }
}

}  // namespace

Mesh CGCaretGenerator::create(RenderQuality quality)
{
    Vertices vertices;
    Indices  indices;

    const int segments = RenderingConstants::segmentCount(quality);

    // 1. The lower-left quarter.
    generatePieSlice(vertices, indices, kRadius, segments, JomlMath::kPi);
    generateQuarterAnnulus(vertices, indices, kRadius, kBorderThicknessRatio, segments,
                           JomlMath::kPi);

    // 2. The top-right quarter.
    generatePieSlice(vertices, indices, kRadius, segments, 0.0F);
    generateQuarterAnnulus(vertices, indices, kRadius, kBorderThicknessRatio, segments, 0.0F);

    // 3. The ring round the centre.
    generateRing(vertices, indices, kRadius, kRadius * 0.9F, segments * 2);

    return {std::move(vertices), std::move(indices)};
}

}  // namespace QtRocket
