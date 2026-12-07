#pragma once

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

/// OpenRocket's figure3d/geometry/components/CGCaretGenerator: the mesh of the centre of gravity's
/// caret, the CG symbol as a flat disc of radius kRadius (0.06) about the origin in the plane
/// z = 0. The lower-left and top-right quarters are filled, a thin quarter annulus borders each,
/// and a ring runs round the whole disc. Every vertex has the normal (0, 0, 1), the texture
/// coordinates (0, 0) and the surface OUTSIDE (0), and every triangle faces +z. The
/// billboard shader turns the disc to the camera and sizes it on the screen
/// (CaretsPassState, run 3's CaretsPass).
///
/// The mesh, in this order (S the SEGMENT count of the quality, 18, 24 or 32: 10 S + 10 vertices,
/// 10 S triangles):
/// - the lower-left quarter from pi to 3 pi / 2: a pie slice (its centre, then S + 1 vertices
///   on the rim, S triangles of a fan) and a quarter annulus from 0.9 kRadius to kRadius (S + 1
///   pairs of an outer and an inner vertex, 2 S triangles);
/// - the top-right quarter from 0 to pi / 2, the same;
/// - a ring from 0.9 kRadius to kRadius all the way round, of 2 S segments (2 S + 1 pairs,
///   4 S triangles).
///
/// A port line by line, with Java's float arithmetic. A quarter's angle is start + (float) i / S *
/// (float) pi / 2 and the ring's (float) i / S' * 2 * (float) pi, all in float. Each cosine and
/// sine is libm's of the widened float rounded to float (std::cos, std::sin), whose last bit may
/// differ from Java's, then multiplied by the radius in float. The annulus's inner radius is
/// kRadius * (1 - kBorderThicknessRatio), the ring's kRadius * 0.9F.
///
/// Deviation from the Java: none. create() takes the quality, as Java's create(RenderQuality)
/// does.
class CGCaretGenerator
{
public:
    /// RADIUS (in the units the billboard shader scales: CaretsPassState).
    static constexpr float kRadius = 0.06F;
    /// BORDER_THICKNESS_RATIO: the quarter annuli's width, a tenth of the radius.
    static constexpr float kBorderThicknessRatio = 0.1F;

    CGCaretGenerator() = delete;

    /// create(RenderQuality): the caret at the SEGMENT count of @p quality
    /// (RenderingConstants::segmentCount()).
    [[nodiscard]] static Mesh create(RenderQuality quality);
};

}  // namespace QtRocket
