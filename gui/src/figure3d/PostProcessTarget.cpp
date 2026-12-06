#include "QtRocket/gui/figure3d/PostProcessTarget.h"

#include <expected>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

Result<std::unique_ptr<PostProcessTarget>> PostProcessTarget::create(const GlFunctions& gl,
                                                                     std::string label, int width,
                                                                     int                  height,
                                                                     TextureStateManager* textures)
{
    QTROCKET_ASSERT(gl.isCurrent());
    auto target = std::make_unique<PostProcessTarget>(Token{}, gl, std::move(label), textures);
    if (Result<void> made = target->resize(width, height); !made.has_value())
    {
        return std::unexpected(std::move(made.error()));
    }
    return target;
}

PostProcessTarget::PostProcessTarget(Token /*token*/, GlFunctions gl, std::string label,
                                     TextureStateManager* textures)
  : m_gl(std::move(gl)), m_label(std::move(label)), m_textures(textures)
{
}

PostProcessTarget::~PostProcessTarget()
{
    if ((m_framebuffer != 0 || m_colorTexture != 0) && m_gl.isCurrent())
    {
        deleteObjects();
    }
}

void PostProcessTarget::bind() const
{
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
}

void PostProcessTarget::unbind() const
{
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
}

Result<void> PostProcessTarget::resize(int width, int height)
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
    return initialize();
}

void PostProcessTarget::release()
{
    if (m_framebuffer == 0 && m_colorTexture == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    deleteObjects();
}

Result<void> PostProcessTarget::initialize()
{
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_gl->glGenFramebuffers(1, &m_framebuffer);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);

    m_gl->glGenTextures(1, &m_colorTexture);
    m_gl->glBindTexture(GL_TEXTURE_2D, m_colorTexture);
    m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, m_width, m_height, 0, GL_RGBA,
                       GL_UNSIGNED_BYTE, nullptr);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                 m_colorTexture, 0);

    const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        deleteObjects();
        return fail(
            ErrorCode::UNKNOWN,
            std::format("{} framebuffer is not complete (status 0x{:04X})", m_label, status));
    }
    return {};
}

void PostProcessTarget::deleteObjects()
{
    if (m_framebuffer != 0)
    {
        m_gl->glDeleteFramebuffers(1, &m_framebuffer);
        m_framebuffer = 0;
    }
    if (m_colorTexture != 0)
    {
        if (m_textures != nullptr)
        {
            m_textures->evictTexture(m_colorTexture);
        }
        m_gl->glDeleteTextures(1, &m_colorTexture);
        m_colorTexture = 0;
    }
}

}  // namespace QtRocket::Gui
