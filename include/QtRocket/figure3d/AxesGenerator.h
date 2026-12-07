#pragma once

#include "QtRocket/figure3d/Mesh.h"

namespace QtRocket
{

/// OpenRocket's figure3d/geometry/basic/AxesGenerator: the mesh of one arrow of the origin axes,
/// along +x from x = -shaftLength / 2: a filled cylinder (the shaft) and a filled cone (the head,
/// from headRadius to 0) after it, both TubeGenerator's at the MEDIUM segment count (24) whatever
/// the view's quality (AxesGenerator.java:27, 30), the head's vertices moved by
/// shaftLength / 2 + headLength / 2 and appended after the shaft's. The scene draws this one mesh
/// three times for the three axes (RocketMeshBuilder.createOriginAxes(), Milestone 6 run 4).
///
/// The shaft is a filled TubeGenerator mesh, so QtRocket's fix of OpenRocket bug 110 turns its aft
/// cap (inside the head's base) to face aft (TubeGenerator.h); the head has no aft cap (its aft
/// radius is 0). The head is a cone, so QtRocket's fix of OpenRocket bug 109 gives its wall
/// normals the profile's slope with the right sign (normalize(-slope, cos, sin): Java's normals
/// with their x negated; the shaft's slope is 0). The gui-pins primitive "axis-arrow" holds
/// OpenRocket's own arrow, without either fix; the tests derive this one from it
/// (Figure3DSnapshotSupport.h's axisArrowDumpWithFixesOf109And110()).
class AxesGenerator
{
public:
    AxesGenerator() = delete;

    /// createArrowMesh(float, float, float, float): the arrow of a shaft of @p shaftLength and
    /// @p shaftRadius and a head of @p headLength and @p headRadius.
    [[nodiscard]] static Mesh createArrowMesh(float shaftLength, float shaftRadius,
                                              float headLength, float headRadius);
};

}  // namespace QtRocket
