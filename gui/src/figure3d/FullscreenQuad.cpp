#include "QtRocket/gui/figure3d/FullscreenQuad.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureBinder.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The floats of a vertex's position and texture coordinates.
constexpr GLint kPositionComponents          = 2;
constexpr GLint kTextureCoordinateComponents = 2;
constexpr int   kFloatsPerVertex             = kPositionComponents + kTextureCoordinateComponents;
constexpr auto  kVertexStrideBytes = static_cast<GLsizei>(kFloatsPerVertex * sizeof(float));
constexpr std::uintptr_t kTextureCoordinateOffsetBytes = kPositionComponents * sizeof(float);

/// The quad's floats.
constexpr std::size_t kQuadFloats =
    std::size_t{FullscreenQuad::kVertexCount} * std::size_t{kFloatsPerVertex};
using QuadVertices = std::array<float, kQuadFloats>;

/// The two triangles: x, y, u, v (FullscreenQuad.VERTICES).
constexpr QuadVertices kVertices{
    -1.0F, 1.0F,  0.0F, 1.0F,  //
    -1.0F, -1.0F, 0.0F, 0.0F,  //
    1.0F,  -1.0F, 1.0F, 0.0F,  //
    -1.0F, 1.0F,  0.0F, 1.0F,  //
    1.0F,  -1.0F, 1.0F, 0.0F,  //
    1.0F,  1.0F,  1.0F, 1.0F,  //
};

}  // namespace

Result<std::unique_ptr<FullscreenQuad>> FullscreenQuad::create(const GlFunctions& gl)
{
    QTROCKET_ASSERT(gl.isCurrent());
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kScreenQuadVertexShader, ShaderProgram::kScreenQuadFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(std::move(program.error()));
    }
    const Result<GLint> textureUniform = (*program)->requireUniformLocation("screenTexture");
    if (!textureUniform.has_value())
    {
        return std::unexpected(textureUniform.error());
    }
    const Result<GLint> gammaCorrectionUniform =
        (*program)->requireUniformLocation("applyGammaCorrection");
    if (!gammaCorrectionUniform.has_value())
    {
        return std::unexpected(gammaCorrectionUniform.error());
    }
    return std::make_unique<FullscreenQuad>(Token{}, gl, std::move(*program), *textureUniform,
                                            *gammaCorrectionUniform);
}

FullscreenQuad::FullscreenQuad(Token /*token*/, GlFunctions gl,
                               std::unique_ptr<ShaderProgram> program, GLint textureUniform,
                               GLint gammaCorrectionUniform)
  : m_gl(std::move(gl)),
    m_program(std::move(program)),
    m_textureUniform(textureUniform),
    m_gammaCorrectionUniform(gammaCorrectionUniform)
{
    m_gl->glGenVertexArrays(1, &m_vertexArray);
    m_gl->glGenBuffers(1, &m_vertexBuffer);
    m_gl->glBindVertexArray(m_vertexArray);
    m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_vertexBuffer);
    m_gl->glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(kVertices)),
                       kVertices.data(), GL_STATIC_DRAW);
    m_gl->glEnableVertexAttribArray(0);
    m_gl->glVertexAttribPointer(0, kPositionComponents, GL_FLOAT, GL_FALSE, kVertexStrideBytes,
                                nullptr);
    m_gl->glEnableVertexAttribArray(1);
    m_gl->glVertexAttribPointer(1, kTextureCoordinateComponents, GL_FLOAT, GL_FALSE,
                                kVertexStrideBytes,
                                std::bit_cast<const void*>(kTextureCoordinateOffsetBytes));
    m_gl->glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_gl->glBindVertexArray(0);
}

FullscreenQuad::~FullscreenQuad()
{
    if (m_vertexArray != 0 && m_gl.isCurrent())
    {
        m_gl->glDeleteVertexArrays(1, &m_vertexArray);
        m_gl->glDeleteBuffers(1, &m_vertexBuffer);
    }
}

void FullscreenQuad::draw() const
{
    m_gl->glBindVertexArray(m_vertexArray);
    m_gl->glDrawArrays(GL_TRIANGLES, 0, kVertexCount);
    m_gl->glBindVertexArray(0);
}

void FullscreenQuad::drawTexture(GLuint textureId, TextureBinder& binder) const
{
    m_program->use();
    binder.bindTexture(kTextureUnit, GL_TEXTURE_2D, textureId);
    m_gl->glUniform1i(m_textureUniform, kTextureUnit);
    m_gl->glUniform1i(m_gammaCorrectionUniform, 0);
    draw();
}

void FullscreenQuad::copyTextureTo(const RenderTarget& target, GLuint textureId, int width,
                                   int height) const
{
    target.bind();
    m_gl->glViewport(0, 0, width, height);
    m_gl->glDisable(GL_DEPTH_TEST);
    m_gl->glClear(GL_COLOR_BUFFER_BIT);
    drawTextureDirect(textureId, false);
    m_gl->glEnable(GL_DEPTH_TEST);
    target.unbind();
}

void FullscreenQuad::present(GLuint textureId, int width, int height) const
{
    present(textureId, width, height, m_gl.defaultFramebuffer());
}

void FullscreenQuad::present(GLuint textureId, int width, int height, GLuint framebuffer) const
{
    if (textureId == 0)
    {
        return;
    }
    GLenum presentBuffer = GL_COLOR_ATTACHMENT0;
    if (framebuffer == 0)
    {
        GLboolean doubleBuffered = GL_FALSE;
        m_gl->glGetBooleanv(GL_DOUBLEBUFFER, &doubleBuffered);
        presentBuffer = doubleBuffered != GL_FALSE ? GL_BACK : GL_FRONT;
    }
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    m_gl->glDrawBuffer(presentBuffer);
    m_gl->glDepthMask(GL_TRUE);
    m_gl->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    m_gl->glViewport(0, 0, width, height);
    m_gl->glDisable(GL_DEPTH_TEST);
    m_gl->glDisable(GL_SCISSOR_TEST);
    m_gl->glDisable(GL_STENCIL_TEST);
    m_gl->glDisable(GL_BLEND);
    m_gl->glDisable(GL_CULL_FACE);
    m_gl->glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    // Gamma is applied in the shader, so that presentation does not depend on whether the
    // platform's default framebuffer converts to sRGB.
    m_gl->glDisable(GL_FRAMEBUFFER_SRGB);

    drawTextureDirect(textureId, true);

    m_gl->glEnable(GL_FRAMEBUFFER_SRGB);
    m_gl->glEnable(GL_DEPTH_TEST);
}

void FullscreenQuad::release()
{
    if (m_vertexArray == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_program->release();
    m_gl->glDeleteVertexArrays(1, &m_vertexArray);
    m_gl->glDeleteBuffers(1, &m_vertexBuffer);
    m_vertexArray  = 0;
    m_vertexBuffer = 0;
}

void FullscreenQuad::drawTextureDirect(GLuint textureId, bool applyGammaCorrection) const
{
    m_program->use();
    m_gl->glActiveTexture(GL_TEXTURE0);
    m_gl->glBindTexture(GL_TEXTURE_2D, textureId);
    m_gl->glUniform1i(m_textureUniform, kTextureUnit);
    m_gl->glUniform1i(m_gammaCorrectionUniform, applyGammaCorrection ? 1 : 0);
    draw();
    if (applyGammaCorrection)
    {
        m_gl->glUniform1i(m_gammaCorrectionUniform, 0);
    }
}

}  // namespace QtRocket::Gui
