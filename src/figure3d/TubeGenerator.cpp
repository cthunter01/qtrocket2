#include "QtRocket/figure3d/TubeGenerator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

using Vertices    = std::vector<MeshVertex>;
using Indices     = std::vector<std::uint32_t>;
using RadiusPoint = TubeGenerator::RadiusPoint;
using Shoulder    = TubeGenerator::Shoulder;

/// Java's 2.0 * Math.PI (the doubling is exact).
constexpr double kTwoPi = 2.0 * std::numbers::pi;

/// TubeGenerator.IndexRange: a range [start, end) of an index list.
struct IndexRange
{
    std::size_t start{0};
    std::size_t end{0};
};

/// TubeGenerator.ProfileSections: where createFromProfile() put its walls and its caps.
struct ProfileSections
{
    IndexRange walls;
    IndexRange foreCap;
    IndexRange aftCap;
};

/// TubeGenerator.SectionedMesh: a shoulder's tube, its vertices and indices with their sections
/// (Java makes a Mesh of them, whose bounds nothing reads).
struct SectionedMesh
{
    Vertices        vertices;
    Indices         indices;
    ProfileSections sections;
};

/// The ends of createFromProfile(): which are capped, and the shoulders that offset the inner
/// wall (null for none, Java's null).
struct ProfileEnds
{
    bool            capFore{false};
    bool            capAft{false};
    const Shoulder* foreShoulder{nullptr};
    const Shoulder* aftShoulder{nullptr};
};

/// Java's Math.max(float, float) (NaN when either is NaN, 0.0 for 0.0 and -0.0): exact through
/// double, which holds every float.
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

/// Java's (float) Math.cos(theta) of a float angle (std::cos of the widened angle).
[[nodiscard]] float cosOf(float theta) noexcept
{
    return static_cast<float>(std::cos(static_cast<double>(theta)));
}

/// Java's (float) Math.sin(theta) of a float angle.
[[nodiscard]] float sinOf(float theta) noexcept
{
    return static_cast<float>(std::sin(static_cast<double>(theta)));
}

/// Java's (float) (2.0 * Math.PI * i / n): the angle of point @p i of @p n, rounded to float.
[[nodiscard]] float floatAngle(int i, int n) noexcept
{
    return static_cast<float>(kTwoPi * static_cast<double>(i) / static_cast<double>(n));
}

/// Java's 2.0 * Math.PI * i / n in double.
[[nodiscard]] double doubleAngle(int i, int n) noexcept
{
    return kTwoPi * static_cast<double>(i) / static_cast<double>(n);
}

/// An index of the list: Java's int.
[[nodiscard]] std::uint32_t indexOf(std::size_t value) noexcept
{
    return static_cast<std::uint32_t>(value);
}

/// An index computed in Java's int arithmetic.
[[nodiscard]] std::uint32_t indexOf(int value) noexcept
{
    return static_cast<std::uint32_t>(value);
}

void addVertex(Vertices& vertices, const Vector3f& position, const Vector3f& normal,
               const Vector2f& uv, SurfaceId surface)
{
    vertices.push_back(MeshVertex{
        .position = position, .normal = normal, .uv = uv, .surfaceId = surfaceIdValue(surface)});
}

void addTriangle(Indices& indices, std::uint32_t a, std::uint32_t b, std::uint32_t c)
{
    indices.push_back(a);
    indices.push_back(b);
    indices.push_back(c);
}

/// addQuadIndices(): (p1, p2, p3) and (p1, p3, p4).
void addQuadIndices(Indices& indices, std::uint32_t p1, std::uint32_t p2, std::uint32_t p3,
                    std::uint32_t p4)
{
    addTriangle(indices, p1, p2, p3);
    addTriangle(indices, p1, p3, p4);
}

/// addQuad(): a fore quad as addQuadIndices(), an aft one wound the other way.
void addQuad(Indices& indices, std::uint32_t p1, std::uint32_t p2, std::uint32_t p3,
             std::uint32_t p4, bool isFore)
{
    if (isFore)
    {
        addTriangle(indices, p1, p2, p3);
        addTriangle(indices, p1, p3, p4);
    }
    else
    {
        addTriangle(indices, p1, p4, p3);
        addTriangle(indices, p1, p3, p2);
    }
}

/// The profile sorted by position, as Java's
/// outerProfile.stream().sorted(Comparator.comparingDouble(RadiusPoint::position)): a stable sort
/// by Double.compare.
[[nodiscard]] std::vector<RadiusPoint> sortedProfile(std::span<const RadiusPoint> profile)
{
    std::vector<RadiusPoint> sorted(profile.begin(), profile.end());
    std::ranges::stable_sort(sorted, [](const RadiusPoint& a, const RadiusPoint& b) {
        return MathUtil::javaDoubleCompare(static_cast<double>(a.position),
                                           static_cast<double>(b.position)) < 0;
    });
    return sorted;
}

/// getCapUV(): the filled cap's texture coordinates, in metres (as Java).
[[nodiscard]] Vector2f capUv(const Vector3f& p) noexcept
{
    return {(p.y * 0.5F) + 0.5F, (p.z * 0.5F) + 0.5F};
}

/// getRingCapUV().
[[nodiscard]] Vector2f ringCapUv(float theta, float radius, float outerR, float innerR,
                                 bool isFore) noexcept
{
    const float u            = 1.0F - (theta / static_cast<float>(kTwoPi));
    const float radialSpan   = javaMaxFloat(outerR - innerR, 1.0e-6F);
    const float radialOffset = (outerR - radius) / radialSpan;
    const float v            = isFore ? 1.0F - radialOffset : radialOffset;
    return {u, v};
}

/// generateFilledCap(): a fan at @p x of the centre and n + 1 ring vertices, its triangles
/// indexed from @p capOffset.
void generateFilledCap(Vertices& vertices, Indices& indices, float radius, float x, int numSegments,
                       bool isFore, std::uint32_t capOffset)
{
    const bool      isCcwCulling = isFore;
    const Vector3f  normal(isCcwCulling ? -1.0F : 1.0F, 0.0F, 0.0F);
    const SurfaceId surface = isFore ? SurfaceId::FORE : SurfaceId::AFT;
    addVertex(vertices, Vector3f(x, 0.0F, 0.0F), normal, Vector2f(0.5F, 0.5F), surface);
    for (int i = 0; i <= numSegments; i++)
    {
        const float    theta = floatAngle(i, numSegments);
        const Vector3f p(x, radius * cosOf(theta), radius * sinOf(theta));
        addVertex(vertices, p, normal, capUv(p), surface);
    }
    for (int i = 0; i < numSegments; i++)
    {
        const std::uint32_t current = capOffset + 1U + indexOf(i);
        if (isCcwCulling)
        {
            addTriangle(indices, capOffset, current + 1U, current);
        }
        else
        {
            addTriangle(indices, capOffset, current, current + 1U);
        }
    }
}

/// generateRingCap(): four vertices and two triangles per segment at @p x, between @p innerR and
/// @p outerR.
void generateRingCap(Vertices& vertices, Indices& indices, float outerR, float innerR, float x,
                     int numSegments, bool isFore)
{
    const bool      isCcwCulling = isFore;
    const Vector3f  normal(isCcwCulling ? -1.0F : 1.0F, 0.0F, 0.0F);
    const SurfaceId surface = isFore ? SurfaceId::FORE : SurfaceId::AFT;
    for (int i = 0; i < numSegments; i++)
    {
        const float theta1 = floatAngle(i, numSegments);
        const float theta2 = floatAngle(i + 1, numSegments);
        const float cos1   = cosOf(theta1);
        const float sin1   = sinOf(theta1);
        const float cos2   = cosOf(theta2);
        const float sin2   = sinOf(theta2);

        const Vector3f pOuter1(x, outerR * cos1, outerR * sin1);
        const Vector3f pInner1(x, innerR * cos1, innerR * sin1);
        const Vector3f pOuter2(x, outerR * cos2, outerR * sin2);
        const Vector3f pInner2(x, innerR * cos2, innerR * sin2);

        const std::uint32_t base = indexOf(vertices.size());
        addVertex(vertices, pInner1, normal, ringCapUv(theta1, innerR, outerR, innerR, isFore),
                  surface);
        addVertex(vertices, pOuter1, normal, ringCapUv(theta1, outerR, outerR, innerR, isFore),
                  surface);
        addVertex(vertices, pOuter2, normal, ringCapUv(theta2, outerR, outerR, innerR, isFore),
                  surface);
        addVertex(vertices, pInner2, normal, ringCapUv(theta2, innerR, outerR, innerR, isFore),
                  surface);

        if (isCcwCulling)
        {
            addQuadIndices(indices, base, base + 3U, base + 2U, base + 1U);
        }
        else
        {
            addQuadIndices(indices, base, base + 1U, base + 2U, base + 3U);
        }
    }
}

/// One plate of addShoulderConnector(): an annulus at @p x between @p radius1 and @p radius2,
/// four vertices and a quad per segment; the angles in double (unlike the walls').
void addConnectorPlate(Vertices& vertices, Indices& indices, float x, float radius1, float radius2,
                       int segments, const Vector3f& normal, SurfaceId surface, bool foreWinding)
{
    for (int i = 0; i < segments; i++)
    {
        const std::uint32_t base   = indexOf(vertices.size());
        const double        theta1 = doubleAngle(i, segments);
        const double        theta2 = doubleAngle(i + 1, segments);
        const auto          cos1   = static_cast<float>(std::cos(theta1));
        const auto          sin1   = static_cast<float>(std::sin(theta1));
        const auto          cos2   = static_cast<float>(std::cos(theta2));
        const auto          sin2   = static_cast<float>(std::sin(theta2));

        const Vector2f uv(0.0F, 0.0F);
        addVertex(vertices, Vector3f(x, radius1 * cos1, radius1 * sin1), normal, uv, surface);
        addVertex(vertices, Vector3f(x, radius2 * cos1, radius2 * sin1), normal, uv, surface);
        addVertex(vertices, Vector3f(x, radius2 * cos2, radius2 * sin2), normal, uv, surface);
        addVertex(vertices, Vector3f(x, radius1 * cos2, radius1 * sin2), normal, uv, surface);
        addQuad(indices, base, base + 1U, base + 2U, base + 3U, foreWinding);
    }
}

/// The radii of a shoulder connector: the tube's and the shoulder's, outside and inside.
struct ConnectorRadii
{
    float tubeOuterR{0.0F};
    float shoulderOuterR{0.0F};
    float tubeInnerR{0.0F};
    float shoulderInnerR{0.0F};
};

/// addShoulderConnector(): the outer plate at @p xOuter (FORE or AFT) and, on a hollow tube, the
/// inner plate at @p xInner (INSIDE), wound the other way.
void addShoulderConnector(Vertices& vertices, Indices& indices, float xOuter, float xInner,
                          const ConnectorRadii& radii, int segments, bool isFore, bool isTubeFilled)
{
    const Vector3f normalOuter(isFore ? -1.0F : 1.0F, 0.0F, 0.0F);
    addConnectorPlate(vertices, indices, xOuter, radii.tubeOuterR, radii.shoulderOuterR, segments,
                      normalOuter, isFore ? SurfaceId::FORE : SurfaceId::AFT, isFore);
    if (!isTubeFilled)
    {
        // QtRocket's fix of OpenRocket bug 112: the inner plate's normal follows its winding.
        // Java's (isFore ? 1 : -1, 0, 0) (TubeGenerator.java:242) faces against the winding where
        // the shoulder's inner radius exceeds the tube's (most nose cones).
        const bool     facesAft = isFore == (radii.tubeInnerR >= radii.shoulderInnerR);
        const Vector3f normalInner(facesAft ? 1.0F : -1.0F, 0.0F, 0.0F);
        addConnectorPlate(vertices, indices, xInner, radii.tubeInnerR, radii.shoulderInnerR,
                          segments, normalInner, SurfaceId::INSIDE, !isFore);
    }
}

/// getAvgOuterSlope(): the first section's slope at the first point, the last's at the last, the
/// mean of the two around any other.
[[nodiscard]] float averageSlope(std::size_t points, const std::vector<float>& slopes,
                                 std::size_t i)
{
    if (i == 0)
    {
        return slopes.front();
    }
    if (i == points - 1)
    {
        return slopes.back();
    }
    return (slopes.at(i - 1) + slopes.at(i)) / 2.0F;
}

/// PASS 1 of createFromProfile(): the slope of each section, 0 for a section of no length.
[[nodiscard]] std::vector<float> sectionSlopes(const std::vector<RadiusPoint>& profile,
                                               float                           length)
{
    std::vector<float> slopes;
    slopes.reserve(profile.size() - 1);
    for (std::size_t i = 0; i + 1 < profile.size(); i++)
    {
        const RadiusPoint& start         = profile.at(i);
        const RadiusPoint& end           = profile.at(i + 1);
        const float        sectionLength = (end.position - start.position) * length;
        slopes.push_back(sectionLength != 0.0F ? (end.radius - start.radius) / sectionLength
                                               : 0.0F);
    }
    return slopes;
}

/// The inner wall's x at point @p i of the profile (createFromProfile()'s innerX): moved to the
/// fore shoulder's thickness at the first point whose next point lies beyond it, and to the aft
/// shoulder's for the points within it. @p foreOffsetAdded is Java's foreShoulderOffsetAdded.
[[nodiscard]] float innerXOf(const std::vector<RadiusPoint>& sorted, std::size_t i, float x,
                             float length, const ProfileEnds& ends, bool& foreOffsetAdded)
{
    const float halfLength = length / 2.0F;
    // A shoulder of any length above 0 offsets the inner wall here, whatever its radius (unlike
    // create(), which builds a shoulder only of a radius above 0 too).
    const bool hasForeShoulder = ends.foreShoulder != nullptr && ends.foreShoulder->length > 0.0;
    const bool hasAftShoulder  = ends.aftShoulder != nullptr && ends.aftShoulder->length > 0.0;
    float      innerX          = x;
    if (hasForeShoulder && !foreOffsetAdded && i + 1 < sorted.size())
    {
        const auto  foreThickness = static_cast<float>(ends.foreShoulder->thickness);
        const float nextX         = (sorted.at(i + 1).position - 0.5F) * length;
        if (nextX > -halfLength + foreThickness)
        {
            innerX          = foreThickness - halfLength;
            foreOffsetAdded = true;
        }
    }
    if (hasAftShoulder)
    {
        const auto aftThickness = static_cast<float>(ends.aftShoulder->thickness);
        if (x >= (halfLength - aftThickness))
        {
            innerX = halfLength - aftThickness;
        }
    }
    return innerX;
}

/// The profiles and slopes of createFromProfile().
struct Profiles
{
    std::vector<RadiusPoint> outer;
    std::vector<RadiusPoint> inner;
    std::vector<float>       outerSlopes;
    std::vector<float>       innerSlopes;
};

/// The inner profile of a hollow tube: max(0, r - wallThickness) at each point. A wall thicker
/// than every radius clamps the inside to a solid centre line, of which OpenRocket logs a warning
/// "Clamping hollow 3D profile to a solid centerline because wall thickness ... exceeds max outer
/// radius ..." (TubeGenerator.java:329-334); QtRocket logs nothing.
[[nodiscard]] std::vector<RadiusPoint> innerProfileOf(const std::vector<RadiusPoint>& outer,
                                                      float                           wallThickness)
{
    std::vector<RadiusPoint> inner;
    inner.reserve(outer.size());
    for (const RadiusPoint& p : outer)
    {
        inner.push_back(
            {.position = p.position, .radius = javaMaxFloat(0.0F, p.radius - wallThickness)});
    }
    return inner;
}

/// PASS 2 of createFromProfile(): the vertices of every ring, the outer one then, on a hollow
/// tube, the inner one after it.
void generateWallVertices(Vertices& vertices, const Profiles& profiles, float length,
                          int numSegments, bool isFilled, const ProfileEnds& ends)
{
    bool foreOffsetAdded = false;
    for (std::size_t i = 0; i < profiles.outer.size(); i++)
    {
        const RadiusPoint& currentPoint = profiles.outer.at(i);
        const float        x            = (currentPoint.position - 0.5F) * length;
        const float        v            = 1.0F - currentPoint.position;
        const float avgOuterSlope = averageSlope(profiles.outer.size(), profiles.outerSlopes, i);
        const float avgInnerSlope =
            isFilled ? 0.0F : averageSlope(profiles.outer.size(), profiles.innerSlopes, i);
        const float innerX =
            isFilled ? x : innerXOf(profiles.outer, i, x, length, ends, foreOffsetAdded);

        for (int j = 0; j <= numSegments; j++)
        {
            const float theta = floatAngle(j, numSegments);
            const float u     = 1.0F - (static_cast<float>(j) / static_cast<float>(numSegments));
            const float cos   = cosOf(theta);
            const float sin   = sinOf(theta);

            // QtRocket's fix of OpenRocket bug 109: the outward normal of r(x) is (-dr/dx, cos,
            // sin); Java's normalize(avgOuterSlope, cos, sin) (TubeGenerator.java:390) has the
            // axial sign the other way.
            const Vector3f nOuter = Vector3f(-avgOuterSlope, cos, sin).normalize();
            const Vector3f pOuter(x, currentPoint.radius * cos, currentPoint.radius * sin);
            addVertex(vertices, pOuter, nOuter, Vector2f(u, v), SurfaceId::OUTSIDE);

            if (!isFilled)
            {
                const RadiusPoint& currentInnerPoint = profiles.inner.at(i);
                // QtRocket's fix of OpenRocket bug 109: the inside's normal points to the axis,
                // (dr/dx, -cos, -sin); Java's normalize(-avgInnerSlope, -cos, -sin)
                // (TubeGenerator.java:397) has the axial sign the other way.
                const Vector3f nInner = Vector3f(avgInnerSlope, -cos, -sin).normalize();
                const Vector3f pInner(innerX, currentInnerPoint.radius * cos,
                                      currentInnerPoint.radius * sin);
                addVertex(vertices, pInner, nInner, Vector2f(u, v), SurfaceId::INSIDE);
            }
        }
    }
}

/// PASS 3 of createFromProfile(): the walls' quads.
void generateWallIndices(Indices& indices, std::size_t points, int numSegments, bool isFilled,
                         int vertexStartIndex)
{
    const int step            = isFilled ? 1 : 2;
    const int verticesPerRing = step * (numSegments + 1);
    for (int i = 0; std::cmp_less(i + 1, points); i++)
    {
        for (int j = 0; j < numSegments; j++)
        {
            const int p1Outer = vertexStartIndex + (i * verticesPerRing) + (j * step);
            const int p2Outer = vertexStartIndex + ((i + 1) * verticesPerRing) + (j * step);
            const int p3Outer = vertexStartIndex + ((i + 1) * verticesPerRing) + ((j + 1) * step);
            const int p4Outer = vertexStartIndex + (i * verticesPerRing) + ((j + 1) * step);

            addQuadIndices(indices, indexOf(p1Outer), indexOf(p4Outer), indexOf(p3Outer),
                           indexOf(p2Outer));

            if (!isFilled)
            {
                addQuadIndices(indices, indexOf(p1Outer + 1), indexOf(p2Outer + 1),
                               indexOf(p3Outer + 1), indexOf(p4Outer + 1));
            }
        }
    }
}

/// createFromProfile(): the walls of @p outerProfile and the caps @p ends asks for; the ranges of
/// the index list it added.
ProfileSections createFromProfile(Vertices& vertices, Indices& indices,
                                  std::span<const RadiusPoint> outerProfile, float wallThickness,
                                  float length, int numSegments, bool isFilled,
                                  int vertexStartIndex, const ProfileEnds& ends)
{
    if (outerProfile.size() < 2)
    {
        bug("Outer profile must contain at least two points.");
    }

    Profiles profiles;
    profiles.outer = sortedProfile(outerProfile);
    if (!isFilled)
    {
        profiles.inner = innerProfileOf(profiles.outer, wallThickness);
    }
    profiles.outerSlopes = sectionSlopes(profiles.outer, length);
    if (!isFilled)
    {
        profiles.innerSlopes = sectionSlopes(profiles.inner, length);
    }

    generateWallVertices(vertices, profiles, length, numSegments, isFilled, ends);

    ProfileSections sections;
    sections.walls.start = indices.size();
    generateWallIndices(indices, profiles.outer.size(), numSegments, isFilled, vertexStartIndex);
    sections.walls.end = indices.size();

    // PASS 4: the end caps (only for ends without shoulders).
    sections.foreCap.start        = indices.size();
    const RadiusPoint& firstPoint = profiles.outer.front();
    if (ends.capFore && firstPoint.radius > 0.0F)
    {
        const float firstX = (firstPoint.position - 0.5F) * length;
        if (isFilled)
        {
            generateFilledCap(vertices, indices, firstPoint.radius, firstX, numSegments, true,
                              indexOf(vertices.size()));
        }
        else
        {
            generateRingCap(vertices, indices, firstPoint.radius, profiles.inner.front().radius,
                            firstX, numSegments, true);
        }
    }
    sections.foreCap.end = indices.size();

    sections.aftCap.start        = indices.size();
    const RadiusPoint& lastPoint = profiles.outer.back();
    if (ends.capAft && lastPoint.radius > 0.0F)
    {
        const float lastX = (lastPoint.position - 0.5F) * length;
        if (isFilled)
        {
            // QtRocket's fix of OpenRocket bug 110: the aft cap faces aft (normal +x, surface
            // AFT, the triangles (centre, i, i + 1)); Java passes isFore = true here
            // (TubeGenerator.java:448), so that the aft end of a filled part looks open from
            // behind.
            generateFilledCap(vertices, indices, lastPoint.radius, lastX, numSegments, false,
                              indexOf(vertices.size()));
        }
        else
        {
            generateRingCap(vertices, indices, lastPoint.radius, profiles.inner.back().radius,
                            lastX, numSegments, false);
        }
    }
    sections.aftCap.end = indices.size();
    return sections;
}

/// createSectionedTube(): a hollow cylinder with both ring caps, and its sections.
[[nodiscard]] SectionedMesh createSectionedTube(float outerRadius, float wallThickness,
                                                float length, int numSegments)
{
    SectionedMesh                    tube;
    const std::array<RadiusPoint, 2> profile{
        {{.position = 0.0F, .radius = outerRadius}, {.position = 1.0F, .radius = outerRadius}}};
    tube.sections = createFromProfile(
        tube.vertices, tube.indices, profile, wallThickness, length, numSegments, false, 0,
        ProfileEnds{
            .capFore = true, .capAft = true, .foreShoulder = nullptr, .aftShoulder = nullptr});
    return tube;
}

/// copyIndexRange().
void copyIndexRange(Indices& destination, const Indices& source, const IndexRange& range)
{
    destination.insert(destination.end(), source.begin() + static_cast<std::ptrdiff_t>(range.start),
                       source.begin() + static_cast<std::ptrdiff_t>(range.end));
}

/// Adds @p dx to the x of the inner vertices (the odd ones) of @p vertices from @p from to @p to:
/// Java's v.position.x += t (and -= t, which is += -t exactly).
void shiftInnerVertices(Vertices& vertices, std::size_t from, std::size_t to, float dx)
{
    for (std::size_t i = from; i < to; i++)
    {
        if (i % 2 == 1)
        {
            vertices.at(i).position.x += dx;
        }
    }
}

/// The end of a shoulder's mesh: its vertices moved by @p translateX into @p vertices, its indices
/// offset into @p indices (Java's loop over shoulderVertices and addAllOffset()).
void appendShoulder(Vertices& vertices, Indices& indices, Vertices shoulderVertices,
                    const Indices& shoulderIndices, float translateX)
{
    const std::uint32_t offset = indexOf(vertices.size());
    for (MeshVertex& vertex : shoulderVertices)
    {
        vertex.position.x += translateX;
        vertices.push_back(vertex);
    }
    for (const std::uint32_t index : shoulderIndices)
    {
        indices.push_back(index + offset);
    }
}

/// Step 2 of create(): the fore shoulder and its connection plates.
void addForeShoulder(Vertices& vertices, Indices& indices, const RadiusPoint& tubeForePoint,
                     const Shoulder& shoulder, float wallThickness, float length, int numSegments,
                     bool isFilled)
{
    const ConnectorRadii radii{
        .tubeOuterR     = tubeForePoint.radius,
        .shoulderOuterR = static_cast<float>(shoulder.radius),
        .tubeInnerR     = javaMaxFloat(0.0F, tubeForePoint.radius - wallThickness),
        .shoulderInnerR =
            static_cast<float>(MathUtil::javaMax(0.0, shoulder.radius - shoulder.thickness))};
    addShoulderConnector(vertices, indices, -length / 2.0F,
                         (-length / 2.0F) + static_cast<float>(shoulder.thickness), radii,
                         numSegments, true, isFilled);

    SectionedMesh generated = createSectionedTube(static_cast<float>(shoulder.radius),
                                                  static_cast<float>(shoulder.thickness),
                                                  static_cast<float>(shoulder.length), numSegments);
    Vertices&     shoulderVertices = generated.vertices;
    Indices       newShoulderIndices;
    const std::size_t verticesPerRing = 2 * static_cast<std::size_t>(numSegments + 1);
    const auto        thickness       = static_cast<float>(shoulder.thickness);

    if (shoulder.isCapped)
    {
        // The inner shell shortened at the free end, and at the connection end to match the
        // offset connector.
        shiftInnerVertices(shoulderVertices, 0, verticesPerRing, thickness);
        shiftInnerVertices(shoulderVertices, verticesPerRing, 2 * verticesPerRing, thickness);
        copyIndexRange(newShoulderIndices, generated.indices, generated.sections.walls);

        const auto  sLength = static_cast<float>(shoulder.length);
        const auto  sRadius = static_cast<float>(shoulder.radius);
        const auto  sThick  = static_cast<float>(shoulder.thickness);
        const float sInnerR = javaMaxFloat(0.0F, sRadius - sThick);
        generateFilledCap(shoulderVertices, newShoulderIndices, sRadius, -sLength / 2.0F,
                          numSegments, true, indexOf(shoulderVertices.size()));
        generateFilledCap(shoulderVertices, newShoulderIndices, sInnerR, (-sLength / 2.0F) + sThick,
                          numSegments, false, indexOf(shoulderVertices.size()));
    }
    else
    {
        shiftInnerVertices(shoulderVertices, verticesPerRing, 2 * verticesPerRing, thickness);
        copyIndexRange(newShoulderIndices, generated.indices, generated.sections.walls);
        copyIndexRange(newShoulderIndices, generated.indices, generated.sections.foreCap);
    }

    const float shoulderTranslateX =
        (-length / 2.0F) - (static_cast<float>(shoulder.length) / 2.0F);
    appendShoulder(vertices, indices, std::move(shoulderVertices), newShoulderIndices,
                   shoulderTranslateX);
}

/// Step 3 of create(): the aft shoulder and its connection plates.
void addAftShoulder(Vertices& vertices, Indices& indices, const RadiusPoint& tubeAftPoint,
                    const Shoulder& shoulder, float wallThickness, float length, int numSegments,
                    bool isFilled)
{
    const ConnectorRadii radii{
        .tubeOuterR     = tubeAftPoint.radius,
        .shoulderOuterR = static_cast<float>(shoulder.radius),
        .tubeInnerR     = javaMaxFloat(0.0F, tubeAftPoint.radius - wallThickness),
        .shoulderInnerR =
            static_cast<float>(MathUtil::javaMax(0.0, shoulder.radius - shoulder.thickness))};
    addShoulderConnector(vertices, indices, length / 2.0F,
                         (length / 2.0F) - static_cast<float>(shoulder.thickness), radii,
                         numSegments, false, isFilled);

    SectionedMesh generated = createSectionedTube(static_cast<float>(shoulder.radius),
                                                  static_cast<float>(shoulder.thickness),
                                                  static_cast<float>(shoulder.length), numSegments);
    Vertices&     shoulderVertices = generated.vertices;
    Indices       newShoulderIndices;
    const std::size_t verticesPerRing = 2 * static_cast<std::size_t>(numSegments + 1);
    const auto        thickness       = static_cast<float>(shoulder.thickness);

    if (shoulder.isCapped)
    {
        // The inner shell shortened at the free end, and at the connection end to match the
        // offset connector (Java's -= thickness: x + -thickness is x - thickness exactly).
        shiftInnerVertices(shoulderVertices, verticesPerRing, 2 * verticesPerRing, -thickness);
        shiftInnerVertices(shoulderVertices, 0, verticesPerRing, -thickness);
        copyIndexRange(newShoulderIndices, generated.indices, generated.sections.walls);

        const auto  sLength = static_cast<float>(shoulder.length);
        const auto  sRadius = static_cast<float>(shoulder.radius);
        const auto  sThick  = static_cast<float>(shoulder.thickness);
        const float sInnerR = javaMaxFloat(0.0F, sRadius - sThick);
        generateFilledCap(shoulderVertices, newShoulderIndices, sRadius, sLength / 2.0F,
                          numSegments, false, indexOf(shoulderVertices.size()));
        generateFilledCap(shoulderVertices, newShoulderIndices, sInnerR, (sLength / 2.0F) - sThick,
                          numSegments, true, indexOf(shoulderVertices.size()));
    }
    else
    {
        shiftInnerVertices(shoulderVertices, 0, verticesPerRing, -thickness);
        copyIndexRange(newShoulderIndices, generated.indices, generated.sections.walls);
        copyIndexRange(newShoulderIndices, generated.indices, generated.sections.aftCap);
    }

    const float shoulderTranslateX = (length / 2.0F) + (static_cast<float>(shoulder.length) / 2.0F);
    appendShoulder(vertices, indices, std::move(shoulderVertices), newShoulderIndices,
                   shoulderTranslateX);
}

/// Whether @p shoulder is built: it exists (not null), of a length and a radius above 0.
[[nodiscard]] bool isBuilt(const Shoulder* shoulder) noexcept
{
    return shoulder != nullptr && shoulder->length > 0.0 && shoulder->radius > 0.0;
}

}  // namespace

Mesh TubeGenerator::create(std::span<const RadiusPoint> outerProfile, float wallThickness,
                           float length, int numSegments, bool isFilled,
                           const std::optional<Shoulder>& foreShoulder,
                           const std::optional<Shoulder>& aftShoulder)
{
    Vertices vertexList;
    Indices  indexList;

    // Java's null for a missing shoulder.
    const Shoulder* const fore = foreShoulder.has_value() ? &*foreShoulder : nullptr;
    const Shoulder* const aft  = aftShoulder.has_value() ? &*aftShoulder : nullptr;

    const bool hasForeShoulder = isBuilt(fore);
    const bool hasAftShoulder  = isBuilt(aft);

    // 1. The main tube body, with open ends where shoulders will attach.
    createFromProfile(vertexList, indexList, outerProfile, wallThickness, length, numSegments,
                      isFilled, 0,
                      ProfileEnds{.capFore      = !hasForeShoulder,
                                  .capAft       = !hasAftShoulder,
                                  .foreShoulder = fore,
                                  .aftShoulder  = aft});

    const std::vector<RadiusPoint> sortedOuterProfile = sortedProfile(outerProfile);
    const RadiusPoint              tubeForePoint      = sortedOuterProfile.front();
    const RadiusPoint              tubeAftPoint       = sortedOuterProfile.back();

    // 2. The fore shoulder and its connection plates.
    if (hasForeShoulder)
    {
        addForeShoulder(vertexList, indexList, tubeForePoint, *fore, wallThickness, length,
                        numSegments, isFilled);
    }

    // 3. The aft shoulder and its connection plates.
    if (hasAftShoulder)
    {
        addAftShoulder(vertexList, indexList, tubeAftPoint, *aft, wallThickness, length,
                       numSegments, isFilled);
    }

    return {std::move(vertexList), std::move(indexList)};
}

Mesh TubeGenerator::create(float foreOuterRadius, float aftOuterRadius, float wallThickness,
                           float length, int numSegments, bool isFilled)
{
    const std::array<RadiusPoint, 2> profile{{{.position = 0.0F, .radius = foreOuterRadius},
                                              {.position = 1.0F, .radius = aftOuterRadius}}};
    return create(profile, wallThickness, length, numSegments, isFilled, std::nullopt,
                  std::nullopt);
}

Mesh TubeGenerator::create(float outerRadius, float wallThickness, float length, int numSegments,
                           bool isFilled)
{
    return create(outerRadius, outerRadius, wallThickness, length, numSegments, isFilled);
}

Mesh TubeGenerator::create(float foreOuterRadius, float aftOuterRadius, float wallThickness,
                           float length, int numSegments, bool isFilled, bool capFore, bool capAft)
{
    Vertices                         vertexList;
    Indices                          indexList;
    const std::array<RadiusPoint, 2> profile{{{.position = 0.0F, .radius = foreOuterRadius},
                                              {.position = 1.0F, .radius = aftOuterRadius}}};
    createFromProfile(
        vertexList, indexList, profile, wallThickness, length, numSegments, isFilled, 0,
        ProfileEnds{
            .capFore = capFore, .capAft = capAft, .foreShoulder = nullptr, .aftShoulder = nullptr});
    return {std::move(vertexList), std::move(indexList)};
}

}  // namespace QtRocket
