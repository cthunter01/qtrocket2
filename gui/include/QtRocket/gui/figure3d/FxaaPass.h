#pragma once

#include <cstddef>
#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class TextureStateManager;

/// Fast approximate anti-aliasing (OpenRocket's FXAAPass, rendering/passes/FXAAPass.java): one
/// full-screen pass over the frame in linear light, the last of the post-processing chain while
/// the configuration has it on (GraphicsQualitySettings::isFxaaEnabled(), the Graphics page's box;
/// it does not pause during an interaction: RealisticRenderer.java:510-512). It draws the input
/// texture through the program of post/fxaa_vertex.glsl and post/fxaa_fragment.glsl into an output
/// target of its own (PostProcessTarget "FXAA"):
/// - the output bound and its colour cleared, the depth test off;
/// - the program current with its uniforms rt_w and rt_h set to the output's width and height in
///   pixels (Java passes the size, though the shader's comments call them reciprocals; the shader
///   takes their reciprocals itself) and screenTexture on unit 0 (set once, by create(), as Java's
///   constructor sets it);
/// - the input texture bound to unit 0 directly (glActiveTexture(), glBindTexture(), as Java does:
///   not through the renderer's TextureStateManager, which the renderer resets at the start of the
///   next frame; nothing after this pass in a frame binds through it), the quad drawn;
/// - no program current, the default framebuffer bound, the depth test on.
/// The viewport is the one the passes before it set (the frame's size).
///
/// Deviations from OpenRocket: none but the area's rules (the factory's Result; the default
/// framebuffer, not 0, bound by unbind()).
///
/// Made with its context current and released with it current (GlFunctions); the full-screen quad
/// must outlive it, and the texture manager given to create() its target. Neither copied nor moved.
/// For the GUI thread only.
class FxaaPass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The texture unit of the input texture (the uniform screenTexture).
    static constexpr int kInputTextureUnit = 0;

    /// The FXAA program's uniforms' locations, which it must all have.
    struct Uniforms
    {
        GLint screenTexture{-1};
        GLint renderTargetWidth{-1};
        GLint renderTargetHeight{-1};
    };

    /// The pass of @p width x @p height pixels in @p gl's context, which is current (FXAAPass's
    /// constructor), drawing over @p quad, its target's deleted texture evicted from @p textures
    /// (null: none): the errors of the program, its required uniforms and the output target;
    /// nothing is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<FxaaPass>> create(const GlFunctions&    gl,
                                                                  const FullscreenQuad& quad,
                                                                  TextureStateManager*  textures,
                                                                  int width, int height);

    /// Only for create().
    FxaaPass(Token /*token*/, GlFunctions gl, const FullscreenQuad& quad,
             std::unique_ptr<ShaderProgram> program, const Uniforms& uniforms,
             std::unique_ptr<PostProcessTarget> output);
    ~FxaaPass();

    FxaaPass(const FxaaPass&)            = delete;
    FxaaPass& operator=(const FxaaPass&) = delete;
    FxaaPass(FxaaPass&&)                 = delete;
    FxaaPass& operator=(FxaaPass&&)      = delete;

    /// FXAAPass.render(): @p inputTexture anti-aliased into the output (the class comment).
    void render(GLuint inputTexture);

    /// How many frames render() anti-aliased (for the tests: that a frame did run the pass).
    [[nodiscard]] std::size_t framesRendered() const noexcept { return m_framesRendered; }

    /// FXAAPass.resize(): the output made again at @p width x @p height pixels: the errors of its
    /// making. The context must be current.
    [[nodiscard]] Result<void> resize(int width, int height);

    /// getOutputTexture(): the output target's colour texture.
    [[nodiscard]] GLuint outputTexture() const noexcept { return m_output->colorTexture(); }
    /// The output target.
    [[nodiscard]] const PostProcessTarget& output() const noexcept { return *m_output; }
    /// The FXAA program and its uniforms' locations.
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }
    [[nodiscard]] const Uniforms&      uniforms() const noexcept { return m_uniforms; }

    /// FXAAPass.cleanup(): deletes the program and the output now; the context must be current
    /// when they are not deleted yet (a second call does nothing).
    void release();

private:
    GlFunctions                        m_gl;
    const FullscreenQuad*              m_quad;
    std::unique_ptr<ShaderProgram>     m_program;
    Uniforms                           m_uniforms;
    std::unique_ptr<PostProcessTarget> m_output;
    std::size_t                        m_framesRendered = 0;
};

}  // namespace QtRocket::Gui
