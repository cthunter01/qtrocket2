#include "QtRocket/gui/figure3d/RenderTarget.h"

#include <algorithm>
#include <expected>
#include <format>
#include <functional>
#include <memory>
#include <string_view>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The error @p what with the framebuffer status @p status.
[[nodiscard]] std::unexpected<Error> incomplete(std::string_view what, GLenum status)
{
    return fail(ErrorCode::UNKNOWN, std::format("{} (status 0x{:04X})", what, status));
}

/// Deletes the renderbuffer @p renderbuffer (0: none) and forgets it.
void deleteRenderbuffer(const GlFunctions& gl, GLuint& renderbuffer)
{
    if (renderbuffer != 0)
    {
        gl->glDeleteRenderbuffers(1, &renderbuffer);
        renderbuffer = 0;
    }
}

/// Deletes the framebuffer @p framebuffer (0: none) and forgets it.
void deleteFramebuffer(const GlFunctions& gl, GLuint& framebuffer)
{
    if (framebuffer != 0)
    {
        gl->glDeleteFramebuffers(1, &framebuffer);
        framebuffer = 0;
    }
}

/// Deletes the texture @p texture (0: none), evicted from @p textures (null: none), and forgets
/// it.
void deleteTexture(const GlFunctions& gl, TextureStateManager* textures, GLuint& texture)
{
    if (texture != 0)
    {
        if (textures != nullptr)
        {
            textures->evictTexture(texture);
        }
        gl->glDeleteTextures(1, &texture);
        texture = 0;
    }
}

}  // namespace

Result<std::unique_ptr<RenderTarget>> RenderTarget::create(const GlFunctions& gl, int width,
                                                           int height, int samples,
                                                           TextureStateManager* textures)
{
    QTROCKET_ASSERT(gl.isCurrent());
    auto target = std::make_unique<RenderTarget>(Token{}, gl, samples, textures);
    if (Result<void> made = target->resize(width, height); !made.has_value())
    {
        return std::unexpected(std::move(made.error()));
    }
    return target;
}

RenderTarget::RenderTarget(Token /*token*/, GlFunctions gl, int samples,
                           TextureStateManager* textures)
  : m_gl(std::move(gl)), m_textures(textures), m_requestedSamples(std::max(0, samples))
{
}

RenderTarget::~RenderTarget()
{
    if (hasObjects() && m_gl.isCurrent())
    {
        deleteObjects();
    }
}

void RenderTarget::bind() const
{
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER,
                            m_activeSamples > 1 ? m_multisampleFramebuffer : m_framebuffer);
}

void RenderTarget::unbind() const
{
    resolveMultisampleAttachments();
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
}

void RenderTarget::bindResolved() const
{
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
}

void RenderTarget::unbindResolved() const
{
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
}

Result<void> RenderTarget::withIsolatedDepthBuffer(const std::function<void()>& drawing)
{
    bindResolved();
    if (Result<void> ensured = ensureIsolatedDepthBuffer(); !ensured.has_value())
    {
        return ensured;
    }
    m_gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                                    m_isolatedDepthRenderbuffer);
    Result<void> drawn;
    if (const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
        status != GL_FRAMEBUFFER_COMPLETE)
    {
        drawn = incomplete("Failed to attach isolated overlay depth buffer", status);
    }
    else
    {
        m_gl->glClear(GL_DEPTH_BUFFER_BIT);
        drawing();
    }
    // OpenRocket's finally block: the scene's depth comes back.
    bindResolved();
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTexture,
                                 0);
    return drawn;
}

Result<void> RenderTarget::setSamples(int samples)
{
    // Before anything is deleted: names of another context are not this target's.
    QTROCKET_ASSERT(m_gl.isCurrent());
    const int sanitizedSamples = std::max(0, samples);
    if (m_requestedSamples == sanitizedSamples && m_framebuffer != 0)
    {
        return {};
    }
    m_requestedSamples = sanitizedSamples;
    deleteObjects();
    return initializeAttachments();
}

Result<void> RenderTarget::resize(int width, int height)
{
    // Before anything is deleted: names of another context are not this target's.
    QTROCKET_ASSERT(m_gl.isCurrent());
    if (width == m_width && height == m_height && m_framebuffer != 0)
    {
        return {};
    }
    m_width  = width;
    m_height = height;
    deleteObjects();
    return initializeAttachments();
}

void RenderTarget::release()
{
    if (!hasObjects())
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    deleteObjects();
}

Result<void> RenderTarget::initializeAttachments()
{
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_activeSamples = determineActiveSampleCount(m_requestedSamples);
    // New textures, whose names may be the deleted ones' (generation()'s comment).
    ++m_generation;

    m_gl->glGenFramebuffers(1, &m_framebuffer);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);

    m_gl->glGenTextures(1, &m_colorTexture);
    m_gl->glBindTexture(GL_TEXTURE_2D, m_colorTexture);
    m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, m_width, m_height, 0, GL_RGBA,
                       GL_UNSIGNED_BYTE, nullptr);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                 m_colorTexture, 0);

    m_gl->glGenTextures(1, &m_depthTexture);
    m_gl->glBindTexture(GL_TEXTURE_2D, m_depthTexture);
    m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, m_width, m_height, 0,
                       GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTexture,
                                 0);

    Result<void> made;
    if (const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
        status != GL_FRAMEBUFFER_COMPLETE)
    {
        made = incomplete("Failed to create off-screen framebuffer", status);
    }
    else if (m_activeSamples > 1)
    {
        made = initializeMultisampleAttachments();
    }
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
    if (made.has_value())
    {
        made = GlErrors::check(m_gl, "off-screen render target creation");
    }
    if (!made.has_value())
    {
        deleteObjects();
    }
    return made;
}

Result<void> RenderTarget::initializeMultisampleAttachments()
{
    m_gl->glGenFramebuffers(1, &m_multisampleFramebuffer);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_multisampleFramebuffer);

    m_gl->glGenRenderbuffers(1, &m_multisampleColorRenderbuffer);
    m_gl->glBindRenderbuffer(GL_RENDERBUFFER, m_multisampleColorRenderbuffer);
    m_gl->glRenderbufferStorageMultisample(GL_RENDERBUFFER, m_activeSamples, GL_SRGB8_ALPHA8,
                                           m_width, m_height);
    m_gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                    m_multisampleColorRenderbuffer);

    m_gl->glGenRenderbuffers(1, &m_multisampleDepthRenderbuffer);
    m_gl->glBindRenderbuffer(GL_RENDERBUFFER, m_multisampleDepthRenderbuffer);
    m_gl->glRenderbufferStorageMultisample(GL_RENDERBUFFER, m_activeSamples, GL_DEPTH_COMPONENT24,
                                           m_width, m_height);
    m_gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                                    m_multisampleDepthRenderbuffer);

    if (const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
        status != GL_FRAMEBUFFER_COMPLETE)
    {
        return incomplete("Failed to create multisampled off-screen framebuffer", status);
    }
    return {};
}

Result<void> RenderTarget::ensureIsolatedDepthBuffer()
{
    if (m_isolatedDepthRenderbuffer != 0)
    {
        return {};
    }
    m_gl->glGenRenderbuffers(1, &m_isolatedDepthRenderbuffer);
    m_gl->glBindRenderbuffer(GL_RENDERBUFFER, m_isolatedDepthRenderbuffer);
    m_gl->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_width, m_height);
    m_gl->glBindRenderbuffer(GL_RENDERBUFFER, 0);
    return GlErrors::check(m_gl, "isolated overlay depth buffer creation");
}

void RenderTarget::resolveMultisampleAttachments() const
{
    if (m_activeSamples <= 1 || m_multisampleFramebuffer == 0 || m_framebuffer == 0)
    {
        return;
    }
    m_gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, m_multisampleFramebuffer);
    m_gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_framebuffer);
    m_gl->glBlitFramebuffer(0, 0, m_width, m_height, 0, 0, m_width, m_height,
                            GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
}

int RenderTarget::determineActiveSampleCount(int requestedSampleCount) const
{
    if (requestedSampleCount <= 1)
    {
        return 0;
    }
    GLint maxSamples = 0;
    m_gl->glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    if (maxSamples <= 1)
    {
        return 0;
    }
    return std::min(requestedSampleCount, maxSamples);
}

bool RenderTarget::hasObjects() const noexcept
{
    return m_framebuffer != 0 || m_colorTexture != 0 || m_depthTexture != 0 ||
           m_multisampleFramebuffer != 0 || m_multisampleColorRenderbuffer != 0 ||
           m_multisampleDepthRenderbuffer != 0 || m_isolatedDepthRenderbuffer != 0;
}

void RenderTarget::deleteObjects()
{
    m_activeSamples = 0;
    deleteFramebuffer(m_gl, m_multisampleFramebuffer);
    deleteRenderbuffer(m_gl, m_multisampleColorRenderbuffer);
    deleteRenderbuffer(m_gl, m_multisampleDepthRenderbuffer);
    deleteRenderbuffer(m_gl, m_isolatedDepthRenderbuffer);
    deleteFramebuffer(m_gl, m_framebuffer);
    deleteTexture(m_gl, m_textures, m_colorTexture);
    deleteTexture(m_gl, m_textures, m_depthTexture);
}

}  // namespace QtRocket::Gui
