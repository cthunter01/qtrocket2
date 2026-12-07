#pragma once

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

class RailButton;

/// OpenRocket's figure3d/geometry/components/RailButtonGenerator: the mesh of a RailButton, stacked
/// along +y from y = 0 (the body's surface; the mesh builder places and turns it), with the
/// SEGMENT count of the quality around (18, 24, 32), all of the surface OUTSIDE (0) but where a
/// TubeGenerator or SphereGenerator mesh it is made of says otherwise:
/// - with a base (its height above 0): the bottom cap (a fan of segments + 2 vertices facing -y)
///   and the base, a cylinder of the outer radius and the base's height, without caps (wall 0, not
///   filled: TubeGenerator's hollow profile of wall 0, its inside at the same radius);
/// - with a base, an inner part (its height above 0) and a step (the outer radius above the inner
///   one): the annulus between the radii on top of the base, facing +y;
/// - always the inner part, a filled cylinder of the inner radius and the inner height without
///   caps (built also when its height is 0);
/// - with a flange (its height above 0), an inner part and a step: the annulus under the flange,
///   wound to face -y;
/// - with a flange: the flange, a filled cylinder of the outer radius without caps;
/// - with a screw (its height above 0): SphereGenerator's hemisphere of the outer radius (segments
///   around and along, stack angles 0 to pi / 2), turned from +z onto +y and squashed to the
///   screw's height, on top of the stack, and the disk closing its underside.
/// Each cylinder is TubeGenerator's along x, turned onto +y (x, y, z) -> (-y, x, z) and moved up
/// to the middle of its height; each annulus has 2 (segments + 1) vertices with the texture
/// coordinates (0, 0).
///
/// A port line by line, with Java's float or double choice per expression: the radii and heights
/// are the doubles rounded to float, the caps' and annuli's angles (float) (2 pi i / segments) in
/// double, their cosines and sines libm's of the widened float (std::cos, std::sin), whose last bit
/// may differ from Java's; every position, normal and texture coordinate is a float computed in
/// Java's order (the moves through JOML's add(x, y, z)).
///
/// QtRocket's fix of OpenRocket bug 114 (the gui-pins family figure3d-meshes' fixes.py and
/// README.md, "QtRocket's fixes", are the rule): an annulus's normal is (0, reversedWinding ? -1 :
/// 1, 0), so the annulus under the flange, wound to face down, faces down (Java's
/// RailButtonGenerator.java:131 gives every annulus (0, 1, 0)).
///
/// Kept from Java (group N's findings, no bug number): a button without a screw has no top (the
/// flange is a filled cylinder without caps, RailButtonGenerator.java:117); the screw's underside
/// disk is wound to face +y with the normal -y (RailButtonGenerator.java:184-201), under the head.
///
/// Deviations from the Java: create() takes the quality where Java takes the
/// RenderingConfiguration, of which it reads the quality alone; Java turns and moves the vertices
/// of the cylinders and the hemisphere into new vertices, as this does (the generated meshes are
/// not changed: Mesh is immutable).
class RailButtonGenerator
{
public:
    RailButtonGenerator() = delete;

    /// create(RailButton, RenderingConfiguration): the mesh of @p railButton at @p quality.
    [[nodiscard]] static Mesh create(const RailButton& railButton, RenderQuality quality);
};

}  // namespace QtRocket
