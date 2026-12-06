#pragma once

#include <cstdint>

namespace QtRocket
{

/// The kinds of light of the 3D view (OpenRocket's Light.LightType, same order), a standalone enum
/// for Java's nested one. The design view has one directional light (LightModel); point lights came
/// with Photo Studio's flames, which are not ported.
enum class LightType : std::uint8_t
{
    /// Parallel rays from one direction, like sunlight (Light::getDirection()).
    DIRECTIONAL = 0,
    /// Light from a point in every direction (Light::getPosition()).
    POINT = 1,
};

/// getShaderValue(): the value of the main shader's lights[i].type (fragment.glsl's
/// LIGHT_DIRECTIONAL 0 and LIGHT_POINT 1).
[[nodiscard]] constexpr std::int32_t lightTypeShaderValue(LightType type) noexcept
{
    return type == LightType::POINT ? 1 : 0;
}

}  // namespace QtRocket
