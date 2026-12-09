#pragma once

#include <cstddef>
#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class TextureStateManager;

/// Screen-space ambient occlusion (OpenRocket's AmbientOcclusionPass, rendering/passes/
/// AmbientOcclusionPass.java): a post-processing pass, the first of the frame's chain
/// (RealisticRenderer.java:301-306), while the quality has it on and the frame does not reduce its
/// effects during an interaction (FramePlan's AMBIENT_OCCLUSION pass runs; off by default: View
/// settings' "3D Rendering" box and the Graphics page). It darkens the scene's colour where the
/// scene's depth (the scene target's resolved depth texture) says a pixel is occluded, sampling
/// the view-space neighbourhood the inverse projection reconstructs (post/ambient_occlusion_
/// fragment.glsl over post/screen_quad_vertex.glsl), into an output target of its own
/// (PostProcessTarget "Ambient occlusion"), which the next pass (the outline) takes as its input:
/// - the output bound and its colour cleared, the depth test off;
/// - the program current with the camera's projection and its inverse (JOML's invert(), whose
///   properties pick the perspective inverse), the output's size in pixels (screenSize), and the
///   quality's radius, strength, bias and sample count (GraphicsQualitySettings: LOW 0.30, 0.70,
///   12; MEDIUM 0.40, 0.85, 24; HIGH 0.50, 1.0, 32; the bias 0.015); screenTexture on unit 0 and
///   depthTexture on unit 1 (set once, by create(), as Java's constructor sets them);
/// - the input texture bound to unit 0 (clamped to the edge, linear filters) and the depth texture
///   to unit 1 (clamped to the edge, nearest filters) through the renderer's TextureStateManager
///   (its parameters set on those textures: the scene target's own), the quad drawn;
/// - no program current, the default framebuffer bound, the depth test on.
/// Nothing is drawn when either texture is 0 (Java's guard; the output then keeps what it had).
/// The viewport is the one the passes before it set (the frame's size).
///
/// Deviations from OpenRocket: none but the area's rules (the factory's Result; the default
/// framebuffer, not 0, bound by unbind()); the quality settings are given to render() (Java's
/// constructor keeps the configuration's).
///
/// Made with its context current and released with it current (GlFunctions); the full-screen quad
/// and the texture manager must outlive it. Neither copied nor moved. For the GUI thread only.
class AmbientOcclusionPass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The texture unit of the input texture (screenTexture) and of the depth (depthTexture).
    static constexpr int kInputTextureUnit = 0;
    static constexpr int kDepthTextureUnit = 1;

    /// The program's uniforms' locations, which it must all have.
    struct Uniforms
    {
        GLint projection{-1};
        GLint inverseProjection{-1};
        GLint screenSize{-1};
        GLint radius{-1};
        GLint strength{-1};
        GLint bias{-1};
        GLint sampleCount{-1};
        GLint screenTexture{-1};
        GLint depthTexture{-1};
    };

    /// The pass of @p width x @p height pixels in @p gl's context, which is current
    /// (AmbientOcclusionPass's constructor), drawing over @p quad, binding through @p textures
    /// (the renderer's TextureStateManager), from which its target's deleted texture is evicted:
    /// the errors of the program, its required uniforms and the output target; nothing is left in
    /// OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<AmbientOcclusionPass>> create(
        const GlFunctions& gl, const FullscreenQuad& quad, TextureStateManager& textures, int width,
        int height);

    /// Only for create().
    AmbientOcclusionPass(Token /*token*/, GlFunctions gl, const FullscreenQuad& quad,
                         TextureStateManager& textures, std::unique_ptr<ShaderProgram> program,
                         const Uniforms& uniforms, std::unique_ptr<PostProcessTarget> output);
    ~AmbientOcclusionPass();

    AmbientOcclusionPass(const AmbientOcclusionPass&)            = delete;
    AmbientOcclusionPass& operator=(const AmbientOcclusionPass&) = delete;
    AmbientOcclusionPass(AmbientOcclusionPass&&)                 = delete;
    AmbientOcclusionPass& operator=(AmbientOcclusionPass&&)      = delete;

    /// AmbientOcclusionPass.render(): @p inputTexture (the scene's colour) occluded as
    /// @p depthTexture (the scene's resolved depth) seen through @p projectionMatrix (the camera's)
    /// says, with @p quality's parameters, into the output (the class comment).
    void render(GLuint inputTexture, GLuint depthTexture, const Matrix4f& projectionMatrix,
                const GraphicsQualitySettings& quality);

    /// How many frames render() drew (for the tests: that a frame did run the pass).
    [[nodiscard]] std::size_t framesRendered() const noexcept { return m_framesRendered; }

    /// resize(): the output made again at @p width x @p height pixels: the errors of its making.
    /// The context must be current.
    [[nodiscard]] Result<void> resize(int width, int height);

    /// getOutputTexture(): the output target's colour texture.
    [[nodiscard]] GLuint outputTexture() const noexcept { return m_output->colorTexture(); }
    /// The output target.
    [[nodiscard]] const PostProcessTarget& output() const noexcept { return *m_output; }
    /// The program and its uniforms' locations.
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }
    [[nodiscard]] const Uniforms&      uniforms() const noexcept { return m_uniforms; }

    /// cleanup(): deletes the program and the output now; the context must be current when they
    /// are not deleted yet (a second call does nothing).
    void release();

private:
    GlFunctions                        m_gl;
    const FullscreenQuad*              m_quad;
    TextureStateManager*               m_textures;
    std::unique_ptr<ShaderProgram>     m_program;
    Uniforms                           m_uniforms;
    std::unique_ptr<PostProcessTarget> m_output;
    std::size_t                        m_framesRendered = 0;
};

}  // namespace QtRocket::Gui
