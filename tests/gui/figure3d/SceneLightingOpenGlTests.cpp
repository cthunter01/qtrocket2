// The gl suite of SceneLighting (gui.opengl): the frame's uniforms of the main program as
// OpenRocket's SceneLighting.bindFrameUniforms() sets them for the design view (the camera, the one
// directional light, the shadow map's sampler on unit 2 with or without shadows, no fog, the
// ambient light factor, the roughness bump), read back from the program (structural checks only).

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/SceneLighting.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"

namespace QtRocket::Gui::Test
{

namespace
{

using SceneLightingOpenGl = OpenGlTest;

/// A camera's view matrix (from (1, 2, 5) at the origin).
[[nodiscard]] Matrix4f cameraView()
{
    Matrix4f view;
    view.setLookAt(1.0F, 2.0F, 5.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F);
    return view;
}

/// A camera's projection matrix.
[[nodiscard]] Matrix4f cameraProjection()
{
    Matrix4f projection;
    projection.setPerspective(0.5F, 4.0F / 3.0F, 0.1F, 100.0F);
    return projection;
}

/// A depth texture of 4 x 4 texels, as the shadow pass's map (bound to unit 0 meanwhile).
[[nodiscard]] GLuint depthTexture(const GlFunctions& gl)
{
    GLuint texture = 0;
    gl->glGenTextures(1, &texture);
    gl->glBindTexture(GL_TEXTURE_2D, texture);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 4, 4, 0, GL_DEPTH_COMPONENT, GL_FLOAT,
                     nullptr);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    gl->glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

TEST_F(SceneLightingOpenGl, SetsTheDesignViewsFrameUniforms)
{
    const GlFunctions gl          = currentGlFunctions();
    const MainProgram mainProgram = makeMainProgram(gl);
    ASSERT_NE(mainProgram.program, nullptr);
    TextureStateManager          textures(gl);
    const SceneLighting          lighting(*mainProgram.program, mainProgram.uniforms, textures);
    const RenderingConfiguration config;
    const LightModel             lights(config.getVisualEffects());
    const SceneLightingUniforms  values =
        SceneLightingUniforms::compute(lights.getLights(), config, false);
    const Vector3f eye(1.0F, 2.0F, 5.0F);

    lighting.bindFrameUniforms(cameraView(), cameraProjection(), eye, values, {});
    expectNoError("after the frame's uniforms were set");

    const ShaderProgram&      program  = *mainProgram.program;
    const MainShaderUniforms& uniforms = mainProgram.uniforms;
    EXPECT_EQ(integerState(GL_CURRENT_PROGRAM), static_cast<GLint>(program.programId()));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.projection, 16), floatsOf(cameraProjection()));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.view, 16), floatsOf(cameraView()));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.viewPos, 3), floatsOf(eye));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.lightSpaceMatrix, 16), floatsOf(Matrix4f{}));
    // The shadow map's sampler on unit 2 with no texture there, also without shadows.
    EXPECT_EQ(uniformInt(gl, program, uniforms.shadowMap), 2);
    EXPECT_EQ(textureBoundToUnit(gl, 2), 0U);
    EXPECT_EQ(uniformInt(gl, program, uniforms.shadowsEnabled), 0);
    EXPECT_EQ(uniformInt(gl, program, uniforms.shadowLightIndex), -1);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.shadowStrength), 0.0F);
    // The design view's one directional light (Scene.java:68-70).
    const Light& light = lights.getLight(0);
    EXPECT_EQ(uniformInt(gl, program, uniforms.numLights), 1);
    EXPECT_EQ(uniformInt(gl, program, uniforms.lights[0].type), 0);
    EXPECT_EQ(uniformFloats(gl, program, uniforms.lights[0].position, 3),
              floatsOf(light.getPosition()));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.lights[0].direction, 3),
              floatsOf(light.getDirection()));
    EXPECT_EQ(uniformFloats(gl, program, uniforms.lights[0].color, 3),
              floatsOf(Vector3f(1.0F, 1.0F, 1.0F)));
    EXPECT_EQ(uniformInt(gl, program, uniforms.fogEnabled), 0);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.ambientLightFactor), 0.1F);
    // HIGH by default: the roughness bump is drawn.
    EXPECT_EQ(uniformInt(gl, program, uniforms.enableRoughnessBump), 1);
    expectNoError("after the uniforms were read");
}

TEST_F(SceneLightingOpenGl, BindsTheShadowMapOnUnitTwoAndLeavesTheMaterialUnitAlone)
{
    const GlFunctions gl          = currentGlFunctions();
    const MainProgram mainProgram = makeMainProgram(gl);
    ASSERT_NE(mainProgram.program, nullptr);
    TextureStateManager textures(gl);
    textures.bindTexture(TextureStateManager::kMaterialTextureUnit, GL_TEXTURE_2D, 0);
    const SceneLighting    lighting(*mainProgram.program, mainProgram.uniforms, textures);
    RenderingConfiguration config;
    config.getQuality().setQuality(RenderQuality::LOW);
    const LightModel            lights(config.getVisualEffects());
    const SceneLightingUniforms values = SceneLightingUniforms::compute(
        lights.getLights(), config, true,
        SceneLightingUniforms::ShadowMap{.castingLightIndex = 0, .strength = 0.68F});
    Matrix4f lightSpace;
    lightSpace.setOrtho(-1.0F, 1.0F, -1.0F, 1.0F, 0.5F, 20.0F);
    const GLuint shadowMap = depthTexture(gl);

    lighting.bindFrameUniforms(cameraView(), cameraProjection(), Vector3f(1.0F, 2.0F, 5.0F), values,
                               {.depthTexture = shadowMap, .lightSpaceMatrix = lightSpace});
    expectNoError("after the frame's uniforms were set with a shadow map");

    const ShaderProgram&      program  = *mainProgram.program;
    const MainShaderUniforms& uniforms = mainProgram.uniforms;
    EXPECT_EQ(textureBoundToUnit(gl, 2), shadowMap);
    EXPECT_EQ(textureBoundToUnit(gl, TextureStateManager::kMaterialTextureUnit), 0U);
    EXPECT_EQ(uniformInt(gl, program, uniforms.shadowMap), 2);
    EXPECT_EQ(uniformFloats(gl, program, uniforms.lightSpaceMatrix, 16), floatsOf(lightSpace));
    EXPECT_EQ(uniformInt(gl, program, uniforms.shadowsEnabled), 1);
    EXPECT_EQ(uniformInt(gl, program, uniforms.shadowLightIndex), 0);
    EXPECT_EQ(uniformFloat(gl, program, uniforms.shadowStrength), 0.68F);
    // LOW (and an interaction that reduces effects): no roughness bump.
    EXPECT_EQ(uniformInt(gl, program, uniforms.enableRoughnessBump), 0);

    textures.evictTexture(shadowMap);
    gl->glDeleteTextures(1, &shadowMap);
    expectNoError("after the shadow map was deleted");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
