// The gl suite of OutlinePass (gui.opengl): its output target and its mask framebuffer (a colour
// texture and a depth renderbuffer of their own), made again at a new size and released, and a
// frame without a selection copied through (structural checks; the outline's pixels around a
// selection are RealisticRendererOpenGlTests.cpp's).

#include <ios>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/OutlinePass.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The outline's colour in these tests (the renderer's is RealisticRenderer::selectionColor()).
constexpr Vector4f kOutlineColor(1.0F, 0.5F, 0.0F, 1.0F);

/// What the pass draws with: the main program, the quad and the texture manager of the context.
class OutlineResources
{
public:
    explicit OutlineResources(const GlFunctions& gl)
      : m_textures(gl), m_main(makeMainProgram(gl)), m_meshes(gl)
    {
        GlSceneState::configure(gl);
        Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
        if (!quad.has_value())
        {
            ADD_FAILURE() << quad.error().message;
            return;
        }
        m_quad = std::move(*quad);
    }

    [[nodiscard]] bool isReady() const noexcept
    {
        return m_main.program != nullptr && m_quad != nullptr;
    }

    [[nodiscard]] OutlinePass::Resources resources() noexcept
    {
        return OutlinePass::Resources{.mainProgram  = m_main.program.get(),
                                      .mainUniforms = &m_main.uniforms,
                                      .quad         = m_quad.get(),
                                      .textures     = &m_textures};
    }

    [[nodiscard]] GlMeshCache& meshes() noexcept { return m_meshes; }

private:
    TextureStateManager             m_textures;
    MainProgram                     m_main;
    GlMeshCache                     m_meshes;
    std::unique_ptr<FullscreenQuad> m_quad;
};

/// The fixture: the gl suites' own, with the checks of the pass's objects.
class OutlinePassOpenGl : public OpenGlTest
{
protected:
    /// The pass in the context, or null after a test failure.
    [[nodiscard]] static std::unique_ptr<OutlinePass> makePass(const GlFunctions& gl,
                                                               OutlineResources&  resources,
                                                               int width, int height)
    {
        Result<std::unique_ptr<OutlinePass>> pass =
            Gui::OutlinePass::create(gl, resources.resources(), kOutlineColor, width, height);
        if (!pass.has_value())
        {
            ADD_FAILURE() << pass.error().message;
            return nullptr;
        }
        return std::move(*pass);
    }

    /// The pass's output and mask of its size: complete, sRGB colour, a depth renderbuffer.
    void expectTargets(const OutlinePass& pass, const std::string& when) const
    {
        EXPECT_TRUE(outputOf(pass)) << when;
        EXPECT_TRUE(maskOf(pass)) << when;
        expectNoError(when);
    }

    /// Whether the pass's output is made, of its size, in sRGB.
    [[nodiscard]] ::testing::AssertionResult outputOf(const OutlinePass& pass) const
    {
        if (pass.output().framebuffer() == 0 || pass.output().width() != pass.width() ||
            pass.output().height() != pass.height())
        {
            return ::testing::AssertionFailure() << "no output of the pass's size";
        }
        if (textureInternalFormat(pass.outputTexture()) != GL_SRGB8_ALPHA8)
        {
            return ::testing::AssertionFailure() << "the output is not sRGB";
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether the pass's mask framebuffer is complete, with an sRGB texture and a depth
    /// renderbuffer of 24 bits of the pass's width.
    [[nodiscard]] ::testing::AssertionResult maskOf(const OutlinePass& pass) const
    {
        if (textureInternalFormat(pass.maskTexture()) != GL_SRGB8_ALPHA8)
        {
            return ::testing::AssertionFailure() << "the mask is not sRGB";
        }
        functions().glBindFramebuffer(GL_FRAMEBUFFER, pass.maskFramebuffer());
        const GLenum status = functions().glCheckFramebufferStatus(GL_FRAMEBUFFER);
        functions().glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            return ::testing::AssertionFailure()
                   << "the mask is not complete: 0x" << std::hex << status;
        }
        GLint depthFormat = 0;
        GLint depthWidth  = 0;
        functions().glBindRenderbuffer(GL_RENDERBUFFER, pass.maskDepthRenderbuffer());
        functions().glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_INTERNAL_FORMAT,
                                                 &depthFormat);
        functions().glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH,
                                                 &depthWidth);
        functions().glBindRenderbuffer(GL_RENDERBUFFER, 0);
        // Apple's software renderer reports the precision it stores (32) for 24.
        if ((depthFormat != GL_DEPTH_COMPONENT24 && depthFormat != GL_DEPTH_COMPONENT32) ||
            depthWidth != pass.width())
        {
            return ::testing::AssertionFailure()
                   << "the mask's depth: 0x" << std::hex << depthFormat << std::dec << ", "
                   << depthWidth << " wide";
        }
        return ::testing::AssertionSuccess();
    }
};

TEST_F(OutlinePassOpenGl, MakesItsOutputAndMaskAtItsSizeAndAgainWhenResized)
{
    const GlFunctions gl = currentGlFunctions();
    OutlineResources  resources(gl);
    ASSERT_TRUE(resources.isReady());
    const std::unique_ptr<OutlinePass> pass = makePass(gl, resources, 64, 48);
    ASSERT_NE(pass, nullptr);
    EXPECT_EQ(pass->width(), 64);
    EXPECT_EQ(pass->height(), 48);
    EXPECT_EQ(pass->selectionColor(), kOutlineColor);
    EXPECT_GE(pass->uniforms().selectionTexture, 0);
    EXPECT_GE(pass->uniforms().outlineColor, 0);
    EXPECT_GE(pass->uniforms().outlineWidth, 0);
    EXPECT_GE(pass->uniforms().screenSize, 0);
    expectTargets(*pass, "made");

    ASSERT_TRUE(pass->resize(80, 60).has_value());
    EXPECT_EQ(pass->width(), 80);
    EXPECT_EQ(pass->height(), 60);
    expectTargets(*pass, "resized");

    pass->release();
    EXPECT_EQ(pass->program().programId(), 0U);
    EXPECT_EQ(pass->output().framebuffer(), 0U);
    EXPECT_EQ(pass->maskFramebuffer(), 0U);
    EXPECT_EQ(pass->maskTexture(), 0U);
    EXPECT_EQ(pass->maskDepthRenderbuffer(), 0U);
    pass->release();
    expectNoError("after the pass was released");
}

TEST_F(OutlinePassOpenGl, CopiesAFrameWithoutASelectionThrough)
{
    const GlFunctions gl = currentGlFunctions();
    OutlineResources  resources(gl);
    ASSERT_TRUE(resources.isReady());
    const std::unique_ptr<OutlinePass> pass = makePass(gl, resources, 64, 48);
    ASSERT_NE(pass, nullptr);

    // A frame of no object: the plan's OUTLINE runs without a draw.
    const RenderingConfiguration config;
    const SceneSelection         selection;
    const InMemoryPreferences    preferences;
    UnfinishedMaterialCache      unfinished;
    const FramePlan              plan = FramePlan::create(
        {}, selection, config, FramePlan::Frame{.framebufferWidth = 64, .framebufferHeight = 48},
        preferences, unfinished);
    ASSERT_TRUE(plan.runs(FramePlan::PassKind::OUTLINE));
    const Matrix4f identity;
    ASSERT_TRUE(pass->render(pass->maskTexture(), plan, std::span<const SceneObject>(),
                             resources.meshes(), identity, identity)
                    .has_value());
    EXPECT_FALSE(pass->hasSelection());
    EXPECT_EQ(integerState(GL_DRAW_FRAMEBUFFER_BINDING),
              static_cast<GLint>(gl.defaultFramebuffer()));
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    EXPECT_EQ(functions().glIsEnabled(GL_BLEND), GL_FALSE);
    expectNoError("after the frame was copied through");
    pass->release();
}

}  // namespace

}  // namespace QtRocket::Gui::Test
