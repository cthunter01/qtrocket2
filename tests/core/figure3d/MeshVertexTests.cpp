#include "QtRocket/figure3d/MeshVertex.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{
namespace
{

// Port of VertexTest.testPackedVertexLayout
// (swing/src/test/java/info/openrocket/swing/gui/figure3d/geometry/ VertexTest.java): the packed
// GPU vertex layout constants, held at compile time as well as here.
static_assert(MeshVertex::kPositionFloats == 3);
static_assert(MeshVertex::kNormalFloats == 3);
static_assert(MeshVertex::kTexCoordFloats == 2);
static_assert(MeshVertex::kSurfaceIdFloats == 1);
static_assert(MeshVertex::kPositionFloats + MeshVertex::kNormalFloats +
                  MeshVertex::kTexCoordFloats + MeshVertex::kSurfaceIdFloats ==
              MeshVertex::kFloatsPerVertex);
static_assert(MeshVertex::kFloatsPerVertex == 9);

TEST(MeshVertex, PackedVertexLayout)
{
    // Port of VertexTest.testPackedVertexLayout.
    EXPECT_EQ(3, MeshVertex::kPositionFloats);
    EXPECT_EQ(3, MeshVertex::kNormalFloats);
    EXPECT_EQ(2, MeshVertex::kTexCoordFloats);
    EXPECT_EQ(1, MeshVertex::kSurfaceIdFloats);
    EXPECT_EQ(MeshVertex::kPositionFloats + MeshVertex::kNormalFloats +
                  MeshVertex::kTexCoordFloats + MeshVertex::kSurfaceIdFloats,
              MeshVertex::kFloatsPerVertex);
    // The shaders and the GL mesh's attribute pointers assume 9 four-byte values per vertex.
    EXPECT_EQ(9, MeshVertex::kFloatsPerVertex);
}

TEST(MeshVertex, IsThePackedLayoutItself)
{
    // The struct uploads as it is: 36 bytes, position at 0, normal at 12, uv at 24, surface id
    // at 32.
    EXPECT_EQ(36U, sizeof(MeshVertex));
    EXPECT_EQ(MeshVertex::kStride, sizeof(MeshVertex));
    EXPECT_EQ(0U, offsetof(MeshVertex, position));
    EXPECT_EQ(12U, offsetof(MeshVertex, normal));
    EXPECT_EQ(24U, offsetof(MeshVertex, uv));
    EXPECT_EQ(32U, offsetof(MeshVertex, surfaceId));
    EXPECT_EQ(0U, MeshVertex::kPositionOffset);
    EXPECT_EQ(12U, MeshVertex::kNormalOffset);
    EXPECT_EQ(24U, MeshVertex::kUvOffset);
    EXPECT_EQ(32U, MeshVertex::kSurfaceIdOffset);
    EXPECT_TRUE(std::is_standard_layout_v<MeshVertex>);
    EXPECT_TRUE(std::is_trivially_copyable_v<MeshVertex>);
}

TEST(MeshVertex, BytesAreTheNineValuesInOrder)
{
    const MeshVertex vertex{.position  = Vector3f(1.0F, 2.0F, 3.0F),
                            .normal    = Vector3f(4.0F, 5.0F, 6.0F),
                            .uv        = Vector2f(7.0F, 8.0F),
                            .surfaceId = surfaceIdValue(SurfaceId::EDGE)};
    // Nine four-byte values: the eight floats, then the int's bits (as OpenRocket packs it).
    const auto values = std::bit_cast<std::array<float, 9>>(vertex);
    EXPECT_EQ(1.0F, values.at(0));
    EXPECT_EQ(2.0F, values.at(1));
    EXPECT_EQ(3.0F, values.at(2));
    EXPECT_EQ(4.0F, values.at(3));
    EXPECT_EQ(5.0F, values.at(4));
    EXPECT_EQ(6.0F, values.at(5));
    EXPECT_EQ(7.0F, values.at(6));
    EXPECT_EQ(8.0F, values.at(7));
    EXPECT_EQ(5, std::bit_cast<std::int32_t>(values.at(8)));
}

TEST(MeshVertex, DefaultsToZeroOutside)
{
    const MeshVertex vertex;
    EXPECT_EQ(Vector3f(), vertex.position);
    EXPECT_EQ(Vector3f(), vertex.normal);
    EXPECT_EQ(Vector2f(), vertex.uv);
    EXPECT_EQ(surfaceIdValue(SurfaceId::OUTSIDE), vertex.surfaceId);
}

TEST(SurfaceId, ValuesAreRenderingConstants)
{
    // RenderingConstants.SURFACE_ID_*: the shaders and the mesh partition test these integers.
    EXPECT_EQ(0, surfaceIdValue(SurfaceId::OUTSIDE));
    EXPECT_EQ(1, surfaceIdValue(SurfaceId::INSIDE));
    EXPECT_EQ(2, surfaceIdValue(SurfaceId::FORE));
    EXPECT_EQ(3, surfaceIdValue(SurfaceId::AFT));
    EXPECT_EQ(4, surfaceIdValue(SurfaceId::RIGHT));
    EXPECT_EQ(5, surfaceIdValue(SurfaceId::EDGE));
}

}  // namespace
}  // namespace QtRocket
