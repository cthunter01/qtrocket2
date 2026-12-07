#include "QtRocket/figure3d/SphereGenerator.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// Java's Math.max(float, float), exact through double.
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

/// Java's Math.min(float, float), exact through double.
[[nodiscard]] float javaMinFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMin(static_cast<double>(a), static_cast<double>(b)));
}

/// Java's (float) Math.cos(angle) of a float angle.
[[nodiscard]] float cosOf(float angle) noexcept
{
    return static_cast<float>(std::cos(static_cast<double>(angle)));
}

/// Java's (float) Math.sin(angle) of a float angle.
[[nodiscard]] float sinOf(float angle) noexcept
{
    return static_cast<float>(std::sin(static_cast<double>(angle)));
}

/// Java's Float.isNaN(t) ? 0 : t, the texture coordinate of a range of 0.
[[nodiscard]] float zeroForNan(float t) noexcept
{
    return std::isnan(t) ? 0.0F : t;
}

/// The angles of the section after Java's checks.
struct SectionAngles
{
    float startStack{0.0F};
    float endStack{0.0F};
    float startSector{0.0F};
    float endSector{0.0F};
};

/// The vertices of the section: (stacks + 1) rings of (sectors + 1).
[[nodiscard]] std::vector<MeshVertex> sphereVertices(float radius, int sectors, int stacks,
                                                     const SectionAngles& angles)
{
    const float stackAngleRange  = angles.endStack - angles.startStack;
    const float sectorAngleRange = angles.endSector - angles.startSector;

    std::vector<MeshVertex> vertices;
    for (int i = 0; i <= stacks; ++i)
    {
        // The angle from the top pole to the bottom pole.
        const float stackAngle =
            angles.startStack +
            ((stackAngleRange / static_cast<float>(stacks)) * static_cast<float>(i));
        const float z  = radius * cosOf(stackAngle);
        const float xy = radius * sinOf(stackAngle);

        for (int j = 0; j <= sectors; ++j)
        {
            // The angle about the z axis.
            const float sectorAngle =
                angles.startSector +
                ((sectorAngleRange / static_cast<float>(sectors)) * static_cast<float>(j));
            const float x = xy * cosOf(sectorAngle);
            const float y = xy * sinOf(sectorAngle);

            const Vector3f position(x, y, z);
            const Vector3f normal = Vector3f(x, y, z).normalize();
            const Vector2f uv(zeroForNan((sectorAngle - angles.startSector) / sectorAngleRange),
                              zeroForNan((stackAngle - angles.startStack) / stackAngleRange));
            vertices.push_back(MeshVertex{.position  = position,
                                          .normal    = normal,
                                          .uv        = uv,
                                          .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)});
        }
    }
    return vertices;
}

/// The triangles of the section, without the degenerate halves of the bands at the poles.
[[nodiscard]] std::vector<std::uint32_t> sphereIndices(int sectors, int stacks,
                                                       const SectionAngles& angles)
{
    // Java: startStackAngleRad > 0.0001f, endStackAngleRad < Math.PI - 0.0001f (the float
    // widened to double against a double).
    const bool topClipped = angles.startStack > 0.0001F;
    const bool bottomClipped =
        static_cast<double>(angles.endStack) < std::numbers::pi - static_cast<double>(0.0001F);

    std::vector<std::uint32_t> indices;
    for (int i = 0; i < stacks; ++i)
    {
        // The current stack's first vertex, and the next stack's.
        int k1 = i * (sectors + 1);
        int k2 = k1 + sectors + 1;

        for (int j = 0; j < sectors; ++j, ++k1, ++k2)
        {
            if (i != 0 || topClipped)
            {
                indices.push_back(static_cast<std::uint32_t>(k1));
                indices.push_back(static_cast<std::uint32_t>(k2));
                indices.push_back(static_cast<std::uint32_t>(k1 + 1));
            }
            if (i != (stacks - 1) || bottomClipped)
            {
                indices.push_back(static_cast<std::uint32_t>(k1 + 1));
                indices.push_back(static_cast<std::uint32_t>(k2));
                indices.push_back(static_cast<std::uint32_t>(k2 + 1));
            }
        }
    }
    return indices;
}

}  // namespace

Mesh SphereGenerator::create(float radius, int sectors, int stacks, float startStackAngleRad,
                             float endStackAngleRad, float startSectorAngleRad,
                             float endSectorAngleRad)
{
    // Ensure valid angles.
    SectionAngles angles{.startStack  = javaMaxFloat(0.0F, startStackAngleRad),
                         .endStack    = javaMinFloat(JomlMath::kPi, endStackAngleRad),
                         .startSector = startSectorAngleRad,
                         .endSector   = endSectorAngleRad};
    if (angles.startStack >= angles.endStack)
    {
        // Ensure a valid range.
        angles.endStack = JomlMath::kPi;
    }
    return {sphereVertices(radius, sectors, stacks, angles),
            sphereIndices(sectors, stacks, angles)};
}

Mesh SphereGenerator::create(float radius, int sectors, int stacks)
{
    return create(radius, sectors, stacks, 0.0F, JomlMath::kPi, 0.0F, JomlMath::kPi * 2.0F);
}

}  // namespace QtRocket
