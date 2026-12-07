#include "QtRocket/figure3d/RailButtonGenerator.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/RailButton.h"

namespace QtRocket
{

namespace
{

/// The vertices and indices of the button, built up part by part (Java's two lists).
struct CombinedMesh
{
    std::vector<MeshVertex>    vertices;
    std::vector<std::uint32_t> indices;

    /// The index the next vertex gets (vertices.size()).
    [[nodiscard]] std::uint32_t nextIndex() const
    {
        return static_cast<std::uint32_t>(vertices.size());
    }

    /// Appends the triangle (a, b, c).
    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        indices.push_back(a);
        indices.push_back(b);
        indices.push_back(c);
    }

    /// Appends every index of @p meshIndices plus @p offset (IntList.addAllOffset()).
    void addAllOffset(const std::vector<std::uint32_t>& meshIndices, std::uint32_t offset)
    {
        for (const std::uint32_t index : meshIndices)
        {
            indices.push_back(index + offset);
        }
    }
};

/// The cosine and sine of the angle of ring vertex @p i of @p segments: theta = (float) (2 pi i /
/// segments) in double, then (float) Math.cos(theta) and (float) Math.sin(theta) of it widened.
struct RingAngle
{
    float cos{0.0F};
    float sin{0.0F};
};

[[nodiscard]] RingAngle ringAngle(int i, int segments) noexcept
{
    const auto theta = static_cast<float>(((2.0 * std::numbers::pi) * static_cast<double>(i)) /
                                          static_cast<double>(segments));
    return {.cos = static_cast<float>(std::cos(static_cast<double>(theta))),
            .sin = static_cast<float>(std::sin(static_cast<double>(theta)))};
}

/// A vertex of the surface OUTSIDE (0).
[[nodiscard]] MeshVertex outsideVertex(const Vector3f& position, const Vector3f& normal,
                                       const Vector2f& uv) noexcept
{
    return MeshVertex{.position  = position,
                      .normal    = normal,
                      .uv        = uv,
                      .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
}

/// The disk closing the bottom of the base cylinder, facing -y (addBottomCap).
void addBottomCap(CombinedMesh& mesh, float outerRadius, int segments)
{
    const std::uint32_t ringVertexOffset = mesh.nextIndex();
    const Vector3f      normal(0.0F, -1.0F, 0.0F);

    mesh.vertices.push_back(
        outsideVertex(Vector3f(0.0F, 0.0F, 0.0F), normal, Vector2f(0.5F, 0.5F)));
    for (int i = 0; i <= segments; ++i)
    {
        const RingAngle angle = ringAngle(i, segments);
        const Vector3f  pOuter(outerRadius * angle.cos, 0.0F, outerRadius * angle.sin);
        mesh.vertices.push_back(outsideVertex(
            pOuter, normal, Vector2f((angle.cos * 0.5F) + 0.5F, (angle.sin * 0.5F) + 0.5F)));
    }

    for (int i = 0; i < segments; ++i)
    {
        const auto step = static_cast<std::uint32_t>(i);
        mesh.addTriangle(ringVertexOffset, ringVertexOffset + 1 + step,
                         ringVertexOffset + 1 + (step + 1));
    }
}

/// Adds @p subMesh (made along the x axis) turned +90 degrees about z onto the y axis, (x, y, z)
/// -> (-y, x, z) for the positions and the normals, and moved up by @p yTranslation
/// (addMeshToCombined).
void addMeshToCombined(CombinedMesh& mesh, const Mesh& subMesh, float yTranslation)
{
    const std::uint32_t vertexOffset = mesh.nextIndex();
    for (const MeshVertex& v : subMesh.vertices())
    {
        // Rotate +90 degrees around z to align the x-generated mesh with the y axis.
        Vector3f       rotatedPos(-v.position.y, v.position.x, v.position.z);
        const Vector3f rotatedNormal(-v.normal.y, v.normal.x, v.normal.z);

        // Translate along the y axis.
        const Vector3f newPos = rotatedPos.add(0.0F, yTranslation, 0.0F);
        mesh.vertices.push_back(MeshVertex{
            .position = newPos, .normal = rotatedNormal, .uv = v.uv, .surfaceId = v.surfaceId});
    }
    mesh.addAllOffset(subMesh.indices(), vertexOffset);
}

/// Stacks one cylinder of the button (TubeGenerator's, wall 0, no caps) on top of what is already
/// there, whose top is @p yOffset; returns the new top (addCylinder).
[[nodiscard]] float addCylinder(CombinedMesh& mesh, float radius, float height, int segments,
                                bool isFilled, float yOffset)
{
    const Mesh cylinder =
        TubeGenerator::create(radius, radius, 0.0F, height, segments, isFilled, false, false);
    addMeshToCombined(mesh, cylinder, yOffset + (height / 2.0F));
    return yOffset + height;
}

/// Fills the flat ring left between the inner and outer radius where the button steps in or out,
/// facing +y, or wound the other way round when @p reversedWinding (addAnnulus).
void addAnnulus(CombinedMesh& mesh, float outerRadius, float innerRadius, float yOffset,
                int segments, bool reversedWinding)
{
    const std::uint32_t ringVertexOffset = mesh.nextIndex();
    // QtRocket's fix of OpenRocket bug 114 (RailButtonGenerator.java:131; figure3d-meshes'
    // fixes.py): the annulus wound to face down (under the flange) has the normal (0, -1, 0), not
    // Java's (0, 1, 0) of every annulus.
    const Vector3f normal(0.0F, reversedWinding ? -1.0F : 1.0F, 0.0F);

    for (int i = 0; i <= segments; ++i)
    {
        const RingAngle angle = ringAngle(i, segments);
        mesh.vertices.push_back(
            outsideVertex(Vector3f(outerRadius * angle.cos, yOffset, outerRadius * angle.sin),
                          normal, Vector2f(0.0F, 0.0F)));
        mesh.vertices.push_back(
            outsideVertex(Vector3f(innerRadius * angle.cos, yOffset, innerRadius * angle.sin),
                          normal, Vector2f(0.0F, 0.0F)));
    }

    for (int i = 0; i < segments; ++i)
    {
        const auto          step = static_cast<std::uint32_t>(i);
        const std::uint32_t v1   = ringVertexOffset + (step * 2);
        const std::uint32_t v2   = ringVertexOffset + (step * 2) + 1;
        const std::uint32_t v3   = ringVertexOffset + ((step + 1) * 2);
        const std::uint32_t v4   = ringVertexOffset + ((step + 1) * 2) + 1;

        if (reversedWinding)
        {
            mesh.addTriangle(v2, v1, v3);
            mesh.addTriangle(v2, v3, v4);
        }
        else
        {
            mesh.addTriangle(v1, v2, v3);
            mesh.addTriangle(v2, v4, v3);
        }
    }
}

/// The hemispherical screw head on top of the button, whose top is @p yOffset, and the disk that
/// closes its underside (addScrew): SphereGenerator builds about the z axis, so the hemisphere is
/// turned onto +y, (x, y, z) -> (x, z, -y), and squashed to @p screwHeight, which need not be the
/// radius.
void addScrew(CombinedMesh& mesh, float outerRadius, float screwHeight, float yOffset, int segments)
{
    const Mesh hemisphereMesh = SphereGenerator::create(
        outerRadius, segments, segments, 0.0F, JomlMath::kPi / 2.0F, 0.0F, JomlMath::kPi * 2.0F);

    const std::uint32_t screwVertexOffset = mesh.nextIndex();
    for (const MeshVertex& v : hemisphereMesh.vertices())
    {
        const Vector3f rotatedPos(v.position.x, v.position.z, -v.position.y);
        Vector3f scaledPos(rotatedPos.x, (rotatedPos.y / outerRadius) * screwHeight, rotatedPos.z);
        const Vector3f finalPos = scaledPos.add(0.0F, yOffset, 0.0F);

        const Vector3f rotatedNormal(v.normal.x, v.normal.z, -v.normal.y);
        mesh.vertices.push_back(MeshVertex{
            .position = finalPos, .normal = rotatedNormal, .uv = v.uv, .surfaceId = v.surfaceId});
    }
    mesh.addAllOffset(hemisphereMesh.indices(), screwVertexOffset);

    const std::uint32_t capVertexOffset = mesh.nextIndex();
    const Vector3f      normal(0.0F, -1.0F, 0.0F);

    mesh.vertices.push_back(
        outsideVertex(Vector3f(0.0F, yOffset, 0.0F), normal, Vector2f(0.5F, 0.5F)));
    for (int i = 0; i <= segments; ++i)
    {
        const RingAngle angle = ringAngle(i, segments);
        const Vector3f  pOuter(outerRadius * angle.cos, yOffset, outerRadius * angle.sin);
        mesh.vertices.push_back(outsideVertex(
            pOuter, normal, Vector2f((angle.cos * 0.5F) + 0.5F, (angle.sin * 0.5F) + 0.5F)));
    }

    for (int i = 0; i < segments; ++i)
    {
        const auto step = static_cast<std::uint32_t>(i);
        mesh.addTriangle(capVertexOffset, capVertexOffset + 1 + (step + 1),
                         capVertexOffset + 1 + step);
    }
}

}  // namespace

Mesh RailButtonGenerator::create(const RailButton& railButton, RenderQuality quality)
{
    CombinedMesh mesh;

    const int segments = RenderingConstants::segmentCount(quality);

    const auto outerRadius = static_cast<float>(railButton.getOuterDiameter() / 2.0);
    const auto innerRadius = static_cast<float>(railButton.getInnerDiameter() / 2.0);
    const bool hasBase     = railButton.getBaseHeight() > 0.0;
    const bool hasInner    = railButton.getInnerHeight() > 0.0;
    const bool hasFlange   = railButton.getFlangeHeight() > 0.0;
    const bool stepped     = outerRadius > innerRadius;

    // The y of the top of whatever has been stacked so far.
    float currentYOffset = 0.0F;

    if (hasBase)
    {
        addBottomCap(mesh, outerRadius, segments);
        // Left unfilled because the cap above closes it.
        currentYOffset =
            addCylinder(mesh, outerRadius, static_cast<float>(railButton.getBaseHeight()), segments,
                        false, currentYOffset);
    }

    if (hasBase && hasInner && stepped)
    {
        addAnnulus(mesh, outerRadius, innerRadius, currentYOffset, segments, false);
    }

    const auto innerHeight = static_cast<float>(railButton.getInnerHeight());
    currentYOffset = addCylinder(mesh, innerRadius, innerHeight, segments, true, currentYOffset);

    if (hasFlange && hasInner && stepped)
    {
        addAnnulus(mesh, outerRadius, innerRadius, currentYOffset, segments, true);
    }

    if (hasFlange)
    {
        currentYOffset =
            addCylinder(mesh, outerRadius, static_cast<float>(railButton.getFlangeHeight()),
                        segments, true, currentYOffset);
    }

    if (railButton.getScrewHeight() > 0.0)
    {
        addScrew(mesh, outerRadius, static_cast<float>(railButton.getScrewHeight()), currentYOffset,
                 segments);
    }

    return {std::move(mesh.vertices), std::move(mesh.indices)};
}

}  // namespace QtRocket
