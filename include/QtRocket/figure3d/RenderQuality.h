#pragma once

#include <cstdint>

namespace QtRocket
{

/// The overall quality tier of the 3D view (OpenRocket's GraphicsQualitySettings.RenderQuality): it
/// picks the meshes' segment counts (RenderingConstants) and the renderer's sample counts. The
/// values are Java's ordinals, which the 3D preferences store.
enum class RenderQuality : std::uint8_t
{
    /// Lowest GPU cost.
    LOW = 0,
    /// Balanced detail and GPU cost.
    MEDIUM = 1,
    /// Highest available detail (GraphicsQualitySettings.DEFAULT_QUALITY).
    HIGH = 2,
};

/// The number of tiers (RenderQuality.values().length).
inline constexpr int kRenderQualityCount = 3;

}  // namespace QtRocket
