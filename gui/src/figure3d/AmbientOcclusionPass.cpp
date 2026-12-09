#include "QtRocket/gui/figure3d/AmbientOcclusionPass.h"

#include <array>
#include <expected>
#include <memory>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The locations of the uniforms AmbientOcclusionPass's constructor requires
/// (requireUniformLocation()), in Java's order: an error naming the first one @p program lacks.
[[nodiscard]] Result<AmbientOcclusionPass::Uniforms> resolveUniforms(const ShaderProgram& program)
{
    AmbientOcclusionPass::Uniforms                      uniforms;
    const std::array<std::pair<std::string, GLint*>, 9> locations{{
        {"projection", &uniforms.projection},
        {"inverseProjection", &uniforms.inverseProjection},
        {"screenSize", &uniforms.screenSize},
        {"radius", &uniforms.radius},
        {"strength", &uniforms.strength},
        {"bias", &uniforms.bias},
        {"sampleCount", &uniforms.sampleCount},
        {"screenTexture", &uniforms.screenTexture},
        {"depthTexture", &uniforms.depthTexture},
    }};
    for (const auto& [name, location] : locations)
    {
        const Result<GLint> found = program.requireUniformLocation(name);
        if (!found.has_value())
        {
            return std::unexpected(found.error());
        }
        *location = *found;
    }
    return uniforms;
}

}  // namespace

Result<std::unique_ptr<AmbientOcclusionPass>> AmbientOcclusionPass::create(
    const GlFunctions& gl, const FullscreenQuad& quad, TextureStateManager& textures, int width,
    int height)
{
    QTROCKET_ASSERT(gl.isCurrent());
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kScreenQuadVertexShader, ShaderProgram::kAmbientOcclusionFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(std::move(program.error()));
    }
    Result<std::unique_ptr<PostProcessTarget>> output =
        PostProcessTarget::create(gl, "Ambient occlusion", width, height, &textures);
    if (!output.has_value())
    {
        (*program)->release();
        return std::unexpected(std::move(output.error()));
    }
    const Result<Uniforms> uniforms = resolveUniforms(**program);
    if (!uniforms.has_value())
    {
        (*output)->release();
        (*program)->release();
        return std::unexpected(uniforms.error());
    }
    // The textures' units, once (the constructor's glUniform1i() of screenTexture and
    // depthTexture).
    (*program)->use();
    (*program)->setUniformInt(uniforms->screenTexture, kInputTextureUnit);
    (*program)->setUniformInt(uniforms->depthTexture, kDepthTextureUnit);
    (*program)->unbind();
    return std::make_unique<AmbientOcclusionPass>(Token{}, gl, quad, textures, std::move(*program),
                                                  *uniforms, std::move(*output));
}

AmbientOcclusionPass::AmbientOcclusionPass(Token /*token*/, GlFunctions gl,
                                           const FullscreenQuad&              quad,
                                           TextureStateManager&               textures,
                                           std::unique_ptr<ShaderProgram>     program,
                                           const Uniforms&                    uniforms,
                                           std::unique_ptr<PostProcessTarget> output)
  : m_gl(std::move(gl)),
    m_quad(&quad),
    m_textures(&textures),
    m_program(std::move(program)),
    m_uniforms(uniforms),
    m_output(std::move(output))
{
}

AmbientOcclusionPass::~AmbientOcclusionPass() = default;

void AmbientOcclusionPass::render(GLuint inputTexture, GLuint depthTexture,
                                  const Matrix4f&                projectionMatrix,
                                  const GraphicsQualitySettings& quality)
{
    if (inputTexture == 0 || depthTexture == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_program->programId() != 0);

    m_output->bind();
    m_gl->glClear(GL_COLOR_BUFFER_BIT);
    m_gl->glDisable(GL_DEPTH_TEST);

    m_program->use();
    m_program->setUniformMatrix4f(m_uniforms.projection, projectionMatrix.data());
    Matrix4f inverseProjection;
    inverseProjection.set(projectionMatrix).invert();
    m_program->setUniformMatrix4f(m_uniforms.inverseProjection, inverseProjection.data());
    // glUniform2f() (ShaderProgram has no vec2 setter; the program is current).
    m_gl->glUniform2f(m_uniforms.screenSize, static_cast<float>(m_output->width()),
                      static_cast<float>(m_output->height()));
    m_program->setUniformFloat(m_uniforms.radius, quality.getAmbientOcclusionRadius());
    m_program->setUniformFloat(m_uniforms.strength, quality.getAmbientOcclusionStrength());
    m_program->setUniformFloat(m_uniforms.bias, GraphicsQualitySettings::getAmbientOcclusionBias());
    m_program->setUniformInt(m_uniforms.sampleCount, quality.getAmbientOcclusionSampleCount());

    m_textures->bindTexture(kInputTextureUnit, GL_TEXTURE_2D, inputTexture);
    m_textures->setTextureParams(GL_TEXTURE_2D, inputTexture, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE,
                                 GL_LINEAR, GL_LINEAR);
    m_textures->bindTexture(kDepthTextureUnit, GL_TEXTURE_2D, depthTexture);
    m_textures->setTextureParams(GL_TEXTURE_2D, depthTexture, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE,
                                 GL_NEAREST, GL_NEAREST);

    m_quad->draw();

    m_program->unbind();
    m_output->unbind();
    m_gl->glEnable(GL_DEPTH_TEST);
    ++m_framesRendered;
}

Result<void> AmbientOcclusionPass::resize(int width, int height)
{
    return m_output->resize(width, height);
}

void AmbientOcclusionPass::release()
{
    m_program->release();
    m_output->release();
}

}  // namespace QtRocket::Gui
