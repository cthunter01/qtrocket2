#include "figure3d/Figure3DMeshPinChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/BugError.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket::Test
{

namespace
{

/// How many vertices a digest samples at most.
constexpr std::size_t kSamples = 8;
/// How many differences of one dump's vertices are listed at most.
constexpr std::size_t kMaxListedVertexDifferences = 20;
/// The relative rounding of a pinned double (eight significant digits) and of the sums.
constexpr double kPinnedDoubleRounding = 1e-8;

/// A triangle's three indices.
struct Triangle
{
    std::uint32_t a{};
    std::uint32_t b{};
    std::uint32_t c{};
};

/// The triangles of @p indices, in order.
[[nodiscard]] std::vector<Triangle> trianglesOf(std::span<const std::uint32_t> indices)
{
    QTROCKET_ASSERT(indices.size() % 3 == 0);
    std::vector<Triangle> triangles;
    triangles.reserve(indices.size() / 3);
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3)
    {
        triangles.push_back(Triangle{.a = indices[t], .b = indices[t + 1], .c = indices[t + 2]});
    }
    return triangles;
}

[[nodiscard]] bool isFaceTriangle(const Triangle& triangle, std::size_t faceLimit) noexcept
{
    return triangle.a < faceLimit && triangle.b < faceLimit && triangle.c < faceLimit;
}

/// (b - a) x (c - a), in double from the floats (MeshDigest.cross()).
[[nodiscard]] std::array<double, 3> crossOf(const MeshVertexValues& a, const MeshVertexValues& b,
                                            const MeshVertexValues& c)
{
    const double abx = static_cast<double>(b.position[0]) - static_cast<double>(a.position[0]);
    const double aby = static_cast<double>(b.position[1]) - static_cast<double>(a.position[1]);
    const double abz = static_cast<double>(b.position[2]) - static_cast<double>(a.position[2]);
    const double acx = static_cast<double>(c.position[0]) - static_cast<double>(a.position[0]);
    const double acy = static_cast<double>(c.position[1]) - static_cast<double>(a.position[1]);
    const double acz = static_cast<double>(c.position[2]) - static_cast<double>(a.position[2]);
    return {(aby * acz) - (abz * acy), (abz * acx) - (abx * acz), (abx * acy) - (aby * acx)};
}

/// The vertex @p index of @p vertices, which must exist.
[[nodiscard]] const MeshVertexValues& vertexAt(std::span<const MeshVertexValues> vertices,
                                               std::uint32_t                     index)
{
    QTROCKET_ASSERT(index < vertices.size());
    return vertices[index];
}

/// The surface id of @p vertex, which must be one.
[[nodiscard]] std::size_t surfaceOf(const MeshVertexValues& vertex)
{
    QTROCKET_ASSERT(vertex.surface >= 0 &&
                    static_cast<std::size_t>(vertex.surface) < kMeshSurfaceNames.size());
    return static_cast<std::size_t>(vertex.surface);
}

void addVertex(MeshSurfacePin& stats, const MeshVertexValues& vertex)
{
    ++stats.vertices;
    for (std::size_t i = 0; i < 3; ++i)
    {
        stats.sumPosition.at(i) += static_cast<double>(vertex.position.at(i));
        stats.sumNormal.at(i) += static_cast<double>(vertex.normal.at(i));
    }
    stats.sumUv[0] += static_cast<double>(vertex.uv[0]);
    stats.sumUv[1] += static_cast<double>(vertex.uv[1]);
}

/// Whether @p a and @p b lie at the same place (their floats equal: 0 equals -0).
[[nodiscard]] bool samePlace(const MeshVertexValues& a, const MeshVertexValues& b) noexcept
{
    return a.position[0] == b.position[0] && a.position[1] == b.position[1] &&
           a.position[2] == b.position[2];
}

/// How far a coordinate @p value can move: one ulp of it (Java's Math.ulp(float)), 0 for 0.
[[nodiscard]] double moveOf(float value) noexcept
{
    if (value == 0.0F)
    {
        return 0.0;
    }
    const float magnitude = std::abs(value);
    return static_cast<double>(std::nextafter(magnitude, std::numeric_limits<float>::infinity()) -
                               magnitude);
}

/// MeshDigest.ulpBound(): how far the length of (b - a) x (c - a) can move when every coordinate
/// that is not 0 moves by one ulp of itself (0 when two vertices lie at the same place), every
/// operation in double in the probe's order.
[[nodiscard]] double ulpBoundOf(const MeshVertexValues& a, const MeshVertexValues& b,
                                const MeshVertexValues& c)
{
    if (samePlace(a, b) || samePlace(a, c) || samePlace(b, c))
    {
        return 0.0;
    }
    std::array<double, 3> e1{};
    std::array<double, 3> e2{};
    std::array<double, 3> d1{};
    std::array<double, 3> d2{};
    for (std::size_t k = 0; k < 3; ++k)
    {
        const auto ak   = static_cast<double>(a.position.at(k));
        e1.at(k)        = static_cast<double>(b.position.at(k)) - ak;
        e2.at(k)        = static_cast<double>(c.position.at(k)) - ak;
        const double da = moveOf(a.position.at(k));
        d1.at(k)        = da + moveOf(b.position.at(k));
        d2.at(k)        = da + moveOf(c.position.at(k));
    }
    std::array<double, 3> bound{};
    for (std::size_t k = 0; k < 3; ++k)
    {
        const std::size_t i = (k + 1) % 3;
        const std::size_t j = (k + 2) % 3;
        bound.at(k)         = (d1.at(i) * std::abs(e2.at(j))) + (d1.at(j) * std::abs(e2.at(i))) +
                              (std::abs(e1.at(i)) * d2.at(j)) + (std::abs(e1.at(j)) * d2.at(i)) +
                              (d1.at(i) * d2.at(j)) + (d1.at(j) * d2.at(i));
    }
    return std::sqrt((bound[0] * bound[0]) + (bound[1] * bound[1]) + (bound[2] * bound[2]));
}

void addTriangle(MeshSurfacePin& stats, const MeshVertexValues& a, const MeshVertexValues& b,
                 const MeshVertexValues& c)
{
    ++stats.triangles;
    const std::array<double, 3> cross = crossOf(a, b, c);
    const double                twiceArea =
        std::sqrt((cross[0] * cross[0]) + (cross[1] * cross[1]) + (cross[2] * cross[2]));
    stats.area += twiceArea / 2;
    for (std::size_t i = 0; i < 3; ++i)
    {
        stats.orientedArea.at(i) += cross.at(i) / 2;
    }
    const double bound = ulpBoundOf(a, b, c);
    if (twiceArea < kMeshDegenerateTwiceArea)
    {
        ++stats.degenerate;
        if (twiceArea + bound >= kMeshDegenerateTwiceArea)
        {
            ++stats.fragile;
        }
        return;
    }
    std::array<double, 3> normals{};
    for (std::size_t i = 0; i < 3; ++i)
    {
        normals.at(i) = static_cast<double>(a.normal.at(i)) + static_cast<double>(b.normal.at(i)) +
                        static_cast<double>(c.normal.at(i));
    }
    const double dot = (cross[0] * normals[0]) + (cross[1] * normals[1]) + (cross[2] * normals[2]);
    if (dot < 0)
    {
        ++stats.flipped;
    }
    const double normalLength = std::sqrt((normals[0] * normals[0]) + (normals[1] * normals[1]) +
                                          (normals[2] * normals[2]));
    if (twiceArea - bound < kMeshDegenerateTwiceArea ||
        (!std::isnan(dot) && normalLength != 0.0 && dot != 0.0 &&
         std::abs(dot) <= bound * normalLength))
    {
        ++stats.fragile;
    }
}

/// min x, y, z, max x, y, z of @p vertices (0 for none).
[[nodiscard]] std::array<double, 6> boundsOf(std::span<const MeshVertexValues> vertices)
{
    if (vertices.empty())
    {
        return {};
    }
    std::array<float, 6> bounds{
        std::numeric_limits<float>::infinity(),  std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),  -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()};
    for (const MeshVertexValues& vertex : vertices)
    {
        for (std::size_t i = 0; i < 3; ++i)
        {
            bounds.at(i)     = std::min(bounds.at(i), vertex.position.at(i));
            bounds.at(i + 3) = std::max(bounds.at(i + 3), vertex.position.at(i));
        }
    }
    std::array<double, 6> result{};
    std::ranges::transform(bounds, result.begin(), [](float v) { return static_cast<double>(v); });
    return result;
}

[[nodiscard]] MeshVertexPin vertexPinOf(const MeshVertexValues& vertex)
{
    MeshVertexPin pin;
    for (std::size_t i = 0; i < 3; ++i)
    {
        pin.position.at(i) = static_cast<double>(vertex.position.at(i));
        pin.normal.at(i)   = static_cast<double>(vertex.normal.at(i));
    }
    pin.uv      = {static_cast<double>(vertex.uv[0]), static_cast<double>(vertex.uv[1])};
    pin.surface = vertex.surface;
    return pin;
}

/// Whether @p actual differs from @p expected by more than @p tolerance (a NaN equals a NaN alone).
[[nodiscard]] bool differs(double expected, double actual, double tolerance) noexcept
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) != std::isnan(actual);
    }
    return std::abs(expected - actual) > tolerance;
}

/// The tolerance of a sum @p s.
[[nodiscard]] double sumTolerance(double s) noexcept
{
    return kMeshSumTolerance * std::max(1.0, std::isnan(s) ? 1.0 : std::abs(s));
}

template <std::size_t N>
void compareNumbers(const std::array<double, N>& expected, const std::array<double, N>& actual,
                    double tolerance, std::string_view what, std::vector<std::string>& out)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        if (differs(expected.at(i), actual.at(i), tolerance))
        {
            out.push_back(std::format("{}[{}]: {}, not {}", what, i, actual.at(i), expected.at(i)));
        }
    }
}

template <std::size_t N>
void compareSums(const std::array<double, N>& expected, const std::array<double, N>& actual,
                 std::string_view what, std::vector<std::string>& out)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        if (differs(expected.at(i), actual.at(i), sumTolerance(expected.at(i))))
        {
            out.push_back(std::format("{}[{}]: {}, not {}", what, i, actual.at(i), expected.at(i)));
        }
    }
}

void compareCount(std::size_t expected, std::size_t actual, std::string_view what,
                  std::vector<std::string>& out)
{
    if (expected != actual)
    {
        out.push_back(std::format("{}: {}, not {}", what, actual, expected));
    }
}

void compareVertex(const MeshVertexPin& expected, const MeshVertexPin& actual,
                   std::string_view what, std::vector<std::string>& out)
{
    compareNumbers(expected.position, actual.position, kMeshPositionTolerance,
                   std::format("{} position", what), out);
    compareNumbers(expected.normal, actual.normal, kMeshDirectionTolerance,
                   std::format("{} normal", what), out);
    compareNumbers(expected.uv, actual.uv, kMeshDirectionTolerance, std::format("{} uv", what),
                   out);
    if (expected.surface != actual.surface)
    {
        out.push_back(
            std::format("{} surface: {}, not {}", what, actual.surface, expected.surface));
    }
}

/// Compares a classification's count, which may differ by the triangles the last bits of a
/// position could reclassify (@p fragile).
void compareClassified(std::size_t expected, std::size_t actual, std::size_t fragile,
                       std::string_view what, std::vector<std::string>& out)
{
    const std::size_t difference = expected > actual ? expected - actual : actual - expected;
    if (difference > fragile)
    {
        out.push_back(fragile == 0 ? std::format("{}: {}, not {}", what, actual, expected)
                                   : std::format("{}: {}, not {} (within {})", what, actual,
                                                 expected, fragile));
    }
}

void compareSurface(const MeshSurfacePin& expected, const MeshSurfacePin& actual,
                    std::string_view what, std::vector<std::string>& out)
{
    compareCount(expected.vertices, actual.vertices, std::format("{} vertices", what), out);
    compareCount(expected.triangles, actual.triangles, std::format("{} triangles", what), out);
    compareClassified(expected.degenerate, actual.degenerate, expected.fragile,
                      std::format("{} degenerate", what), out);
    compareClassified(expected.flipped, actual.flipped, expected.fragile,
                      std::format("{} flipped", what), out);
    compareSums(expected.sumPosition, actual.sumPosition, std::format("{} sumPosition", what), out);
    compareSums(expected.sumNormal, actual.sumNormal, std::format("{} sumNormal", what), out);
    compareSums(expected.sumUv, actual.sumUv, std::format("{} sumUv", what), out);
    compareSums(std::array<double, 1>{expected.area}, std::array<double, 1>{actual.area},
                std::format("{} area", what), out);
    compareSums(expected.orientedArea, actual.orientedArea, std::format("{} orientedArea", what),
                out);
}

void compareSurfaces(const MeshDigestPin& expected, const MeshDigestPin& actual,
                     std::string_view what, std::vector<std::string>& out)
{
    for (const auto& [id, stats] : expected.surfaces)
    {
        const std::string_view name  = kMeshSurfaceNames.at(static_cast<std::size_t>(id));
        const auto             found = actual.surfaces.find(id);
        if (found == actual.surfaces.end())
        {
            out.push_back(std::format("{}: no surface {}", what, name));
            continue;
        }
        compareSurface(stats, found->second, std::format("{} {}", what, name), out);
    }
    for (const auto& [id, stats] : actual.surfaces)
    {
        if (!expected.surfaces.contains(id))
        {
            out.push_back(std::format("{}: a surface {} the pin has not", what,
                                      kMeshSurfaceNames.at(static_cast<std::size_t>(id))));
        }
    }
}

void compareSamples(const MeshDigestPin& expected, const MeshDigestPin& actual,
                    std::string_view what, std::vector<std::string>& out)
{
    if (expected.samples.size() != actual.samples.size())
    {
        out.push_back(std::format("{}: {} samples, not {}", what, actual.samples.size(),
                                  expected.samples.size()));
        return;
    }
    for (std::size_t i = 0; i < expected.samples.size(); ++i)
    {
        const MeshSamplePin& e = expected.samples[i];
        const MeshSamplePin& a = actual.samples[i];
        if (e.index != a.index)
        {
            out.push_back(
                std::format("{} sample {}: vertex {}, not {}", what, i, a.index, e.index));
            continue;
        }
        compareVertex(e.vertex, a.vertex, std::format("{} vertex {}", what, e.index), out);
    }
}

/// 2D: the z of (b - a) x (c - a) in double.
[[nodiscard]] double crossZ(const MeshVertexValues& a, const MeshVertexValues& b,
                            const MeshVertexValues& c)
{
    return crossOf(a, b, c)[2];
}

/// Whether the point (x, y) lies inside the polygon of the first @p points vertices (even-odd).
[[nodiscard]] bool insideOutline(std::span<const MeshVertexValues> vertices, std::size_t points,
                                 double x, double y)
{
    bool inside = false;
    for (std::size_t i = 0, j = points - 1; i < points; j = i++)
    {
        const auto xi = static_cast<double>(vertices[i].position[0]);
        const auto yi = static_cast<double>(vertices[i].position[1]);
        const auto xj = static_cast<double>(vertices[j].position[0]);
        const auto yj = static_cast<double>(vertices[j].position[1]);
        if ((yi > y) != (yj > y) && x < ((xj - xi) * (y - yi) / (yj - yi)) + xi)
        {
            inside = !inside;
        }
    }
    return inside;
}

/// The sign of the orientation of (p, q, r) in x and y: 1, -1 or 0.
[[nodiscard]] int orientation(const MeshVertexValues& p, const MeshVertexValues& q,
                              const MeshVertexValues& r)
{
    const double z = crossZ(p, q, r);
    if (z > 0)
    {
        return 1;
    }
    return z < 0 ? -1 : 0;
}

/// Whether the segments (p1, p2) and (q1, q2) cross properly (each strictly on both sides of the
/// other).
[[nodiscard]] bool crossProperly(const MeshVertexValues& p1, const MeshVertexValues& p2,
                                 const MeshVertexValues& q1, const MeshVertexValues& q2)
{
    return orientation(p1, p2, q1) * orientation(p1, p2, q2) < 0 &&
           orientation(q1, q2, p1) * orientation(q1, q2, p2) < 0;
}

/// Whether the edge (u, v) of a front triangle crosses an edge of the outline it does not share
/// a vertex with.
[[nodiscard]] bool crossesOutline(std::span<const MeshVertexValues> vertices, std::size_t points,
                                  std::uint32_t u, std::uint32_t v)
{
    for (std::size_t i = 0; i < points; ++i)
    {
        const std::size_t j = (i + 1) % points;
        if (i == u || i == v || j == u || j == v)
        {
            continue;
        }
        if (crossProperly(vertices[u], vertices[v], vertices[i], vertices[j]))
        {
            return true;
        }
    }
    return false;
}

/// The problems of one front triangle of QtRocket's face: clockwise, its centroid outside the
/// outline, an edge crossing it.
void checkFrontTriangle(std::span<const MeshVertexValues> vertices, std::size_t points,
                        const Triangle& t, std::string_view what, std::vector<std::string>& out)
{
    const MeshVertexValues& a = vertices[t.a];
    const MeshVertexValues& b = vertices[t.b];
    const MeshVertexValues& c = vertices[t.c];
    const double            z = crossZ(a, b, c);
    if (std::abs(z) < kMeshDegenerateTwiceArea)
    {
        return;
    }
    const std::string name = std::format("{} front triangle ({}, {}, {})", what, t.a, t.b, t.c);
    if (z < 0)
    {
        out.push_back(name + " is clockwise");
    }
    const double x = (static_cast<double>(a.position[0]) + static_cast<double>(b.position[0]) +
                      static_cast<double>(c.position[0])) /
                     3;
    const double y = (static_cast<double>(a.position[1]) + static_cast<double>(b.position[1]) +
                      static_cast<double>(c.position[1])) /
                     3;
    if (!insideOutline(vertices, points, x, y))
    {
        out.push_back(name + " lies outside the outline");
    }
    if (crossesOutline(vertices, points, t.a, t.b) || crossesOutline(vertices, points, t.b, t.c) ||
        crossesOutline(vertices, points, t.c, t.a))
    {
        out.push_back(name + " crosses the outline");
    }
}

/// The front triangles (three indices below @p points) of @p parts, in order.
[[nodiscard]] std::vector<Triangle> frontTriangles(const std::vector<const MeshValues*>& parts,
                                                   std::size_t                           points)
{
    std::vector<Triangle> front;
    for (const MeshValues* part : parts)
    {
        for (const Triangle& t : trianglesOf(part->indices))
        {
            if (isFaceTriangle(t, points))
            {
                front.push_back(t);
            }
        }
    }
    return front;
}

void compareFace(const FinFacePin& expected, const FinFacePin& actual, std::string_view what,
                 std::vector<std::string>& out)
{
    compareCount(expected.points, actual.points, std::format("{} face points", what), out);
    // JTS keeps a point the outline repeats as a triangle of no area; QtRocket's ear clipper of
    // the welded outline makes none: the triangles that are not degenerate.
    compareCount(expected.triangles - expected.degenerate, actual.triangles - actual.degenerate,
                 std::format("{} face triangles (not degenerate)", what), out);
    if (actual.degenerate != 0)
    {
        out.push_back(std::format("{} face: {} degenerate triangles (the welded outline has none)",
                                  what, actual.degenerate));
    }
    if (differs(expected.area, actual.area, finFaceAreaTolerance(expected)))
    {
        out.push_back(std::format("{} face area: {}, not {} (within {})", what, actual.area,
                                  expected.area, finFaceAreaTolerance(expected)));
    }
    if (differs(expected.perimeter, actual.perimeter,
                (static_cast<double>(expected.points) * 2 * kMeshPositionTolerance) +
                    (kPinnedDoubleRounding * expected.perimeter)))
    {
        out.push_back(std::format("{} face perimeter: {}, not {}", what, actual.perimeter,
                                  expected.perimeter));
    }
}

void compareInstances(const std::vector<MeshInstancePin>&    expected,
                      const std::vector<MeshInstanceValues>& actual, std::string_view what,
                      std::vector<std::string>& out)
{
    if (expected.size() != actual.size())
    {
        out.push_back(
            std::format("{}: {} instances, not {}", what, actual.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const std::vector<std::string> differences =
            meshInstanceDifferences(expected[i], actual[i], std::format("{} instance {}", what, i));
        out.insert(out.end(), differences.begin(), differences.end());
    }
}

void compareMotor(const MeshComponentPin& expected, const MeshComponentValues& actual,
                  std::string_view what, std::vector<std::string>& out)
{
    if (expected.motor.has_value() != actual.motor.has_value())
    {
        out.push_back(std::format(
            "{}: {}", what, expected.motor.has_value() ? "no motor" : "a motor the pin has not"));
        return;
    }
    if (!expected.motor.has_value())
    {
        return;
    }
    const std::string              motor       = std::format("{} motor", what);
    const std::vector<std::string> differences = meshDigestDifferences(
        expected.motor->mesh, computeMeshDigest(actual.motor->mesh, 0), motor);
    out.insert(out.end(), differences.begin(), differences.end());
    compareInstances(expected.motor->instances, actual.motor->instances, motor, out);
}

void compareParts(const MeshComponentPin& expected, const MeshComponentValues& actual,
                  std::string_view what, std::vector<std::string>& out)
{
    if (expected.parts.size() != actual.parts.size())
    {
        out.push_back(
            std::format("{}: {} parts, not {}", what, actual.parts.size(), expected.parts.size()));
        return;
    }
    for (std::size_t i = 0; i < expected.parts.size(); ++i)
    {
        const std::string part = std::format("{} {}", what, expected.parts[i].role);
        if (expected.parts[i].role != actual.parts[i].role)
        {
            out.push_back(std::format("{}: the role {}", part, actual.parts[i].role));
            continue;
        }
        const std::vector<std::string> differences = meshDigestDifferences(
            expected.parts[i].digest,
            computeMeshDigest(actual.parts[i].mesh, 2 * actual.finOutlinePoints), part);
        out.insert(out.end(), differences.begin(), differences.end());
    }
}

void compareFaces(const MeshComponentPin& expected, const MeshComponentValues& actual,
                  std::string_view what, std::vector<std::string>& out)
{
    if (!expected.face.has_value())
    {
        if (actual.finOutlinePoints != 0)
        {
            out.push_back(std::format("{}: faces the pin has not", what));
        }
        return;
    }
    if (actual.finOutlinePoints != expected.face->points || actual.parts.empty())
    {
        out.push_back(std::format("{}: an outline of {} points, not {}", what,
                                  actual.finOutlinePoints, expected.face->points));
        return;
    }
    std::vector<const MeshValues*> parts;
    parts.reserve(actual.parts.size());
    for (const MeshPartValues& part : actual.parts)
    {
        parts.push_back(&part.mesh);
    }
    const std::vector<std::string> differences =
        finFaceDifferences(*expected.face, actual.parts.front().mesh.vertices, parts, what);
    out.insert(out.end(), differences.begin(), differences.end());
}

/// The triangles of @p indices but the face triangles, in order.
[[nodiscard]] std::vector<Triangle> otherTriangles(std::span<const std::uint32_t> indices,
                                                   std::size_t                    faceLimit)
{
    std::vector<Triangle> other;
    for (const Triangle& t : trianglesOf(indices))
    {
        if (!isFaceTriangle(t, faceLimit))
        {
            other.push_back(t);
        }
    }
    return other;
}

/// The face triangles of @p mesh (three indices below @p faceLimit) that are not degenerate.
[[nodiscard]] std::size_t solidFaceTriangles(const MeshValues& mesh, std::size_t faceLimit)
{
    std::size_t solid = 0;
    for (const Triangle& t : trianglesOf(mesh.indices))
    {
        if (!isFaceTriangle(t, faceLimit))
        {
            continue;
        }
        const std::array<double, 3> cross =
            crossOf(vertexAt(mesh.vertices, t.a), vertexAt(mesh.vertices, t.b),
                    vertexAt(mesh.vertices, t.c));
        if (std::sqrt((cross[0] * cross[0]) + (cross[1] * cross[1]) + (cross[2] * cross[2])) >=
            kMeshDegenerateTwiceArea)
        {
            ++solid;
        }
    }
    return solid;
}

void compareDumpIndices(const MeshDumpPin& expected, const MeshValues& actual,
                        std::size_t faceLimit, std::string_view what, std::vector<std::string>& out)
{
    const std::vector<Triangle> expectedOther = otherTriangles(expected.indices, faceLimit);
    const std::vector<Triangle> actualOther   = otherTriangles(actual.indices, faceLimit);
    compareCount(expectedOther.size(), actualOther.size(),
                 std::format("{} triangles (but the faces)", what), out);
    // The faces' triangles are the triangulator's: their number but JTS's degenerate ones.
    compareCount(solidFaceTriangles(meshValuesOf(expected), faceLimit),
                 solidFaceTriangles(actual, faceLimit),
                 std::format("{} face triangles (not degenerate)", what), out);
    for (std::size_t i = 0; i < std::min(expectedOther.size(), actualOther.size()); ++i)
    {
        const Triangle& e = expectedOther[i];
        const Triangle& a = actualOther[i];
        if (e.a != a.a || e.b != a.b || e.c != a.c)
        {
            out.push_back(
                std::format("{}: triangle {} (but the faces) is ({}, {}, {}), not ({}, {}, {})",
                            what, i, a.a, a.b, a.c, e.a, e.b, e.c));
            return;
        }
    }
}

}  // namespace

std::vector<std::size_t> meshSampleIndices(std::size_t vertexCount)
{
    std::vector<std::size_t> indices;
    indices.reserve(std::min(vertexCount, kSamples));
    if (vertexCount <= kSamples)
    {
        for (std::size_t k = 0; k < vertexCount; ++k)
        {
            indices.push_back(k);
        }
        return indices;
    }
    for (std::size_t i = 0; i < kSamples; ++i)
    {
        indices.push_back(i * (vertexCount - 1) / (kSamples - 1));
    }
    return indices;
}

std::uint64_t meshIndexHash(std::span<const std::uint32_t> indices, std::size_t faceLimit)
{
    constexpr std::uint64_t kOffsetBasis = 0xcbf29ce484222325ULL;
    constexpr std::uint64_t kPrime       = 0x100000001b3ULL;
    std::uint64_t           hash         = kOffsetBasis;
    for (const Triangle& t : trianglesOf(indices))
    {
        if (isFaceTriangle(t, faceLimit))
        {
            continue;
        }
        for (const std::uint32_t index : {t.a, t.b, t.c})
        {
            for (unsigned shift = 0; shift < 32; shift += 8)
            {
                hash ^= (index >> shift) & 0xffU;
                hash *= kPrime;
            }
        }
    }
    return hash;
}

MeshDigestPin computeMeshDigest(const MeshValues& mesh, std::size_t faceLimit)
{
    MeshDigestPin digest;
    digest.vertices  = mesh.vertices.size();
    digest.triangles = otherTriangles(mesh.indices, faceLimit).size();
    digest.bounds    = boundsOf(mesh.vertices);
    digest.indexHash = meshIndexHash(mesh.indices, faceLimit);
    std::array<MeshSurfacePin, kMeshSurfaceNames.size()> surfaces{};
    for (const MeshVertexValues& vertex : mesh.vertices)
    {
        addVertex(surfaces.at(surfaceOf(vertex)), vertex);
    }
    for (const Triangle& t : trianglesOf(mesh.indices))
    {
        if (isFaceTriangle(t, faceLimit))
        {
            continue;
        }
        const MeshVertexValues& a = vertexAt(mesh.vertices, t.a);
        const MeshVertexValues& b = vertexAt(mesh.vertices, t.b);
        const MeshVertexValues& c = vertexAt(mesh.vertices, t.c);
        QTROCKET_ASSERT(a.surface == b.surface && a.surface == c.surface);
        addTriangle(surfaces.at(surfaceOf(a)), a, b, c);
    }
    for (std::size_t id = 0; id < surfaces.size(); ++id)
    {
        if (surfaces.at(id).vertices != 0 || surfaces.at(id).triangles != 0)
        {
            digest.surfaces.emplace(static_cast<int>(id), surfaces.at(id));
        }
    }
    for (const std::size_t index : meshSampleIndices(mesh.vertices.size()))
    {
        digest.samples.push_back(
            MeshSamplePin{.index = index, .vertex = vertexPinOf(mesh.vertices[index])});
    }
    return digest;
}

FinFacePin computeFinFace(std::span<const MeshVertexValues>     vertices,
                          const std::vector<const MeshValues*>& parts, std::size_t points,
                          std::vector<std::string>& problems)
{
    QTROCKET_ASSERT(points >= 3 && vertices.size() >= 2 * points);
    const std::vector<Triangle> front = frontTriangles(parts, points);
    std::vector<Triangle>       back;
    for (const MeshValues* part : parts)
    {
        for (const Triangle& t : trianglesOf(part->indices))
        {
            if (isFaceTriangle(t, 2 * points) && !isFaceTriangle(t, points))
            {
                back.push_back(t);
            }
        }
    }
    const auto n = static_cast<std::uint32_t>(points);
    if (back.size() != front.size())
    {
        problems.push_back(
            std::format("front and back faces of {} and {} triangles", front.size(), back.size()));
    }
    for (std::size_t k = 0; k < std::min(front.size(), back.size()); ++k)
    {
        const Triangle& f = front[k];
        const Triangle& b = back[k];
        if (b.a != f.a + n || b.b != f.c + n || b.c != f.b + n)
        {
            problems.push_back(
                std::format("the back face does not mirror the front at triangle {}", k));
            break;
        }
    }
    FinFacePin face;
    face.points    = points;
    face.triangles = front.size();
    for (const Triangle& t : front)
    {
        const double z = crossZ(vertices[t.a], vertices[t.b], vertices[t.c]);
        face.area += z / 2;
        if (std::abs(z) < kMeshDegenerateTwiceArea)
        {
            ++face.degenerate;
        }
        else if (z < 0)
        {
            ++face.clockwise;
        }
    }
    for (std::size_t i = 0; i < points; ++i)
    {
        const MeshVertexValues& p = vertices[i];
        const MeshVertexValues& q = vertices[(i + 1) % points];
        const double dx = static_cast<double>(q.position[0]) - static_cast<double>(p.position[0]);
        const double dy = static_cast<double>(q.position[1]) - static_cast<double>(p.position[1]);
        face.perimeter += std::sqrt((dx * dx) + (dy * dy));
    }
    return face;
}

double finFaceAreaTolerance(const FinFacePin& expected) noexcept
{
    // Each coordinate within e moves a vertex by up to e sqrt(2) in x and y.
    return (std::numbers::sqrt2 * expected.perimeter * kMeshPositionTolerance) +
           (2.0 * static_cast<double>(expected.points) * kMeshPositionTolerance *
            kMeshPositionTolerance) +
           (kPinnedDoubleRounding * std::abs(expected.area));
}

std::vector<std::string> meshDigestDifferences(const MeshDigestPin& expected,
                                               const MeshDigestPin& actual, std::string_view what)
{
    std::vector<std::string> out;
    compareCount(expected.vertices, actual.vertices, std::format("{} vertices", what), out);
    compareCount(expected.triangles, actual.triangles, std::format("{} triangles", what), out);
    if (expected.indexHash != actual.indexHash)
    {
        out.push_back(std::format("{} index hash: {:016x}, not {:016x}", what, actual.indexHash,
                                  expected.indexHash));
    }
    compareNumbers(expected.bounds, actual.bounds, kMeshPositionTolerance,
                   std::format("{} bounds", what), out);
    compareSurfaces(expected, actual, what, out);
    compareSamples(expected, actual, what, out);
    return out;
}

std::vector<std::string> meshInstanceDifferences(const MeshInstancePin&    expected,
                                                 const MeshInstanceValues& actual,
                                                 std::string_view          what)
{
    std::vector<std::string> out;
    std::array<double, 16>   model{};
    std::ranges::transform(actual.model, model.begin(),
                           [](float v) { return static_cast<double>(v); });
    std::array<double, 6> aabb{};
    std::ranges::transform(actual.worldAabb, aabb.begin(),
                           [](float v) { return static_cast<double>(v); });
    compareNumbers(expected.model, model, kMeshMatrixTolerance, std::format("{} model", what), out);
    compareNumbers(expected.worldAabb, aabb, kMeshWorldPositionTolerance,
                   std::format("{} worldAabb", what), out);
    return out;
}

std::vector<std::string> finFaceDifferences(const FinFacePin&                     expected,
                                            std::span<const MeshVertexValues>     vertices,
                                            const std::vector<const MeshValues*>& parts,
                                            std::string_view                      what)
{
    std::vector<std::string> out;
    if (expected.points < 3 || vertices.size() < 2 * expected.points)
    {
        out.push_back(std::format("{}: {} vertices for an outline of {} points", what,
                                  vertices.size(), expected.points));
        return out;
    }
    std::vector<std::string> problems;
    const FinFacePin         actual = computeFinFace(vertices, parts, expected.points, problems);
    for (const std::string& problem : problems)
    {
        out.push_back(std::format("{}: {}", what, problem));
    }
    compareFace(expected, actual, what, out);
    for (const Triangle& t : frontTriangles(parts, expected.points))
    {
        checkFrontTriangle(vertices, expected.points, t, what, out);
    }
    return out;
}

std::vector<std::string> meshComponentDifferences(const MeshComponentPin&    expected,
                                                  const MeshComponentValues& actual)
{
    std::vector<std::string> out;
    const std::string        what = std::format("component {} '{}'", expected.tree, expected.name);
    compareParts(expected, actual, what, out);
    compareFaces(expected, actual, what, out);
    compareInstances(expected.instances, actual.instances, what, out);
    compareMotor(expected, actual, what, out);
    return out;
}

std::vector<std::string> meshDumpDifferences(const MeshDumpPin& expected, const MeshValues& actual,
                                             std::size_t faceLimit, std::string_view what)
{
    std::vector<std::string> out;
    if (expected.vertices.size() != actual.vertices.size())
    {
        out.push_back(std::format("{}: {} vertices, not {}", what, actual.vertices.size(),
                                  expected.vertices.size()));
        return out;
    }
    for (std::size_t i = 0; i < expected.vertices.size(); ++i)
    {
        if (out.size() >= kMaxListedVertexDifferences)
        {
            out.push_back(std::format("{}: more differences not listed", what));
            return out;
        }
        compareVertex(expected.vertices[i], vertexPinOf(actual.vertices[i]),
                      std::format("{} vertex {}", what, i), out);
    }
    compareDumpIndices(expected, actual, faceLimit, what, out);
    return out;
}

MeshValues meshValuesOf(const MeshDumpPin& dump)
{
    MeshValues mesh;
    mesh.indices = dump.indices;
    for (const MeshVertexPin& vertex : dump.vertices)
    {
        MeshVertexValues values;
        for (std::size_t i = 0; i < 3; ++i)
        {
            values.position.at(i) = static_cast<float>(vertex.position.at(i));
            values.normal.at(i)   = static_cast<float>(vertex.normal.at(i));
        }
        values.uv      = {static_cast<float>(vertex.uv[0]), static_cast<float>(vertex.uv[1])};
        values.surface = vertex.surface;
        mesh.vertices.push_back(values);
    }
    return mesh;
}

}  // namespace QtRocket::Test
