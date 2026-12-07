// CameraPointOfInterestGenerator (Milestone 6, run 2, part M2): the rotation pivot marker. The
// comparison with OpenRocket's marker is caret_marker_generators_golden_tests.cpp's (the primitive
// "point-of-interest" of figure3d-meshes).

#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "figure3d/BillboardMeshTestSupport.h"

namespace QtRocket::Test
{
namespace
{

using Differences = std::vector<std::string>;

/// The marker's vertex at (@p x, @p y, 0).
[[nodiscard]] MeshVertex markerVertexAt(float x, float y)
{
    return MeshVertex{.position  = Vector3f(x, y, 0.0F),
                      .normal    = Vector3f(0.0F, 0.0F, 1.0F),
                      .uv        = Vector2f(0.0F, 0.0F),
                      .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
}

TEST(CameraPointOfInterestGenerator, IsTwoCrossedArms)
{
    const Mesh marker = CameraPointOfInterestGenerator::create();
    // The horizontal arm 0.22 by 0.02, then the vertical one, each corner counter-clockwise from
    // its lower left: no arithmetic but the halved thickness, so exact.
    EXPECT_EQ(marker.vertices(), (std::vector<MeshVertex>{
                                     markerVertexAt(-0.11F, -0.01F), markerVertexAt(0.11F, -0.01F),
                                     markerVertexAt(0.11F, 0.01F), markerVertexAt(-0.11F, 0.01F),
                                     markerVertexAt(-0.01F, -0.11F), markerVertexAt(0.01F, -0.11F),
                                     markerVertexAt(0.01F, 0.11F), markerVertexAt(-0.01F, 0.11F)}));
    EXPECT_EQ(marker.indices(), (std::vector<std::uint32_t>{0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7}));
    EXPECT_EQ(billboardMeshDifferences(marker), Differences{});

    EXPECT_EQ(marker.boundsMin(), Vector3f(-0.11F, -0.11F, 0.0F));
    EXPECT_EQ(marker.boundsMax(), Vector3f(0.11F, 0.11F, 0.0F));
}

}  // namespace
}  // namespace QtRocket::Test
