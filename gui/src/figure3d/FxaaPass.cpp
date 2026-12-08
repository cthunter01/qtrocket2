#include "QtRocket/gui/figure3d/FxaaPass.h"

#include <array>
#include <expected>
#include <memory>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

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

/// The locations of the uniforms FXAAPass's constructor requires (requireUniformLocation()), in
/// Java's order: an error naming the first one @p program lacks.
[[nodiscard]] Result<FxaaPass::Uniforms> resolveUniforms(const ShaderProgram& program)
{
    FxaaPass::Uniforms                                  uniforms;
    const std::array<std::pair<std::string, GLint*>, 3> locations{{
        {"screenTexture", &uniforms.screenTexture},
        {"rt_w", &uniforms.renderTargetWidth},
        {"rt_h", &uniforms.renderTargetHeight},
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

Result<std::unique_ptr<FxaaPass>> FxaaPass::create(const GlFunctions&    gl,
                                                   const FullscreenQuad& quad,
                                                   TextureStateManager* textures, int width,
                                                   int height)
{
    QTROCKET_ASSERT(gl.isCurrent());
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kFxaaVertexShader, ShaderProgram::kFxaaFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(std::move(program.error()));
    }
    const Result<Uniforms> uniforms = resolveUniforms(**program);
    if (!uniforms.has_value())
    {
        (*program)->release();
        return std::unexpected(uniforms.error());
    }
    Result<std::unique_ptr<PostProcessTarget>> output =
        PostProcessTarget::create(gl, "FXAA", width, height, textures);
    if (!output.has_value())
    {
        (*program)->release();
        return std::unexpected(std::move(output.error()));
    }
    // The input's unit, once (the constructor's shader.setUniformInt(screenTextureUniform, 0)).
    (*program)->use();
    (*program)->setUniformInt(uniforms->screenTexture, kInputTextureUnit);
    (*program)->unbind();
    return std::make_unique<FxaaPass>(Token{}, gl, quad, std::move(*program), *uniforms,
                                      std::move(*output));
}

FxaaPass::FxaaPass(Token /*token*/, GlFunctions gl, const FullscreenQuad& quad,
                   std::unique_ptr<ShaderProgram> program, const Uniforms& uniforms,
                   std::unique_ptr<PostProcessTarget> output)
  : m_gl(std::move(gl)),
    m_quad(&quad),
    m_program(std::move(program)),
    m_uniforms(uniforms),
    m_output(std::move(output))
{
}

FxaaPass::~FxaaPass() = default;

void FxaaPass::render(GLuint inputTexture)
{
    QTROCKET_ASSERT(m_program->programId() != 0);
    m_output->bind();
    m_gl->glClear(GL_COLOR_BUFFER_BIT);
    m_gl->glDisable(GL_DEPTH_TEST);

    m_program->use();
    m_program->setUniformFloat(m_uniforms.renderTargetWidth, static_cast<float>(m_output->width()));
    m_program->setUniformFloat(m_uniforms.renderTargetHeight,
                               static_cast<float>(m_output->height()));

    m_gl->glActiveTexture(GL_TEXTURE0);  // kInputTextureUnit
    m_gl->glBindTexture(GL_TEXTURE_2D, inputTexture);

    m_quad->draw();

    m_program->unbind();
    m_output->unbind();
    m_gl->glEnable(GL_DEPTH_TEST);
    ++m_framesRendered;
}

Result<void> FxaaPass::resize(int width, int height)
{
    return m_output->resize(width, height);
}

void FxaaPass::release()
{
    m_program->release();
    m_output->release();
}

}  // namespace QtRocket::Gui
