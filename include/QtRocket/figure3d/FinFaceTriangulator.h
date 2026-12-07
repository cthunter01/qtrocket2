#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

/// The triangulation of a fin's faces (FinSetGenerator; OpenRocket's
/// FinSetGenerator.triangulateWithJTS()): QtRocket's own ear clipper of the fin's outline, where
/// OpenRocket hands the outline to JTS's ConstrainedDelaunayTriangulator (decision O-M6-13: no JTS
/// or GEOS). The two triangulate differently; what any triangulation of the outline shares is the
/// same (the gui-pins family figure3d-meshes compares a fin set's faces by it: README.md,
/// "figure3d-meshes", "A snapshot" and "Tolerances (O-M6-12) and the fin faces").
///
/// The outline is welded as OpenRocket welds it for JTS: each point's key is (Math.round(x /
/// 1e-6), Math.round(y / 1e-6)) of its doubles (Java's Math.round, floor(v + 0.5):
/// MathUtil::javaRound(), packed into Java's long as quantizedCoordinateKey() packs it), and every
/// point maps to the first point of its key (Java's coordIndexMap.putIfAbsent()). The welded
/// outline is the cycle of those first indices with each run of one index kept once (the last
/// point of an outline that repeats its first is the first). Its geometry is the points' floats
/// (the fin's vertices, (float) x and (float) y), every orientation the z of (b - a) x (c - a) in
/// double from the floats, as the pins' checks compute it.
///
/// The ear clipper turns a clockwise welded outline round (a fin's outline runs from the leading
/// root up to the tip and back along the root: clockwise in x and y), then clips ears until three
/// points are left: an ear is a corner whose doubled area (the z above) is at least
/// kMinimumTwiceArea (strictly convex, and no triangle the pins' checks call degenerate) and
/// whose closed triangle, widened by the band of kMinimumTwiceArea, holds no other point of what
/// is left (none inside, none on an edge, none outside it by float noise, so that no point lies on
/// the cut and what is left stays a simple polygon: a point that lies on the diagonal in the
/// outline's doubles can lie a little outside it in their floats, as a freeform fin's points on a
/// round grid do). A simple outline of positive area with W welded points gives W - 2 triangles,
/// each counter-clockwise (the front face's, normal +z), none degenerate, with its centroid inside
/// the outline and no edge crossing it; but where points lie off a diagonal by more than the band
/// and yet by next to nothing (fractions of a nanometre, far below any fin's precision), the
/// clipping can still stop with a sliver of next to no area left, which gets no triangle: fewer
/// than W - 2 triangles, the area missing too small to be seen (about 1e-11 m^2 in the cases
/// found). Where no corner is an ear the clipping stops with the triangles made so far: an
/// outline of no area (every point on one line: a fin of height 0) gets none, where JTS throws
/// "Unable to find a convex corner" and OpenRocket's whole 3D view fails (OpenRocket bug 105,
/// fixed in FinSetGenerator). An outline that is not simple gets what was clipped, whose triangles
/// may overlap and cover more than its area: FreeformFinSet::setPoints() (Java's check,
/// Line2D.linesIntersect() in doubles) does not compare adjacent edges, so a freeform fin's outline
/// can fold back along an edge (a spike whose point lies on the edge before it).
/// The triangles use the outline's indices, so that the front face's are the mesh's vertex
/// indices and the back face's the same plus the outline's size: the first index of each welded
/// point, but where a welded point's points lie at several places (floats within the weld but not
/// equal: "Two stage high power rocket"'s fin with its tab, whose corner (0, 0) is also the tab's
/// (9.7e-17, 0)), a triangle takes the first combination of its corners' places (each corner's
/// first point first, then its other places in the outline's order) that lies in the unwelded
/// outline as a face triangle must (doubled area at least kMinimumTwiceArea, counter-clockwise,
/// its centroid inside, no edge crossing the outline): the welded outline cuts such a corner by
/// less than the weld, and a cut that adds a sliver outside the outline would let a diagonal cross
/// its tiny edges.
class FinFaceTriangulator
{
public:
    FinFaceTriangulator() = delete;

    /// TRIANGULATION_WELD_EPSILON: the size of a weld cell (m).
    static constexpr double kWeldEpsilon = 1e-6;

    /// The smallest doubled area (m^2) of an ear: below it a corner is collinear (the pins' checks
    /// call a triangle whose doubled area is below it degenerate).
    static constexpr double kMinimumTwiceArea = 1e-14;

    /// quantizedCoordinateKey(): (Math.round(@p x / 1e-6) << 32) ^ (Math.round(@p y / 1e-6) &
    /// 0xffffffff), Java's long as its bits.
    [[nodiscard]] static std::uint64_t weldKey(double x, double y) noexcept;

    /// The welded outline of @p outline: for each point, in order, the index of the first point of
    /// its key, each run of one index kept once, and the last dropped while it is the first (an
    /// outline that repeats its first point). Empty for an empty outline.
    [[nodiscard]] static std::vector<std::uint32_t> weldedOutline(
        std::span<const Coordinate> outline);

    /// The front face's triangles of @p outline (three indices into it per triangle,
    /// counter-clockwise in x and y), as the class comment says: welded - 2 of them for a simple
    /// outline of positive area (but where a point lies off a diagonal by float noise beyond the
    /// band of kMinimumTwiceArea: the class comment), none for an outline of no area.
    [[nodiscard]] static std::vector<std::uint32_t> triangulate(
        std::span<const Coordinate> outline);
};

}  // namespace QtRocket
