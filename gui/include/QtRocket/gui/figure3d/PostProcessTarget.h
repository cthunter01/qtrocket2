#pragma once

#include <memory>
#include <string>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class TextureStateManager;

/// The colour-only framebuffer of a screen-space post-processing pass (OpenRocket's
/// PostProcessRenderTarget, passes/PostProcessRenderTarget.java): a colour texture of
/// GL_SRGB8_ALPHA8, linear filtering and clamped to the edge, the output of the outline, FXAA and
/// ambient-occlusion passes.
///
/// unbind() binds the context's default framebuffer (GlFunctions::defaultFramebuffer()), where
/// OpenRocket binds 0. Made with its context current and released with it current
/// (GlFunctions); a deleted texture is evicted from the manager given to create(). Neither copied
/// nor moved. For the GUI thread only.
class PostProcessTarget
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// A target named @p label in its errors ("outline"), of @p width x @p height pixels, in
    /// @p gl's context, which is current, whose deleted textures are evicted from @p textures
    /// (none: null), which must outlive the target (it is used by release(), resize() and the
    /// destructor): the error "<label> framebuffer is not complete" (with OpenGL's status) when it
    /// cannot be made, after which nothing is left in OpenGL.
    [[nodiscard]] static Result<std::unique_ptr<PostProcessTarget>> create(
        const GlFunctions& gl, std::string label, int width, int height,
        TextureStateManager* textures = nullptr);

    /// Only for create(): an empty target.
    PostProcessTarget(Token /*token*/, GlFunctions gl, std::string label,
                      TextureStateManager* textures);
    ~PostProcessTarget();

    PostProcessTarget(const PostProcessTarget&)            = delete;
    PostProcessTarget& operator=(const PostProcessTarget&) = delete;
    PostProcessTarget(PostProcessTarget&&)                 = delete;
    PostProcessTarget& operator=(PostProcessTarget&&)      = delete;

    /// Binds its framebuffer.
    void bind() const;
    /// Binds the default framebuffer.
    void unbind() const;

    /// Its colour texture and framebuffer (0 once released or when creation failed).
    [[nodiscard]] GLuint             colorTexture() const noexcept { return m_colorTexture; }
    [[nodiscard]] GLuint             framebuffer() const noexcept { return m_framebuffer; }
    [[nodiscard]] int                width() const noexcept { return m_width; }
    [[nodiscard]] int                height() const noexcept { return m_height; }
    [[nodiscard]] const std::string& label() const noexcept { return m_label; }

    /// Makes the target again at @p width x @p height pixels, unless that is its size
    /// (PostProcessRenderTarget.resize()); the errors of create(). Its context must be current (a
    /// BugError before anything is deleted otherwise).
    [[nodiscard]] Result<void> resize(int width, int height);

    /// Deletes its objects now (PostProcessRenderTarget.cleanup()); its context must be current
    /// when there is one.
    void release();

private:
    /// PostProcessRenderTarget.initialize(); deletes what it made when it fails.
    [[nodiscard]] Result<void> initialize();
    /// PostProcessRenderTarget.cleanup(), with the context current.
    void deleteObjects();

    GlFunctions          m_gl;
    std::string          m_label;
    TextureStateManager* m_textures;
    GLuint               m_framebuffer  = 0;
    GLuint               m_colorTexture = 0;
    int                  m_width        = 0;
    int                  m_height       = 0;
};

}  // namespace QtRocket::Gui
