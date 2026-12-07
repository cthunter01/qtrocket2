#pragma once

#include "QtRocket/figure3d/Mesh.h"

namespace QtRocket
{

/// OpenRocket's figure3d/geometry/basic/SphereGenerator: the mesh of a sphere, or of a section of
/// one, about the origin with its poles on the z axis: (stacks + 1) rings of (sectors + 1)
/// vertices (the seam duplicated), the stack angle from the +z pole, the sector angle about z from
/// +x, each vertex's normal its normalized position, its texture coordinates the fractions of the
/// two angles' ranges (0 for a range of 0), its surface OUTSIDE (0). Each sector of a stack is two
/// triangles, (k1, k2, k1 + 1) and (k1 + 1, k2, k2 + 1) (k1 the sector's first vertex in its
/// stack's ring, k2 the one below it in the next ring), but at a pole the sector keeps one: when
/// the section starts at the pole (the start stack angle at most 1e-4), each sector of the first
/// stack keeps only (k1 + 1, k2, k2 + 1); when it ends at the other (the end stack angle at least
/// pi - 1e-4), each sector of the last stack keeps only (k1, k2, k1 + 1). The rail buttons' screw
/// heads (a hemisphere) and the light visualizers' spheres are made with it.
///
/// A port line by line, Java's float arithmetic: the angles are floats (start + range / count * i),
/// their cosines and sines libm's of the widened angle rounded to float, the normals JOML's
/// normalize().
class SphereGenerator
{
public:
    SphereGenerator() = delete;

    /// create(float, int, int, float, float, float, float): the section of the sphere of @p radius
    /// between the stack angles @p startStackAngleRad and @p endStackAngleRad (clamped to
    /// [0, pi]; a start at or past the end makes the end pi) and the sector angles
    /// @p startSectorAngleRad and @p endSectorAngleRad, with @p sectors segments around and
    /// @p stacks along.
    [[nodiscard]] static Mesh create(float radius, int sectors, int stacks,
                                     float startStackAngleRad, float endStackAngleRad,
                                     float startSectorAngleRad, float endSectorAngleRad);

    /// create(float, int, int): the whole sphere, stack angles 0 to (float) pi and sector angles 0
    /// to (float) pi * 2.
    [[nodiscard]] static Mesh create(float radius, int sectors, int stacks);
};

}  // namespace QtRocket
