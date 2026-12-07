// MotorGenerator: its parts, texture strip, layout and QtRocket's fix of OpenRocket bug 113. No
// JUnit test of its own; the meshes themselves are compared with OpenRocket's in
// MassRailMotorGeneratorsGolden (the gui-pins family figure3d-meshes' case inner-tube-motor and
// every motor of the designs).

#include "QtRocket/figure3d/MotorGenerator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
namespace
{

/// Where the parts start in the vertex list of a motor of @p segments segments around: the body
/// (2 (S + 1)), the front cap (1 + 5 (S + 1)), the nozzle ring (4 (S + 1)) and the nozzle cone
/// (1 + 4 (S + 1)).
struct MotorParts
{
    std::size_t frontCap{0};
    std::size_t nozzleRing{0};
    std::size_t nozzleCone{0};
    std::size_t end{0};
};

[[nodiscard]] MotorParts motorParts(std::size_t segments)
{
    const std::size_t ring = segments + 1;
    MotorParts        parts;
    parts.frontCap   = 2 * ring;
    parts.nozzleRing = parts.frontCap + 1 + (5 * ring);
    parts.nozzleCone = parts.nozzleRing + (4 * ring);
    parts.end        = parts.nozzleCone + 1 + (4 * ring);
    return parts;
}

/// Whether every vertex in [@p first, @p last) of @p mesh has the normal @p normal.
[[nodiscard]] bool haveNormal(const Mesh& mesh, std::size_t first, std::size_t last,
                              const Vector3f& normal)
{
    for (std::size_t i = first; i < last; ++i)
    {
        if (mesh.vertices().at(i).normal != normal)
        {
            return false;
        }
    }
    return true;
}

/// Whether every vertex of the nozzle cone's rings (after its apex, [@p first + 1, @p last)) of
/// @p mesh has a unit normal facing aft (+x) and towards the axis: the cone's own.
[[nodiscard]] bool coneNormalsFaceAftAndInwards(const Mesh& mesh, std::size_t first,
                                                std::size_t last)
{
    for (std::size_t i = first + 1; i < last; ++i)
    {
        const MeshVertex& vertex = mesh.vertices().at(i);
        const float       radial =
            (vertex.normal.y * vertex.position.y) + (vertex.normal.z * vertex.position.z);
        if (!(vertex.normal.x > 0.0F) || !(radial < 0.0F) ||
            std::abs(vertex.normal.length() - 1.0F) > 1e-6F)
        {
            return false;
        }
    }
    return true;
}

/// Whether every vertex of @p mesh is of the surface OUTSIDE with its v on the strip, [0, 1].
[[nodiscard]] bool areOutsideOnTheStrip(const Mesh& mesh)
{
    return std::ranges::all_of(mesh.vertices(), [](const MeshVertex& vertex) {
        return vertex.surfaceId == surfaceIdValue(SurfaceId::OUTSIDE) && vertex.uv.y >= 0.0F &&
               vertex.uv.y <= 1.0F;
    });
}

TEST(MotorGenerator, MakesTheBodyTheCapTheNozzleRingAndTheConeOfEveryQuality)
{
    const auto motor = QtRocket::Test::motorC6();
    // 15 (S + 1) + 2 vertices and 24 S triangles of the COMPLEX count S.
    for (const auto& [quality, segments] :
         {std::pair{RenderQuality::LOW, 24U}, std::pair{RenderQuality::MEDIUM, 32U},
          std::pair{RenderQuality::HIGH, 48U}})
    {
        const Mesh mesh = MotorGenerator::create(*motor, quality);
        EXPECT_EQ(mesh.vertices().size(), (15U * (segments + 1U)) + 2U);
        EXPECT_EQ(mesh.indices().size(), 3U * 24U * segments);
    }
}

TEST(MotorGenerator, SpansTheMotorAboutTheOrigin)
{
    const auto motor = QtRocket::Test::motorC6();
    const Mesh mesh  = MotorGenerator::create(*motor, RenderQuality::LOW);
    // The C6's 70 mm and 18 mm.
    EXPECT_FLOAT_EQ(mesh.boundsMin().x, -0.035F);
    EXPECT_FLOAT_EQ(mesh.boundsMax().x, 0.035F);
    EXPECT_FLOAT_EQ(mesh.boundsMax().y, 0.009F);
    EXPECT_FLOAT_EQ(mesh.boundsMin().y, -0.009F);
    EXPECT_TRUE(areOutsideOnTheStrip(mesh));
}

TEST(MotorGenerator, DividesTheTextureStripAlongV)
{
    constexpr std::size_t kSegments = 24;
    const auto            motor     = QtRocket::Test::motorC6();
    const Mesh            mesh      = MotorGenerator::create(*motor, RenderQuality::LOW);
    const MotorParts      parts     = motorParts(kSegments);
    ASSERT_EQ(mesh.vertices().size(), parts.end);

    // The body: 0.125 at the back, 0.875 at the front.
    EXPECT_EQ(mesh.vertices().at(0).uv.y, 0.125F);
    EXPECT_EQ(mesh.vertices().at(1).uv.y, 0.875F);
    // The front cap: 1 at its centre, down to 0.875 at its edge.
    EXPECT_EQ(mesh.vertices().at(parts.frontCap).uv.y, 1.0F);
    EXPECT_FLOAT_EQ(mesh.vertices().at(parts.nozzleRing - 1).uv.y, 0.875F);
    // The nozzle ring: 0.1 at the mouth to 0.125 at the body.
    EXPECT_EQ(mesh.vertices().at(parts.nozzleRing).uv.y, 0.1F);
    EXPECT_FLOAT_EQ(mesh.vertices().at(parts.nozzleCone - 1).uv.y, 0.125F);
    // The cone: 0 at the apex, 5 % of the length forward of the back, to 0.1 at the mouth.
    EXPECT_EQ(mesh.vertices().at(parts.nozzleCone).uv.y, 0.0F);
    EXPECT_FLOAT_EQ(mesh.vertices().at(parts.nozzleCone).position.x, 0.035F - (0.07F * 0.05F));
    EXPECT_FLOAT_EQ(mesh.vertices().at(parts.end - 1).uv.y, 0.1F);

    // The front cap faces -x, the nozzle ring +x.
    EXPECT_TRUE(haveNormal(mesh, parts.frontCap, parts.nozzleRing, Vector3f(-1.0F, 0.0F, 0.0F)));
    EXPECT_TRUE(haveNormal(mesh, parts.nozzleRing, parts.nozzleCone, Vector3f(1.0F, 0.0F, 0.0F)));
}

/// QtRocket's fix of OpenRocket bug 113: the nozzle cone's ring vertices take the cone's own
/// normal, aft and towards the axis; Java's (r x a) x r gives (-1, 0, 0) on every ring, against the
/// cone's winding.
TEST(MotorGenerator, GivesTheNozzleConeItsOwnNormals)
{
    constexpr std::size_t kSegments = 24;
    const auto            motor     = QtRocket::Test::motorC6();
    const Mesh            mesh      = MotorGenerator::create(*motor, RenderQuality::LOW);
    const MotorParts      parts     = motorParts(kSegments);

    // The apex keeps (1, 0, 0).
    EXPECT_EQ(mesh.vertices().at(parts.nozzleCone).normal, Vector3f(1.0F, 0.0F, 0.0F));
    EXPECT_TRUE(coneNormalsFaceAftAndInwards(mesh, parts.nozzleCone, parts.end));
    EXPECT_FALSE(haveNormal(mesh, parts.nozzleCone + 1, parts.end, Vector3f(-1.0F, 0.0F, 0.0F)));
}

}  // namespace
}  // namespace QtRocket
