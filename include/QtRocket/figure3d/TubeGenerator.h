#pragma once

#include <optional>
#include <span>

#include "QtRocket/figure3d/Mesh.h"

namespace QtRocket
{

/// OpenRocket's figure3d/geometry/basic/TubeGenerator: the mesh of a body of revolution along the x
/// axis, from x = -length / 2 (the fore end) to x = +length / 2 (the aft end), its profile given
/// as radii at relative positions, hollow (an outer and an inner wall) or filled, with an end cap
/// where it has no shoulder and optional fore and aft shoulders (hollow cylinders, capped or not).
/// The transitions, nose cones and every coaxial component (TransitionGenerator,
/// CoaxialGenerator), the rail buttons' cylinders and the origin axes' arrow (AxesGenerator) are
/// made with it.
///
/// A port line by line, with Java's float or double choice per expression: the walls' angles are
/// rounded to float before their cosine (theta = (float) (2 pi j / n), (float) Math.cos(theta)),
/// the shoulder connectors' are not (theta = 2 pi i / n in double); every position, normal and
/// texture coordinate is a float computed in Java's order, and the normals are JOML's
/// normalize(). The cosines and sines are libm's (std::cos and std::sin of the double), whose last
/// bit may differ from Java's.
///
/// The mesh:
/// - the walls: per profile point (sorted by position, Java's stable sort with Double.compare)
///   n + 1 vertices around (the seam duplicated): u = 1 - j / n, v = 1 - position; hollow, an
///   inner vertex after each outer one (radius max(0, r - wallThickness), surface INSIDE), the
///   outer surface OUTSIDE; two triangles per quad, outer (p1, p4, p3, p2), inner (p1, p2, p3, p4);
/// - the end caps, only at an end without a shoulder and of a radius above 0: filled, a fan of
///   n + 2 vertices (the centre, then the ring; texture coordinates (y / 2 + 1/2, z / 2 + 1/2), in
///   metres, as in Java); hollow, a ring of 4 vertices and 2 triangles per segment (surfaces FORE
///   and AFT);
/// - a shoulder (a fore or aft Shoulder whose length and radius are above 0): an outer connector
///   plate at the tube's end between the tube's radius and the shoulder's (FORE or AFT), on a
///   hollow tube an inner one between the inner radii at the shoulder's thickness from the end
///   (INSIDE), and the shoulder itself, always a hollow cylinder of its radius and thickness:
///   capped, its walls and two filled caps (its outer radius at the free end, its inner radius at
///   its thickness from it); not capped, its walls and the ring cap of its free end (the other
///   ring cap's vertices stay, unreferenced).
///
/// QtRocket's fixes of OpenRocket's bugs (plan 13.4; the gui-pins family figure3d-meshes' fixes.py
/// and README.md, "QtRocket's fixes", are the rules):
/// - bug 109: the walls' normals carry the profile's slope with the right sign, outside
///   normalize(-slope, cos, sin) and inside normalize(slope, -cos, -sin) (Java's
///   TubeGenerator.java:390, 397 has the opposite signs: a nose cone or transition lit as if
///   mirrored front to back);
/// - bug 110: the aft cap of a filled profile faces aft: normal (+1, 0, 0), surface AFT, the
///   triangles (centre, i, i + 1) (Java's TubeGenerator.java:448 makes it a fore cap);
/// - bug 112: the inner connector plate between a hollow profile and its shoulder has the normal
///   ((isFore == (tubeInnerR >= shoulderInnerR)) ? 1 : -1, 0, 0), which follows its winding
///   (Java's TubeGenerator.java:242 gives (isFore ? 1 : -1, 0, 0) whatever the radii).
///
/// Kept from Java: a hollow profile whose wall is thicker than its radius is clamped to a solid
/// centre line (the inner radius 0), which OpenRocket logs as a warning (TubeGenerator.java:332)
/// and QtRocket does silently; the filled caps' texture coordinates are in metres; the unreferenced
/// vertices of an uncapped shoulder's other ring cap and the degenerate triangles of a radius of 0
/// (a nose cone's tip, a clamped inside) are made.
///
/// Deviations from the Java: a missing shoulder is std::nullopt (Java's null); a profile of fewer
/// than two points throws BugError (Java: IllegalArgumentException, which RocketMeshBuilder turns
/// into a BugException); nothing is logged.
class TubeGenerator
{
public:
    TubeGenerator() = delete;

    /// A point of a profile (TubeGenerator.RadiusPoint): its relative @c position along the length
    /// (0 the fore end, 1 the aft end) and the outer @c radius there.
    struct RadiusPoint
    {
        float position{0.0F};
        float radius{0.0F};
    };

    /// A shoulder (TubeGenerator.Shoulder): its length, radius and wall thickness (m), and whether
    /// its free end is capped. It exists when its length and radius are above 0.
    struct Shoulder
    {
        double length{0.0};
        double radius{0.0};
        double thickness{0.0};
        bool   isCapped{false};
    };

    /// create(List<RadiusPoint>, float, float, int, boolean, Shoulder, Shoulder): the tube of
    /// @p outerProfile (at least two points, in any order), @p wallThickness (ignored when
    /// @p isFilled), @p length and @p numSegments segments around, with its shoulders.
    /// @throws BugError for a profile of fewer than two points.
    [[nodiscard]] static Mesh create(std::span<const RadiusPoint> outerProfile, float wallThickness,
                                     float length, int numSegments, bool isFilled,
                                     const std::optional<Shoulder>& foreShoulder,
                                     const std::optional<Shoulder>& aftShoulder);

    /// create(float, float, float, float, int, boolean): a conical tube from @p foreOuterRadius to
    /// @p aftOuterRadius (the profile (0, fore), (1, aft)), both ends capped, no shoulders.
    [[nodiscard]] static Mesh create(float foreOuterRadius, float aftOuterRadius,
                                     float wallThickness, float length, int numSegments,
                                     bool isFilled);

    /// create(float, float, float, int, boolean): a cylinder of @p outerRadius, both ends capped.
    [[nodiscard]] static Mesh create(float outerRadius, float wallThickness, float length,
                                     int numSegments, bool isFilled);

    /// create(float, float, float, float, int, boolean, boolean, boolean): a conical tube with a
    /// cap at the fore end when @p capFore and at the aft end when @p capAft (the rail buttons'
    /// cylinders).
    [[nodiscard]] static Mesh create(float foreOuterRadius, float aftOuterRadius,
                                     float wallThickness, float length, int numSegments,
                                     bool isFilled, bool capFore, bool capAft);
};

}  // namespace QtRocket
