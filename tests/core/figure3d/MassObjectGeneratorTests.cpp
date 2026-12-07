// MassObjectGenerator: the port of OpenRocket's MassObjectGeneratorTest and the generator's counts,
// layout and QtRocket's fix of OpenRocket bug 106. The meshes themselves are compared with
// OpenRocket's in MassRailMotorGeneratorsGolden (the gui-pins family figure3d-meshes).

#include "QtRocket/figure3d/MassObjectGenerator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/MassComponent.h"

namespace QtRocket
{
namespace
{

/// The doubled area, squared, of every triangle of @p mesh as the Java test computes it with JOML:
/// (v1 - v0) x (v2 - v0), its lengthSquared() in float.
[[nodiscard]] std::vector<float> doubleAreasSquared(const Mesh& mesh)
{
    std::vector<float>                areas;
    const std::vector<MeshVertex>&    vertices = mesh.vertices();
    const std::vector<std::uint32_t>& indices  = mesh.indices();
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        const MeshVertex& v0 = vertices.at(indices.at(i));
        const MeshVertex& v1 = vertices.at(indices.at(i + 1));
        const MeshVertex& v2 = vertices.at(indices.at(i + 2));
        Vector3f          edge1(v1.position);
        edge1.sub(v0.position);
        Vector3f edge2(v2.position);
        edge2.sub(v0.position);
        areas.push_back(edge1.cross(edge2).lengthSquared());
    }
    return areas;
}

/// Whether every vertex of @p mesh is of the surface OUTSIDE with a radial unit normal (its x 0).
[[nodiscard]] bool areOutsideWithRadialUnitNormals(const Mesh& mesh)
{
    return std::ranges::all_of(mesh.vertices(), [](const MeshVertex& vertex) {
        return vertex.surfaceId == surfaceIdValue(SurfaceId::OUTSIDE) && vertex.normal.x == 0.0F &&
               std::abs(vertex.normal.length() - 1.0F) <= 1e-6F;
    });
}

/// Port of MassObjectGeneratorTest.collapsedTipsDoNotEmitDegenerateTriangles: a mass object of
/// length 0.20 and radius 0.03 on the axis (the mock's radial position and direction 0), at the
/// default quality (new RenderingConfiguration(): HIGH); every triangle's doubled area squared
/// above 1e-12f.
TEST(MassObjectGenerator, CollapsedTipsDoNotEmitDegenerateTriangles)
{
    const MassComponent massObject(0.20, 0.03, 0.0);
    const Mesh          mesh  = MassObjectGenerator::create(massObject, RenderQuality::HIGH);
    const auto          areas = doubleAreasSquared(mesh);
    ASSERT_FALSE(areas.empty());
    for (std::size_t i = 0; i < areas.size(); ++i)
    {
        EXPECT_GT(areas[i], 1.0e-12F) << "Triangle " << i << " must have non-zero area";
    }
}

TEST(MassObjectGenerator, MakesTheRingsOfEveryQuality)
{
    const MassComponent massObject(0.20, 0.03, 0.0);
    // (stacks + 1) (slices + 1) vertices and slices (2 stacks - 2) triangles: stacks the SEGMENT
    // count, slices the COMPLEX count.
    const Mesh low = MassObjectGenerator::create(massObject, RenderQuality::LOW);
    EXPECT_EQ(low.vertices().size(), 19U * 25U);
    EXPECT_EQ(low.indices().size(), 3U * 24U * ((2U * 18U) - 2U));
    const Mesh medium = MassObjectGenerator::create(massObject, RenderQuality::MEDIUM);
    EXPECT_EQ(medium.vertices().size(), 25U * 33U);
    EXPECT_EQ(medium.indices().size(), 3U * 32U * ((2U * 24U) - 2U));
    const Mesh high = MassObjectGenerator::create(massObject, RenderQuality::HIGH);
    EXPECT_EQ(high.vertices().size(), 1617U);
    EXPECT_EQ(high.indices().size(), 3U * 2976U);
}

TEST(MassObjectGenerator, SpansTheLengthAboutTheOriginWithRadialNormals)
{
    const MassComponent massObject(0.20, 0.03, 0.0);
    const Mesh          mesh = MassObjectGenerator::create(massObject, RenderQuality::LOW);

    EXPECT_FLOAT_EQ(mesh.boundsMin().x, -0.1F);
    EXPECT_FLOAT_EQ(mesh.boundsMax().x, 0.1F);
    EXPECT_NEAR(mesh.boundsMax().y, 0.03F, 1e-7F);
    EXPECT_NEAR(mesh.boundsMin().y, -0.03F, 1e-7F);

    EXPECT_TRUE(areOutsideWithRadialUnitNormals(mesh));
    // The first and the last ring collapse onto the axis at the ends.
    EXPECT_EQ(mesh.vertices().front().position.y, 0.0F);
    EXPECT_EQ(mesh.vertices().back().position.y, 0.0F);
    EXPECT_FLOAT_EQ(mesh.vertices().back().position.x, 0.1F);
    // u = i / slices, v = j / stacks.
    EXPECT_EQ(mesh.vertices().at(25).uv.x, 0.0F);
    EXPECT_EQ(mesh.vertices().at(25).uv.y, 1.0F / 18.0F);
    EXPECT_EQ(mesh.vertices().back().uv.x, 1.0F);
    EXPECT_EQ(mesh.vertices().back().uv.y, 1.0F);
}

/// QtRocket's fix of OpenRocket bug 106: an off-axis mass object is drawn on the side its radial
/// direction says. Mesh space is OpenRocket's frame with z negated, so a radial direction of pi / 2
/// (OpenRocket's +z) puts the object at mesh z = -radialPosition; Java's MassObjectGenerator puts
/// it at +radialPosition (mirrored).
TEST(MassObjectGenerator, PutsAnOffAxisObjectOnTheSideOfItsRadialDirection)
{
    MassComponent massObject(0.02, 0.008, 0.0);
    massObject.setRadialPosition(0.006);
    massObject.setRadialDirection(std::numbers::pi / 2.0);
    const Mesh mesh = MassObjectGenerator::create(massObject, RenderQuality::LOW);

    // The tips lie on the shape's axis.
    const Vector3f& tip = mesh.vertices().front().position;
    EXPECT_NEAR(tip.y, 0.0F, 1e-9F);
    EXPECT_FLOAT_EQ(tip.z, -0.006F);
    EXPECT_NEAR((mesh.boundsMin().z + mesh.boundsMax().z) / 2.0F, -0.006F, 1e-8F);

    // Radial direction 0 (OpenRocket's +y) is mesh +y.
    massObject.setRadialDirection(0.0);
    const Mesh up = MassObjectGenerator::create(massObject, RenderQuality::LOW);
    EXPECT_FLOAT_EQ(up.vertices().front().position.y, 0.006F);
    EXPECT_EQ(up.vertices().front().position.z, 0.0F);
}

}  // namespace
}  // namespace QtRocket
