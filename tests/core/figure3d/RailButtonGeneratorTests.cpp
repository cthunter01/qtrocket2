// RailButtonGenerator: its parts per variant (RailButtonGenerator.java:48-82: hasBase, hasInner,
// hasFlange, stepped, the screw), its layout along +y and QtRocket's fix of OpenRocket bug 114. No
// JUnit test of its own; the meshes themselves are compared with OpenRocket's in
// MassRailMotorGeneratorsGolden (the gui-pins family figure3d-meshes' cases rail-button*).

#include "QtRocket/figure3d/RailButtonGenerator.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/RailButton.h"

namespace QtRocket
{
namespace
{

/// A button of outer diameter 10 mm, inner 6 mm, total height 8 mm, base and flange 2 mm (the
/// gui-pins case rail-button's), with a screw of @p screwHeight.
[[nodiscard]] RailButton steppedButton(double screwHeight)
{
    RailButton button(0.01, 0.006, 0.008, 0.002, 0.002);
    button.setScrewHeight(screwHeight);
    return button;
}

/// The triangle @p t of @p mesh: (b - a) x (c - a) of its positions.
[[nodiscard]] Vector3f windingNormal(const Mesh& mesh, std::size_t t)
{
    const Vector3f& a = mesh.vertices().at(mesh.indices().at(3 * t)).position;
    const Vector3f& b = mesh.vertices().at(mesh.indices().at((3 * t) + 1)).position;
    const Vector3f& c = mesh.vertices().at(mesh.indices().at((3 * t) + 2)).position;
    Vector3f        ab(b);
    ab.sub(a);
    Vector3f ac(c);
    ac.sub(a);
    return ab.cross(ac);
}

/// The triangles of @p mesh whose three vertices lie in [@p first, @p first + @p count).
[[nodiscard]] std::vector<std::size_t> trianglesWithin(const Mesh& mesh, std::size_t first,
                                                       std::size_t count)
{
    std::vector<std::size_t>          triangles;
    const std::vector<std::uint32_t>& indices = mesh.indices();
    for (std::size_t t = 0; (3 * t) + 2 < indices.size(); ++t)
    {
        bool inside = true;
        for (std::size_t k = 0; k < 3; ++k)
        {
            const std::size_t index = indices.at((3 * t) + k);
            inside                  = inside && index >= first && index < first + count;
        }
        if (inside)
        {
            triangles.push_back(t);
        }
    }
    return triangles;
}

/// Whether every vertex in [@p first, @p first + @p count) of @p mesh has the normal (0, @p y, 0)
/// and lies at the height @p height (within 1e-9 m).
[[nodiscard]] bool isAnnulusAt(const Mesh& mesh, std::size_t first, std::size_t count, float y,
                               float height)
{
    for (std::size_t i = first; i < first + count; ++i)
    {
        const MeshVertex& vertex = mesh.vertices().at(i);
        if (vertex.normal != Vector3f(0.0F, y, 0.0F) ||
            std::abs(vertex.position.y - height) > 1e-9F)
        {
            return false;
        }
    }
    return true;
}

/// The y of the winding normals of @p triangles of @p mesh: all of the sign of @p sign.
[[nodiscard]] bool windingsHaveSign(const Mesh& mesh, const std::vector<std::size_t>& triangles,
                                    float sign)
{
    for (const std::size_t t : triangles)
    {
        if (windingNormal(mesh, t).y * sign <= 0.0F)
        {
            return false;
        }
    }
    return !triangles.empty();
}

TEST(RailButtonGenerator, MakesTheCapTheCylindersAndTheAnnuliOfASteppedButton)
{
    const RailButton button = steppedButton(0.0);
    // The bottom cap (S + 2 vertices, S triangles), the base (a hollow tube of wall 0 without
    // caps: 4 (S + 1), 4 S), the two annuli (2 (S + 1), 2 S each), the inner part and the flange
    // (filled tubes without caps: 2 (S + 1), 2 S each): 13 S + 14 vertices, 13 S triangles of the
    // SEGMENT count S.
    for (const auto& [quality, segments] :
         {std::pair{RenderQuality::LOW, 18U}, std::pair{RenderQuality::MEDIUM, 24U},
          std::pair{RenderQuality::HIGH, 32U}})
    {
        const Mesh mesh = RailButtonGenerator::create(button, quality);
        EXPECT_EQ(mesh.vertices().size(), (13U * segments) + 14U);
        EXPECT_EQ(mesh.indices().size(), 3U * 13U * segments);
    }
}

TEST(RailButtonGenerator, StacksTheButtonAlongYFromTheBodysSurface)
{
    const Mesh mesh = RailButtonGenerator::create(steppedButton(0.0), RenderQuality::LOW);
    EXPECT_EQ(mesh.boundsMin().y, 0.0F);
    EXPECT_FLOAT_EQ(mesh.boundsMax().y, 0.008F);
    EXPECT_NEAR(mesh.boundsMax().x, 0.005F, 1e-9F);
    EXPECT_NEAR(mesh.boundsMin().x, -0.005F, 1e-9F);
    // 18 segments: no vertex at a quarter turn, where z would reach the radius.
    EXPECT_LE(mesh.boundsMax().z, 0.005F);
    EXPECT_GT(mesh.boundsMax().z, 0.0049F);

    // The screw's hemisphere, squashed to its height, tops the flange.
    const Mesh screw = RailButtonGenerator::create(steppedButton(0.002), RenderQuality::LOW);
    EXPECT_FLOAT_EQ(screw.boundsMax().y, 0.010F);
    EXPECT_EQ(screw.boundsMin().y, 0.0F);
}

TEST(RailButtonGenerator, LeavesOutWhatTheButtonDoesNotHave)
{
    constexpr std::size_t kSegments = 18;
    constexpr std::size_t kRing     = kSegments + 1;

    // The hemisphere ((S + 1)^2 vertices, S (2 S - 1) triangles: no fan at its pole) and the disk
    // under it (S + 2, S).
    const Mesh screw = RailButtonGenerator::create(steppedButton(0.002), RenderQuality::LOW);
    EXPECT_EQ(screw.vertices().size(), (13 * kSegments) + 14 + (kRing * kRing) + kSegments + 2);
    EXPECT_EQ(screw.indices().size(),
              3 * ((13 * kSegments) + (kSegments * ((2 * kSegments) - 1)) + kSegments));

    // No base: no bottom cap, no base cylinder, no lower annulus.
    const RailButton noBase(0.01, 0.006, 0.008, 0.002, 0.0);
    const Mesh       noBaseMesh = RailButtonGenerator::create(noBase, RenderQuality::LOW);
    EXPECT_EQ(noBaseMesh.vertices().size(), 6 * kRing);
    EXPECT_EQ(noBaseMesh.indices().size(), 3 * (6 * kSegments));

    // No flange: no upper annulus, no flange.
    const RailButton noFlange(0.01, 0.006, 0.008, 0.0, 0.002);
    const Mesh       noFlangeMesh = RailButtonGenerator::create(noFlange, RenderQuality::LOW);
    EXPECT_EQ(noFlangeMesh.vertices().size(), kSegments + 2 + (8 * kRing));
    EXPECT_EQ(noFlangeMesh.indices().size(), 3 * (9 * kSegments));

    // No inner part (base and flange make the total height): the inner cylinder of height 0 is
    // built all the same, no annulus.
    const RailButton noInner(0.01, 0.006, 0.004, 0.002, 0.002);
    const Mesh       noInnerMesh = RailButtonGenerator::create(noInner, RenderQuality::LOW);
    EXPECT_EQ(noInnerMesh.vertices().size(), kSegments + 2 + (8 * kRing));
    EXPECT_EQ(noInnerMesh.indices().size(), 3 * (9 * kSegments));

    // Not stepped (equal diameters): no annulus.
    const RailButton unstepped(0.008, 0.008, 0.008, 0.002, 0.002);
    const Mesh       unsteppedMesh = RailButtonGenerator::create(unstepped, RenderQuality::LOW);
    EXPECT_EQ(unsteppedMesh.vertices().size(), kSegments + 2 + (8 * kRing));
    EXPECT_EQ(unsteppedMesh.indices().size(), 3 * (9 * kSegments));
}

/// QtRocket's fix of OpenRocket bug 114: the annulus under the flange, wound to face down, has the
/// normal (0, -1, 0); Java gives it (0, 1, 0), that of the annulus on top of the base, which faces
/// up.
TEST(RailButtonGenerator, TurnsTheAnnulusUnderTheFlangeDown)
{
    constexpr std::size_t kSegments = 18;
    constexpr std::size_t kRing     = kSegments + 1;
    const Mesh mesh = RailButtonGenerator::create(steppedButton(0.0), RenderQuality::LOW);

    // After the bottom cap and the base: the annulus on top of the base, at y = 2 mm.
    const std::size_t lower = (kSegments + 2) + (4 * kRing);
    EXPECT_TRUE(isAnnulusAt(mesh, lower, 2 * kRing, 1.0F, 0.002F));
    EXPECT_TRUE(windingsHaveSign(mesh, trianglesWithin(mesh, lower, 2 * kRing), 1.0F));

    // After the inner part: the annulus under the flange, at y = 6 mm.
    const std::size_t upper = lower + (2 * kRing) + (2 * kRing);
    EXPECT_TRUE(isAnnulusAt(mesh, upper, 2 * kRing, -1.0F, 0.006F));
    EXPECT_TRUE(windingsHaveSign(mesh, trianglesWithin(mesh, upper, 2 * kRing), -1.0F));
    EXPECT_EQ(trianglesWithin(mesh, upper, 2 * kRing).size(), 2 * kSegments);
}

}  // namespace
}  // namespace QtRocket
