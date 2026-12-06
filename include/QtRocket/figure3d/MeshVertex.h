#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

/// One vertex of a mesh (OpenRocket's figure3d/geometry/Vertex): its position, its normal, its
/// texture coordinates and the integer of its SurfaceId (surfaceIdValue()).
///
/// The struct is the packed GPU layout itself, so a mesh's vertices upload as they are: 9 four-byte
/// values, 36 bytes, position at offset 0, normal at 12, uv at 24 and the surface id at 32 (a
/// std::int32_t, which the GL mesh binds with glVertexAttribIPointer as GL_INT; OpenRocket packs
/// the int's bits into a float slot with Float.intBitsToFloat, the same bytes). The static_asserts
/// below hold the layout; a stride or offset that does not match the attribute pointers is not
/// reported by OpenGL and silently corrupts the geometry.
struct MeshVertex
{
    /// Floats of the position attribute (Vertex.POSITION_FLOATS).
    static constexpr int kPositionFloats = 3;
    /// Floats of the normal attribute (Vertex.NORMAL_FLOATS).
    static constexpr int kNormalFloats = 3;
    /// Floats of the texture coordinate attribute (Vertex.TEX_COORD_FLOATS).
    static constexpr int kTexCoordFloats = 2;
    /// Four-byte slots of the surface id attribute, an int (Vertex.SURFACE_ID_FLOATS).
    static constexpr int kSurfaceIdFloats = 1;
    /// Four-byte values per vertex (Vertex.FLOATS_PER_VERTEX): the stride is this times 4 bytes.
    static constexpr int kFloatsPerVertex =
        kPositionFloats + kNormalFloats + kTexCoordFloats + kSurfaceIdFloats;

    /// Byte offset of position (attribute 0).
    static constexpr std::size_t kPositionOffset = 0;
    /// Byte offset of normal (attribute 1).
    static constexpr std::size_t kNormalOffset = 12;
    /// Byte offset of uv (attribute 2, the texture coordinates).
    static constexpr std::size_t kUvOffset = 24;
    /// Byte offset of surfaceId (attribute 3, an integer attribute).
    static constexpr std::size_t kSurfaceIdOffset = 32;
    /// The stride, sizeof(MeshVertex).
    static constexpr std::size_t kStride = 36;

    Vector3f position;
    Vector3f normal;
    /// The texture coordinates (Vertex.texCoords).
    Vector2f uv;
    /// The SurfaceId as its integer (Vertex.surfaceID).
    std::int32_t surfaceId{0};

    /// IEEE equality of every float and the same surface id.
    [[nodiscard]] friend constexpr bool operator==(const MeshVertex& a,
                                                   const MeshVertex& b) noexcept = default;
};

static_assert(std::is_standard_layout_v<MeshVertex>);
static_assert(std::is_trivially_copyable_v<MeshVertex>);
static_assert(sizeof(float) == 4 && sizeof(std::int32_t) == 4);
static_assert(sizeof(Vector2f) == 2 * sizeof(float));
static_assert(sizeof(Vector3f) == 3 * sizeof(float));
static_assert(MeshVertex::kFloatsPerVertex == 9);
static_assert(sizeof(MeshVertex) == MeshVertex::kStride);
static_assert(sizeof(MeshVertex) ==
              static_cast<std::size_t>(MeshVertex::kFloatsPerVertex) * sizeof(float));
static_assert(offsetof(MeshVertex, position) == MeshVertex::kPositionOffset);
static_assert(offsetof(MeshVertex, normal) == MeshVertex::kNormalOffset);
static_assert(offsetof(MeshVertex, uv) == MeshVertex::kUvOffset);
static_assert(offsetof(MeshVertex, surfaceId) == MeshVertex::kSurfaceIdOffset);
static_assert(MeshVertex::kNormalOffset ==
              static_cast<std::size_t>(MeshVertex::kPositionFloats) * sizeof(float));
static_assert(MeshVertex::kUvOffset ==
              static_cast<std::size_t>(MeshVertex::kPositionFloats + MeshVertex::kNormalFloats) *
                  sizeof(float));
static_assert(MeshVertex::kSurfaceIdOffset ==
              static_cast<std::size_t>(MeshVertex::kPositionFloats + MeshVertex::kNormalFloats +
                                       MeshVertex::kTexCoordFloats) *
                  sizeof(float));

}  // namespace QtRocket
