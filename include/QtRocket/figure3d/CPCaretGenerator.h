#pragma once

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

/// OpenRocket's figure3d/geometry/components/CPCaretGenerator: the mesh of the centre of
/// pressure's caret, the CP symbol as a flat disc about the origin in the plane z = 0: a ring from
/// 0.9 kRadius to kRadius (0.06) round a filled circle of 0.75 kRadius. Every vertex has the
/// normal (0, 0, 1), the texture coordinates (0, 0) and the surface OUTSIDE (0), and every
/// triangle faces +z. The billboard shader turns the disc to the camera and sizes it on the screen
/// (CaretsPassState, run 3's CaretsPass).
///
/// The mesh, in this order (S the SEGMENT count of the quality, 18, 24 or 32: 3 S + 4 vertices,
/// 3 S triangles):
/// - the ring: S + 1 pairs of an outer and an inner vertex (the first pair repeated at the end),
///   2 S triangles;
/// - the filled circle: its centre, then S + 1 vertices on its rim, S triangles of a fan.
///
/// A port line by line, with Java's float arithmetic. An angle is (float) i / S * 2 * (float) pi
/// in float. Each cosine and sine is libm's of the widened float rounded to float (std::cos,
/// std::sin), whose last bit may differ from Java's, then multiplied by the radius in float. The
/// radii are kRadius * 0.9F and kRadius * 0.75F in float.
class CPCaretGenerator
{
public:
    /// RADIUS (in the units the billboard shader scales: CaretsPassState).
    static constexpr float kRadius = 0.06F;

    CPCaretGenerator() = delete;

    /// create(RenderQuality): the caret at the SEGMENT count of @p quality
    /// (RenderingConstants::segmentCount()).
    [[nodiscard]] static Mesh create(RenderQuality quality);
};

}  // namespace QtRocket
