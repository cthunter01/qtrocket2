// SphereGenerator (Milestone 6, run 2, part G1): the counts, the poles and the normals of its
// meshes. The comparison with OpenRocket's whole sphere is tube_generators_golden_tests.cpp's
// (the primitive "sphere" of figure3d-meshes).

#include "QtRocket/figure3d/SphereGenerator.h"

#include <cmath>
#include <cstddef>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{
namespace
{

/// Whether every vertex of @p mesh lies at @p radius from the origin with its position's direction
/// as its normal, of the surface OUTSIDE, its texture coordinates within [0, 1].
[[nodiscard]] ::testing::AssertionResult isOnTheSphere(const Mesh& mesh, float radius)
{
    for (std::size_t i = 0; i < mesh.vertices().size(); ++i)
    {
        const MeshVertex& vertex = mesh.vertices()[i];
        Vector3f          direction;
        vertex.position.normalize(direction);
        if (std::abs(vertex.position.length() - radius) > 1e-6F ||
            std::abs(direction.dot(vertex.normal) - 1.0F) > 1e-6F ||
            vertex.surfaceId != surfaceIdValue(SurfaceId::OUTSIDE) || vertex.uv.x < 0.0F ||
            vertex.uv.x > 1.0F || vertex.uv.y < 0.0F || vertex.uv.y > 1.0F)
        {
            return ::testing::AssertionFailure() << "vertex " << i;
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(SphereGenerator, MakesAWholeSphereWithOneTriangleASectorAtEachPole)
{
    const Mesh mesh = SphereGenerator::create(0.5F, 16, 8);
    EXPECT_EQ(mesh.vertices().size(), static_cast<std::size_t>(9 * 17));
    // Two triangles a sector in every stack but the first and the last, one in those.
    EXPECT_EQ(mesh.indices().size(), static_cast<std::size_t>(3 * 16 * ((2 * 8) - 2)));
    EXPECT_TRUE(isOnTheSphere(mesh, 0.5F));
    // The first ring is the +z pole, the last the -z pole; the texture's v runs from 0 to 1.
    EXPECT_FLOAT_EQ(mesh.vertices().front().position.z, 0.5F);
    EXPECT_FLOAT_EQ(mesh.vertices().back().position.z, -0.5F);
    EXPECT_FLOAT_EQ(mesh.vertices().front().uv.y, 0.0F);
    EXPECT_FLOAT_EQ(mesh.vertices().back().uv.y, 1.0F);
    EXPECT_FLOAT_EQ(mesh.vertices().at(16).uv.x, 1.0F);
}

TEST(SphereGenerator, KeepsBothTrianglesOfAStackAtAClippedPole)
{
    // The rail button's screw head: the upper half (stack angles 0 to pi / 2), its bottom stack
    // ending at the equator with two triangles a sector.
    const Mesh mesh = SphereGenerator::create(0.004F, 18, 18, 0.0F, JomlMath::kPi / 2.0F, 0.0F,
                                              JomlMath::kPi * 2.0F);
    EXPECT_EQ(mesh.vertices().size(), static_cast<std::size_t>(19 * 19));
    EXPECT_EQ(mesh.indices().size(), static_cast<std::size_t>(3 * 18 * ((2 * 18) - 1)));
    EXPECT_TRUE(isOnTheSphere(mesh, 0.004F));
    EXPECT_NEAR(mesh.vertices().back().position.z, 0.0F, 1e-9F);

    // A band clipped at both ends.
    const Mesh band = SphereGenerator::create(1.0F, 8, 4, 0.5F, 2.5F, 0.0F, JomlMath::kPi * 2.0F);
    EXPECT_EQ(band.indices().size(), static_cast<std::size_t>(3 * 8 * 2 * 4));
}

TEST(SphereGenerator, ClampsTheStackAnglesAndGivesAnEmptyRangeTheWholeSphere)
{
    // A start below 0 is 0, an end beyond pi is pi; a start at or past the end makes the end pi.
    EXPECT_EQ(SphereGenerator::create(1.0F, 8, 4, -1.0F, 4.0F, 0.0F, JomlMath::kPi * 2.0F),
              SphereGenerator::create(1.0F, 8, 4));
    const Mesh fromEquator =
        SphereGenerator::create(1.0F, 8, 4, JomlMath::kPi / 2.0F, 0.1F, 0.0F, JomlMath::kPi * 2.0F);
    EXPECT_NEAR(fromEquator.vertices().front().position.z, 0.0F, 1e-7F);
    EXPECT_FLOAT_EQ(fromEquator.vertices().back().position.z, -1.0F);
}

TEST(SphereGenerator, GivesARangeOfNoSectorsTextureCoordinatesOfZero)
{
    // (sectorAngle - start) / 0 is NaN, which Java replaces with 0.
    const Mesh mesh = SphereGenerator::create(1.0F, 4, 4, 0.0F, JomlMath::kPi, 1.0F, 1.0F);
    for (const MeshVertex& vertex : mesh.vertices())
    {
        EXPECT_EQ(vertex.uv.x, 0.0F);
    }
}

}  // namespace
}  // namespace QtRocket
