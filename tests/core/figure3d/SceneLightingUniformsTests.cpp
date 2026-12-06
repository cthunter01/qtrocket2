#include "QtRocket/figure3d/SceneLightingUniforms.h"

#include <cstddef>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"

// SceneLightingUniforms: the frame's lighting values of SceneLighting.bindFrameUniforms().

namespace QtRocket
{
namespace
{

// The design view's frame with the default settings: its one light, the shadow map's unit and no
// shadow, no fog, the ambient 0.1 and the roughness bump (HIGH quality, bump on).
TEST(SceneLightingUniforms, DesignViewFrame)
{
    const LightModel             lights{VisualEffectsSettings{}};
    const RenderingConfiguration config;
    const SceneLightingUniforms  uniforms =
        SceneLightingUniforms::compute(lights.getLights(), config, false);

    EXPECT_EQ(1, uniforms.numLights);
    ASSERT_EQ(1U, uniforms.lights.size());
    const Light& light = lights.getLight(0);
    EXPECT_EQ((SceneLightingUniforms::LightUniforms{.type      = 0,
                                                    .position  = Vector3f{0.0F, 0.0F, 0.0F},
                                                    .direction = light.getDirection(),
                                                    .color     = Vector3f{1.0F, 1.0F, 1.0F}}),
              uniforms.lights.front());
    EXPECT_EQ(2, uniforms.shadowMap);
    EXPECT_FALSE(uniforms.shadowsEnabled);
    EXPECT_EQ(-1, uniforms.shadowLightIndex);
    EXPECT_EQ(0.0F, uniforms.shadowStrength);
    EXPECT_FALSE(uniforms.fogEnabled);
    EXPECT_EQ(0.1F, uniforms.ambientLightFactor);
    EXPECT_TRUE(uniforms.enableRoughnessBump);
}

// The roughness bump is off for an interaction that reduces effects, at LOW quality and when it is
// turned off.
TEST(SceneLightingUniforms, RoughnessBump)
{
    const LightModel       lights{VisualEffectsSettings{}};
    RenderingConfiguration config;
    EXPECT_FALSE(
        SceneLightingUniforms::compute(lights.getLights(), config, true).enableRoughnessBump);
    config.getQuality().setQuality(RenderQuality::LOW);
    EXPECT_FALSE(
        SceneLightingUniforms::compute(lights.getLights(), config, false).enableRoughnessBump);
    config.getQuality().setQuality(RenderQuality::MEDIUM);
    EXPECT_TRUE(
        SceneLightingUniforms::compute(lights.getLights(), config, false).enableRoughnessBump);
    config.getQuality().setRoughnessBumpEnabled(false);
    EXPECT_FALSE(
        SceneLightingUniforms::compute(lights.getLights(), config, false).enableRoughnessBump);
}

// The ambient light factor is the visual effects' setting.
TEST(SceneLightingUniforms, AmbientLightFactor)
{
    const LightModel       lights{VisualEffectsSettings{}};
    RenderingConfiguration config;
    config.getVisualEffects().setAmbientLightFactor(0.35F);
    EXPECT_EQ(0.35F,
              SceneLightingUniforms::compute(lights.getLights(), config, false).ambientLightFactor);
}

// With the shadow pass's map: enabled, its casting light and strength.
TEST(SceneLightingUniforms, ShadowMap)
{
    const LightModel             lights{VisualEffectsSettings{}};
    const RenderingConfiguration config;
    const SceneLightingUniforms  uniforms = SceneLightingUniforms::compute(
        lights.getLights(), config, false,
        SceneLightingUniforms::ShadowMap{.castingLightIndex = 0, .strength = 0.68F});
    EXPECT_EQ(2, uniforms.shadowMap);
    EXPECT_TRUE(uniforms.shadowsEnabled);
    EXPECT_EQ(0, uniforms.shadowLightIndex);
    EXPECT_EQ(0.68F, uniforms.shadowStrength);
}

// Every light as it is, a point light's type 1, at most RenderingConstants::kMaxLights of them.
TEST(SceneLightingUniforms, LightsAsTheyAreUpToTheMaximum)
{
    std::vector<Light> lights;
    lights.push_back(Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{0.5F, 0.6F, 0.7F}));
    for (int i = 0; i < 11; ++i)
    {
        lights.push_back(Light::directional(static_cast<float>(i), -1.0F, 0.0F));
    }
    const RenderingConfiguration config;
    const SceneLightingUniforms  uniforms = SceneLightingUniforms::compute(lights, config, false);
    EXPECT_EQ(10, uniforms.numLights);
    ASSERT_EQ(10U, uniforms.lights.size());
    EXPECT_EQ((SceneLightingUniforms::LightUniforms{.type      = 1,
                                                    .position  = Vector3f{1.0F, 2.0F, 3.0F},
                                                    .direction = Vector3f{0.0F, 0.0F, 0.0F},
                                                    .color     = Vector3f{0.5F, 0.6F, 0.7F}}),
              uniforms.lights.front());
    EXPECT_EQ(lights.at(9).getDirection(), uniforms.lights.back().direction);
}

// No light: no lights[].
TEST(SceneLightingUniforms, NoLight)
{
    const RenderingConfiguration config;
    const SceneLightingUniforms  uniforms = SceneLightingUniforms::compute({}, config, false);
    EXPECT_EQ(0, uniforms.numLights);
    EXPECT_TRUE(uniforms.lights.empty());
}

// The shadow pass casts from the first directional light (ShadowPass.selectDirectionalLight()).
TEST(SceneLightingUniforms, ShadowCastingLight)
{
    const Light point = Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{1.0F});
    EXPECT_EQ(std::nullopt, SceneLightingUniforms::shadowCastingLight({}));
    EXPECT_EQ(std::nullopt, SceneLightingUniforms::shadowCastingLight(std::vector<Light>{point}));
    EXPECT_EQ(std::optional<std::size_t>{1},
              SceneLightingUniforms::shadowCastingLight(std::vector<Light>{
                  point, LightModel::designViewLight(), Light::directional(1.0F, 0.0F, 0.0F)}));
}

}  // namespace
}  // namespace QtRocket
