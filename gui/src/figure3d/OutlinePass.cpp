#include "QtRocket/gui/figure3d/OutlinePass.h"

#include <array>
#include <expected>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The locations of the uniforms OutlinePass's constructor requires (requireUniformLocation()),
/// in Java's order: an error naming the first one @p program lacks.
[[nodiscard]] Result<OutlinePass::Uniforms> resolveUniforms(const ShaderProgram& program)
{
    OutlinePass::Uniforms                               uniforms;
    const std::array<std::pair<std::string, GLint*>, 4> locations{{
        {"selectionTexture", &uniforms.selectionTexture},
        {"outlineColor", &uniforms.outlineColor},
        {"outlineWidth", &uniforms.outlineWidth},
        {"screenSize", &uniforms.screenSize},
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

/// Switches the capability @p capability on or off.
void setEnabled(const GlFunctions& gl, GLenum capability, bool enabled)
{
    if (enabled)
    {
        gl->glEnable(capability);
    }
    else
    {
        gl->glDisable(capability);
    }
}

}  // namespace

Result<std::unique_ptr<OutlinePass>> OutlinePass::create(const GlFunctions& gl,
                                                         const Resources&   resources,
                                                         const Vector4f& selectionColor, int width,
                                                         int height)
{
    QTROCKET_ASSERT(gl.isCurrent());
    QTROCKET_ASSERT(resources.mainProgram != nullptr && resources.mainUniforms != nullptr &&
                    resources.quad != nullptr && resources.textures != nullptr);
    Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kOutlineVertexShader, ShaderProgram::kOutlineFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(std::move(program.error()));
    }
    Result<std::unique_ptr<PostProcessTarget>> output =
        PostProcessTarget::create(gl, "Outline output", width, height, resources.textures);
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
    auto pass = std::make_unique<OutlinePass>(Token{}, gl, resources, selectionColor,
                                              std::move(*program), *uniforms, std::move(*output));
    if (Result<void> mask = pass->createMaskFramebuffer(); !mask.has_value())
    {
        pass->release();
        return std::unexpected(std::move(mask.error()));
    }
    return pass;
}

OutlinePass::OutlinePass(Token /*token*/, GlFunctions gl, const Resources& resources,
                         const Vector4f&                selectionColor,
                         std::unique_ptr<ShaderProgram> outlineProgram, const Uniforms& uniforms,
                         std::unique_ptr<PostProcessTarget> output)
  : m_gl(std::move(gl)),
    m_resources(resources),
    m_selectionColor(selectionColor),
    m_program(std::move(outlineProgram)),
    m_uniforms(uniforms),
    m_output(std::move(output)),
    m_width(m_output->width()),
    m_height(m_output->height())
{
}

OutlinePass::~OutlinePass()
{
    if (m_gl.isCurrent())
    {
        deleteMaskFramebuffer();
    }
}

Result<void> OutlinePass::render(GLuint inputTexture, const FramePlan& plan,
                                 std::span<const SceneObject> objects, GlMeshCache& meshes,
                                 const Matrix4f& viewMatrix, const Matrix4f& projectionMatrix)
{
    QTROCKET_ASSERT(plan.objects().size() == objects.size());
    QTROCKET_ASSERT(m_program->programId() != 0);
    m_hasSelection = !plan.pass(FramePlan::PassKind::OUTLINE).draws.empty();

    // Always through the output, so that frames with and without a selection follow one path.
    m_output->bind();
    m_gl->glViewport(0, 0, m_width, m_height);
    m_gl->glClear(GL_COLOR_BUFFER_BIT);
    // drawScreenTexture(): the scene from the previous pass.
    m_gl->glDisable(GL_DEPTH_TEST);
    m_resources.quad->drawTexture(inputTexture, *m_resources.textures);

    Result<void> drawn;
    if (m_hasSelection)
    {
        drawn = drawMask(plan, objects, meshes, viewMatrix, projectionMatrix);
        if (drawn.has_value())
        {
            m_output->bind();
            renderOutlinePostProcess();
        }
    }

    // Ready for the next pass.
    m_output->unbind();
    m_gl->glEnable(GL_DEPTH_TEST);
    return drawn;
}

Result<void> OutlinePass::drawMask(const FramePlan& plan, std::span<const SceneObject> objects,
                                   GlMeshCache& meshes, const Matrix4f& viewMatrix,
                                   const Matrix4f& projectionMatrix)
{
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_maskFramebuffer);
    m_gl->glClearColor(0.0F, 0.0F, 0.0F, 0.0F);
    m_gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // The selected objects white into the mask.
    const ShaderProgram&      program  = *m_resources.mainProgram;
    const MainShaderUniforms& uniforms = *m_resources.mainUniforms;
    program.use();
    program.setUniformMatrix4f(uniforms.projection, projectionMatrix.data());
    program.setUniformMatrix4f(uniforms.view, viewMatrix.data());
    program.setUniformInt(uniforms.forceWhite, 1);
    m_gl->glEnable(GL_DEPTH_TEST);

    Result<void> drawn;
    for (const FramePlan::Draw& draw : plan.pass(FramePlan::PassKind::OUTLINE).draws)
    {
        QTROCKET_ASSERT(draw.object < objects.size());
        const SceneObject& object = objects[draw.object];
        QTROCKET_ASSERT(plan.object(draw.object).sceneObjectId == object.getId());
        const Result<const GlMesh*> mesh = meshes.meshFor(object);
        if (!mesh.has_value())
        {
            drawn = std::unexpected(mesh.error());
            break;
        }
        // The plan's state of the draw: the frame's culling and the depth test, as Java leaves
        // them.
        setEnabled(m_gl, GL_CULL_FACE, draw.cull);
        setEnabled(m_gl, GL_DEPTH_TEST, draw.depthTest);
        program.setUniformMatrix4f(uniforms.model, object.getModelMatrix().data());
        (*mesh)->render();
    }

    program.setUniformInt(uniforms.forceWhite, 0);
    setEnabled(m_gl, GL_CULL_FACE, plan.cullsBackFaces());
    return drawn;
}

void OutlinePass::renderOutlinePostProcess()
{
    m_gl->glDisable(GL_DEPTH_TEST);
    m_gl->glEnable(GL_BLEND);
    m_gl->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_program->use();
    m_resources.textures->bindTexture(kMaskTextureUnit, GL_TEXTURE_2D, m_maskTexture);
    m_program->setUniformInt(m_uniforms.selectionTexture, kMaskTextureUnit);
    m_program->setUniformVector4f(m_uniforms.outlineColor, m_selectionColor.x, m_selectionColor.y,
                                  m_selectionColor.z, m_selectionColor.w);
    m_program->setUniformFloat(m_uniforms.outlineWidth, kSelectionOutlineWidth);
    // glUniform2f() (ShaderProgram has no vec2 setter; the program is current).
    m_gl->glUniform2f(m_uniforms.screenSize, static_cast<float>(m_width),
                      static_cast<float>(m_height));

    m_resources.quad->draw();

    m_gl->glDisable(GL_BLEND);
    m_gl->glEnable(GL_DEPTH_TEST);
}

Result<void> OutlinePass::resize(int width, int height)
{
    QTROCKET_ASSERT(m_gl.isCurrent());
    if (Result<void> resized = m_output->resize(width, height); !resized.has_value())
    {
        return resized;
    }
    m_width  = width;
    m_height = height;
    deleteMaskFramebuffer();
    return createMaskFramebuffer();
}

void OutlinePass::release()
{
    if (m_program->programId() == 0 && m_maskFramebuffer == 0 && m_maskTexture == 0 &&
        m_maskDepthRenderbuffer == 0 && m_output->framebuffer() == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_program->release();
    m_output->release();
    deleteMaskFramebuffer();
}

Result<void> OutlinePass::createMaskFramebuffer()
{
    QTROCKET_ASSERT(m_gl.isCurrent());
    m_gl->glGenFramebuffers(1, &m_maskFramebuffer);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_maskFramebuffer);

    // createTexture(): bound to unit 0, so that the shadow map's binding on unit 2 stays.
    m_gl->glActiveTexture(GL_TEXTURE0);
    m_gl->glGenTextures(1, &m_maskTexture);
    m_gl->glBindTexture(GL_TEXTURE_2D, m_maskTexture);
    m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, m_width, m_height, 0, GL_RGBA,
                       GL_UNSIGNED_BYTE, nullptr);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // The texture was bound behind the manager's back: it forgets what it knew.
    m_resources.textures->reset();
    m_gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_maskTexture,
                                 0);

    m_gl->glGenRenderbuffers(1, &m_maskDepthRenderbuffer);
    m_gl->glBindRenderbuffer(GL_RENDERBUFFER, m_maskDepthRenderbuffer);
    m_gl->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_width, m_height);
    m_gl->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                                    m_maskDepthRenderbuffer);

    const GLenum status = m_gl->glCheckFramebufferStatus(GL_FRAMEBUFFER);
    m_gl->glBindFramebuffer(GL_FRAMEBUFFER, m_gl.defaultFramebuffer());
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        deleteMaskFramebuffer();
        return fail(ErrorCode::UNKNOWN,
                    std::format("Mask framebuffer is not complete (status 0x{:04X})", status));
    }
    return {};
}

void OutlinePass::deleteMaskFramebuffer()
{
    if (m_maskFramebuffer != 0)
    {
        m_gl->glDeleteFramebuffers(1, &m_maskFramebuffer);
        m_maskFramebuffer = 0;
    }
    if (m_maskTexture != 0)
    {
        m_resources.textures->evictTexture(m_maskTexture);
        m_gl->glDeleteTextures(1, &m_maskTexture);
        m_maskTexture = 0;
    }
    if (m_maskDepthRenderbuffer != 0)
    {
        m_gl->glDeleteRenderbuffers(1, &m_maskDepthRenderbuffer);
        m_maskDepthRenderbuffer = 0;
    }
}

}  // namespace QtRocket::Gui
