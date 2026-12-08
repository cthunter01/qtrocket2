#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class TextureStateManager;

/// The scene's framebuffer of the multi-pass renderer (OpenRocket's OffscreenRenderTarget,
/// OffscreenRenderTarget.java): a resolve framebuffer with a colour texture (GL_SRGB8_ALPHA8,
/// linear filtering) and a depth texture (GL_DEPTH_COMPONENT24, nearest, clamped to the edge),
/// which the screen-space passes read, and, when multisampling, a multisampled framebuffer of
/// renderbuffers of the same formats that bind() binds and unbind() resolves into it (a blit of
/// colour and depth). The samples are the ones asked for, clamped to GL_MAX_SAMPLES; none when one
/// or fewer is asked for or the driver has no multisampling (Mesa's opengl32sw may have none).
///
/// The colour is sRGB: the renderer writes linear colours with GL_FRAMEBUFFER_SRGB on, which the
/// context's set-up turns on before anything is drawn, as OpenRocket's
/// GLScenePanel.configureGlState() does (FullscreenQuad's class comment).
///
/// Every "unbind" binds the context's default framebuffer (GlFunctions::defaultFramebuffer(): a
/// QOpenGLWidget's own while it paints), where OpenRocket binds 0. While it makes its textures it
/// binds them to the active texture unit: the renderer resets its TextureStateManager afterwards
/// (it does at the start of every frame), and a deleted texture is evicted from the manager given
/// to create() (TextureStateManager's deviation).
///
/// Made with its context current and released with it current (GlFunctions). Neither copied nor
/// moved. For the GUI thread only.
class RenderTarget
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// A target of @p width x @p height pixels with @p samples samples asked for (negative: none)
    /// in @p gl's context, which is current (OffscreenRenderTarget's constructor), whose deleted
    /// textures are evicted from @p textures (none: null), which must outlive the target (it is
    /// used by release(), resize(), setSamples() and the destructor; OpenRocket's targets find the
    /// live managers through a weak set instead): an error when a framebuffer is not
    /// complete ("Failed to create off-screen framebuffer", "Failed to create multisampled
    /// off-screen framebuffer", with OpenGL's status) or OpenGL errors are left ("off-screen render
    /// target creation"); nothing is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<RenderTarget>> create(
        const GlFunctions& gl, int width, int height, int samples,
        TextureStateManager* textures = nullptr);

    /// Only for create(): an empty target.
    RenderTarget(Token /*token*/, GlFunctions gl, int samples, TextureStateManager* textures);
    ~RenderTarget();

    RenderTarget(const RenderTarget&)            = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;
    RenderTarget(RenderTarget&&)                 = delete;
    RenderTarget& operator=(RenderTarget&&)      = delete;

    /// Binds the framebuffer the scene is drawn into: the multisampled one when multisampling, else
    /// the resolve one.
    void bind() const;
    /// Resolves the multisampled framebuffer into the resolve one (when multisampling) and binds
    /// the default framebuffer.
    void unbind() const;
    /// Binds the resolve framebuffer, which receives the resolve and the screen-space and
    /// transparency passes.
    void bindResolved() const;
    /// Binds the default framebuffer.
    void unbindResolved() const;

    /// Draws @p drawing into the resolved colour texture with a fresh depth buffer of its own
    /// (OffscreenRenderTarget.withIsolatedDepthBuffer()): overlay geometry (the origin axes) is
    /// depth-tested against itself while it stays in front of the scene. The scene's depth texture
    /// is detached without being cleared and attached again afterwards (also when the depth buffer
    /// cannot be attached: the error "Failed to attach isolated overlay depth buffer", and
    /// @p drawing is not called), so that later passes still see the scene's depth. Leaves the
    /// resolve framebuffer bound.
    [[nodiscard]] Result<void> withIsolatedDepthBuffer(const std::function<void()>& drawing);

    /// The resolve framebuffer's colour texture, its framebuffer and its depth texture (0 before
    /// the first creation succeeded and once released).
    [[nodiscard]] GLuint colorTexture() const noexcept { return m_colorTexture; }
    [[nodiscard]] GLuint framebuffer() const noexcept { return m_framebuffer; }
    [[nodiscard]] GLuint depthTexture() const noexcept { return m_depthTexture; }
    /// The multisampled framebuffer (0 without multisampling).
    [[nodiscard]] GLuint multisampleFramebuffer() const noexcept
    {
        return m_multisampleFramebuffer;
    }
    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    /// The samples it has (0 without multisampling; OffscreenRenderTarget.getSamples()).
    [[nodiscard]] int samples() const noexcept { return m_activeSamples; }
    /// The samples asked for (never negative).
    [[nodiscard]] int requestedSamples() const noexcept { return m_requestedSamples; }
    /// How many times its objects were made (by create(), resize() and setSamples(); 0 before):
    /// what a pass that attaches the depth texture to a framebuffer of its own compares, besides
    /// the name and the size, to know that the texture is still the one it attached
    /// (WeightedBlendedTransparency). A name alone cannot tell: OpenGL may give a deleted
    /// texture's name to the next new one (Mesa does), and a texture attached to a framebuffer
    /// that is not bound stays attached after it is deleted. Not in OpenRocket, whose
    /// WeightedBlendedTransparency compares the name and the size alone, so that after
    /// setSamples() at the same size it may keep testing against the deleted depth texture
    /// (OpenRocket bug 125).
    [[nodiscard]] std::uint64_t generation() const noexcept { return m_generation; }

    /// Makes the target again with @p samples samples asked for, unless that is what it has
    /// (OffscreenRenderTarget.setSamples()); the errors of create(). Its context must be current
    /// (a BugError before anything is deleted otherwise).
    [[nodiscard]] Result<void> setSamples(int samples);
    /// Makes the target again at @p width x @p height pixels, unless that is its size
    /// (OffscreenRenderTarget.resize()); the errors of create(). Its context must be current (a
    /// BugError before anything is deleted otherwise).
    [[nodiscard]] Result<void> resize(int width, int height);

    /// Deletes every object now (OffscreenRenderTarget.cleanup()); its context must be current
    /// when there is one.
    void release();

private:
    /// OffscreenRenderTarget.initializeAttachments(); deletes what it made when it fails.
    [[nodiscard]] Result<void> initializeAttachments();
    /// OffscreenRenderTarget.initializeMultisampleAttachments().
    [[nodiscard]] Result<void> initializeMultisampleAttachments();
    /// OffscreenRenderTarget.ensureIsolatedDepthBuffer().
    [[nodiscard]] Result<void> ensureIsolatedDepthBuffer();
    /// OffscreenRenderTarget.resolveMultisampleAttachments().
    void resolveMultisampleAttachments() const;
    /// OffscreenRenderTarget.determineActiveSampleCount().
    [[nodiscard]] int determineActiveSampleCount(int requestedSampleCount) const;
    /// Whether it holds an OpenGL object.
    [[nodiscard]] bool hasObjects() const noexcept;
    /// OffscreenRenderTarget.cleanup(), with the context current.
    void deleteObjects();

    GlFunctions          m_gl;
    TextureStateManager* m_textures;
    GLuint               m_framebuffer                  = 0;
    GLuint               m_colorTexture                 = 0;
    GLuint               m_depthTexture                 = 0;
    GLuint               m_multisampleFramebuffer       = 0;
    GLuint               m_multisampleColorRenderbuffer = 0;
    GLuint               m_multisampleDepthRenderbuffer = 0;
    GLuint               m_isolatedDepthRenderbuffer    = 0;
    int                  m_width                        = 0;
    int                  m_height                       = 0;
    int                  m_requestedSamples;
    int                  m_activeSamples = 0;
    std::uint64_t        m_generation    = 0;
};

}  // namespace QtRocket::Gui
