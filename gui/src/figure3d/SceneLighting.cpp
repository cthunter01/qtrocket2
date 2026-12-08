#include "QtRocket/gui/figure3d/SceneLighting.h"

#include <cstddef>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureBinder.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

// SceneLighting.SHADOW_TEXTURE_UNIT, the core's and the texture manager's alike.
static_assert(SceneLightingUniforms::kShadowTextureUnit == TextureStateManager::kShadowMapUnit);

/// @p matrix's sixteen values, column by column, as a uniform takes them.
[[nodiscard]] std::span<const float, 16> columns(const Matrix4f& matrix) noexcept
{
    return {matrix.data()};
}

/// A bool as GLSL's bool uniform takes it (glUniform1i).
[[nodiscard]] int flag(bool value) noexcept
{
    return value ? 1 : 0;
}

}  // namespace

SceneLighting::SceneLighting(const ShaderProgram& program, const MainShaderUniforms& uniforms,
                             TextureBinder& textures) noexcept
  : m_program(&program), m_uniforms(&uniforms), m_textures(&textures)
{
}

void SceneLighting::bindFrameUniforms(const Matrix4f& viewMatrix, const Matrix4f& projectionMatrix,
                                      const Vector3f&              cameraPosition,
                                      const SceneLightingUniforms& lighting,
                                      const ShadowMapTexture&      shadowMap) const
{
    m_program->use();
    m_program->setUniformMatrix4f(m_uniforms->projection, columns(projectionMatrix));
    m_program->setUniformMatrix4f(m_uniforms->view, columns(viewMatrix));
    m_program->setUniformVector3f(m_uniforms->viewPos, cameraPosition.x, cameraPosition.y,
                                  cameraPosition.z);

    bindShadowUniforms(lighting, shadowMap);
    bindLights(lighting);
    // bindFog(): the design view's fog is never on (the core's struct comment), so fogColor and
    // fogDensity are not set, as Java returns before them.
    m_program->setUniformInt(m_uniforms->fogEnabled, flag(lighting.fogEnabled));

    m_program->setUniformFloat(m_uniforms->ambientLightFactor, lighting.ambientLightFactor);
    m_program->setUniformInt(m_uniforms->enableRoughnessBump, flag(lighting.enableRoughnessBump));
}

void SceneLighting::bindShadowUniforms(const SceneLightingUniforms& lighting,
                                       const ShadowMapTexture&      shadowMap) const
{
    QTROCKET_ASSERT(lighting.shadowMap == SceneLightingUniforms::kShadowTextureUnit);
    m_program->setUniformMatrix4f(m_uniforms->lightSpaceMatrix,
                                  columns(shadowMap.lightSpaceMatrix));
    m_textures->bindTexture(lighting.shadowMap, GL_TEXTURE_2D, shadowMap.depthTexture);
    m_program->setUniformInt(m_uniforms->shadowMap, lighting.shadowMap);
    m_program->setUniformInt(m_uniforms->shadowsEnabled, flag(lighting.shadowsEnabled));
    m_program->setUniformInt(m_uniforms->shadowLightIndex, lighting.shadowLightIndex);
    m_program->setUniformFloat(m_uniforms->shadowStrength, lighting.shadowStrength);
}

void SceneLighting::bindLights(const SceneLightingUniforms& lighting) const
{
    QTROCKET_ASSERT(lighting.lights.size() <=
                    static_cast<std::size_t>(MainShaderUniforms::kLightCount));
    QTROCKET_ASSERT(static_cast<std::size_t>(lighting.numLights) == lighting.lights.size());
    m_program->setUniformInt(m_uniforms->numLights, lighting.numLights);
    for (std::size_t i = 0; i < lighting.lights.size(); ++i)
    {
        const SceneLightingUniforms::LightUniforms& light = lighting.lights[i];
        const MainShaderUniforms::LightUniforms&    names = m_uniforms->lights.at(i);
        m_program->setUniformInt(names.type, light.type);
        m_program->setUniformVector3f(names.position, light.position.x, light.position.y,
                                      light.position.z);
        m_program->setUniformVector3f(names.direction, light.direction.x, light.direction.y,
                                      light.direction.z);
        m_program->setUniformVector3f(names.color, light.color.x, light.color.y, light.color.z);
    }
}

}  // namespace QtRocket::Gui
