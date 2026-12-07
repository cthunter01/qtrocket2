#pragma once

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

class MassObject;

/// OpenRocket's figure3d/geometry/components/MassObjectGenerator: the mesh of a MassObject (a mass
/// component, a parachute, a streamer, a shock cord), a body of revolution along the x axis from
/// x = -length / 2 to +length / 2 whose radius at the distance x from the fore end is
/// massObjectRadius() (0 at both ends: the rounded ends close on the axis), off the axis by the
/// component's radial position in its radial direction.
///
/// The mesh: (stacks + 1) rings of (slices + 1) vertices (the seam duplicated), stacks the SEGMENT
/// count of the quality along (18, 24, 32) and slices the COMPLEX count around (24, 32, 48); ring
/// j at x = j * (length / stacks) - length / 2, its radius massObjectRadius() of that x (the last
/// ring's 0); vertex i of a ring at the angle u * 2 * pi, u = i / slices, its position (x,
/// cos * r + yOffset, sin * r + zOffset), its normal the radial direction normalize(0, cos, sin),
/// its texture coordinates (i / slices, j / stacks), its surface OUTSIDE. Two triangles per quad
/// (p1, p4, p2) and (p4, p3, p2), but the first and last bands, whose rings collapse to a point,
/// have only their non-degenerate one: slices (2 stacks - 2) triangles (at HIGH 1617 vertices and
/// 2976 triangles).
///
/// A port line by line, with Java's float or double choice per expression: the radial offset and
/// the radius in double, rounded to float; the angles, positions and texture coordinates in float;
/// the cosines and sines libm's of the widened float angle (std::cos, std::sin), whose last bit
/// may differ from Java's; the normals JOML's normalize().
///
/// QtRocket's fix of OpenRocket bug 106 (the gui-pins family figure3d-meshes' fixes.py and
/// README.md, "QtRocket's fixes", are the rule): the radial offset is baked into the mesh, whose
/// space is OpenRocket's frame with z negated, so zOffset = -(float) (radialPosition *
/// sin(radialDirection)) (yOffset = (float) (radialPosition * cos(radialDirection)) as Java's).
/// Java's MassObjectGenerator.java:57 omits the minus: an off-axis mass object is drawn mirrored to
/// (r cos d, -r sin d), where MassObject.java:192-193 and the 2D figure put it at (r cos d, r sin
/// d).
///
/// Deviation from the Java: create() takes the quality where Java takes the
/// RenderingConfiguration, of which it reads the quality alone.
class MassObjectGenerator
{
public:
    MassObjectGenerator() = delete;

    /// create(MassObject, RenderingConfiguration): the mesh of @p massObject at @p quality. Its
    /// getLength() and getRadius() are called in Java's order (they store what they compute).
    [[nodiscard]] static Mesh create(const MassObject& massObject, RenderQuality quality);
};

}  // namespace QtRocket
