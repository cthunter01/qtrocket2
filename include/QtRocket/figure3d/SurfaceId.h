#pragma once

#include <cstdint>

namespace QtRocket
{

/// The surface a mesh vertex belongs to (RenderingConstants.SURFACE_ID_*): the renderer and the
/// mesh partition tell a component's material groups and its true internal walls apart by it, and
/// the shaders receive it as the integer attribute aSurfaceID. MeshVertex stores it as its
/// std::int32_t value (surfaceIdValue()).
enum class SurfaceId : std::int32_t
{
    /// The outside of a component (SURFACE_ID_OUTSIDE).
    OUTSIDE = 0,
    /// A true internal wall: the inside of a tube, a shoulder's inner plate (SURFACE_ID_INSIDE).
    INSIDE = 1,
    /// A fore cap or plate (SURFACE_ID_FORE).
    FORE = 2,
    /// An aft cap or plate (SURFACE_ID_AFT).
    AFT = 3,
    /// The independently styled right side of a fin (SURFACE_ID_RIGHT).
    RIGHT = 4,
    /// A fin's edge band and fillet caps (SURFACE_ID_EDGE).
    EDGE = 5,
};

/// The integer a MeshVertex stores for @p id (OUTSIDE 0, INSIDE 1, FORE 2, AFT 3, RIGHT 4, EDGE 5).
[[nodiscard]] constexpr std::int32_t surfaceIdValue(SurfaceId id) noexcept
{
    return static_cast<std::int32_t>(id);
}

}  // namespace QtRocket
