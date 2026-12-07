// FinSetGenerator (Milestone 6, run 2, part G3): the mesh of a fin, its tab, its root on the body
// and its fillet. The ports of OpenRocket's FinSetGeneratorTest, and QtRocket's fixes of
// OpenRocket's bugs 105 (a fin of height 0) and 111 (the root's normals). The comparisons with
// OpenRocket's meshes are fin_set_generator_golden_tests.cpp's.

#include "QtRocket/figure3d/FinSetGenerator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/FinFaceTriangulator.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket
{
namespace
{

using Test::finFaceDifferences;
using Test::FinFacePin;
using Test::MeshValues;
using Test::meshValuesOf;
using Test::MeshVertexValues;

/// FinSetGeneratorTest.EPSILON.
constexpr float kEpsilon = 1.0e-5F;

/// new RenderingConfiguration()'s quality.
constexpr RenderQuality kDefaultQuality = GraphicsQualitySettings::kDefaultQuality;

/// The body tube and trapezoidal fin set the fillet tests of FinSetGeneratorTest make: the tube of
/// radius 0.05 and length 0.5, the fins of root chord 0.20, tip chord 0.10, sweep @p sweep, height
/// 0.12, thickness 0.004 and fillet radius @p filletRadius.
struct TrapezoidFins
{
    BodyTube         parent;
    TrapezoidFinSet* finSet{nullptr};

    explicit TrapezoidFins(double filletRadius = 0.0, double sweep = 0.04)
    {
        parent.setOuterRadius(0.05);
        parent.setLength(0.5);
        auto fins = std::make_unique<TrapezoidFinSet>();
        fins->setRootChord(0.20);
        fins->setTipChord(0.10);
        fins->setSweep(sweep);
        fins->setHeight(0.12);
        fins->setThickness(0.004);
        if (filletRadius > 0.0)
        {
            fins->setFilletRadius(filletRadius);
        }
        finSet = &parent.addChild(std::move(fins));
    }
};

/// The outline's bounds in floats, as FinSetGeneratorTest computes them (Math.min and Math.max of
/// the floats from +inf and -inf).
struct OutlineSpan
{
    float minX{0.0F};
    float spanX{0.0F};
    float minY{0.0F};
    float spanY{0.0F};
};

[[nodiscard]] OutlineSpan outlineSpanOf(std::span<const Coordinate> shapePoints)
{
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    float           minX      = kInfinity;
    float           maxX      = -kInfinity;
    float           minY      = kInfinity;
    float           maxY      = -kInfinity;
    for (const Coordinate& point : shapePoints)
    {
        minX = std::min(minX, static_cast<float>(point.x));
        maxX = std::max(maxX, static_cast<float>(point.x));
        minY = std::min(minY, static_cast<float>(point.y));
        maxY = std::max(maxY, static_cast<float>(point.y));
    }
    return OutlineSpan{.minX = minX, .spanX = maxX - minX, .minY = minY, .spanY = maxY - minY};
}

/// findMatchingPointIndex(): the first point of @p points within kEpsilon of @p target, or the
/// outline's size (Java: an AssertionError).
[[nodiscard]] std::size_t findMatchingPointIndex(std::span<const Coordinate> points,
                                                 const Coordinate&           target)
{
    for (std::size_t i = 0; i < points.size(); i++)
    {
        if (std::abs(points[i].x - target.x) < static_cast<double>(kEpsilon) &&
            std::abs(points[i].y - target.y) < static_cast<double>(kEpsilon))
        {
            return i;
        }
    }
    ADD_FAILURE() << "Point not present in perimeter";
    return points.size();
}

/// distance(): the float distance between two points.
[[nodiscard]] float distance(const Coordinate& a, const Coordinate& b)
{
    const auto dx = static_cast<float>(b.x - a.x);
    const auto dy = static_cast<float>(b.y - a.y);
    return static_cast<float>(std::sqrt(static_cast<double>((dx * dx) + (dy * dy))));
}

/// expectedTrailingEdgeU(): the perimeter's length up to the trailing root point, over @p spanX.
[[nodiscard]] float expectedTrailingEdgeU(std::span<const Coordinate> shapePoints,
                                          const Coordinate& trailingRootPoint, float spanX)
{
    const std::size_t trailingIndex     = findMatchingPointIndex(shapePoints, trailingRootPoint);
    float             accumulatedLength = 0.0F;
    for (std::size_t i = 0; i < shapePoints.size(); i++)
    {
        const std::size_t end           = (i + 1) % shapePoints.size();
        const float       segmentLength = distance(shapePoints[i], shapePoints[end]);
        if (end == trailingIndex)
        {
            return (accumulatedLength + segmentLength) / spanX;
        }
        accumulatedLength += segmentLength;
    }
    ADD_FAILURE() << "Trailing root point was not found on the perimeter";
    return 0.0F;
}

/// edgeSegmentNormal(): the outward normal of the edge band over the segment @p fromIndex to
/// @p toIndex.
[[nodiscard]] Vector3f edgeSegmentNormal(const FinSet&               finSet,
                                         std::span<const Coordinate> shapePoints,
                                         std::size_t fromIndex, std::size_t toIndex)
{
    const auto     thickness = static_cast<float>(finSet.getThickness());
    const Vector3f p1Front(static_cast<float>(shapePoints[fromIndex].x),
                           static_cast<float>(shapePoints[fromIndex].y), thickness / 2.0F);
    const Vector3f p2Front(static_cast<float>(shapePoints[toIndex].x),
                           static_cast<float>(shapePoints[toIndex].y), thickness / 2.0F);
    const Vector3f p1Back(static_cast<float>(shapePoints[fromIndex].x),
                          static_cast<float>(shapePoints[fromIndex].y), -thickness / 2.0F);
    return Vector3f(p2Front).sub(p1Front).cross(Vector3f(p1Back).sub(p1Front)).normalize();
}

/// expectedTrailingEdgeNormal(): the normal of the band arriving at the trailing root point.
[[nodiscard]] Vector3f expectedTrailingEdgeNormal(const FinSet&               finSet,
                                                  std::span<const Coordinate> shapePoints,
                                                  const Coordinate&           trailingRootPoint)
{
    const std::size_t trailingIndex = findMatchingPointIndex(shapePoints, trailingRootPoint);
    const std::size_t previousIndex = (trailingIndex + shapePoints.size() - 1) % shapePoints.size();
    return edgeSegmentNormal(finSet, shapePoints, previousIndex, trailingIndex);
}

/// @p vertex has the normal @p expectedNormal within kEpsilon.
void expectCapNormal(const MeshVertex& vertex, const Vector3f& expectedNormal)
{
    EXPECT_NEAR(expectedNormal.x, vertex.normal.x, kEpsilon)
        << "Cap should inherit the edge normal";
    EXPECT_NEAR(expectedNormal.y, vertex.normal.y, kEpsilon)
        << "Cap should inherit the edge normal";
    EXPECT_NEAR(expectedNormal.z, vertex.normal.z, kEpsilon)
        << "Cap should inherit the edge normal";
}

/// Every vertex of @p vertices has the texture u @p expectedU (when given) and the normal
/// @p expectedNormal, within kEpsilon.
void expectCapVertices(std::span<const MeshVertex> vertices, std::optional<float> expectedU,
                       const Vector3f& expectedNormal)
{
    for (const MeshVertex& vertex : vertices)
    {
        if (expectedU.has_value())
        {
            EXPECT_NEAR(*expectedU, vertex.uv.x, kEpsilon)
                << "Trailing cap should share the edge surface U basis";
        }
        expectCapNormal(vertex, expectedNormal);
    }
}

/// The arc's and the rows' segments of FinSetGeneratorTest's fillets.
constexpr int kArcSegments = 6;
constexpr int kXSegments   = 4;
/// The fillet strip's vertices: (xSegments + 1) rows of 2 (arcSegments + 1).
constexpr std::size_t kStripVertexCount =
    (std::size_t{kXSegments} + 1) * 2 * (std::size_t{kArcSegments} + 1);
/// A fillet cap's vertices: 4 (arcSegments + 1).
constexpr std::size_t kCapVertexCount = 4 * (std::size_t{kArcSegments} + 1);

/// FinSetGenerator::createFilletMesh() of @p fins with kArcSegments and kXSegments and the
/// texture box (@p minX, @p spanX, @p minY, @p spanY); an empty mesh (and a test failure) for
/// none.
[[nodiscard]] Mesh filletMeshOf(const FinSet& fins, const BodyTube& parent, float minX = 0.0F,
                                float spanX = 1.0F, float minY = 0.0F, float spanY = 1.0F)
{
    std::optional<Mesh> fillet = FinSetGenerator::createFilletMesh(
        fins, parent, kArcSegments, kXSegments, minX, spanX, minY, spanY);
    if (!fillet.has_value())
    {
        ADD_FAILURE() << "no fillet";
        return Mesh{};
    }
    return *std::move(fillet);
}

/// ringVertex(): the right vertex of the fillet's ring @p ring at its row @p xIndex.
[[nodiscard]] Vector3f ringVertex(const Mesh& fillet, int arcSegments, int xIndex, int ring)
{
    return fillet.vertices()
        .at(((static_cast<std::size_t>(xIndex) * (static_cast<std::size_t>(arcSegments) + 1)) +
             static_cast<std::size_t>(ring)) *
            2)
        .position;
}

/// ringXSpan(): the smallest and largest x of the fillet's ring @p ring over its rows.
[[nodiscard]] std::pair<float, float> ringXSpan(const Mesh& fillet, int arcSegments, int xSegments,
                                                int ring)
{
    float minX = std::numeric_limits<float>::infinity();
    float maxX = -std::numeric_limits<float>::infinity();
    for (int i = 0; i <= xSegments; i++)
    {
        const float x = ringVertex(fillet, arcSegments, i, ring).x;
        minX          = std::min(minX, x);
        maxX          = std::max(maxX, x);
    }
    return {minX, maxX};
}

/// signedTwiceTriangleArea(): in float, as Java computes it from the vertices' floats.
[[nodiscard]] double signedTwiceTriangleArea(const MeshVertex& first, const MeshVertex& second,
                                             const MeshVertex& third)
{
    return static_cast<double>(
        ((second.position.x - first.position.x) * (third.position.y - first.position.y)) -
        ((third.position.x - first.position.x) * (second.position.y - first.position.y)));
}

/// polygonArea(): the shoelace area of the outline's doubles.
[[nodiscard]] double polygonArea(std::span<const Coordinate> points)
{
    double twiceArea = 0.0;
    for (std::size_t i = 0; i < points.size(); i++)
    {
        const Coordinate& current = points[i];
        const Coordinate& next    = points[(i + 1) % points.size()];
        twiceArea += (current.x * next.y) - (next.x * current.y);
    }
    return std::abs(twiceArea) * 0.5;
}

/// The face triangles of @p mesh (all three indices below @p limit), in order.
[[nodiscard]] std::vector<std::uint32_t> faceTriangles(const Mesh& mesh, std::size_t limit)
{
    std::vector<std::uint32_t>        out;
    const std::vector<std::uint32_t>& indices = mesh.indices();
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        if (indices[i] < limit && indices[i + 1] < limit && indices[i + 2] < limit)
        {
            out.insert(out.end(), {indices[i], indices[i + 1], indices[i + 2]});
        }
    }
    return out;
}

/// How many vertices of @p mesh are on the edge band (EDGE), on the left face (normal z below
/// -0.99: OUTSIDE) and on the right face (above 0.99: RIGHT); a face vertex of another surface
/// is a test failure.
struct SurfaceCounts
{
    int edge{0};
    int leftFace{0};
    int rightFace{0};
};

[[nodiscard]] SurfaceCounts surfaceCountsOf(const Mesh& mesh)
{
    SurfaceCounts counts;
    for (const MeshVertex& vertex : mesh.vertices())
    {
        if (vertex.surfaceId == surfaceIdValue(SurfaceId::EDGE))
        {
            counts.edge++;
        }
        else if (vertex.normal.z < -0.99F)
        {
            EXPECT_EQ(surfaceIdValue(SurfaceId::OUTSIDE), vertex.surfaceId)
                << "Fin left faces should use the primary surface ID";
            counts.leftFace++;
        }
        else if (vertex.normal.z > 0.99F)
        {
            EXPECT_EQ(surfaceIdValue(SurfaceId::RIGHT), vertex.surfaceId)
                << "Fin right faces should use the secondary surface ID";
            counts.rightFace++;
        }
    }
    return counts;
}

// Port of FinSetGeneratorTest.finFacesAndEdgesUseDistinctSurfaceIds.
TEST(FinSetGenerator, FinFacesAndEdgesUseDistinctSurfaceIds)
{
    const TrapezoidFins fins;
    const Mesh          mesh = FinSetGenerator::create(*fins.finSet, fins.parent, kDefaultQuality);
    ASSERT_FALSE(mesh.vertices().empty());

    const SurfaceCounts counts = surfaceCountsOf(mesh);
    EXPECT_GT(counts.edge, 0) << "Fin mesh should mark its edge band with the edge surface ID";
    EXPECT_GT(counts.leftFace, 0) << "Fin mesh should contain left-face vertices";
    EXPECT_GT(counts.rightFace, 0) << "Fin mesh should contain right-face vertices";
}

// Port of FinSetGeneratorTest.filletTrailingCapUsesAdjacentEdgeAppearanceBasis.
TEST(FinSetGenerator, FilletTrailingCapUsesAdjacentEdgeAppearanceBasis)
{
    const TrapezoidFins           fins(0.006);
    const std::vector<Coordinate> shapePoints = fins.finSet->generateContinuousFinAndTabShape();
    const OutlineSpan             span        = outlineSpanOf(shapePoints);

    const Mesh filletMesh =
        filletMeshOf(*fins.finSet, fins.parent, span.minX, span.spanX, span.minY, span.spanY);
    ASSERT_FALSE(filletMesh.vertices().empty());
    ASSERT_GE(filletMesh.vertices().size(), kStripVertexCount + (2 * kCapVertexCount));
    const std::span<const MeshVertex> trailingCapVertices =
        std::span(filletMesh.vertices())
            .subspan(kStripVertexCount + kCapVertexCount, kCapVertexCount);

    const Coordinate trailingRootPoint = fins.finSet->getRootPoints().back();
    const float      expectedU = expectedTrailingEdgeU(shapePoints, trailingRootPoint, span.spanX);
    const Vector3f   expectedNormal =
        expectedTrailingEdgeNormal(*fins.finSet, shapePoints, trailingRootPoint);

    EXPECT_GT(expectedU, 1.0F) << "Trailing edge unwrap should extend past the face-space U range";
    expectCapVertices(trailingCapVertices, expectedU, expectedNormal);
}

// Port of FinSetGeneratorTest.filletLeadingCapUsesAdjacentEdgeAppearanceBasis: the leading cap
// closes the fillet against the leading edge band, so it shades and unwraps like that band.
TEST(FinSetGenerator, FilletLeadingCapUsesAdjacentEdgeAppearanceBasis)
{
    const TrapezoidFins           fins(0.006);
    const std::vector<Coordinate> shapePoints = fins.finSet->generateContinuousFinAndTabShape();
    const Mesh                    filletMesh  = filletMeshOf(*fins.finSet, fins.parent);
    ASSERT_GE(filletMesh.vertices().size(), kStripVertexCount + kCapVertexCount);
    const std::span<const MeshVertex> leadingCapVertices =
        std::span(filletMesh.vertices()).subspan(kStripVertexCount, kCapVertexCount);

    // The band's normal comes from the edge segment leaving the leading root corner.
    const Coordinate  leadingRootPoint = fins.finSet->getRootPoints().front();
    const std::size_t leadingIndex     = findMatchingPointIndex(shapePoints, leadingRootPoint);
    ASSERT_LT(leadingIndex, shapePoints.size());
    const Vector3f expectedNormal = edgeSegmentNormal(*fins.finSet, shapePoints, leadingIndex,
                                                      (leadingIndex + 1) % shapePoints.size());

    EXPECT_LT(expectedNormal.x, 0.0F) << "Leading edge normal should face forwards";
    EXPECT_GT(std::abs(expectedNormal.y), kEpsilon)
        << "A swept leading edge should tilt the normal away from a plain -X wall";
    expectCapVertices(leadingCapVertices, std::nullopt, expectedNormal);
}

// Port of FinSetGeneratorTest.filletCapsUseEdgeSurfaceId: the caps sit flush against the fin's
// edge band and share its surface id.
TEST(FinSetGenerator, FilletCapsUseEdgeSurfaceId)
{
    const TrapezoidFins fins(0.006);
    const Mesh          filletMesh = filletMeshOf(*fins.finSet, fins.parent);
    ASSERT_GE(filletMesh.vertices().size(), kStripVertexCount);
    const std::span<const MeshVertex> capVertices =
        std::span(filletMesh.vertices()).subspan(kStripVertexCount);
    EXPECT_EQ(2 * kCapVertexCount, capVertices.size()) << "Both fillet caps should be present";
    EXPECT_TRUE(std::ranges::all_of(capVertices, [](const MeshVertex& vertex) {
        return vertex.surfaceId == surfaceIdValue(SurfaceId::EDGE);
    })) << "Fillet caps should carry the fin edge band's surface ID";
}

/// FinSetGeneratorTest.filletTopEndsAtTheFinEdgeAtItsOwnHeight's checks at the sweep @p sweep.
void expectFilletTopEndsAtTheFinEdge(double sweep)
{
    SCOPED_TRACE(sweep);
    constexpr double    kRootChord = 0.20;
    constexpr double    kTipChord  = 0.10;
    constexpr double    kHeight    = 0.12;
    const TrapezoidFins fins(0.006, sweep);
    const Mesh          fillet = filletMeshOf(*fins.finSet, fins.parent);
    ASSERT_EQ(fillet.vertices().size(), kStripVertexCount + (2 * kCapVertexCount));

    // Ring 0 is the top of the fillet, where it meets the fin; ring kArcSegments is its base on
    // the body. Each (row, ring) emits a right vertex, then a left one.
    const float topY     = ringVertex(fillet, kArcSegments, 0, 0).y;
    const auto  topSpan  = ringXSpan(fillet, kArcSegments, kXSegments, 0);
    const auto  baseSpan = ringXSpan(fillet, kArcSegments, kXSegments, kArcSegments);

    // The straight leading and trailing edges from the root corners to the tip.
    const double expectedLeading = sweep / kHeight * static_cast<double>(topY);
    const double expectedTrailing =
        kRootChord + ((sweep + kTipChord - kRootChord) / kHeight * static_cast<double>(topY));

    EXPECT_NEAR(expectedLeading, static_cast<double>(topSpan.first), kEpsilon)
        << "Fillet top should start at the fin's leading edge at its own height";
    EXPECT_NEAR(expectedTrailing, static_cast<double>(topSpan.second), kEpsilon)
        << "Fillet top should end at the fin's trailing edge at its own height";

    const std::vector<Coordinate> rootPoints = fins.finSet->getRootPoints();
    EXPECT_NEAR(rootPoints.front().x, static_cast<double>(baseSpan.first), kEpsilon)
        << "Fillet base should still start at the root chord";
    EXPECT_NEAR(rootPoints.back().x, static_cast<double>(baseSpan.second), kEpsilon)
        << "Fillet base should still end at the root chord";
}

// Port of FinSetGeneratorTest.filletTopEndsAtTheFinEdgeAtItsOwnHeight: the top of the fillet
// ends where the fin does at its height, for a backward, no and a forward sweep.
TEST(FinSetGenerator, FilletTopEndsAtTheFinEdgeAtItsOwnHeight)
{
    expectFilletTopEndsAtTheFinEdge(0.04);
    expectFilletTopEndsAtTheFinEdge(0.0);
    expectFilletTopEndsAtTheFinEdge(-0.04);
}

/// A freeform fin set of thickness @p thickness and outline @p points on a body tube of radius
/// @p radius and length @p length, added before its points are set, as FinSetGeneratorTest does.
struct FreeformFins
{
    BodyTube        parent;
    FreeformFinSet* finSet{nullptr};

    FreeformFins(double radius, double length, double thickness,
                 const std::vector<Coordinate>& points)
    {
        parent.setOuterRadius(radius);
        parent.setLength(length);
        finSet = &parent.addChild(std::make_unique<FreeformFinSet>());
        finSet->setThickness(thickness);
        finSet->setPoints(points, false);
    }
};

// Port of FinSetGeneratorTest.triangulatesFinWithCoincidentPlanformPoints. Beyond the Java test:
// the welded outline (two points within 1e-6 are one) gives welded - 2 face triangles, none
// degenerate, where JTS makes one of no area more.
TEST(FinSetGenerator, TriangulatesFinWithCoincidentPlanformPoints)
{
    const FreeformFins fins(
        0.05, 0.5, 0.004,
        {Coordinate::kZero, Coordinate{0.06, 0.12}, Coordinate{0.0600003, 0.1200002},
         Coordinate{0.16, 0.05}, Coordinate{0.22, 0.0}});

    const Mesh mesh = FinSetGenerator::create(*fins.finSet, fins.parent, kDefaultQuality);
    ASSERT_FALSE(mesh.vertices().empty());
    ASSERT_FALSE(mesh.indices().empty());
    EXPECT_EQ(0U, mesh.indices().size() % 3) << "Fin mesh should contain complete triangles";
    EXPECT_TRUE(std::ranges::all_of(mesh.indices(), [&mesh](std::uint32_t index) {
        return index < mesh.vertices().size();
    })) << "Triangle index should refer to a vertex";

    const std::vector<Coordinate> outline = fins.finSet->generateContinuousFinAndTabShape();
    const std::size_t             welded  = FinFaceTriangulator::weldedOutline(outline).size();
    EXPECT_EQ(welded, 4U);
    const std::vector<std::uint32_t> front = faceTriangles(mesh, outline.size());
    EXPECT_EQ(front.size(), 3 * (welded - 2));
    for (std::size_t i = 0; i + 2 < front.size(); i += 3)
    {
        EXPECT_GE(
            signedTwiceTriangleArea(mesh.vertices().at(front[i]), mesh.vertices().at(front[i + 1]),
                                    mesh.vertices().at(front[i + 2])),
            FinFaceTriangulator::kMinimumTwiceArea);
    }
}

/// The closed outline's length through the first @p points of @p vertices (their floats), as
/// the pins' faces measure it.
[[nodiscard]] double perimeterOf(std::span<const MeshVertexValues> vertices, std::size_t points)
{
    double perimeter = 0.0;
    for (std::size_t i = 0; i < points; i++)
    {
        const MeshVertexValues& p = vertices[i];
        const MeshVertexValues& q = vertices[(i + 1) % points];
        const double dx = static_cast<double>(q.position[0]) - static_cast<double>(p.position[0]);
        const double dy = static_cast<double>(q.position[1]) - static_cast<double>(p.position[1]);
        perimeter += std::sqrt((dx * dx) + (dy * dy));
    }
    return perimeter;
}

/// The front face's area of @p mesh (its triangles of three indices below @p points), each
/// triangle counter-clockwise.
[[nodiscard]] double frontFaceArea(const Mesh& mesh, std::size_t points)
{
    double                           faceArea = 0.0;
    const std::vector<std::uint32_t> front    = faceTriangles(mesh, points);
    for (std::size_t i = 0; i + 2 < front.size(); i += 3)
    {
        const double signedArea =
            signedTwiceTriangleArea(mesh.vertices().at(front[i]), mesh.vertices().at(front[i + 1]),
                                    mesh.vertices().at(front[i + 2]));
        faceArea += std::abs(signedArea) * 0.5;
        EXPECT_GT(signedArea, 0.0) << "Front-face triangles must use counter-clockwise winding";
    }
    return faceArea;
}

/// finFaceDifferences() of @p mesh, the mesh of @p fins: what every triangulation of their outline
/// shares (welded - 2 triangles, none degenerate, each counter-clockwise with its centroid inside
/// the outline and no edge crossing it, the back face mirroring the front, the outline's area).
[[nodiscard]] std::vector<std::string> faceInvariantDifferences(const FreeformFins& fins,
                                                                const Mesh&         mesh,
                                                                std::string_view    what)
{
    const std::vector<Coordinate>        planform = fins.finSet->generateContinuousFinAndTabShape();
    const MeshValues                     values   = meshValuesOf(mesh);
    const std::vector<const MeshValues*> parts{&values};
    FinFacePin                           expected;
    expected.points    = planform.size();
    expected.triangles = FinFaceTriangulator::weldedOutline(planform).size() - 2;
    expected.area      = polygonArea(planform);
    expected.perimeter = perimeterOf(values.vertices, planform.size());
    return finFaceDifferences(expected, values.vertices, parts, what);
}

// Port of FinSetGeneratorTest.concaveFinFaceMatchesPlanformArea: a concave freeform fin keeps its
// indentation instead of filling its hull. Java checks each front triangle with JTS (the outline
// buffered by 1e-7 covers it); QtRocket checks what a triangle inside the outline must be
// (finFaceDifferences(): its centroid inside the outline, no edge crossing it, the back face
// mirroring the front).
TEST(FinSetGenerator, ConcaveFinFaceMatchesPlanformArea)
{
    const FreeformFins fins(
        0.025, 0.2, 0.001,
        {Coordinate{0.0, 0.0}, Coordinate{0.0, 0.0067818}, Coordinate{0.092075, 0.0067818},
         Coordinate{0.098425, 0.02032}, Coordinate{0.111125, 0.02032}, Coordinate{0.111125, 0.0}});

    const std::vector<Coordinate> planform = fins.finSet->generateContinuousFinAndTabShape();
    const Mesh mesh = FinSetGenerator::create(*fins.finSet, fins.parent, kDefaultQuality);

    EXPECT_NEAR(polygonArea(planform), frontFaceArea(mesh, planform.size()), 1.0e-8)
        << "Front-face triangles must cover only the concave fin planform";

    EXPECT_EQ(faceInvariantDifferences(fins, mesh, "concave fin"), std::vector<std::string>{});
}

// A freeform fin on a 5 mm grid whose point (0.025, 0.015) lies on the diagonal from
// (-0.005, 0.025) to (0.04, 0.01) in its doubles and just outside the ear that diagonal cuts off
// in its floats: the ear clipper keeps that ear (FinFaceTriangulator's band of
// kMinimumTwiceArea), so the face has its welded - 2 triangles and no T-junction at the point,
// where clipping it left a remainder of no area and one triangle fewer.
TEST(FinSetGenerator, AFinPointOnADiagonalInItsDoublesGetsEveryFaceTriangle)
{
    const FreeformFins fins(
        0.025, 0.3, 0.003,
        {Coordinate{0.0, 0.0}, Coordinate{-0.005, 0.025}, Coordinate{0.01, 0.035},
         Coordinate{0.025, 0.015}, Coordinate{0.04, 0.01}, Coordinate{0.05, 0.005},
         Coordinate{0.06, 0.0}});
    const std::vector<Coordinate> planform = fins.finSet->generateContinuousFinAndTabShape();
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(planform).size(), 7U);

    const Mesh mesh = FinSetGenerator::create(*fins.finSet, fins.parent, RenderQuality::HIGH);
    EXPECT_EQ(faceTriangles(mesh, planform.size()).size(), 3U * 5U);
    EXPECT_NEAR(polygonArea(planform), frontFaceArea(mesh, planform.size()), 1.0e-8);
    EXPECT_EQ(faceInvariantDifferences(fins, mesh, "fin on the grid"), std::vector<std::string>{});
}

/// The fin set of FinSetGeneratorTest's trapezoid with a height of 0 (TrapezoidFinSetConfig's
/// spinner allows it).
struct FlatFins
{
    BodyTube         parent;
    TrapezoidFinSet* finSet{nullptr};

    FlatFins()
    {
        parent.setOuterRadius(0.025);
        parent.setLength(0.3);
        auto fins = std::make_unique<TrapezoidFinSet>();
        fins->setRootChord(0.05);
        fins->setTipChord(0.03);
        fins->setSweep(0.02);
        fins->setHeight(0.0);
        fins->setThickness(0.003);
        finSet = &parent.addChild(std::move(fins));
    }
};

// QtRocket's fix of OpenRocket bug 105: a fin of height 0, whose outline has no area, gets no
// face triangles, and the rest of its mesh is made (Java: JTS throws "Unable to find a convex
// corner", RocketMeshBuilder makes it a BugException, and the whole 3D view fails).
TEST(FinSetGenerator, FinOfHeightZeroGetsAMeshWithoutFaceTriangles)
{
    const FlatFins                fins;
    const std::vector<Coordinate> outline = fins.finSet->generateContinuousFinAndTabShape();
    ASSERT_GE(outline.size(), 3U);
    EXPECT_TRUE(FinFaceTriangulator::triangulate(outline).empty());

    for (const RenderQuality quality :
         {RenderQuality::LOW, RenderQuality::MEDIUM, RenderQuality::HIGH})
    {
        const Mesh mesh = FinSetGenerator::create(*fins.finSet, fins.parent, quality);
        // The faces' vertices are there, their triangles are not; the edge bands and the root's
        // grid and connections are.
        EXPECT_GT(mesh.vertices().size(), 2 * outline.size());
        EXPECT_FALSE(mesh.indices().empty());
        EXPECT_TRUE(faceTriangles(mesh, 2 * outline.size()).empty());
        EXPECT_GT(surfaceCountsOf(mesh).edge, 0);
    }
}

/// The root grid's vertex @p vertex of a fin on a body tube of radius @p radius, with QtRocket's
/// fix of OpenRocket bug 111: on the tube's surface below the fin, its normal pointing down,
/// towards the axis, and across the thickness away from the vertex's side (-(y_drop + r) =
/// -sqrt(r^2 - z^2), and -z).
void expectRootGridVertex(const MeshVertex& vertex, float radius)
{
    EXPECT_EQ(vertex.surfaceId, surfaceIdValue(SurfaceId::EDGE));
    EXPECT_LE(vertex.position.y, 0.0F);
    EXPECT_LT(vertex.normal.y, 0.0F);
    EXPECT_LE(vertex.normal.z * vertex.position.z, 0.0F);
    EXPECT_FLOAT_EQ(vertex.normal.x, 0.0F);
    const float expectedY =
        -std::sqrt((radius * radius) - (vertex.position.z * vertex.position.z)) / radius;
    EXPECT_NEAR(vertex.normal.y, expectedY, 1e-5F);
}

// QtRocket's fix of OpenRocket bug 111: the fin's root grid (its bottom, on the body) faces out of
// the fin, into the body, as its winding does: normalize(0, -(y_drop + r), -z), where Java gives it
// the body's outward normal normalize(0, y_drop + r, z).
TEST(FinSetGenerator, RootGridFacesIntoTheBody)
{
    const TrapezoidFins           fins;
    const std::vector<Coordinate> outline = fins.finSet->generateContinuousFinAndTabShape();
    // The trapezoid's outline: (0, 0), the tip's two points, the trailing root point twice and
    // the leading one again: three sides (four band vertices each), then the root.
    ASSERT_EQ(outline.size(), 6U);
    const std::size_t rootGridStart = (2 * outline.size()) + (std::size_t{3} * 4);
    const auto        rows =
        static_cast<std::size_t>(RenderingConstants::finRootXSegments(kDefaultQuality)) + 1;
    const auto columns =
        static_cast<std::size_t>(RenderingConstants::finRootSegments(kDefaultQuality)) + 1;

    const Mesh mesh = FinSetGenerator::create(*fins.finSet, fins.parent, kDefaultQuality);
    ASSERT_GE(mesh.vertices().size(), rootGridStart + (rows * columns));
    for (const MeshVertex& vertex :
         std::span(mesh.vertices()).subspan(rootGridStart, rows * columns))
    {
        expectRootGridVertex(vertex, 0.05F);
    }
}

TEST(FinSetGenerator, MakesTheFilletAboveLowOnly)
{
    const TrapezoidFins withFillet(0.006);
    const TrapezoidFins without;
    const Mesh          low =
        FinSetGenerator::create(*withFillet.finSet, withFillet.parent, RenderQuality::LOW);
    EXPECT_EQ(low, FinSetGenerator::create(*without.finSet, without.parent, RenderQuality::LOW));

    const Mesh medium =
        FinSetGenerator::create(*withFillet.finSet, withFillet.parent, RenderQuality::MEDIUM);
    const Mesh plain =
        FinSetGenerator::create(*without.finSet, without.parent, RenderQuality::MEDIUM);
    // The fillet's strip and its two caps after the fin's mesh.
    const auto arc  = static_cast<std::size_t>(RenderingConstants::kMediumFinFilletSegments);
    const auto rows = static_cast<std::size_t>(RenderingConstants::kMediumFinFilletXSegments) + 1;
    EXPECT_EQ(medium.vertices().size(),
              plain.vertices().size() + (rows * 2 * (arc + 1)) + (8 * (arc + 1)));
    EXPECT_TRUE(std::ranges::equal(std::span(medium.vertices()).first(plain.vertices().size()),
                                   plain.vertices()));
}

TEST(FinSetGenerator, TakesThePlacedFinSetsParent)
{
    const TrapezoidFins fins;
    EXPECT_EQ(FinSetGenerator::create(*fins.finSet, RenderQuality::LOW),
              FinSetGenerator::create(*fins.finSet, fins.parent, RenderQuality::LOW));

    const TrapezoidFinSet loose;
    EXPECT_THROW(static_cast<void>(FinSetGenerator::create(loose, RenderQuality::LOW)), BugError);
}

TEST(FinSetGenerator, GivesNoFilletWithoutARadius)
{
    const TrapezoidFins fins;
    EXPECT_FALSE(
        FinSetGenerator::createFilletMesh(*fins.finSet, fins.parent, 6, 4, 0.0F, 1.0F, 0.0F, 1.0F)
            .has_value());
}

}  // namespace
}  // namespace QtRocket
