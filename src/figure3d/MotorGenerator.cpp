#include "QtRocket/figure3d/MotorGenerator.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/motor/Motor.h"

namespace QtRocket
{

namespace
{

/// v where the body ends and the nozzle ring begins, at the back of the motor (BODY_V_MIN).
constexpr float kBodyVMin = 0.125F;
/// v where the body ends and the front cap begins (BODY_V_MAX).
constexpr float kBodyVMax = 0.875F;
/// v at which the nozzle ring starts, the nozzle cone taking everything below (NOZZLE_RING_V_MIN).
constexpr float kNozzleRingVMin = 0.1F;

/// FRONT_CAP_RINGS
constexpr int kFrontCapRings = 5;
/// NOZZLE_RING_DIVISIONS
constexpr int kNozzleRingDivisions = 3;
/// NOZZLE_CONE_DIVISIONS
constexpr int kNozzleConeDivisions = 4;

/// NOZZLE_INNER_RADIUS_FRACTION
constexpr float kNozzleInnerRadiusFraction = 0.8F;
/// NOZZLE_DEPTH_FRACTION
constexpr float kNozzleDepthFraction = 0.05F;

using Vertices = std::vector<MeshVertex>;
using Indices  = std::vector<std::uint32_t>;

/// u = (float) i / segments, and the cosine and sine of the angle u * 2 * pi in float, each
/// (float) Math.cos of the widened float.
struct RingPoint
{
    float u{0.0F};
    float cosTheta{0.0F};
    float sinTheta{0.0F};
};

[[nodiscard]] RingPoint ringPoint(int i, int segments) noexcept
{
    const float u     = static_cast<float>(i) / static_cast<float>(segments);
    const float theta = (u * 2.0F) * JomlMath::kPi;
    return {.u        = u,
            .cosTheta = static_cast<float>(std::cos(static_cast<double>(theta))),
            .sinTheta = static_cast<float>(std::sin(static_cast<double>(theta)))};
}

/// A vertex of the surface OUTSIDE (0), the only one the motor has.
[[nodiscard]] MeshVertex motorVertex(const Vector3f& position, const Vector3f& normal,
                                     const Vector2f& uv) noexcept
{
    return MeshVertex{.position  = position,
                      .normal    = normal,
                      .uv        = uv,
                      .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
}

/// Appends the triangle (a, b, c).
void addTriangle(Indices& indices, int a, int b, int c)
{
    indices.push_back(static_cast<std::uint32_t>(a));
    indices.push_back(static_cast<std::uint32_t>(b));
    indices.push_back(static_cast<std::uint32_t>(c));
}

/// The index the next vertex of @p vertices gets.
[[nodiscard]] int nextIndex(const Vertices& vertices)
{
    return static_cast<int>(vertices.size());
}

/// Adds one ring of segments + 1 vertices around the x axis, all sharing @p normal and @p v. The
/// ring repeats its first position at u = 1 rather than closing on itself, so the texture does not
/// wrap over the seam (addRing).
void addRing(Vertices& vertices, float x, float ringRadius, float v, const Vector3f& normal,
             int segments)
{
    for (int i = 0; i <= segments; ++i)
    {
        const RingPoint point = ringPoint(i, segments);
        vertices.push_back(
            motorVertex(Vector3f(x, ringRadius * point.cosTheta, ringRadius * point.sinTheta),
                        normal, Vector2f(point.u, v)));
    }
}

/// As addRing(), but every vertex takes the normal of the cone surface rather than a shared one
/// (addConeRing).
void addConeRing(Vertices& vertices, const Vector3f& apex, float x, float ringRadius, float v,
                 int segments)
{
    for (int i = 0; i <= segments; ++i)
    {
        const RingPoint point = ringPoint(i, segments);

        const Vector3f p(x, ringRadius * point.cosTheta, ringRadius * point.sinTheta);
        Vector3f       toApex(apex);
        toApex.sub(p);
        // QtRocket's fix of OpenRocket bug 113 (MotorGenerator.java:207; figure3d-meshes'
        // fixes.py): the cone's own normal, aft and towards the axis, where Java's
        // (radialDir x toApex) x radialDir keeps toApex's axial part alone, (-1, 0, 0).
        const Vector3f normal =
            Vector3f(ringRadius, toApex.x * point.cosTheta, toApex.x * point.sinTheta).normalize();

        vertices.push_back(motorVertex(p, normal, Vector2f(point.u, v)));
    }
}

/// Joins the centre vertex at @p centreIndex to the ring that follows it (fanFromCentre).
void fanFromCentre(Indices& indices, int centreIndex, int segments)
{
    for (int i = 0; i < segments; ++i)
    {
        addTriangle(indices, centreIndex, centreIndex + 1 + i, centreIndex + 1 + i + 1);
    }
}

/// As fanFromCentre(), wound the other way for a face pointing along -x (fanFromCentreReversed).
void fanFromCentreReversed(Indices& indices, int centreIndex, int segments)
{
    for (int i = 0; i < segments; ++i)
    {
        addTriangle(indices, centreIndex, centreIndex + 1 + i + 1, centreIndex + 1 + i);
    }
}

/// Joins two concentric rings into a band of quads, facing +x (stitchRings).
void stitchRings(Indices& indices, int ringStart, int nextRingStart, int segments)
{
    for (int i = 0; i < segments; ++i)
    {
        const int p1 = ringStart + i;
        const int p2 = p1 + 1;
        const int p3 = nextRingStart + i + 1;
        const int p4 = nextRingStart + i;

        addTriangle(indices, p1, p4, p2);
        addTriangle(indices, p2, p4, p3);
    }
}

/// As stitchRings(), wound the other way for a face pointing along -x (stitchRingsReversed).
void stitchRingsReversed(Indices& indices, int ringStart, int nextRingStart, int segments)
{
    for (int i = 0; i < segments; ++i)
    {
        const int p1 = ringStart + i;
        const int p2 = p1 + 1;
        const int p3 = nextRingStart + i + 1;
        const int p4 = nextRingStart + i;

        addTriangle(indices, p1, p2, p4);
        addTriangle(indices, p2, p3, p4);
    }
}

/// The outer tube of the motor (addBody).
void addBody(Vertices& vertices, Indices& indices, float halfLength, float radius, int segments)
{
    const int bodyStartIndex = nextIndex(vertices);
    for (int i = 0; i <= segments; ++i)
    {
        const RingPoint point = ringPoint(i, segments);

        const Vector3f normal(0.0F, point.cosTheta, point.sinTheta);
        vertices.push_back(
            motorVertex(Vector3f(-halfLength, radius * point.cosTheta, radius * point.sinTheta),
                        normal, Vector2f(point.u, kBodyVMin)));
        vertices.push_back(
            motorVertex(Vector3f(halfLength, radius * point.cosTheta, radius * point.sinTheta),
                        normal, Vector2f(point.u, kBodyVMax)));
    }

    // The two ends alternate in the vertex list, so a segment's quad is four consecutive entries
    // rather than one entry in each of two separate rings.
    for (int i = 0; i < segments; ++i)
    {
        const int p1 = bodyStartIndex + (i * 2);
        const int p2 = p1 + 1;
        const int p3 = p1 + 3;
        const int p4 = p1 + 2;
        addTriangle(indices, p1, p4, p2);
        addTriangle(indices, p2, p4, p3);
    }
}

/// The flat disk closing the front of the motor, facing -x (addFrontCap).
void addFrontCap(Vertices& vertices, Indices& indices, float halfLength, float radius, int segments)
{
    const int      frontCapStartIndex = nextIndex(vertices);
    const Vector3f frontNormal(-1.0F, 0.0F, 0.0F);

    for (int r = 0; r <= kFrontCapRings; ++r)
    {
        const float radialFactor  = static_cast<float>(r) / static_cast<float>(kFrontCapRings);
        const float currentRadius = radius * radialFactor;
        // v runs from the centre (1.0) out to the edge, where the body starts.
        const float v = 1.0F - ((1.0F - kBodyVMax) * radialFactor);

        if (r == 0)
        {
            vertices.push_back(
                motorVertex(Vector3f(-halfLength, 0.0F, 0.0F), frontNormal, Vector2f(0.5F, v)));
        }
        else
        {
            addRing(vertices, -halfLength, currentRadius, v, frontNormal, segments);
        }
    }

    fanFromCentreReversed(indices, frontCapStartIndex, segments);
    for (int r = 1; r < kFrontCapRings; ++r)
    {
        const int ringStart = frontCapStartIndex + 1 + ((r - 1) * (segments + 1));
        stitchRingsReversed(indices, ringStart, ringStart + segments + 1, segments);
    }
}

/// The flat annulus around the nozzle at the back of the motor, facing +x (addNozzleRing).
void addNozzleRing(Vertices& vertices, Indices& indices, float halfLength, float radius,
                   float nozzleInnerRadius, int segments)
{
    const int      nozzleRingStartIndex = nextIndex(vertices);
    const Vector3f nozzleRingNormal(1.0F, 0.0F, 0.0F);

    for (int r = 0; r <= kNozzleRingDivisions; ++r)
    {
        const float radialFactor = static_cast<float>(r) / static_cast<float>(kNozzleRingDivisions);
        const float currentRadius =
            nozzleInnerRadius + ((radius - nozzleInnerRadius) * radialFactor);
        // v runs from the inner edge out to where the body starts.
        const float v = kNozzleRingVMin + ((kBodyVMin - kNozzleRingVMin) * radialFactor);

        addRing(vertices, halfLength, currentRadius, v, nozzleRingNormal, segments);
    }

    for (int r = 0; r < kNozzleRingDivisions; ++r)
    {
        const int ringStart = nozzleRingStartIndex + (r * (segments + 1));
        stitchRings(indices, ringStart, ringStart + segments + 1, segments);
    }
}

/// The cone recessed into the back of the motor (addNozzleCone).
void addNozzleCone(Vertices& vertices, Indices& indices, float halfLength, float nozzleDepth,
                   float nozzleInnerRadius, int segments)
{
    const int      nozzleConeStartIndex = nextIndex(vertices);
    const Vector3f apex(halfLength - nozzleDepth, 0.0F, 0.0F);

    for (int r = 0; r <= kNozzleConeDivisions; ++r)
    {
        const float radialFactor = static_cast<float>(r) / static_cast<float>(kNozzleConeDivisions);
        const float currentRadius = nozzleInnerRadius * radialFactor;
        const float v             = kNozzleRingVMin * radialFactor;
        // Walk the apex out to the mouth as the radius grows.
        const float x = halfLength - (nozzleDepth * (1.0F - radialFactor));

        if (r == 0)
        {
            vertices.push_back(motorVertex(apex, Vector3f(1.0F, 0.0F, 0.0F), Vector2f(0.5F, v)));
        }
        else
        {
            addConeRing(vertices, apex, x, currentRadius, v, segments);
        }
    }

    fanFromCentre(indices, nozzleConeStartIndex, segments);
    for (int r = 1; r < kNozzleConeDivisions; ++r)
    {
        const int ringStart = nozzleConeStartIndex + 1 + ((r - 1) * (segments + 1));
        stitchRings(indices, ringStart, ringStart + segments + 1, segments);
    }
}

}  // namespace

Mesh MotorGenerator::create(const Motor& motor, RenderQuality quality)
{
    Vertices vertices;
    Indices  indices;

    const auto  length     = static_cast<float>(motor.getLength());
    const float radius     = static_cast<float>(motor.getDiameter()) / 2.0F;
    const float halfLength = length / 2.0F;

    const int segments = RenderingConstants::complexSegmentCount(quality);

    const float nozzleInnerRadius = radius * kNozzleInnerRadiusFraction;
    const float nozzleDepth       = length * kNozzleDepthFraction;

    addBody(vertices, indices, halfLength, radius, segments);
    addFrontCap(vertices, indices, halfLength, radius, segments);
    addNozzleRing(vertices, indices, halfLength, radius, nozzleInnerRadius, segments);
    addNozzleCone(vertices, indices, halfLength, nozzleDepth, nozzleInnerRadius, segments);

    return {std::move(vertices), std::move(indices)};
}

}  // namespace QtRocket
