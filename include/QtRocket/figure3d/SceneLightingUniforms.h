#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

/// The lighting values the main shader gets once per frame (OpenRocket's
/// figure3d/rendering/SceneLighting.bindFrameUniforms(), SceneLighting.java:77-144, without its GL
/// calls): the lights, the shadow map's, the fog's, the ambient light factor and the roughness
/// bump. The renderer (Milestone 6 run 3) sets each as the uniform of the same name; the frame's
/// projection, view and viewPos (the camera's position) and the shadow pass's lightSpaceMatrix are
/// bound there too, from the camera and the shadow pass, as Java binds them in the same call.
///
/// - numLights and lights[i] (bindLights()): the first min(lights, RenderingConstants::kMaxLights)
///   lights, each its lightTypeShaderValue(), position, direction and colour as they are; the
///   uniforms of the lights after them are not set (the shader reads numLights).
/// - shadowMap (bindShadowUniforms()): the texture unit of the shadow pass's depth map, always
///   kShadowTextureUnit; with a shadow map, shadowsEnabled, shadowLightIndex and shadowStrength are
///   the pass's (its casting light, shadowCastingLight(), and ShadowPass.SHADOW_STRENGTH, 0.68);
///   without one, false, kNoShadowLight and 0.
/// - fogEnabled (bindFog()): always false: the design view never turns fog on (nothing in
///   OpenRocket calls Scene.setFogEnabled()), so fogColor and fogDensity are never set.
/// - ambientLightFactor: VisualEffectsSettings::getAmbientLightFactor() (0.1 by default).
/// - enableRoughnessBump: MaterialBinding::roughnessBumpEnabled() of the quality and whether the
///   frame belongs to an interaction that reduces effects.
///
/// Not ported: SceneLighting.updateFlameLights() (flames are out of Milestone 6).
struct SceneLightingUniforms
{
    /// SHADOW_TEXTURE_UNIT: the texture unit of the shadow map, bound in every frame.
    static constexpr std::int32_t kShadowTextureUnit = 2;
    /// NO_SHADOW_LIGHT: the shadowLightIndex without a shadow map.
    static constexpr std::int32_t kNoShadowLight = -1;

    /// One element of the shader's lights[] (MainShaderUniforms.LightUniforms).
    struct LightUniforms
    {
        /// lights[i].type: lightTypeShaderValue().
        std::int32_t type{0};
        /// lights[i].position
        Vector3f position;
        /// lights[i].direction
        Vector3f direction;
        /// lights[i].color
        Vector3f color;

        [[nodiscard]] friend bool operator==(const LightUniforms& a,
                                             const LightUniforms& b) noexcept = default;
    };

    /// What the shadow pass made for this frame (ShadowPass.hasShadowMap() true): the index of the
    /// light casting the shadow (getShadowCastingLightIndex()) and the shadow's strength
    /// (getShadowStrength()).
    struct ShadowMap
    {
        std::int32_t castingLightIndex{kNoShadowLight};
        float        strength{0.0F};

        [[nodiscard]] friend bool operator==(const ShadowMap& a,
                                             const ShadowMap& b) noexcept = default;
    };

    /// numLights: the number of elements of lights.
    std::int32_t numLights{0};
    /// lights[0 .. numLights - 1]
    std::vector<LightUniforms> lights;
    /// shadowMap: the texture unit.
    std::int32_t shadowMap{kShadowTextureUnit};
    /// shadowsEnabled
    bool shadowsEnabled{false};
    /// shadowLightIndex
    std::int32_t shadowLightIndex{kNoShadowLight};
    /// shadowStrength
    float shadowStrength{0.0F};
    /// fogEnabled
    bool fogEnabled{false};
    /// ambientLightFactor
    float ambientLightFactor{0.0F};
    /// enableRoughnessBump
    bool enableRoughnessBump{false};

    /// bindFrameUniforms()' values for @p lights (LightModel::getLights()) and @p config, in a
    /// frame that reduces effects for an interaction or not (@p reduceInteractionEffects), with
    /// the shadow pass's @p shadowMap or none (nullopt: shadows off, or no directional light).
    [[nodiscard]] static SceneLightingUniforms compute(
        std::span<const Light> lights, const RenderingConfiguration& config,
        bool reduceInteractionEffects, const std::optional<ShadowMap>& shadowMap = std::nullopt);

    /// The light the shadow pass casts its shadow from (ShadowPass.selectDirectionalLight(),
    /// ShadowPass.java:333-341): the index of the first directional light, or nullopt when there is
    /// none (no shadow map then).
    [[nodiscard]] static std::optional<std::size_t> shadowCastingLight(
        std::span<const Light> lights) noexcept;

    [[nodiscard]] friend bool operator==(const SceneLightingUniforms& a,
                                         const SceneLightingUniforms& b) = default;
};

}  // namespace QtRocket
