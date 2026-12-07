#pragma once

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

class Motor;

/// OpenRocket's figure3d/geometry/components/MotorGenerator: the mesh of a motor, along the x axis
/// from x = -length / 2 (the front) to +length / 2 (the nozzle's end), of the motor's length and
/// diameter, with the COMPLEX segment count of the quality around (24, 32, 48), every vertex of
/// the surface OUTSIDE (0). The motor's texture is one strip divided along v between its parts:
/// the nozzle cone takes 0 to 0.1, the nozzle ring 0.1 to 0.125, the body 0.125 to 0.875 and the
/// front cap 0.875 to 1.
///
/// The mesh, in this order (15 (segments + 1) + 2 vertices, 24 segments triangles):
/// - the body: segments + 1 pairs of vertices (the front's, the back's) around, the normal (0,
///   cos, sin), u = i / segments, v 0.125 at the back and 0.875 at the front;
/// - the front cap, facing -x: its centre (v 1) and 5 rings of segments + 1 vertices at the
///   radii r / 5 to r (v down to 0.875), joined by a fan and 4 bands wound for -x;
/// - the nozzle ring, facing +x at the back: 4 rings from 0.8 r (the nozzle's mouth) to r (v 0.1
///   to 0.125), joined by 3 bands;
/// - the nozzle cone recessed into the back: its apex (normal (1, 0, 0), v 0) 0.05 length forward
///   of the back, and 4 rings out to the mouth (v up to 0.1), joined by a fan and 3 bands.
///
/// A port line by line, with Java's float arithmetic: the length and diameter are the doubles
/// rounded to float (the radius (float) diameter / 2), every angle u * 2 * pi in float, its cosine
/// and sine libm's of the widened float (std::cos, std::sin), whose last bit may differ from
/// Java's; the cone's normals JOML's normalize().
///
/// QtRocket's fix of OpenRocket bug 113 (the gui-pins family figure3d-meshes' fixes.py and
/// README.md, "QtRocket's fixes", are the rule): a nozzle cone ring's normal is
/// normalize(ringRadius, toApex.x * cos, toApex.x * sin), toApex = apex - p (its x negative: the
/// apex lies forward of the ring), the cone's own normal, aft and towards the axis. Java's
/// MotorGenerator.java:207 computes (r x a) x r of the radial direction r and toApex a, which
/// keeps a's axial part alone: (-1, 0, 0) on every ring, against the cone's winding.
///
/// Deviation from the Java: create() takes the quality where Java takes the
/// RenderingConfiguration, of which it reads the quality alone.
class MotorGenerator
{
public:
    MotorGenerator() = delete;

    /// create(Motor, RenderingConfiguration): the mesh of @p motor at @p quality.
    [[nodiscard]] static Mesh create(const Motor& motor, RenderQuality quality);
};

}  // namespace QtRocket
