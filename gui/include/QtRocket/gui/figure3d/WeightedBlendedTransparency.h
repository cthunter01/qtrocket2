#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class RenderTarget;
class TextureStateManager;

/// The weighted blended order-independent transparency of the scene's translucent geometry
/// (OpenRocket's WeightedBlendedTransparency, rendering/passes/WeightedBlendedTransparency.java):
/// the translucent fragments accumulate on the GPU without depending on the order of the objects
/// or triangles, so that "3D Figure"'s tubes at opacity 0.1 and "3D Unfinished"'s body tubes at 0.2
/// stay stable while the camera moves.
///
/// A framebuffer of its own holds an accumulation texture (GL_RGBA16F) at colour attachment 0, a
/// revealage texture (GL_R8) at colour attachment 1 and the scene target's resolved depth texture
/// (RenderTarget::depthTexture()) as its depth attachment, made and remade with the scene target:
/// at the first render() and whenever the target's size, depth texture or generation
/// (RenderTarget::generation()) changed since, or after invalidateAttachments() (the geometry
/// pass's resize()). OpenGL 3.1, which OpenRocket targets, has no blend functions per attachment,
/// so render() draws the translucent geometry twice (WeightedBlendedTransparency.java:193-249):
/// - the attachments cleared (the accumulation to 0, the revealage to 1), the depth test on
///   against the opaque scene's resolved depth, depth writes off, blending on (GL_FUNC_ADD);
/// - the accumulation pass into attachment 0 with glBlendFunc(GL_ONE, GL_ONE), the main program's
///   output ACCUMULATION (fragment.glsl: the colour premultiplied by its alpha and weighted by its
///   eye depth, a weight in which OpenRocket's WORLD_SCALE 20, one unit 50 mm, is baked: the meshes
///   keep it, RocketMeshBuilder);
/// - the revealage pass into attachment 1 with glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA), the
///   output REVEALAGE;
/// - the composite into the scene target's resolved framebuffer: the depth test off, depth writes
///   off, glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
///   GL_ONE_MINUS_SRC_ALPHA), the program of post/screen_quad_vertex.glsl and
///   post/transparency_composite_fragment.glsl (accumulationTexture on unit 0, revealageTexture on
///   unit 1) over the full-screen quad;
/// then, whatever happened (Java's finally), the resolved framebuffer bound with its draw buffer
/// GL_COLOR_ATTACHMENT0, GL_FUNC_ADD, blending off, depth writes on and the depth test on.
///
/// The geometry is drawn by the caller (the geometry pass: FramePlan's TRANSPARENCY draws, each
/// once per pass, in order) for the output mode render() names. Making the attachments binds their
/// textures to unit 0 (after glActiveTexture(GL_TEXTURE0), so that the shadow map's binding on
/// unit 2 stays) and resets the TextureStateManager; a deleted texture is evicted from it.
///
/// Deviations from OpenRocket: the attachments follow the scene target's generation too, OpenRocket
/// bug 125 (the user's decision of 2026-12-08): Java compares the depth texture's name and the
/// size, which a target made again at the same size by setSamples() (the Graphics page's
/// anti-aliasing box, or, with it ticked, another level of detail: GraphicsQualitySettings'
/// sample count) may keep: a deleted texture's name comes back, the deleted texture stays
/// attached to this framebuffer, and '3D Figure' draws its translucent parts against a stale
/// depth; a framebuffer that is not complete is an error of render()
/// ("Failed to create weighted transparency framebuffer", with OpenGL's status), after which
/// nothing of the attachments is left (Java throws IllegalStateException); the OpenGL errors left
/// after the attachments are made are an error too ("weighted transparency target creation",
/// Java's GLErrors.check()); not ported: GpuResourceTracker (O-M6-18).
///
/// Made with its context current and released with it current (GlFunctions); the full-screen quad
/// and the texture manager must outlive it. Neither copied nor moved. For the GUI thread only.
class WeightedBlendedTransparency
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The texture unit of the accumulation texture in the composite (ACCUMULATION_TEXTURE_UNIT).
    static constexpr int kAccumulationTextureUnit = 0;
    /// The texture unit of the revealage texture in the composite (REVEALAGE_TEXTURE_UNIT).
    static constexpr int kRevealageTextureUnit = 1;

    /// Draws the translucent geometry for one of the two passes, with the main program's output
    /// mode @p mode (ACCUMULATION, then REVEALAGE): an error stops render().
    using GeometryDrawing = std::function<Result<void>(TransparencyOutputMode mode)>;

    /// The transparency of @p gl's context, which is current, compositing over @p quad and binding
    /// its textures through @p textures (the renderer's TextureStateManager, which forgets the
    /// textures it deletes): the errors of ShaderProgram::create() for the composite program and of
    /// its required uniforms (accumulationTexture, revealageTexture). No attachment is made yet.
    [[nodiscard]] static Result<std::unique_ptr<WeightedBlendedTransparency>> create(
        const GlFunctions& gl, const FullscreenQuad& quad, TextureStateManager& textures);

    /// Only for create().
    WeightedBlendedTransparency(Token /*token*/, GlFunctions gl, const FullscreenQuad& quad,
                                TextureStateManager&           textures,
                                std::unique_ptr<ShaderProgram> compositeProgram,
                                GLint accumulationTextureUniform, GLint revealageTextureUniform);
    ~WeightedBlendedTransparency();

    WeightedBlendedTransparency(const WeightedBlendedTransparency&)            = delete;
    WeightedBlendedTransparency& operator=(const WeightedBlendedTransparency&) = delete;
    WeightedBlendedTransparency(WeightedBlendedTransparency&&)                 = delete;
    WeightedBlendedTransparency& operator=(WeightedBlendedTransparency&&)      = delete;

    /// WeightedBlendedTransparency.render(): the two geometry passes through @p drawGeometry and
    /// the composite into @p sceneTarget, whose multisampling the caller resolved (the class
    /// comment); the error of the attachments' making or of @p drawGeometry, after which the state
    /// is restored all the same. The resolved framebuffer is bound when it returns.
    [[nodiscard]] Result<void> render(RenderTarget&          sceneTarget,
                                      const GeometryDrawing& drawGeometry);

    /// invalidateAttachments(): deletes the attachments, which the next render() makes again (the
    /// geometry pass's resize()). The context must be current when there are any.
    void invalidateAttachments();

    /// cleanup(): deletes the attachments and the composite program now and resets the texture
    /// manager; the context must be current. Once only: render() fails afterwards.
    void release();

    /// The framebuffer and its two colour textures (0 before the first render() and once
    /// deleted), and the depth texture it attached (the scene target's).
    [[nodiscard]] GLuint framebuffer() const noexcept { return m_framebuffer; }
    [[nodiscard]] GLuint accumulationTexture() const noexcept { return m_accumulationTexture; }
    [[nodiscard]] GLuint revealageTexture() const noexcept { return m_revealageTexture; }
    [[nodiscard]] GLuint attachedDepthTexture() const noexcept { return m_attachedDepthTexture; }
    /// The scene target's generation (RenderTarget::generation()) the attachments were made for
    /// (0 without attachments).
    [[nodiscard]] std::uint64_t attachedTargetGeneration() const noexcept
    {
        return m_attachedGeneration;
    }
    /// The attachments' size (0 x 0 without attachments).
    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    /// The composite program (post/screen_quad_vertex.glsl, post/transparency_composite_fragment
    /// .glsl).
    [[nodiscard]] const ShaderProgram& compositeProgram() const noexcept { return *m_composite; }

private:
    /// ensureAttachments(): makes them when the scene target is not the one they were made for.
    [[nodiscard]] Result<void> ensureAttachments(const RenderTarget& sceneTarget);
    /// The two passes and the composite, without the state's restoration.
    [[nodiscard]] Result<void> drawPasses(RenderTarget&          sceneTarget,
                                          const GeometryDrawing& drawGeometry);
    /// composite().
    void composite(const RenderTarget& sceneTarget);
    /// createTexture(): a colour attachment's texture of the attachments' size.
    [[nodiscard]] GLuint createTexture(GLint internalFormat, GLenum format, GLenum type) const;
    /// deleteAttachments(): the context must be current when there are any.
    void deleteAttachments();
    /// deleteAttachments() with the context current (the destructor's).
    void deleteAttachmentObjects();

    GlFunctions                    m_gl;
    const FullscreenQuad*          m_quad;
    TextureStateManager*           m_textures;
    std::unique_ptr<ShaderProgram> m_composite;
    GLint                          m_accumulationTextureUniform;
    GLint                          m_revealageTextureUniform;
    GLuint                         m_framebuffer          = 0;
    GLuint                         m_accumulationTexture  = 0;
    GLuint                         m_revealageTexture     = 0;
    GLuint                         m_attachedDepthTexture = 0;
    std::uint64_t                  m_attachedGeneration   = 0;
    int                            m_width                = 0;
    int                            m_height               = 0;
};

}  // namespace QtRocket::Gui
