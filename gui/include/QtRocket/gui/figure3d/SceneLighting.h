#pragma once

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureBinder.h"

namespace QtRocket::Gui
{

/// The frame's uniforms of the main program (OpenRocket's SceneLighting, rendering/
/// SceneLighting.java): the camera's projection, view and eye (viewPos), the shadow map's sampler
/// and matrix, the lights, the fog switch, the ambient light factor and the roughness bump, set
/// once per frame before the geometry is drawn (RealisticRenderer.render(),
/// RealisticRenderer.java:209-211).
///
/// The values are the core's: SceneLightingUniforms::compute() of the view's LightModel (the design
/// view's one directional light, normalize(-0.5, -1, -0.5), white: Scene.java:68-70), its
/// RenderingConfiguration (the ambient light factor, 0.1 by default; the roughness bump, on unless
/// the quality is LOW or the frame reduces its effects: FramePlan::roughnessBumpEnabled()) and the
/// shadow pass's map (ShadowPass::mapTexture(), Milestone 6 run 4, group O). bindFrameUniforms()
/// sets each as the uniform of the same name (the core's struct comment) in Java's order:
/// - projection, view, viewPos;
/// - lightSpaceMatrix, the shadow map's depth texture bound to unit 2 and the sampler shadowMap set
///   to that unit, in every frame, also without shadows (SceneLighting.SHADOW_TEXTURE_UNIT,
///   TextureStateManager::kShadowMapUnit: a sampler2DShadow left on unit 0 with the material's
///   sampler2D makes every draw GL_INVALID_OPERATION on a strict driver), then shadowsEnabled,
///   shadowLightIndex and shadowStrength;
/// - numLights and lights[i].type, position, direction and color for the first numLights lights;
/// - fogEnabled (always false in the design view: nothing in OpenRocket turns its fog on, so
///   fogColor and fogDensity are never set, as SceneLighting.bindFog() returns before them);
/// - ambientLightFactor and enableRoughnessBump.
///
/// Not ported: updateFlameLights() (flames are out, U-M6-1). Java's bindFrameUniforms() takes the
/// scene, the camera and the shadow pass and reads the values off them; here the caller computes
/// them (the core's SceneLightingUniforms, the camera's matrices and eye, the shadow pass's
/// ShadowMap) and the class only sets them.
///
/// It refers to the renderer's main program, its uniforms and its texture binder, which must
/// outlive it. Their context must be current whenever it is used. For the GUI thread only.
class SceneLighting
{
public:
    /// The shadow pass's depth map and the matrix into its light's clip space
    /// (ShadowPass.getDepthMapTexture(), getLightSpaceMatrix(): ShadowPass::mapTexture()). The
    /// defaults are a pass's without a map and without a shadow: no texture (0) and the identity,
    /// as a new ShadowPass's matrix is.
    struct ShadowMapTexture
    {
        /// The depth texture, bound to unit 2 (0: none).
        GLuint depthTexture{0};
        /// lightSpaceMatrix.
        Matrix4f lightSpaceMatrix;
    };

    /// The lighting of @p program, the main program (ShaderProgram::kMainVertexShader and
    /// kMainFragmentShader), whose uniforms are @p uniforms, binding the shadow map through
    /// @p textures (the renderer's TextureStateManager).
    SceneLighting(const ShaderProgram& program, const MainShaderUniforms& uniforms,
                  TextureBinder& textures) noexcept;

    /// SceneLighting.bindFrameUniforms(): makes the main program current and sets the frame's
    /// uniforms (the class comment): the camera's @p viewMatrix, @p projectionMatrix and
    /// @p cameraPosition (Camera::getViewMatrix(), getProjectionMatrix(), getPosition()), the
    /// lighting @p lighting (SceneLightingUniforms::compute(); its lights at most
    /// MainShaderUniforms::kLightCount, its shadowMap unit 2) and the shadow pass's @p shadowMap.
    /// @throws BugError when @p lighting is not one compute() makes (more lights than the shader
    /// takes, numLights not their count, the shadow map's unit not 2).
    void bindFrameUniforms(const Matrix4f& viewMatrix, const Matrix4f& projectionMatrix,
                           const Vector3f& cameraPosition, const SceneLightingUniforms& lighting,
                           const ShadowMapTexture& shadowMap) const;

private:
    /// SceneLighting.bindShadowUniforms().
    void bindShadowUniforms(const SceneLightingUniforms& lighting,
                            const ShadowMapTexture&      shadowMap) const;
    /// SceneLighting.bindLights().
    void bindLights(const SceneLightingUniforms& lighting) const;

    const ShaderProgram*      m_program;
    const MainShaderUniforms* m_uniforms;
    TextureBinder*            m_textures;
};

}  // namespace QtRocket::Gui
