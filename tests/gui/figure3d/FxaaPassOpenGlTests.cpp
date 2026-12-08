// The gl suite of FxaaPass (gui.opengl): its program with its uniforms, its output target, a frame
// anti-aliased into it and the state it leaves, made again at a new size and released (structural
// checks; the anti-aliased frames' pixels are RealisticRendererOpenGlTests.cpp's).

#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/FxaaPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using FxaaPassOpenGl = OpenGlTest;

TEST_F(FxaaPassOpenGl, AntiAliasesATextureIntoItsOutputAndFollowsItsSize)
{
    const GlFunctions gl = currentGlFunctions();
    GlSceneState::configure(gl);
    TextureStateManager                           textures(gl);
    const Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
    ASSERT_TRUE(quad.has_value()) << quad.error().message;
    const Result<std::unique_ptr<FxaaPass>> made =
        Gui::FxaaPass::create(gl, **quad, &textures, 64, 48);
    ASSERT_TRUE(made.has_value()) << made.error().message;
    FxaaPass& pass = **made;

    EXPECT_GE(pass.uniforms().screenTexture, 0);
    EXPECT_GE(pass.uniforms().renderTargetWidth, 0);
    EXPECT_GE(pass.uniforms().renderTargetHeight, 0);
    // The input's unit, set once.
    EXPECT_EQ(uniformInt(gl, pass.program(), pass.uniforms().screenTexture),
              FxaaPass::kInputTextureUnit);
    EXPECT_EQ(pass.output().width(), 64);
    EXPECT_EQ(pass.output().height(), 48);
    EXPECT_EQ(textureInternalFormat(pass.outputTexture()), GL_SRGB8_ALPHA8);

    // Its own output cannot be its input: a second target's texture is.
    const Result<std::unique_ptr<FxaaPass>> other =
        Gui::FxaaPass::create(gl, **quad, &textures, 64, 48);
    ASSERT_TRUE(other.has_value()) << other.error().message;
    functions().glViewport(0, 0, 64, 48);
    pass.render((*other)->outputTexture());
    EXPECT_EQ(uniformFloat(gl, pass.program(), pass.uniforms().renderTargetWidth), 64.0F);
    EXPECT_EQ(uniformFloat(gl, pass.program(), pass.uniforms().renderTargetHeight), 48.0F);
    EXPECT_EQ(integerState(GL_CURRENT_PROGRAM), 0);
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(gl.defaultFramebuffer()));
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    EXPECT_EQ(pass.framesRendered(), 1U);
    expectNoError("after a frame was anti-aliased");

    ASSERT_TRUE(pass.resize(100, 30).has_value());
    EXPECT_EQ(pass.output().width(), 100);
    EXPECT_EQ(pass.output().height(), 30);
    pass.render((*other)->outputTexture());
    EXPECT_EQ(uniformFloat(gl, pass.program(), pass.uniforms().renderTargetWidth), 100.0F);
    EXPECT_EQ(pass.framesRendered(), 2U);
    expectNoError("after the pass was resized");

    pass.release();
    EXPECT_EQ(pass.program().programId(), 0U);
    EXPECT_EQ(pass.outputTexture(), 0U);
    pass.release();
    (*other)->release();
    (*quad)->release();
    expectNoError("after the pass was released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
