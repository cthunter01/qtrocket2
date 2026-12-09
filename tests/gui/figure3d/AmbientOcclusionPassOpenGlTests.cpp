// The gl suite of AmbientOcclusionPass (gui.opengl): its program with its uniforms (the texture
// units set once; the camera's projection and its inverse, the output's size and the quality's
// radius, strength, bias and sample count set at each frame), its output target, the scene's colour
// and depth bound to units 0 and 1 with their parameters, the state it leaves, made again at a new
// size and released (structural checks; the occluded frames' pixels are
// RealisticRendererOpenGlTests.cpp's and ExampleRendersOpenGlTests.cpp's).

#include <memory>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/gui/figure3d/AmbientOcclusionPass.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The fixture: the gl suites' own, with the pass's checks.
class AmbientOcclusionPassOpenGl : public OpenGlTest
{
protected:
    /// Whether @p pass's program holds the uniforms of a frame through @p projection at @p quality
    /// into an output of @p width x @p height pixels.
    [[nodiscard]] ::testing::AssertionResult setTheFramesUniforms(
        const AmbientOcclusionPass& pass, const Matrix4f& projection,
        const GraphicsQualitySettings& quality, int width, int height) const
    {
        const GlFunctions                     gl       = currentGlFunctions();
        const ShaderProgram&                  program  = pass.program();
        const AmbientOcclusionPass::Uniforms& uniforms = pass.uniforms();
        Matrix4f                              inverse;
        projection.invert(inverse);
        if (uniformFloats(gl, program, uniforms.projection, 16) != floatsOf(projection) ||
            uniformFloats(gl, program, uniforms.inverseProjection, 16) != floatsOf(inverse))
        {
            return ::testing::AssertionFailure() << "not the projection and its inverse";
        }
        if (uniformFloats(gl, program, uniforms.screenSize, 2) !=
            std::vector<float>{static_cast<float>(width), static_cast<float>(height)})
        {
            return ::testing::AssertionFailure() << "not the output's size";
        }
        if (uniformFloat(gl, program, uniforms.radius) != quality.getAmbientOcclusionRadius() ||
            uniformFloat(gl, program, uniforms.strength) != quality.getAmbientOcclusionStrength() ||
            uniformFloat(gl, program, uniforms.bias) !=
                GraphicsQualitySettings::getAmbientOcclusionBias() ||
            uniformInt(gl, program, uniforms.sampleCount) !=
                quality.getAmbientOcclusionSampleCount())
        {
            return ::testing::AssertionFailure() << "not the quality's parameters";
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether the framebuffer object @p framebuffer is complete (its binding restored).
    [[nodiscard]] bool framebufferComplete(GLuint framebuffer) const
    {
        const GLint previous = integerState(GL_FRAMEBUFFER_BINDING);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        const GLenum status = functions().glCheckFramebufferStatus(GL_FRAMEBUFFER);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        return status == GL_FRAMEBUFFER_COMPLETE;
    }

    /// Whether @p colour and @p depth are bound to units 0 and 1, clamped to the edge, filtered
    /// linearly and nearest.
    [[nodiscard]] ::testing::AssertionResult boundTheScene(GLuint colour, GLuint depth) const
    {
        const GlFunctions gl = currentGlFunctions();
        if (textureBoundToUnit(gl, AmbientOcclusionPass::kInputTextureUnit) != colour ||
            textureBoundToUnit(gl, AmbientOcclusionPass::kDepthTextureUnit) != depth)
        {
            return ::testing::AssertionFailure() << "not the scene's textures on units 0 and 1";
        }
        for (const GLuint texture : {colour, depth})
        {
            const GLint filter = texture == colour ? GL_LINEAR : GL_NEAREST;
            if (textureParameter(gl, texture, GL_TEXTURE_WRAP_S) != GL_CLAMP_TO_EDGE ||
                textureParameter(gl, texture, GL_TEXTURE_WRAP_T) != GL_CLAMP_TO_EDGE ||
                textureParameter(gl, texture, GL_TEXTURE_MIN_FILTER) != filter ||
                textureParameter(gl, texture, GL_TEXTURE_MAG_FILTER) != filter)
            {
                return ::testing::AssertionFailure()
                       << "the texture " << texture << "'s parameters";
            }
        }
        return ::testing::AssertionSuccess();
    }
};

/// Whether the program has every uniform the pass requires.
[[nodiscard]] ::testing::AssertionResult everyUniformLocated(
    const AmbientOcclusionPass::Uniforms& uniforms)
{
    for (const GLint location :
         {uniforms.projection, uniforms.inverseProjection, uniforms.screenSize, uniforms.radius,
          uniforms.strength, uniforms.bias, uniforms.sampleCount, uniforms.screenTexture,
          uniforms.depthTexture})
    {
        if (location < 0)
        {
            return ::testing::AssertionFailure() << "a uniform is not located";
        }
    }
    return ::testing::AssertionSuccess();
}

/// A camera's projection of a frame of 64 x 48 pixels.
[[nodiscard]] Matrix4f cameraProjection()
{
    Matrix4f projection;
    projection.setPerspective(0.17453292F, 64.0F / 48.0F, 0.1F, 100.0F);
    return projection;
}

TEST_F(AmbientOcclusionPassOpenGl, OccludesTheScenesColourIntoItsOutputAndFollowsItsSize)
{
    const GlFunctions gl = currentGlFunctions();
    GlSceneState::configure(gl);
    TextureStateManager                           textures(gl);
    const Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
    ASSERT_TRUE(quad.has_value()) << quad.error().message;
    // The scene's target: a colour texture and a depth texture.
    const Result<std::unique_ptr<RenderTarget>> scene =
        RenderTarget::create(gl, 64, 48, 0, &textures);
    ASSERT_TRUE(scene.has_value()) << scene.error().message;
    const GLuint                                        colour = (*scene)->colorTexture();
    const GLuint                                        depth  = (*scene)->depthTexture();
    const Result<std::unique_ptr<AmbientOcclusionPass>> made =
        Gui::AmbientOcclusionPass::create(gl, **quad, textures, 64, 48);
    ASSERT_TRUE(made.has_value()) << made.error().message;
    AmbientOcclusionPass& pass = **made;

    const AmbientOcclusionPass::Uniforms& uniforms = pass.uniforms();
    EXPECT_TRUE(everyUniformLocated(uniforms));
    // The textures' units, set once.
    EXPECT_EQ(uniformInt(gl, pass.program(), uniforms.screenTexture),
              AmbientOcclusionPass::kInputTextureUnit);
    EXPECT_EQ(uniformInt(gl, pass.program(), uniforms.depthTexture),
              AmbientOcclusionPass::kDepthTextureUnit);
    EXPECT_EQ(pass.output().width(), 64);
    EXPECT_EQ(pass.output().height(), 48);
    EXPECT_EQ(pass.output().label(), "Ambient occlusion");
    EXPECT_EQ(textureInternalFormat(pass.outputTexture()), GL_SRGB8_ALPHA8);
    EXPECT_TRUE(framebufferComplete(pass.output().framebuffer()));

    // A frame at MEDIUM quality.
    GraphicsQualitySettings quality;
    quality.setQuality(RenderQuality::MEDIUM);
    functions().glViewport(0, 0, 64, 48);
    pass.render(colour, depth, cameraProjection(), quality);
    EXPECT_EQ(pass.framesRendered(), 1U);
    EXPECT_TRUE(setTheFramesUniforms(pass, cameraProjection(), quality, 64, 48));
    EXPECT_TRUE(boundTheScene(colour, depth));
    EXPECT_EQ(integerState(GL_CURRENT_PROGRAM), 0);
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(gl.defaultFramebuffer()));
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    expectNoError("after a frame was occluded");

    // Without a texture, nothing (Java's guard).
    pass.render(0, depth, cameraProjection(), quality);
    pass.render(colour, 0, cameraProjection(), quality);
    EXPECT_EQ(pass.framesRendered(), 1U);

    // A new size, at HIGH quality.
    ASSERT_TRUE(pass.resize(100, 30).has_value());
    EXPECT_EQ(pass.output().width(), 100);
    EXPECT_EQ(pass.output().height(), 30);
    quality.setQuality(RenderQuality::HIGH);
    functions().glViewport(0, 0, 100, 30);
    pass.render(colour, depth, cameraProjection(), quality);
    EXPECT_EQ(pass.framesRendered(), 2U);
    EXPECT_TRUE(setTheFramesUniforms(pass, cameraProjection(), quality, 100, 30));
    expectNoError("after the pass was resized");

    pass.release();
    EXPECT_EQ(pass.program().programId(), 0U);
    EXPECT_EQ(pass.outputTexture(), 0U);
    pass.release();
    (*scene)->release();
    (*quad)->release();
    expectNoError("after the pass was released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
