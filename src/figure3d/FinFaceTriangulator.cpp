#include "QtRocket/figure3d/FinFaceTriangulator.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// A corner of the welded outline: its index in the outline and its floats, as doubles.
struct Corner
{
    std::uint32_t index{0};
    double        x{0.0};
    double        y{0.0};
};

/// The corner of the outline's point @p index: the fin's vertex, (float) x and (float) y.
[[nodiscard]] Corner cornerOf(std::span<const Coordinate> outline, std::uint32_t index)
{
    const Coordinate& point = outline[index];
    return Corner{.index = index,
                  .x     = static_cast<double>(static_cast<float>(point.x)),
                  .y     = static_cast<double>(static_cast<float>(point.y))};
}

/// The z of (b - a) x (c - a) in double, as the pins' checks compute a triangle's (twice its
/// signed area: positive when a, b, c run counter-clockwise).
[[nodiscard]] double twiceArea(const Corner& a, const Corner& b, const Corner& c) noexcept
{
    const double abx = b.x - a.x;
    const double aby = b.y - a.y;
    const double acx = c.x - a.x;
    const double acy = c.y - a.y;
    return (abx * acy) - (aby * acx);
}

/// Whether @p p lies in the closed counter-clockwise triangle (@p a, @p b, @p c): inside, on an
/// edge, or outside it by less than the band of kMinimumTwiceArea (each doubled area of @p p with
/// an edge at least -kMinimumTwiceArea). The band keeps an ear from being clipped where a point
/// that lies on its diagonal in the outline's doubles lies just outside it in their floats (a
/// freeform fin's points on a round grid): clipping it would leave a remainder of no area, which
/// is dropped, and the face would have one triangle fewer than welded - 2, with a T-junction at
/// that point.
[[nodiscard]] bool insideOrOn(const Corner& a, const Corner& b, const Corner& c,
                              const Corner& p) noexcept
{
    constexpr double kBand = -FinFaceTriangulator::kMinimumTwiceArea;
    return twiceArea(a, b, p) >= kBand && twiceArea(b, c, p) >= kBand &&
           twiceArea(c, a, p) >= kBand;
}

/// Twice the signed area of @p polygon (the shoelace sum, positive counter-clockwise).
[[nodiscard]] double twiceSignedArea(const std::vector<Corner>& polygon) noexcept
{
    double sum = 0.0;
    for (std::size_t i = 0; i < polygon.size(); ++i)
    {
        const Corner& p = polygon[i];
        const Corner& q = polygon[(i + 1) % polygon.size()];
        sum += (p.x * q.y) - (q.x * p.y);
    }
    return sum;
}

/// Whether the corner @p current of @p polygon (between @p previous and @p next) is an ear: its
/// triangle's doubled area is at least kMinimumTwiceArea and no other corner lies in it.
[[nodiscard]] bool isEar(const std::vector<Corner>& polygon, std::size_t previous,
                         std::size_t current, std::size_t next) noexcept
{
    const Corner& a = polygon[previous];
    const Corner& b = polygon[current];
    const Corner& c = polygon[next];
    if (twiceArea(a, b, c) < FinFaceTriangulator::kMinimumTwiceArea)
    {
        return false;
    }
    for (std::size_t k = 0; k < polygon.size(); ++k)
    {
        if (k != previous && k != current && k != next && insideOrOn(a, b, c, polygon[k]))
        {
            return false;
        }
    }
    return true;
}

void addTriangle(std::vector<std::uint32_t>& triangles, const Corner& a, const Corner& b,
                 const Corner& c)
{
    triangles.push_back(a.index);
    triangles.push_back(b.index);
    triangles.push_back(c.index);
}

/// Clips the ears of the counter-clockwise @p polygon (the class comment).
[[nodiscard]] std::vector<std::uint32_t> clipEars(std::vector<Corner> polygon)
{
    std::vector<std::uint32_t> triangles;
    if (polygon.size() < 3)
    {
        return triangles;
    }
    triangles.reserve(3 * (polygon.size() - 2));
    std::size_t current = 0;
    // The corners tried since the last ear: a whole round without one leaves no ear.
    std::size_t tried = 0;
    while (polygon.size() > 3 && tried < polygon.size())
    {
        const std::size_t size     = polygon.size();
        const std::size_t previous = (current + size - 1) % size;
        const std::size_t next     = (current + 1) % size;
        if (isEar(polygon, previous, current, next))
        {
            addTriangle(triangles, polygon[previous], polygon[current], polygon[next]);
            polygon.erase(std::next(polygon.begin(), static_cast<std::ptrdiff_t>(current)));
            // The corner before the ear may have become one: try it next.
            current = previous < current ? previous : previous - 1;
            tried   = 0;
        }
        else
        {
            current = next;
            ++tried;
        }
    }
    if (polygon.size() == 3 &&
        twiceArea(polygon[0], polygon[1], polygon[2]) >= FinFaceTriangulator::kMinimumTwiceArea)
    {
        addTriangle(triangles, polygon[0], polygon[1], polygon[2]);
    }
    return triangles;
}

/// For each point of @p outline, the index of the first point of its weld key.
[[nodiscard]] std::vector<std::uint32_t> firstIndicesOf(std::span<const Coordinate> outline)
{
    std::unordered_map<std::uint64_t, std::uint32_t> firstIndex;
    std::vector<std::uint32_t>                       firsts;
    firsts.reserve(outline.size());
    for (std::size_t i = 0; i < outline.size(); ++i)
    {
        const auto index = static_cast<std::uint32_t>(i);
        firsts.push_back(
            firstIndex.try_emplace(FinFaceTriangulator::weldKey(outline[i].x, outline[i].y), index)
                .first->second);
    }
    return firsts;
}

/// The sign of the orientation of (p, q, r): 1 counter-clockwise, -1 clockwise, 0 collinear.
[[nodiscard]] int orientationOf(const Corner& p, const Corner& q, const Corner& r) noexcept
{
    const double z = twiceArea(p, q, r);
    if (z > 0.0)
    {
        return 1;
    }
    return z < 0.0 ? -1 : 0;
}

/// Whether the segments (p1, p2) and (q1, q2) cross properly: each strictly on both sides of the
/// other.
[[nodiscard]] bool crossProperly(const Corner& p1, const Corner& p2, const Corner& q1,
                                 const Corner& q2) noexcept
{
    return orientationOf(p1, p2, q1) * orientationOf(p1, p2, q2) < 0 &&
           orientationOf(q1, q2, p1) * orientationOf(q1, q2, p2) < 0;
}

/// The outline as corners, every point (repeated ones too) in its order.
using Points = std::vector<Corner>;

/// Whether the edge (@p u, @p v) crosses an edge of @p outline that has neither of their indices.
[[nodiscard]] bool crossesOutline(const Points& outline, const Corner& u, const Corner& v) noexcept
{
    for (std::size_t i = 0; i < outline.size(); ++i)
    {
        const Corner& p = outline[i];
        const Corner& q = outline[(i + 1) % outline.size()];
        if (p.index == u.index || p.index == v.index || q.index == u.index || q.index == v.index)
        {
            continue;
        }
        if (crossProperly(u, v, p, q))
        {
            return true;
        }
    }
    return false;
}

/// Whether the point (@p x, @p y) lies inside @p outline (the even-odd rule).
[[nodiscard]] bool insideOutline(const Points& outline, double x, double y) noexcept
{
    bool inside = false;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
    {
        const Corner& p = outline[i];
        const Corner& q = outline[j];
        if ((p.y > y) != (q.y > y) && x < ((q.x - p.x) * (y - p.y) / (q.y - p.y)) + p.x)
        {
            inside = !inside;
        }
    }
    return inside;
}

/// Whether the triangle (@p a, @p b, @p c) lies in @p outline as a face triangle must:
/// counter-clockwise with a doubled area of at least kMinimumTwiceArea, its centroid inside the
/// outline and no edge crossing it.
[[nodiscard]] bool liesInside(const Points& outline, const Corner& a, const Corner& b,
                              const Corner& c) noexcept
{
    return twiceArea(a, b, c) >= FinFaceTriangulator::kMinimumTwiceArea &&
           insideOutline(outline, (a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0) &&
           !crossesOutline(outline, a, b) && !crossesOutline(outline, b, c) &&
           !crossesOutline(outline, c, a);
}

/// For each welded point (by its first index), its first point and those of its points at other
/// places (their floats unlike those before them), in the outline's order; empty for the other
/// indices.
[[nodiscard]] std::vector<std::vector<std::uint32_t>> placesOf(
    const Points& outline, const std::vector<std::uint32_t>& firsts)
{
    std::vector<std::vector<std::uint32_t>> places(outline.size());
    for (std::size_t i = 0; i < outline.size(); ++i)
    {
        std::vector<std::uint32_t>& members = places[firsts[i]];
        const Corner&               point   = outline[i];
        if (std::ranges::none_of(members, [&outline, &point](std::uint32_t member) {
                return outline[member].x == point.x && outline[member].y == point.y;
            }))
        {
            members.push_back(point.index);
        }
    }
    return places;
}

/// The first combination of the places of @p triangle's welded points (each corner's first
/// point first) that liesInside() @p outline, or @p triangle when none does.
[[nodiscard]] std::array<std::uint32_t, 3> placedTriangle(
    const Points& outline, const std::vector<std::vector<std::uint32_t>>& places,
    const std::array<std::uint32_t, 3>& triangle)
{
    for (const std::uint32_t a : places[triangle[0]])
    {
        for (const std::uint32_t b : places[triangle[1]])
        {
            for (const std::uint32_t c : places[triangle[2]])
            {
                if (liesInside(outline, outline[a], outline[b], outline[c]))
                {
                    return {a, b, c};
                }
            }
        }
    }
    return triangle;
}

/// Puts each triangle of @p triangles (of first indices) whose welded points lie at several
/// places on the places that keep it inside the outline (placedTriangle()).
void placeTriangles(std::vector<std::uint32_t>& triangles, const Points& outline,
                    const std::vector<std::uint32_t>& firsts)
{
    const std::vector<std::vector<std::uint32_t>> places = placesOf(outline, firsts);
    for (std::size_t t = 0; t + 2 < triangles.size(); t += 3)
    {
        const std::array<std::uint32_t, 3> triangle{triangles[t], triangles[t + 1],
                                                    triangles[t + 2]};
        if (places[triangle[0]].size() == 1 && places[triangle[1]].size() == 1 &&
            places[triangle[2]].size() == 1)
        {
            continue;
        }
        const std::array<std::uint32_t, 3> placed = placedTriangle(outline, places, triangle);
        triangles[t]                              = placed[0];
        triangles[t + 1]                          = placed[1];
        triangles[t + 2]                          = placed[2];
    }
}

}  // namespace

std::uint64_t FinFaceTriangulator::weldKey(double x, double y) noexcept
{
    const std::int64_t quantizedX = MathUtil::javaRound(x / kWeldEpsilon);
    const std::int64_t quantizedY = MathUtil::javaRound(y / kWeldEpsilon);
    return (static_cast<std::uint64_t>(quantizedX) << 32U) ^
           (static_cast<std::uint64_t>(quantizedY) & 0xffffffffULL);
}

std::vector<std::uint32_t> FinFaceTriangulator::weldedOutline(std::span<const Coordinate> outline)
{
    std::vector<std::uint32_t> welded;
    welded.reserve(outline.size());
    for (const std::uint32_t first : firstIndicesOf(outline))
    {
        if (welded.empty() || welded.back() != first)
        {
            welded.push_back(first);
        }
    }
    while (welded.size() > 1 && welded.back() == welded.front())
    {
        welded.pop_back();
    }
    return welded;
}

std::vector<std::uint32_t> FinFaceTriangulator::triangulate(std::span<const Coordinate> outline)
{
    Points points;
    points.reserve(outline.size());
    for (std::size_t i = 0; i < outline.size(); ++i)
    {
        points.push_back(cornerOf(outline, static_cast<std::uint32_t>(i)));
    }
    std::vector<Corner> polygon;
    for (const std::uint32_t index : weldedOutline(outline))
    {
        polygon.push_back(points[index]);
    }
    if (twiceSignedArea(polygon) < 0.0)
    {
        std::ranges::reverse(polygon);
    }
    std::vector<std::uint32_t> triangles = clipEars(std::move(polygon));
    placeTriangles(triangles, points, firstIndicesOf(outline));
    return triangles;
}

}  // namespace QtRocket
