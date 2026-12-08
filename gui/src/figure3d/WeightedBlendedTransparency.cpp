#include "QtRocket/gui/figure3d/WeightedBlendedTransparency.h"

#include <array>
#include <expected>
#include <format>
#include <memory>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// DRAW_BUFFERS: both colour attachments, for the clears.
constexpr std::array<GLenum, 2> kDrawBuffers{GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
/// CLEAR_ACCUMULATION and CLEAR_REVEALAGE.
constexpr std::array<GLfloat, 4> kClearAccumulation{0.0F, 0.0F, 0.0F, 0.0F};
constexpr std::array<GLfloat, 4> kClearRevealage{1.0F, 1.0F, 1.0F, 1.0F};

/// Deletes the texture @p texture (0: none) after evicting it from @p textures, and zeroes it.
void deleteTexture(const GlFunctions& gl, TextureStateManager& textures, GLuint& texture)
{
    if (texture == 0)
    {
        return;
    }
    textures.evictTexture(texture);
    gl->glDeleteTextures(1, &texture);
    texture = 0;
}

}  // namespace

Result<std::unique_ptr<WeightedBlendedTransparency>> WeightedBlendedTransparency::create(
    const GlFunctions& gl, const FullscreenQuad& quad, TextureStateManager& textures)
{
    QTROCKET_ASSERT(gl.isCurrent());
    Result<std::unique_ptr<ShaderProgram>> program =
        ShaderProgram::create(gl, ShaderProgram::kScreenQuadVertexShader,
                              ShaderProgram::kTransparencyCompositeFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(std::move(program.error()));
    }
    const Result<GLint> accumulation = (*program)->requireUniformLocation("accumulationTexture");
    const Result<GLint> revealage    = (*program)->requireUniformLocation("revealageTexture");
    if (!accumulation.has_value() || !revealage.has_value())
    {
        (*program)->release();
        return std::unexpected(!accumulation.has_value() ? accumulation.error()
                                                         : revealage.error());
    }
    return std::make_unique<WeightedBlendedTransparency>(
        Token{}, gl, quad, textures, std::move(*program), *accumulation, *revealage);
}

WeightedBlendedTransparency::WeightedBlendedTransparency(
    Token /*token*/, GlFunctions gl, const FullscreenQuad& quad, TextureStateManager& textures,
    std::unique_ptr<ShaderProgram> compositeProgram, GLint accumulationTextureUniform,
    GLint revealageTextureUniform)
  : m_gl(std::move(gl)),
    m_quad(&quad),
    m_textures(&textures),
    m_composite(std::move(compositeProgram)),
    m_accumulationTextureUniform(accumulationTextureUniform),
    m_revealageTextureUniform(revealageTextureUniform)
{
}

WeightedBlendedTransparency::~WeightedBlendedTransparency()
{
    if (m_gl.isCurrent())
    {
        deleteAttachmentObjects();
    }
}

Result<void> WeightedBlendedTransparency::render(RenderTarget&          sceneTarget,
                                                 const GeometryDrawing& drawGeometry)
{
    QTROCKET_ASSERT(m_composite->programId() != 0);
    const Result<void> drawn = drawPasses(sceneTarget, drawGeometry);
    // Java's finally: the state the passes after it expect, whatever happened.
    sceneTarget.bindResolved();
    m_gl->glDrawBuffer(GL_COLOR_ATTACHMENT0);
    m_gl->glBlendEquation(GL_FUNC_ADD);
    m_gl->glDisable(GL_BLEND);
    m_gl->glDepthMask(GL_TRUE);
    m_gl->glEnable(GL_DEPTH_TEST);
    return drawn;
}

Result<void> WeightedBlendedTransparency::drawPasses(RenderTarget&          sceneTarget,
                                                     const GeometryDrawing& drawGeometry)
{
    if (Result<void> ensured = ensureAttachments(sceneTarget); !ensured.has_value())
    {
        return ensured;
    }

    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    m_gl->glViewport(0, 0, m_width, m_height);
    m_gl->glDrawBuffers(static_cast<GLsizei>(kDrawBuffers.size()), kDrawBuffers.data());
    m_gl->glClearBufferfv(GL_COLOR, 0, kClearAccumulation.data());
    m_gl->glClearBufferfv(GL_COLOR, 1, kClearRevealage.data());

    m_gl->glEnable(GL_DEPTH_TEST);
    m_gl->glDepthMask(GL_FALSE);
    m_gl->glEnable(GL_BLEND);
    m_gl->glBlendEquation(GL_FUNC_ADD);

    m_gl->glDrawBuffer(GL_COLOR_ATTACHMENT0);
    m_gl->glBlendFunc(GL_ONE, GL_ONE);
    if (Result<void> accumulated = drawGeometry(TransparencyOutputMode::ACCUMULATION);
        !accumulated.has_value())
    {
        return accumulated;
    }

    m_gl->glDrawBuffer(GL_COLOR_ATTACHMENT1);
    m_gl->glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    if (Result<void> revealed = drawGeometry(TransparencyOutputMode::REVEALAGE);
        !revealed.has_value())
    {
        return revealed;
    }

    composite(sceneTarget);
    return {};
}

void WeightedBlendedTransparency::invalidateAttachments()
{
    deleteAttachments();
}

void WeightedBlendedTransparency::release()
{
    deleteAttachments();
    m_composite->release();
    m_textures->reset();
}

void WeightedBlendedTransparency::composite(const RenderTarget& sceneTarget)
{
    sceneTarget.bindResolved();
    m_gl->glViewport(0, 0, m_width, m_height);
    m_gl->glDrawBuffer(GL_COLOR_ATTACHMENT0);
    m_gl->glDisable(GL_DEPTH_TEST);
    m_gl->glDepthMask(GL_FALSE);
    m_gl->glEnable(GL_BLEND);
    m_gl->glBlendEquation(GL_FUNC_ADD);
    m_gl->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_composite->use();
    m_textures->bindTexture(kAccumulationTextureUnit, GL_TEXTURE_2D, m_accumulationTexture);
    m_textures->bindTexture(kRevealageTextureUnit, GL_TEXTURE_2D, m_revealageTexture);
    m_composite->setUniformInt(m_accumulationTextureUniform, kAccumulationTextureUnit);
    m_composite->setUniformInt(m_revealageTextureUniform, kRevealageTextureUnit);
    m_quad->draw();
}

Result<void> WeightedBlendedTransparency::ensureAttachments(const RenderTarget& sceneTarget)
{
    // OpenRocket bug 125: Java compares the depth texture's name and the size alone; after
    // setSamples() at the same size the new depth texture may get the deleted one's name, and the
    // deleted texture stays attached. The target's generation tells them apart.
    if (m_framebuffer != 0 && m_width == sceneTarget.width() && m_height == sceneTarget.height() &&
        m_attachedDepthTexture == sceneTarget.depthTexture() &&
        m_attachedGeneration == sceneTarget.generation())
    {
        return {};
    }

    QTROCKET_ASSERT(m_gl.isCurrent());
    deleteAttachments();
    m_width                = sceneTarget.width();
    m_height               = sceneTarget.height();
    m_attachedDepthTexture = sceneTarget.depthTexture();
    m_attachedGeneration   = sceneTarget.generation();

    m_gl->glGenFramebuffers(1, &m_framebuffer);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    // The shadow map stays bound on unit 2: the attachments' textures are bound to unit 0.
    m_gl->glActiveTexture(GL_TEXTURE0);

    m_accumulationTexture = createTexture(GL_RGBA16F, GL_RGBA, GL_FLOAT);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                 m_accumulationTexture, 0);
    m_revealageTexture = createTexture(GL_R8, GL_RED, GL_UNSIGNED_BYTE);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D,
                                 m_revealageTexture, 0);
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D,
                                 m_attachedDepthTexture, 0);
    m_gl->glDrawBuffers(static_cast<GLsizei>(kDrawBuffers.size()), kDrawBuffers.data());

    const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
    // The textures were bound behind the manager's back: it forgets what it knew.
    m_textures->reset();
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        deleteAttachments();
        return fail(ErrorCode::UNKNOWN,
                    std::format("Failed to create weighted transparency framebuffer (status "
                                "0x{:04X})",
                                status));
    }
    if (Result<void> checked = GlErrors::check(m_gl, "weighted transparency target creation");
        !checked.has_value())
    {
        deleteAttachments();
        return checked;
    }
    return {};
}

GLuint WeightedBlendedTransparency::createTexture(GLint internalFormat, GLenum format,
                                                  GLenum type) const
{
    GLuint texture = 0;
    m_gl->glGenTextures(1, &texture);
    m_gl->glBindTexture(GL_TEXTURE_2D, texture);
    m_gl->glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, m_width, m_height, 0, format, type,
                       nullptr);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

void WeightedBlendedTransparency::deleteAttachments()
{
    if (m_framebuffer != 0 || m_accumulationTexture != 0 || m_revealageTexture != 0)
    {
        QTROCKET_ASSERT(m_gl.isCurrent());
    }
    deleteAttachmentObjects();
}

void WeightedBlendedTransparency::deleteAttachmentObjects()
{
    if (m_framebuffer != 0)
    {
        m_gl->glDeleteFramebuffers(1, &m_framebuffer);
        m_framebuffer = 0;
    }
    deleteTexture(m_gl, *m_textures, m_accumulationTexture);
    deleteTexture(m_gl, *m_textures, m_revealageTexture);
    m_attachedDepthTexture = 0;
    m_attachedGeneration   = 0;
    m_width                = 0;
    m_height               = 0;
}

}  // namespace QtRocket::Gui
