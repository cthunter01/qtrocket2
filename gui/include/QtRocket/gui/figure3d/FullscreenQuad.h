#pragma once

#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class RenderTarget;
class TextureBinder;

/// The full-screen quad and its texture program, shared by the post-processing passes and the
/// presentation (OpenRocket's FullscreenQuad, FullscreenQuad.java): two triangles over the
/// viewport, the position at attribute 0 and the texture coordinates at attribute 1 (the
/// locations ShaderProgram binds for every vertex shader but the main one), and the program of
/// post/screen_quad_vertex.glsl and post/screen_quad_fragment.glsl (its uniforms screenTexture and
/// applyGammaCorrection).
///
/// present() is the frame's last step: it draws the renderer's linear frame into the target
/// framebuffer with the sRGB transfer function applied in the shader (applyGammaCorrection), with
/// GL_FRAMEBUFFER_SRGB off, so that the result does not depend on whether the platform's
/// framebuffer converts (a QOpenGLWidget's framebuffer object is linear), and turns it on again.
/// GL_FRAMEBUFFER_SRGB is on from the context's set-up: OpenRocket's
/// GLScenePanel.configureGlState() (GLScenePanel.java:877-891) enables the depth test, back-face
/// culling and GL_FRAMEBUFFER_SRGB once, before anything is made or drawn, so that every pass
/// encodes the linear colours it writes into the sRGB targets (RenderTarget, PostProcessTarget),
/// the first frame and copyTextureTo() too; the 3D host's initializeGL() does the same (the smoke
/// test's configureGlState(), tests/gui/figure3d/FullscreenQuadOpenGlTests.cpp).
///
/// Made with its context current and released with it current (GlFunctions). Neither copied nor
/// moved. For the GUI thread only.
class FullscreenQuad
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The texture unit it samples (FullscreenQuad.TEXTURE_UNIT).
    static constexpr int kTextureUnit = 0;
    /// The vertices: 6, of a position (x, y) and texture coordinates (u, v) each.
    static constexpr int kVertexCount = 6;

    /// The quad and its program in @p gl's context, which is current (FullscreenQuad's
    /// constructor): the errors of ShaderProgram::create() and of the program's required uniforms.
    [[nodiscard]] static Result<std::unique_ptr<FullscreenQuad>> create(const GlFunctions& gl);

    /// Only for create().
    FullscreenQuad(Token /*token*/, GlFunctions gl, std::unique_ptr<ShaderProgram> program,
                   GLint textureUniform, GLint gammaCorrectionUniform);
    ~FullscreenQuad();

    FullscreenQuad(const FullscreenQuad&)            = delete;
    FullscreenQuad& operator=(const FullscreenQuad&) = delete;
    FullscreenQuad(FullscreenQuad&&)                 = delete;
    FullscreenQuad& operator=(FullscreenQuad&&)      = delete;

    /// Draws the quad with the program and textures the caller prepared (FullscreenQuad.draw()):
    /// the passes' own programs.
    void draw() const;
    /// Draws the texture @p textureId (bound to kTextureUnit through @p binder) into the bound
    /// framebuffer without gamma conversion (FullscreenQuad.drawTexture()).
    void drawTexture(GLuint textureId, TextureBinder& binder) const;
    /// Copies the texture @p textureId into @p target (bound, cleared, drawn, unbound and so
    /// resolved) at @p width x @p height pixels, with the depth test off meanwhile
    /// (FullscreenQuad.copyTextureTo()).
    void copyTextureTo(const RenderTarget& target, GLuint textureId, int width, int height) const;
    /// Presents the linear texture @p textureId (nothing for 0) into the context's default
    /// framebuffer (GlFunctions::defaultFramebuffer(): a QOpenGLWidget's own while it paints) at
    /// @p width x @p height pixels (FullscreenQuad.present()).
    void present(GLuint textureId, int width, int height) const;
    /// As present(), into the framebuffer @p framebuffer: 0 is a window's (drawn into its back
    /// buffer when double-buffered, else its front buffer, as OpenRocket draws), any other a
    /// framebuffer object (its colour attachment 0, where OpenRocket's glDrawBuffer(GL_BACK) would
    /// be an error). The state OpenRocket's present() sets is left so: depth writes and every
    /// colour channel on, the scissor, stencil, blending and culling off, filled polygons, the
    /// depth test and GL_FRAMEBUFFER_SRGB on.
    void present(GLuint textureId, int width, int height, GLuint framebuffer) const;

    /// The texture program (its uniforms screenTexture and applyGammaCorrection).
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }

    /// Deletes the program, the vertex array and the buffer now (FullscreenQuad.cleanup()); its
    /// context must be current. Once only.
    void release();

private:
    /// FullscreenQuad.drawTextureDirect(): binds @p textureId to unit 0 itself.
    void drawTextureDirect(GLuint textureId, bool applyGammaCorrection) const;

    GlFunctions                    m_gl;
    std::unique_ptr<ShaderProgram> m_program;
    GLint                          m_textureUniform;
    GLint                          m_gammaCorrectionUniform;
    GLuint                         m_vertexArray  = 0;
    GLuint                         m_vertexBuffer = 0;
};

}  // namespace QtRocket::Gui
