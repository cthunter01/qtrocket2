#include "QtRocket/figure3d/SceneLightingUniforms.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RenderingConstants.h"

namespace QtRocket
{

SceneLightingUniforms SceneLightingUniforms::compute(std::span<const Light>        lights,
                                                     const RenderingConfiguration& config,
                                                     bool reduceInteractionEffects,
                                                     const std::optional<ShadowMap>& shadowMap)
{
    SceneLightingUniforms uniforms;

    // bindShadowUniforms(): the unit is bound whether or not there is a map.
    uniforms.shadowMap = kShadowTextureUnit;
    if (shadowMap.has_value())
    {
        uniforms.shadowsEnabled   = true;
        uniforms.shadowLightIndex = shadowMap->castingLightIndex;
        uniforms.shadowStrength   = shadowMap->strength;
    }
    else
    {
        uniforms.shadowsEnabled   = false;
        uniforms.shadowLightIndex = kNoShadowLight;
        uniforms.shadowStrength   = 0.0F;
    }

    // bindLights(): Math.min(lights.size(), uniforms.lights.length).
    const std::size_t activeLightCount =
        std::min(lights.size(), static_cast<std::size_t>(RenderingConstants::kMaxLights));
    uniforms.numLights = static_cast<std::int32_t>(activeLightCount);
    uniforms.lights.reserve(activeLightCount);
    for (const Light& light : lights.first(activeLightCount))
    {
        uniforms.lights.push_back(LightUniforms{.type      = lightTypeShaderValue(light.getType()),
                                                .position  = light.getPosition(),
                                                .direction = light.getDirection(),
                                                .color     = light.getColor()});
    }

    // bindFog(): the design view's scene never enables fog.
    uniforms.fogEnabled = false;

    uniforms.ambientLightFactor = config.getVisualEffects().getAmbientLightFactor();
    uniforms.enableRoughnessBump =
        MaterialBinding::roughnessBumpEnabled(config.getQuality(), reduceInteractionEffects);
    return uniforms;
}

std::optional<std::size_t> SceneLightingUniforms::shadowCastingLight(
    std::span<const Light> lights) noexcept
{
    for (std::size_t index = 0; index < lights.size(); ++index)
    {
        if (lights[index].getType() == LightType::DIRECTIONAL)
        {
            return index;
        }
    }
    return std::nullopt;
}

}  // namespace QtRocket
