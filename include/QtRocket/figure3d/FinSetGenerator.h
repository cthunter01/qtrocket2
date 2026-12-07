#pragma once

#include <optional>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

class FinSet;
class SymmetricComponent;

/// OpenRocket's figure3d/geometry/components/FinSetGenerator: the mesh of one fin of a fin set
/// (a trapezoidal, elliptical or freeform one) with its tab, on its parent's surface, and its
/// fillet, in the fin's frame (x along the root from the fin's front, y outwards, z across the
/// thickness; the mesh builder places each instance).
///
/// The outline is generateContinuousFinAndTabShape()'s n points (the fin's with its root, and the
/// tab's). The mesh is, in this order:
/// - the front face's n vertices (the outline's floats at z = +thickness / 2, normal +z, surface
///   RIGHT) and the back face's n (z = -thickness / 2, normal -z, OUTSIDE), texture coordinates
///   from the outline's bounding box; their triangles QtRocket's own ear clipper's
///   (FinFaceTriangulator, decision O-M6-13: OpenRocket's are JTS's
///   ConstrainedDelaunayTriangulator's and differ), each front triangle (a, b, c) followed by the
///   back face's (a + n, c + n, b + n);
/// - each segment of the outline in order: a DEGENERATE one (its two points' floats within 1e-9)
///   nothing, a ROOT one (both points among getRootPoints()) a grid of finRootXSegments() by
///   finRootSegments() quads that follows the parent's radius at x plus the fin's axial offset
///   (surface EDGE), a SIDE one the edge band of four vertices (EDGE; the normal of the faceted
///   band, or of an EllipticalFinSet the gradient of its ellipse at each end) and two triangles;
/// - for each root segment, in ascending order of its segment (decision O-M6-13), the fans that
///   join the front and the back face to the root's grid (RIGHT and OUTSIDE) and the quads that
///   join the grid to the previous segment (a side's band or the previous root's grid) and to
///   the next side's band (EDGE);
/// - above LOW, the fillet (createFilletMesh()).
///
/// A port line by line with Java's float or double choice per expression (Math.pow(d, 2) is the
/// square d * d, which fdlibm's pow returns for an exponent of 2; Math.sin, cos, acos and the
/// parent's radius go through libm). The outline's largest x and y start at Float.MIN_VALUE, the
/// smallest positive subnormal (FinSetGenerator.java:101-102), as in Java.
///
/// QtRocket's fixes and decisions (figure3d-meshes' fixes.py, its rules exactly):
/// - OpenRocket bug 105: an outline of no area (a fin of height 0) gets no face triangles, and the
///   rest of the mesh is built as for any outline (Java: JTS throws "Unable to find a convex
///   corner" and the whole 3D view fails);
/// - OpenRocket bug 111: the root grid's normals are normalize(0, -(y_drop + r), -z), out of the
///   fin into the body (Java: normalize(0, y_drop + r, z), against the grid's winding); the
///   root-to-root quads whose cross product vanishes take the sum of two of them;
/// - decision O-M6-13: the root segments are joined in ascending segment order (Java iterates a
///   HashMap, whose order differs for the legacy elliptical fins of v1.0 and v1.4's
///   roll-stabilized designs).
///
/// Deviations from the Java: create() takes the quality where Java takes the
/// RenderingConfiguration, of which it reads the quality alone; createShapeMesh()'s
/// reverseEdgeWinding, which its one caller passes as false, is not ported (only its false
/// branches are); createFilletMesh() gives nullopt where Java gives null.
class FinSetGenerator
{
public:
    FinSetGenerator() = delete;

    /// POINT_EPSILON: two outline points whose floats are this close are one (a DEGENERATE
    /// segment), and a point within it of a root point is one.
    static constexpr float kPointEpsilon = 1e-9F;
    /// PLANFORM_INTERSECTION_EPSILON: the slack of planformSpanAtY()'s intersections.
    static constexpr double kPlanformIntersectionEpsilon = 1e-6;
    /// PLANFORM_SPAN_EPSILON: the shortest span planformSpanAtY() gives.
    static constexpr float kPlanformSpanEpsilon = 1e-6F;
    /// NORMAL_LENGTH_SQUARED_EPSILON: a fillet cap's edge normal shorter than this is none.
    static constexpr float kNormalLengthSquaredEpsilon = 1e-12F;

    /// create(FinSet, SymmetricComponent, RenderingConfiguration): the mesh of one fin of
    /// @p finSet on @p parent (its parent body: Java's (SymmetricComponent) getParent()) at
    /// @p quality. An empty mesh for an empty outline.
    [[nodiscard]] static Mesh create(const FinSet& finSet, const SymmetricComponent& parent,
                                     RenderQuality quality);

    /// create() on @p finSet's parent, as RocketMeshBuilder.createComponentMesh() calls it.
    /// @throws BugError when the parent is not a SymmetricComponent (Java: a ClassCastException).
    [[nodiscard]] static Mesh create(const FinSet& finSet, RenderQuality quality);

    /// createFilletMesh(): @p finSet's fillet on @p parent, @p filletSegments around its arc and
    /// @p filletXSegments along the root (finFilletSegments() and finFilletXSegments() of the
    /// quality), texture coordinates from the outline's bounding box (@p globalMinX, ...); its
    /// right band (RIGHT) and left band (OUTSIDE), then the leading and the trailing cap (EDGE),
    /// each with the normal and the texture u of the edge band it abuts. nullopt (Java's null)
    /// when the fillet radius is not positive or the fin has fewer than two root points.
    [[nodiscard]] static std::optional<Mesh> createFilletMesh(const FinSet&             finSet,
                                                              const SymmetricComponent& parent,
                                                              int filletSegments,
                                                              int filletXSegments, float globalMinX,
                                                              float globalSpanX, float globalMinY,
                                                              float globalSpanY);
};

}  // namespace QtRocket
