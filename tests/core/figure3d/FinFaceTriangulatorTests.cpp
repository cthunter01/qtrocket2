// FinFaceTriangulator (Milestone 6, run 2, part G3): QtRocket's own ear clipper of a fin's outline
// (decision O-M6-13), tested on its own against the invariants every triangulation of an outline
// shares (finFaceDifferences(), as the pins compare the fins' faces: the welded points less two
// triangles, none degenerate, each counter-clockwise with its centroid inside the outline and no
// edge crossing it, the back face mirroring the front, the outline's area), never against JTS's
// triangles: convex and concave outlines, either way round, collinear runs, a point on a
// diagonal in the outline's doubles, repeated and nearly repeated points, a spiral, a comb, an
// outline folded back along an edge, and outlines of no area (OpenRocket bug 105).

#include "QtRocket/figure3d/FinFaceTriangulator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/Coordinate.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket
{
namespace
{

using Test::FinFacePin;
using Test::MeshValues;
using Test::MeshVertexValues;

using Outline = std::vector<Coordinate>;

/// The outline of the points (x, y).
[[nodiscard]] Outline outlineOf(const std::vector<std::pair<double, double>>& points)
{
    Outline outline;
    outline.reserve(points.size());
    for (const auto& [x, y] : points)
    {
        outline.emplace_back(x, y);
    }
    return outline;
}

/// The front and back faces' vertices of @p outline, as FinSetGenerator makes them: the
/// outline's floats at z = 0.001 and at z = -0.001.
[[nodiscard]] std::vector<MeshVertexValues> faceVerticesOf(const Outline& outline)
{
    std::vector<MeshVertexValues> vertices;
    for (const float z : {0.001F, -0.001F})
    {
        for (const Coordinate& point : outline)
        {
            MeshVertexValues vertex;
            vertex.position = {static_cast<float>(point.x), static_cast<float>(point.y), z};
            vertices.push_back(vertex);
        }
    }
    return vertices;
}

/// The faces of @p triangles: each front triangle (a, b, c) and the back face's (a + n, c + n,
/// b + n), as FinSetGenerator adds them.
[[nodiscard]] MeshValues facesOf(const std::vector<std::uint32_t>& triangles, std::size_t points)
{
    MeshValues mesh;
    const auto n = static_cast<std::uint32_t>(points);
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
    {
        mesh.indices.insert(mesh.indices.end(), {triangles[i], triangles[i + 1], triangles[i + 2]});
        mesh.indices.insert(mesh.indices.end(),
                            {triangles[i] + n, triangles[i + 2] + n, triangles[i + 1] + n});
    }
    return mesh;
}

/// What any triangulation of @p outline shares, for finFaceDifferences(): its points, its
/// welded points, welded - 2 triangles (none when @p hasArea is false), none clockwise or
/// degenerate, its area (the shoelace sum of its floats) and its perimeter.
[[nodiscard]] FinFacePin expectedFaceOf(const Outline& outline, bool hasArea)
{
    FinFacePin face;
    face.points      = outline.size();
    face.welded      = FinFaceTriangulator::weldedOutline(outline).size();
    face.triangles   = hasArea ? face.welded - 2 : 0;
    double twiceArea = 0.0;
    for (std::size_t i = 0; i < outline.size(); ++i)
    {
        const Coordinate& p  = outline[i];
        const Coordinate& q  = outline[(i + 1) % outline.size()];
        const auto        px = static_cast<double>(static_cast<float>(p.x));
        const auto        py = static_cast<double>(static_cast<float>(p.y));
        const auto        qx = static_cast<double>(static_cast<float>(q.x));
        const auto        qy = static_cast<double>(static_cast<float>(q.y));
        twiceArea += (px * qy) - (qx * py);
        face.perimeter += std::sqrt(((qx - px) * (qx - px)) + ((qy - py) * (qy - py)));
    }
    face.area = std::abs(twiceArea) / 2.0;
    return face;
}

/// The differences between @p outline's triangulation and the invariants of its faces.
[[nodiscard]] std::vector<std::string> triangulationDifferences(const Outline& outline,
                                                                bool           hasArea = true)
{
    const std::vector<std::uint32_t>     triangles = FinFaceTriangulator::triangulate(outline);
    const MeshValues                     faces     = facesOf(triangles, outline.size());
    const std::vector<const MeshValues*> parts{&faces};
    std::vector<std::string>             differences = Test::finFaceDifferences(
        expectedFaceOf(outline, hasArea), faceVerticesOf(outline), parts, "outline");
    if (triangles.size() % 3 != 0)
    {
        differences.emplace_back("an incomplete triangle");
    }
    return differences;
}

/// A rectangle of @p width by @p height from the origin, counter-clockwise.
[[nodiscard]] Outline rectangle(double width, double height)
{
    return outlineOf({{0.0, 0.0}, {width, 0.0}, {width, height}, {0.0, height}});
}

using Differences = std::vector<std::string>;

TEST(FinFaceTriangulator, WeldsAsOpenRocketsQuantizedCoordinateKey)
{
    // Math.round(v / 1e-6), Java's floor(v + 0.5): halves round up, also below zero.
    EXPECT_EQ(FinFaceTriangulator::weldKey(0.0, 0.0), 0U);
    // Exact halves of the cell: 0.5 * 1e-6 / 1e-6 is 0.5.
    constexpr double kHalfCell = 0.5 * FinFaceTriangulator::kWeldEpsilon;
    EXPECT_EQ(FinFaceTriangulator::weldKey(0.0, kHalfCell), 1U);
    EXPECT_EQ(FinFaceTriangulator::weldKey(0.0, -kHalfCell), 0U);
    EXPECT_EQ(FinFaceTriangulator::weldKey(0.0, 0.4e-6), 0U);
    EXPECT_EQ(FinFaceTriangulator::weldKey(0.0, -0.6e-6), 0xffffffffU);
    EXPECT_EQ(FinFaceTriangulator::weldKey(2e-6, 0.0), 2ULL << 32U);
    // (quantizedX << 32) ^ (quantizedY & 0xffffffff): a negative x fills the upper half.
    EXPECT_EQ(FinFaceTriangulator::weldKey(-1e-6, 3e-6), 0xffffffff00000003ULL);
}

TEST(FinFaceTriangulator, WeldedOutlineKeepsTheFirstIndexOfEachRunAndDropsTheClosingPoint)
{
    // A trapezoidal fin's outline: its points, then its root back to the start (FinSet's
    // getFinPointsWithRoot() repeats the root's ends).
    const Outline trapezoid =
        outlineOf({{0.0, 0.0}, {0.02, 0.04}, {0.05, 0.04}, {0.05, 0.0}, {0.05, 0.0}, {0.0, 0.0}});
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(trapezoid),
              (std::vector<std::uint32_t>{0, 1, 2, 3}));

    // Within the weld (1e-6) but not equal: the first index of the key.
    const Outline withinTheWeld =
        outlineOf({{0.0, 0.0}, {0.06, 0.12}, {0.0600003, 0.1200002}, {0.16, 0.05}, {0.22, 0.0}});
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(withinTheWeld),
              (std::vector<std::uint32_t>{0, 1, 3, 4}));

    EXPECT_TRUE(FinFaceTriangulator::weldedOutline(Outline{}).empty());
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(outlineOf({{0.1, 0.1}, {0.1, 0.1}})),
              (std::vector<std::uint32_t>{0}));
}

TEST(FinFaceTriangulator, TriangulatesConvexOutlinesEitherWayRound)
{
    EXPECT_EQ(triangulationDifferences(rectangle(0.05, 0.03)), Differences{});
    // A fin's outline runs clockwise (up the leading edge, back along the root).
    EXPECT_EQ(
        triangulationDifferences(outlineOf({{0.0, 0.0}, {0.02, 0.04}, {0.05, 0.04}, {0.05, 0.0}})),
        Differences{});
    EXPECT_EQ(FinFaceTriangulator::triangulate(rectangle(0.05, 0.03)).size(), 6U);

    // A regular 40-gon, counter-clockwise and clockwise.
    Outline circle;
    for (int i = 0; i < 40; ++i)
    {
        const double angle = 2.0 * std::numbers::pi * i / 40.0;
        circle.emplace_back(0.03 * std::cos(angle), 0.03 * std::sin(angle));
    }
    EXPECT_EQ(triangulationDifferences(circle), Differences{});
    const Outline reversed(circle.rbegin(), circle.rend());
    EXPECT_EQ(triangulationDifferences(reversed), Differences{});
}

TEST(FinFaceTriangulator, TriangulatesConcaveOutlinesInsideThem)
{
    // OpenRocket's FinSetGeneratorTest.concaveFinFaceMatchesPlanformArea's planform, which an
    // unconstrained triangulation fills to its hull.
    EXPECT_EQ(triangulationDifferences(outlineOf({{0.0, 0.0},
                                                  {0.0, 0.0067818},
                                                  {0.092075, 0.0067818},
                                                  {0.098425, 0.02032},
                                                  {0.111125, 0.02032},
                                                  {0.111125, 0.0}})),
              Differences{});
    // An L and a U.
    EXPECT_EQ(
        triangulationDifferences(outlineOf(
            {{0.0, 0.0}, {0.04, 0.0}, {0.04, 0.01}, {0.01, 0.01}, {0.01, 0.04}, {0.0, 0.04}})),
        Differences{});
    EXPECT_EQ(triangulationDifferences(outlineOf({{0.0, 0.0},
                                                  {0.03, 0.0},
                                                  {0.03, 0.03},
                                                  {0.02, 0.03},
                                                  {0.02, 0.01},
                                                  {0.01, 0.01},
                                                  {0.01, 0.03},
                                                  {0.0, 0.03}})),
              Differences{});
}

TEST(FinFaceTriangulator, MakesNoDegenerateTriangleOfCollinearRuns)
{
    // A root of many points on a straight line, and collinear points on the other sides: every
    // point is a corner of a triangle of area, none of a sliver.
    Outline outline{Coordinate{0.0, 0.0}};
    for (int i = 1; i <= 20; ++i)
    {
        outline.emplace_back(0.0025 * i, 0.0);
    }
    outline.emplace_back(0.05, 0.01);
    outline.emplace_back(0.05, 0.02);
    outline.emplace_back(0.03, 0.03);
    outline.emplace_back(0.02, 0.03);
    outline.emplace_back(0.01, 0.03);
    outline.emplace_back(0.0, 0.015);
    EXPECT_EQ(triangulationDifferences(outline), Differences{});
    EXPECT_EQ(FinFaceTriangulator::triangulate(outline).size(), 3 * (outline.size() - 2));

    // A triangle whose every side holds points: only a corner next to a point of a side is an
    // ear.
    EXPECT_EQ(triangulationDifferences(outlineOf({{0.0, 0.0},
                                                  {0.01, 0.0},
                                                  {0.02, 0.0},
                                                  {0.03, 0.0},
                                                  {0.02, 0.01},
                                                  {0.01, 0.02},
                                                  {0.0, 0.03},
                                                  {0.0, 0.02},
                                                  {0.0, 0.01}})),
              Differences{});
    EXPECT_EQ(
        triangulationDifferences(outlineOf({{0.0, 0.0}, {0.01, 0.0}, {0.02, 0.0}, {0.01, 0.01}})),
        Differences{});
}

TEST(FinFaceTriangulator, ClipsNoEarWithAPointOnItsDiagonalInTheOutlinesDoubles)
{
    // Freeform fins on a 5 mm grid: the point (0.025, 0.015) lies on the diagonal from
    // (-0.005, 0.025) to (0.04, 0.01) in the outline's doubles, and in their floats outside the
    // ear that diagonal cuts off by 8.7e-19 (doubled area). Clipping that ear left a remainder of
    // no area, which got no triangle: four triangles of seven welded points, one too few, with a
    // T-junction at the point.
    const Outline first = outlineOf({{0.0, 0.0},
                                     {-0.005, 0.025},
                                     {0.01, 0.035},
                                     {0.025, 0.015},
                                     {0.04, 0.01},
                                     {0.05, 0.005},
                                     {0.06, 0.0}});
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(first).size(), 7U);
    EXPECT_EQ(triangulationDifferences(first), Differences{});
    EXPECT_EQ(FinFaceTriangulator::triangulate(first).size(), 3U * 5U);

    const Outline second = outlineOf({{0.0, 0.0},
                                      {-0.005, 0.025},
                                      {0.0, 0.04},
                                      {0.01, 0.035},
                                      {0.025, 0.015},
                                      {0.04, 0.01},
                                      {0.06, 0.0}});
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(second).size(), 7U);
    EXPECT_EQ(triangulationDifferences(second), Differences{});
}

/// How many triangles of @p triangles (of @p outline's indices) are clockwise or have a doubled
/// area below kMinimumTwiceArea (in double, from the outline's floats).
[[nodiscard]] std::size_t degenerateOrClockwise(const Outline&                    outline,
                                                const std::vector<std::uint32_t>& triangles)
{
    std::size_t out = 0;
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
    {
        const Coordinate& a   = outline.at(triangles[i]);
        const Coordinate& b   = outline.at(triangles[i + 1]);
        const Coordinate& c   = outline.at(triangles[i + 2]);
        const auto        ax  = static_cast<double>(static_cast<float>(a.x));
        const auto        ay  = static_cast<double>(static_cast<float>(a.y));
        const double      abx = static_cast<double>(static_cast<float>(b.x)) - ax;
        const double      aby = static_cast<double>(static_cast<float>(b.y)) - ay;
        const double      acx = static_cast<double>(static_cast<float>(c.x)) - ax;
        const double      acy = static_cast<double>(static_cast<float>(c.y)) - ay;
        if ((abx * acy) - (aby * acx) < FinFaceTriangulator::kMinimumTwiceArea)
        {
            ++out;
        }
    }
    return out;
}

TEST(FinFaceTriangulator, GivesTrianglesOfAreaToAnOutlineFoldedBackAlongAnEdge)
{
    // Not simple, as a freeform fin may be (FreeformFinSet does not compare adjacent edges): the
    // point (0.02, 0.02) lies on the edge before it, from (0.015, 0.005) to (0.025, 0.035), so
    // the outline folds back along that edge. Its triangles overlap there (they cover more than
    // the outline's area), but each is counter-clockwise and of area, at most welded - 2 of them.
    const Outline                    folded    = outlineOf({{0.0, 0.0},
                                                            {0.015, 0.005},
                                                            {0.025, 0.035},
                                                            {0.02, 0.02},
                                                            {0.035, 0.01},
                                                            {0.045, 0.01},
                                                            {0.055, 0.005},
                                                            {0.065, 0.0}});
    const std::vector<std::uint32_t> triangles = FinFaceTriangulator::triangulate(folded);
    EXPECT_EQ(triangles.size() % 3, 0U);
    EXPECT_FALSE(triangles.empty());
    EXPECT_LE(triangles.size(), 3 * (FinFaceTriangulator::weldedOutline(folded).size() - 2));
    EXPECT_EQ(degenerateOrClockwise(folded, triangles), 0U);
}

TEST(FinFaceTriangulator, TriangulatesTheWeldedOutlineOfRepeatedPoints)
{
    // OpenRocket's FinSetGeneratorTest.triangulatesFinWithCoincidentPlanformPoints' outline: two
    // points within the weld, one welded point, two triangles (JTS makes three, one of no area).
    const Outline coincident =
        outlineOf({{0.0, 0.0}, {0.06, 0.12}, {0.0600003, 0.1200002}, {0.16, 0.05}, {0.22, 0.0}});
    EXPECT_EQ(triangulationDifferences(coincident), Differences{});
    EXPECT_EQ(FinFaceTriangulator::triangulate(coincident).size(), 6U);

    // Exact repeats, a closing point equal to the first, and a run of three.
    EXPECT_EQ(triangulationDifferences(outlineOf({{0.0, 0.0},
                                                  {0.0, 0.0},
                                                  {0.02, 0.04},
                                                  {0.05, 0.04},
                                                  {0.05, 0.04},
                                                  {0.05, 0.04},
                                                  {0.05, 0.0},
                                                  {0.03, 0.0},
                                                  {0.0, 0.0}})),
              Differences{});
}

TEST(FinFaceTriangulator, PlacesAWeldedCornerWhereItsTrianglesStayInTheOutline)
{
    // "Two stage high power rocket"'s booster fins (tree 22) with their tab along the whole root:
    // the leading root corner (0, 0) is also the tab's (9.7e-17, 0) (points 7 and 8 weld into
    // point 0, point 4 into 3). The diagonal from the tab's trailing corner to point 0 would
    // cross the tab's leading edge (6, 7) just below its top: the triangles take point 7 there.
    const Outline outline = outlineOf({{0.0, 0.0},
                                       {0.038099999999999967, 0.15239999999999998},
                                       {0.11429999999999996, 0.15239999999999998},
                                       {0.14604999999999999, 0.0},
                                       {0.14605000000000001, 0.0},
                                       {0.14605000000000001, -0.011429999999999996},
                                       {9.7144514654701197e-17, -0.011429999999999996},
                                       {9.7144514654701197e-17, 0.0},
                                       {0.0, 0.0}});
    EXPECT_EQ(FinFaceTriangulator::weldedOutline(outline),
              (std::vector<std::uint32_t>{0, 1, 2, 3, 5, 6}));
    EXPECT_EQ(triangulationDifferences(outline), Differences{});
    const std::vector<std::uint32_t> triangles = FinFaceTriangulator::triangulate(outline);
    EXPECT_NE(std::ranges::find(triangles, 7U), triangles.end());
}

TEST(FinFaceTriangulator, TriangulatesASpiral)
{
    // A band along a spiral of three turns: out along its outer edge, back along its inner one.
    std::vector<std::pair<double, double>> outer;
    std::vector<std::pair<double, double>> inner;
    for (int i = 0; i <= 120; ++i)
    {
        const double angle  = 0.15 * i;
        const double radius = 0.01 + (0.002 * angle);
        outer.emplace_back(radius * std::cos(angle), radius * std::sin(angle));
        inner.emplace_back((radius - 0.004) * std::cos(angle), (radius - 0.004) * std::sin(angle));
    }
    std::vector<std::pair<double, double>> band(outer);
    band.insert(band.end(), inner.rbegin(), inner.rend());
    EXPECT_EQ(triangulationDifferences(outlineOf(band)), Differences{});
}

TEST(FinFaceTriangulator, TriangulatesAComb)
{
    // A base with ten teeth: twenty reflex corners.
    std::vector<std::pair<double, double>> comb{{0.0, 0.0}, {0.1, 0.0}};
    for (int i = 9; i >= 0; --i)
    {
        const double x = 0.01 * i;
        comb.emplace_back(x + 0.01, 0.04);
        comb.emplace_back(x + 0.005, 0.04);
        comb.emplace_back(x + 0.005, 0.01);
        comb.emplace_back(x, 0.01);
    }
    EXPECT_EQ(triangulationDifferences(outlineOf(comb)), Differences{});
}

TEST(FinFaceTriangulator, GivesNoTriangleOfAnOutlineWithoutArea)
{
    // A trapezoidal fin of height 0 (OpenRocket bug 105, where JTS throws "Unable to find a
    // convex corner"): every point on the root.
    const Outline flat =
        outlineOf({{0.0, 0.0}, {0.02, 0.0}, {0.05, 0.0}, {0.05, 0.0}, {0.05, 0.0}, {0.0, 0.0}});
    EXPECT_TRUE(FinFaceTriangulator::triangulate(flat).empty());
    EXPECT_EQ(triangulationDifferences(flat, false), Differences{});

    // Points on a slanted line, out and back.
    EXPECT_TRUE(FinFaceTriangulator::triangulate(
                    outlineOf({{0.0, 0.0}, {0.01, 0.02}, {0.02, 0.04}, {0.01, 0.02}}))
                    .empty());
    // Fewer than three welded points.
    EXPECT_TRUE(FinFaceTriangulator::triangulate(outlineOf({{0.0, 0.0}, {0.01, 0.0}})).empty());
    EXPECT_TRUE(FinFaceTriangulator::triangulate(
                    outlineOf({{0.0, 0.0}, {0.01, 0.0}, {0.0100004, 0.0000004}}))
                    .empty());
    EXPECT_TRUE(FinFaceTriangulator::triangulate(Outline{}).empty());
}

}  // namespace
}  // namespace QtRocket
