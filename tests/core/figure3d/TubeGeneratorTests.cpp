// TubeGenerator (Milestone 6, run 2, part G1): the ports of OpenRocket's TubeGeneratorTest, the
// counts of its meshes, and QtRocket's fixes of OpenRocket's bugs 109, 110 and 112 by their rules
// (tools/openrocket-gui-pins/figure3d-meshes/fixes.py). The comparisons with OpenRocket's meshes
// are tube_generators_golden_tests.cpp's.

#include "QtRocket/figure3d/TubeGenerator.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

/// TubeGeneratorTest.EPSILON.
constexpr float kEpsilon = 1.0e-5F;

using RadiusPoint = TubeGenerator::RadiusPoint;
using Shoulder    = TubeGenerator::Shoulder;

/// TubeGeneratorTest.createTubeWithShoulders(): a tube of radius 0.05 m, 0.30 m long, walls of
/// 2 mm, 16 segments, with a shoulder of 0.05 m, radius 0.04 m, 2 mm thick at each end.
[[nodiscard]] Mesh createTubeWithShoulders(bool capped)
{
    const std::array<RadiusPoint, 2> profile{
        {{.position = 0.0F, .radius = 0.05F}, {.position = 1.0F, .radius = 0.05F}}};
    const Shoulder shoulder{.length = 0.05, .radius = 0.04, .thickness = 0.002, .isCapped = capped};
    return TubeGenerator::create(profile, 0.002F, 0.30F, 16, false, shoulder, shoulder);
}

/// TubeGeneratorTest.assertIndexedSurfaceAt(): an indexed vertex of the surface @p surfaceId at
/// x = @p expectedX (within EPSILON, in float).
[[nodiscard]] ::testing::AssertionResult indexedSurfaceAt(const Mesh& mesh, SurfaceId surfaceId,
                                                          float expectedX)
{
    for (const std::uint32_t index : mesh.indices())
    {
        const MeshVertex& vertex = mesh.vertices().at(index);
        if (vertex.surfaceId == surfaceIdValue(surfaceId) &&
            std::abs(vertex.position.x - expectedX) < kEpsilon)
        {
            return ::testing::AssertionSuccess();
        }
    }
    return ::testing::AssertionFailure()
           << "No indexed surface " << surfaceIdValue(surfaceId) << " at x=" << expectedX;
}

/// TubeGeneratorTest.assertIndicesReferenceExistingVertices().
[[nodiscard]] ::testing::AssertionResult indicesReferenceExistingVertices(const Mesh& mesh)
{
    for (const std::uint32_t index : mesh.indices())
    {
        if (index >= mesh.vertices().size())
        {
            return ::testing::AssertionFailure() << "Index " << index << " outside vertex range 0.."
                                                 << mesh.vertices().size() - 1;
        }
    }
    return ::testing::AssertionSuccess();
}

/// The winding normal of triangle @p t of @p mesh: (b - a) x (c - a).
[[nodiscard]] Vector3f windingOf(const Mesh& mesh, std::size_t t)
{
    const Vector3f& a = mesh.vertices().at(mesh.indices().at(3 * t)).position;
    const Vector3f& b = mesh.vertices().at(mesh.indices().at((3 * t) + 1)).position;
    const Vector3f& c = mesh.vertices().at(mesh.indices().at((3 * t) + 2)).position;
    Vector3f        ab;
    Vector3f        ac;
    b.sub(a, ab);
    c.sub(a, ac);
    return ab.cross(ac);
}

/// The triangles of @p mesh whose vertices are all of @p surface and whose winding is not
/// degenerate, that face against their first vertex's normal.
[[nodiscard]] std::vector<std::size_t> trianglesAgainstTheirNormals(const Mesh& mesh,
                                                                    SurfaceId   surface)
{
    std::vector<std::size_t> against;
    for (std::size_t t = 0; t < mesh.indices().size() / 3; ++t)
    {
        const MeshVertex& a = mesh.vertices().at(mesh.indices().at(3 * t));
        if (a.surfaceId != surfaceIdValue(surface))
        {
            continue;
        }
        const Vector3f winding = windingOf(mesh, t);
        if (winding.length() > 1e-12F && winding.dot(a.normal) < 0.0F)
        {
            against.push_back(t);
        }
    }
    return against;
}

/// The vertices of @p mesh of @p surface.
[[nodiscard]] std::vector<MeshVertex> verticesOf(const Mesh& mesh, SurfaceId surface)
{
    std::vector<MeshVertex> vertices;
    for (const MeshVertex& vertex : mesh.vertices())
    {
        if (vertex.surfaceId == surfaceIdValue(surface))
        {
            vertices.push_back(vertex);
        }
    }
    return vertices;
}

/// Port of TubeGeneratorTest.hollowTubeUsesSurfaceIdIndices: a hollow tube identifies its outer
/// wall, inner wall, and both end surfaces.
TEST(TubeGenerator, HollowTubeUsesSurfaceIdIndices)
{
    const Mesh mesh = TubeGenerator::create(0.05F, 0.05F, 0.002F, 0.3F, 16, false);

    std::set<std::int32_t> seen;
    for (const MeshVertex& vertex : mesh.vertices())
    {
        seen.insert(vertex.surfaceId);
        EXPECT_TRUE(vertex.surfaceId >= 0 && vertex.surfaceId <= surfaceIdValue(SurfaceId::EDGE))
            << "Surface ID should be a small bit index, got " << vertex.surfaceId;
    }

    EXPECT_TRUE(seen.contains(surfaceIdValue(SurfaceId::OUTSIDE)))
        << "outer wall vertices expected";
    EXPECT_TRUE(seen.contains(surfaceIdValue(SurfaceId::INSIDE))) << "inner wall vertices expected";
    EXPECT_TRUE(seen.contains(surfaceIdValue(SurfaceId::FORE))) << "fore end vertices expected";
    EXPECT_TRUE(seen.contains(surfaceIdValue(SurfaceId::AFT))) << "aft end vertices expected";
}

/// Port of TubeGeneratorTest.uncappedShouldersKeepTheirFreeEndRingCaps.
TEST(TubeGenerator, UncappedShouldersKeepTheirFreeEndRingCaps)
{
    const Mesh mesh = createTubeWithShoulders(false);

    EXPECT_TRUE(indexedSurfaceAt(mesh, SurfaceId::FORE, -0.20F));
    EXPECT_TRUE(indexedSurfaceAt(mesh, SurfaceId::AFT, 0.20F));
    EXPECT_TRUE(indicesReferenceExistingVertices(mesh));
}

/// Port of TubeGeneratorTest.cappedShouldersGenerateFilledFreeEnds.
TEST(TubeGenerator, CappedShouldersGenerateFilledFreeEnds)
{
    const Mesh mesh = createTubeWithShoulders(true);

    EXPECT_TRUE(indexedSurfaceAt(mesh, SurfaceId::FORE, -0.20F));
    EXPECT_TRUE(indexedSurfaceAt(mesh, SurfaceId::AFT, 0.20F));
    EXPECT_TRUE(indicesReferenceExistingVertices(mesh));
}

TEST(TubeGenerator, MakesAHollowTubeOf12NPlus4VerticesAnd8NTriangles)
{
    // The meshes scout's counts (REPORT.txt 2.1): two rings of 2 (n + 1) vertices, two ring caps
    // of 4 n vertices; walls of 4 n and caps of 4 n triangles.
    for (const int n : {16, 24, 48})
    {
        const Mesh mesh = TubeGenerator::create(0.02F, 0.002F, 0.1F, n, false);
        EXPECT_EQ(mesh.vertices().size(), static_cast<std::size_t>((12 * n) + 4)) << n;
        EXPECT_EQ(mesh.indices().size(), static_cast<std::size_t>(3 * 8 * n)) << n;
    }
}

TEST(TubeGenerator, MakesAFilledTubeOf4NPlus6VerticesAnd4NTriangles)
{
    for (const int n : {16, 24, 48})
    {
        const Mesh mesh = TubeGenerator::create(0.02F, 0.002F, 0.1F, n, true);
        EXPECT_EQ(mesh.vertices().size(), static_cast<std::size_t>((4 * n) + 6)) << n;
        EXPECT_EQ(mesh.indices().size(), static_cast<std::size_t>(3 * 4 * n)) << n;
    }
}

TEST(TubeGenerator, PutsTheWallsBetweenMinusAndPlusHalfTheLength)
{
    const Mesh mesh = TubeGenerator::create(0.02F, 0.03F, 0.0F, 0.1F, 24, true);
    EXPECT_FLOAT_EQ(mesh.boundsMin().x, -0.05F);
    EXPECT_FLOAT_EQ(mesh.boundsMax().x, 0.05F);
    EXPECT_FLOAT_EQ(mesh.boundsMax().y, 0.03F);
    // The seam is duplicated (at the angles 0 and (float) 2 pi, whose sine is not 0 in float): u
    // runs from 1 to 0 around a ring, v from 1 at the fore end to 0.
    const MeshVertex& first = mesh.vertices().front();
    const MeshVertex& seam  = mesh.vertices().at(24);
    EXPECT_EQ(first.position.x, seam.position.x);
    EXPECT_EQ(first.position.y, seam.position.y);
    EXPECT_NEAR(first.position.z, seam.position.z, 1e-8F);
    EXPECT_FLOAT_EQ(first.uv.x, 1.0F);
    EXPECT_FLOAT_EQ(seam.uv.x, 0.0F);
    EXPECT_FLOAT_EQ(first.uv.y, 1.0F);
    EXPECT_FLOAT_EQ(mesh.vertices().at(25).uv.y, 0.0F);
}

TEST(TubeGenerator, CapsOnlyTheEndsItIsAskedToAndOfARadiusAboveZero)
{
    // The rail buttons' cylinders: no cap at all.
    const Mesh open = TubeGenerator::create(0.01F, 0.01F, 0.0F, 0.02F, 18, false, false, false);
    EXPECT_EQ(open.vertices().size(), static_cast<std::size_t>(4 * 19));
    EXPECT_TRUE(verticesOf(open, SurfaceId::FORE).empty());
    EXPECT_TRUE(verticesOf(open, SurfaceId::AFT).empty());

    // A cone to a point: no cap at its tip.
    const Mesh cone = TubeGenerator::create(0.04F, 0.0F, 0.0F, 0.2F, 24, true);
    EXPECT_EQ(verticesOf(cone, SurfaceId::FORE).size(), 26U);
    EXPECT_TRUE(verticesOf(cone, SurfaceId::AFT).empty());
}

TEST(TubeGenerator, ClampsAWallThickerThanTheRadiusToTheAxis)
{
    // OpenRocket logs a warning here (TubeGenerator.java:332); QtRocket clamps silently.
    const Mesh mesh = TubeGenerator::create(0.01F, 0.05F, 0.1F, 16, false);
    for (const MeshVertex& vertex : verticesOf(mesh, SurfaceId::INSIDE))
    {
        EXPECT_EQ(vertex.position.y, 0.0F);
        EXPECT_EQ(vertex.position.z, 0.0F);
    }
}

TEST(TubeGenerator, RefusesAProfileOfOnePoint)
{
    const std::array<RadiusPoint, 1> profile{{{.position = 0.0F, .radius = 0.05F}}};
    EXPECT_THROW(static_cast<void>(TubeGenerator::create(profile, 0.002F, 0.3F, 16, false,
                                                         std::nullopt, std::nullopt)),
                 BugError);
}

TEST(TubeGenerator, SortsTheProfileByPosition)
{
    const std::array<RadiusPoint, 3> sorted{{{.position = 0.0F, .radius = 0.01F},
                                             {.position = 0.5F, .radius = 0.02F},
                                             {.position = 1.0F, .radius = 0.015F}}};
    const std::array<RadiusPoint, 3> shuffled{{sorted[2], sorted[0], sorted[1]}};
    EXPECT_EQ(TubeGenerator::create(sorted, 0.001F, 0.1F, 16, false, std::nullopt, std::nullopt),
              TubeGenerator::create(shuffled, 0.001F, 0.1F, 16, false, std::nullopt, std::nullopt));
}

/// Java's wall normal at a ring of slope @p slope and angle index @p j of @p n:
/// normalize(slope, cos, sin) (TubeGenerator.java:390; the inside's is the same with -slope and
/// the radial part negated).
[[nodiscard]] Vector3f javaWallNormal(float slope, std::size_t j, int n, bool outside)
{
    const auto theta = static_cast<float>(2.0 * std::numbers::pi * static_cast<double>(j) /
                                          static_cast<double>(n));
    const auto cos   = static_cast<float>(std::cos(static_cast<double>(theta)));
    const auto sin   = static_cast<float>(std::sin(static_cast<double>(theta)));
    return outside ? Vector3f(slope, cos, sin).normalize()
                   : Vector3f(-slope, -cos, -sin).normalize();
}

/// The differences between the wall normals of the ring @p ring of @p mesh (a profile of @p n
/// segments, hollow or not) and Java's of the average slope @p slope (outside) and
/// @p innerSlope (inside) with their x negated (QtRocket's fix of OpenRocket bug 109).
[[nodiscard]] std::vector<std::string> wallNormalDifferences(const Mesh& mesh, std::size_t ring,
                                                             int n, bool hollow, float slope,
                                                             float innerSlope)
{
    std::vector<std::string> out;
    const std::size_t        step   = hollow ? 2 : 1;
    const std::size_t        offset = ring * step * static_cast<std::size_t>(n + 1);
    for (std::size_t j = 0; std::cmp_less_equal(j, n); ++j)
    {
        for (std::size_t side = 0; side < step; ++side)
        {
            const MeshVertex& vertex  = mesh.vertices().at(offset + (j * step) + side);
            const bool        outside = side == 0;
            const Vector3f    java    = javaWallNormal(outside ? slope : innerSlope, j, n, outside);
            if (vertex.normal.x != -java.x || vertex.normal.y != java.y ||
                vertex.normal.z != java.z)
            {
                out.push_back(
                    std::format("ring {} vertex {} side {}: ({}, {}, {}), Java's ({}, "
                                "{}, {})",
                                ring, j, side, vertex.normal.x, vertex.normal.y, vertex.normal.z,
                                java.x, java.y, java.z));
            }
        }
    }
    return out;
}

TEST(TubeGenerator, GivesTheWallsTheOutwardNormalsOfTheProfileByTheFixOfBug109)
{
    // QtRocket's fix of OpenRocket bug 109: the outward normal of r(x) is (-dr/dx, cos, sin).
    // A cone widening aft, dr/dx = 0.2: the outer normals point forward (x < 0), the inner ones
    // aft (x > 0); Java's (TubeGenerator.java:390, 397) have the other axial sign. QtRocket's is
    // Java's normalized normal with its x negated, exactly.
    const Mesh  mesh       = TubeGenerator::create(0.01F, 0.03F, 0.002F, 0.1F, 16, false);
    const float slope      = (0.03F - 0.01F) / ((1.0F - 0.0F) * 0.1F);
    const float innerSlope = ((0.03F - 0.002F) - (0.01F - 0.002F)) / ((1.0F - 0.0F) * 0.1F);
    for (const std::size_t ring : {0U, 1U})
    {
        EXPECT_EQ(wallNormalDifferences(mesh, ring, 16, true, slope, innerSlope),
                  std::vector<std::string>{});
    }
    for (const MeshVertex& vertex : verticesOf(mesh, SurfaceId::OUTSIDE))
    {
        EXPECT_LT(vertex.normal.x, 0.0F);
    }
    EXPECT_TRUE(trianglesAgainstTheirNormals(mesh, SurfaceId::OUTSIDE).empty());
    EXPECT_TRUE(trianglesAgainstTheirNormals(mesh, SurfaceId::INSIDE).empty());
}

TEST(TubeGenerator, NegatesTheAxialPartOfJavasNormalOfTheAverageSlopeByTheFixOfBug109)
{
    // A curved profile: at a middle point the normal takes the mean of the two sections' slopes.
    const std::array<RadiusPoint, 3> profile{{{.position = 0.0F, .radius = 0.0F},
                                              {.position = 0.5F, .radius = 0.02F},
                                              {.position = 1.0F, .radius = 0.025F}}};
    const Mesh                       mesh =
        TubeGenerator::create(profile, 0.0F, 0.08F, 8, true, std::nullopt, std::nullopt);
    const float first  = (0.02F - 0.0F) / ((0.5F - 0.0F) * 0.08F);
    const float second = (0.025F - 0.02F) / ((1.0F - 0.5F) * 0.08F);
    EXPECT_EQ(wallNormalDifferences(mesh, 0, 8, false, first, 0.0F), std::vector<std::string>{});
    EXPECT_EQ(wallNormalDifferences(mesh, 1, 8, false, (first + second) / 2.0F, 0.0F),
              std::vector<std::string>{});
    EXPECT_EQ(wallNormalDifferences(mesh, 2, 8, false, second, 0.0F), std::vector<std::string>{});
}

/// The differences between the vertices of @p mesh of the surface @p surface and a cap at x =
/// @p x with the normal @p normal.
[[nodiscard]] std::vector<std::string> capDifferences(const Mesh& mesh, SurfaceId surface, float x,
                                                      const Vector3f& normal)
{
    std::vector<std::string> out;
    for (const MeshVertex& vertex : verticesOf(mesh, surface))
    {
        if (vertex.position.x != x || vertex.normal != normal)
        {
            out.push_back(std::format("a vertex at x {} with the normal ({}, {}, {})",
                                      vertex.position.x, vertex.normal.x, vertex.normal.y,
                                      vertex.normal.z));
        }
    }
    return out;
}

/// The differences between the last @p n triangles of @p mesh and the fan (centre, centre + 1 + i,
/// centre + 2 + i) wound to face +x.
[[nodiscard]] std::vector<std::string> aftFanDifferences(const Mesh& mesh, std::uint32_t centre,
                                                         std::size_t n)
{
    std::vector<std::string> out;
    const std::size_t        first = (mesh.indices().size() / 3) - n;
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::size_t   t      = first + i;
        const auto          offset = static_cast<std::uint32_t>(i);
        const std::uint32_t a      = mesh.indices().at(3 * t);
        const std::uint32_t b      = mesh.indices().at((3 * t) + 1);
        const std::uint32_t c      = mesh.indices().at((3 * t) + 2);
        if (a != centre || b != centre + 1 + offset || c != centre + 2 + offset ||
            windingOf(mesh, t).x <= 0.0F)
        {
            out.push_back(std::format("triangle {}: ({}, {}, {})", t, a, b, c));
        }
    }
    return out;
}

TEST(TubeGenerator, TurnsAFilledTubesAftCapAftByTheFixOfBug110)
{
    // QtRocket's fix of OpenRocket bug 110: the aft cap of a filled profile faces aft (normal +x,
    // surface AFT, the triangles (centre, i, i + 1)); Java makes it a fore cap at x = +L/2
    // (TubeGenerator.java:448), which back-face culling hides from behind.
    const Mesh mesh = TubeGenerator::create(0.02F, 0.0F, 0.1F, 24, true);
    EXPECT_EQ(verticesOf(mesh, SurfaceId::AFT).size(), 26U);
    EXPECT_EQ(capDifferences(mesh, SurfaceId::AFT, 0.05F, Vector3f(1.0F, 0.0F, 0.0F)),
              std::vector<std::string>{});
    EXPECT_EQ(capDifferences(mesh, SurfaceId::FORE, -0.05F, Vector3f(-1.0F, 0.0F, 0.0F)),
              std::vector<std::string>{});
    // The aft cap's centre is vertex 2 (n + 1) + (n + 2), its triangles the last n.
    EXPECT_EQ(aftFanDifferences(mesh, (2 * 25) + 26, 24), std::vector<std::string>{});
    EXPECT_TRUE(trianglesAgainstTheirNormals(mesh, SurfaceId::AFT).empty());
    EXPECT_TRUE(trianglesAgainstTheirNormals(mesh, SurfaceId::FORE).empty());
}

/// The x of the normals of the inner connector plates of @p mesh (a hollow profile with
/// shoulders), in order: its INSIDE vertices with a normal along x.
[[nodiscard]] std::vector<float> innerPlateNormalsOf(const Mesh& mesh)
{
    std::vector<float> normals;
    for (const MeshVertex& vertex : verticesOf(mesh, SurfaceId::INSIDE))
    {
        if (vertex.normal.y == 0.0F && vertex.normal.z == 0.0F)
        {
            normals.push_back(vertex.normal.x);
        }
    }
    return normals;
}

/// @p count normals of @p x, then @p count2 of @p x2.
[[nodiscard]] std::vector<float> plateNormals(std::size_t count, float x, std::size_t count2 = 0,
                                              float x2 = 0.0F)
{
    std::vector<float> normals(count, x);
    normals.resize(count + count2, x2);
    return normals;
}

TEST(TubeGenerator, TurnsTheShouldersInnerStepWithItsWindingByTheFixOfBug112)
{
    // QtRocket's fix of OpenRocket bug 112: the inner plate between a hollow profile and its
    // shoulder has the normal ((isFore == (tubeInnerR >= shoulderInnerR)) ? 1 : -1, 0, 0); Java's
    // (isFore ? 1 : -1, 0, 0) (TubeGenerator.java:242) faces against the winding where the
    // shoulder's inner radius exceeds the tube's.
    const std::array<RadiusPoint, 2> profile{
        {{.position = 0.0F, .radius = 0.02F}, {.position = 1.0F, .radius = 0.03F}}};
    // A wall of 4 mm: the tube's inner radii 16 and 26 mm, the fore shoulder's 17 mm (above), the
    // aft shoulder's 26.5 mm (above): the fore plate (4 n vertices) faces aft and the aft plate
    // forward, Java's the other way.
    const Shoulder fore{.length = 0.02, .radius = 0.018, .thickness = 0.001, .isCapped = true};
    const Shoulder aft{.length = 0.03, .radius = 0.028, .thickness = 0.0015, .isCapped = false};
    const Mesh     mesh = TubeGenerator::create(profile, 0.004F, 0.05F, 16, false, fore, aft);
    EXPECT_EQ(innerPlateNormalsOf(mesh), plateNormals(64, -1.0F, 64, 1.0F));
    EXPECT_TRUE(trianglesAgainstTheirNormals(mesh, SurfaceId::INSIDE).empty());

    // A shoulder whose inner radius is below the tube's keeps Java's normal.
    const Shoulder narrow{.length = 0.02, .radius = 0.014, .thickness = 0.002, .isCapped = false};
    const Mesh     narrowMesh =
        TubeGenerator::create(profile, 0.004F, 0.05F, 16, false, narrow, std::nullopt);
    EXPECT_EQ(innerPlateNormalsOf(narrowMesh), plateNormals(64, 1.0F));
    EXPECT_TRUE(trianglesAgainstTheirNormals(narrowMesh, SurfaceId::INSIDE).empty());
}

TEST(TubeGenerator, BuildsAShoulderOnlyOfALengthAndARadiusAboveZero)
{
    const std::array<RadiusPoint, 2> profile{
        {{.position = 0.0F, .radius = 0.02F}, {.position = 1.0F, .radius = 0.02F}}};
    const Mesh plain =
        TubeGenerator::create(profile, 0.001F, 0.1F, 16, false, std::nullopt, std::nullopt);
    const Shoulder flat{.length = 0.02, .radius = 0.0, .thickness = 0.001, .isCapped = true};
    const Shoulder none{.length = 0.0, .radius = 0.018, .thickness = 0.001, .isCapped = true};
    EXPECT_EQ(TubeGenerator::create(profile, 0.001F, 0.1F, 16, false, none, none), plain);
    // A shoulder of no radius still offsets the inner wall's first ring (createFromProfile() asks
    // for its length alone), and caps the end as no shoulder.
    const Mesh offset = TubeGenerator::create(profile, 0.001F, 0.1F, 16, false, flat, std::nullopt);
    EXPECT_EQ(offset.vertices().size(), plain.vertices().size());
    EXPECT_FLOAT_EQ(offset.vertices().at(1).position.x, 0.001F - 0.05F);
    EXPECT_FLOAT_EQ(plain.vertices().at(1).position.x, -0.05F);
}

}  // namespace
}  // namespace QtRocket
