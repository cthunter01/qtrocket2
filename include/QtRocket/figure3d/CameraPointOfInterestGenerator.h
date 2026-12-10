#pragma once

#include "QtRocket/figure3d/Mesh.h"

namespace QtRocket
{

/// OpenRocket's figure3d/geometry/components/CameraPointOfInterestGenerator: the mesh of the
/// rotation pivot marker (View settings' "Show rotation pivot"), a flat cross about the origin in
/// the plane z = 0 that the billboard shader turns to the camera and sizes on the screen (Java's
/// CameraPointOfInterestPass, the GUI's: FIXED_SCREEN_SCALE 25, never scaled with the view, at the
/// pivot of the drag mode). It is two rectangles, the horizontal arm from (-kArmLength,
/// -kArmThickness * 0.5F) to (kArmLength, kArmThickness * 0.5F) and then the vertical arm, the same
/// turned a quarter. Each rectangle has 4 vertices (the corners counter-clockwise from the lower
/// left) and 2 triangles (0, 1, 2) and (0, 2, 3) facing +z: 8 vertices and 4 triangles in all.
/// Every vertex has the normal (0, 0, 1), the texture coordinates (0, 0) and the surface
/// OUTSIDE (0). The mesh does not depend on the quality.
class CameraPointOfInterestGenerator
{
public:
    /// ARM_LENGTH: half an arm's length.
    static constexpr float kArmLength = 0.11F;
    /// ARM_THICKNESS: an arm's width.
    static constexpr float kArmThickness = 0.02F;

    CameraPointOfInterestGenerator() = delete;

    /// create(): the marker.
    [[nodiscard]] static Mesh create();
};

}  // namespace QtRocket
